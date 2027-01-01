#include "Core/GameMode_AF.h"

#include "Data/ArtifactData_AF.h"
#include "Data/EconomyData_AF.h"
#include "Data/GameData_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/PlayerController_AF.h"
#include "Core/PlayerState_AF.h"
#include "Core/RunSubsystem_AF.h"
#include "Core/SessionSubsystem_AF.h"
#include "Engine/World.h"
#include "Afterform.h"
#include "GameFramework/GameStateBase.h"
#include "TimerManager.h"
#include "UI/HUD_AF.h"
#include "World/AbyssGenerator_AF.h"
#include "World/SoulShell_AF.h"

namespace GameRoutes_AF
{
	/** Where an attempt ends. */
	static const TCHAR* InterworldMap = TEXT("/Game/Afterform/Maps/L_Interworld");
}

AGameMode_AF::AGameMode_AF()
{
	DefaultPawnClass = AHeroCharacter_AF::StaticClass();
	PlayerControllerClass = APlayerController_AF::StaticClass();
	PlayerStateClass = APlayerState_AF::StaticClass();
	HUDClass = AHUD_AF::StaticClass();
	SoulShellClass = ASoulShell_AF::StaticClass();
}

UClass* AGameMode_AF::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	UClass* Chosen = Run && InController ? Run->FindHero(InController->PlayerState) : nullptr;
	return Chosen ? Chosen : Super::GetDefaultPawnClassForController_Implementation(InController);
}

void AGameMode_AF::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	Super::HandleStartingNewPlayer_Implementation(NewPlayer);
	if (URunSubsystem_AF* Run = URunSubsystem_AF::Get(this))
	{
		APlayerState_AF* PlayerState_AF = NewPlayer ? NewPlayer->GetPlayerState<APlayerState_AF>() : nullptr;
		AHeroCharacter_AF* Hero = NewPlayer ? Cast<AHeroCharacter_AF>(NewPlayer->GetPawn()) : nullptr;
		Run->RestorePlayer(PlayerState_AF, Hero);
		if (Hero && Run->IsSecondChanceSpent(PlayerState_AF))
		{
			SpendSecondChance(Hero);
		}
	}

	// GDD 22.13: a player whose thread was severed comes back as the hero left, and everyone is told in the team chat;
	// so is a guest who comes into this game for the first time (a map change brings every guest in again: not a join).
	const APlayerState* Arrived = NewPlayer ? NewPlayer->PlayerState.Get() : nullptr;
	if (Arrived && !NewPlayer->IsLocalController())
	{
		const FString Key = URunSubsystem_AF::GetPlayerKey(Arrived);
		USessionSubsystem_AF* Sessions = USessionSubsystem_AF::Get(this);
		const bool bNew = Sessions && Sessions->NoteTeamMember(Key);
		if (SeveredKeys.Remove(Key) > 0)
		{
			TellTeam(ETeamEvent_AF::Returned, Arrived);
		}
		else if (bNew)
		{
			TellTeam(ETeamEvent_AF::Joined, Arrived);
		}
	}
}

namespace LoginTools_AF
{
	/** Test tool: this many next guests are refused at the door (each refusal takes one off). */
	static TAutoConsoleVariable<int32> CVarRejectLogins(TEXT("Afterform.Net.RejectLogins"), 0,
		TEXT("Test tool: the host refuses this many next connections, as a host that is still loading does over Steam."));
}

void AGameMode_AF::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	const int32 Left = LoginTools_AF::CVarRejectLogins.GetValueOnGameThread();
	if (ErrorMessage.IsEmpty() && Left > 0)
	{
		LoginTools_AF::CVarRejectLogins->Set(Left - 1, ECVF_SetByConsole);
		ErrorMessage = TEXT("Connection rejected (Afterform.Net.RejectLogins)");
		UE_LOG(LogAfterform, Display, TEXT("A guest was turned away on purpose: %d refusals left"), Left - 1);
	}
}

void AGameMode_AF::Logout(AController* Exiting)
{
	const APlayerController* Leaving = Cast<APlayerController>(Exiting);
	const APlayerState* Gone = Leaving ? Leaving->PlayerState.Get() : nullptr;
	if (Gone && !Leaving->IsLocalController())
	{
		// GDD 22.14: the hero was written down as it left (APlayerController_AF::PawnLeavingGame); rejoining brings it back.
		SeveredKeys.Add(URunSubsystem_AF::GetPlayerKey(Gone));
		TellTeam(ETeamEvent_AF::Left, Gone);
	}
	Super::Logout(Exiting);
}

void AGameMode_AF::BeginFinale()
{
	URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	if (bDiving || !Run)
	{
		return;
	}
	Run->BeginFinale();
	TravelSoon(AbyssGenerator_AF::GetDimensionMap(AbyssGenerator_AF::HeartDimension), NSLOCTEXT("Afterform", "FinaleStarted", "The Heart of the Rift draws you in"));
}

void AGameMode_AF::BeginDive(const FString& TargetMap)
{
	TravelSoon(TargetMap, NSLOCTEXT("Afterform", "DiveStarted", "The Abyss takes you"));
}

void AGameMode_AF::BeginPortalTravel(const FString& TargetMap)
{
	TravelSoon(TargetMap, NSLOCTEXT("Afterform", "PortalStarted", "The portal opens"));
}

void AGameMode_AF::BeginReturnHome()
{
	TravelSoon(GameRoutes_AF::InterworldMap, NSLOCTEXT("Afterform", "ReturnStarted", "The Interworld calls you back"));
}

void AGameMode_AF::BeginResume()
{
	URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	if (!bDiving && Run && Run->ResumeAttempt())
	{
		// At once, without storing heroes: the heroes of the hub have nothing to do with the attempt.
		bDiving = true;
		// An attempt saved between two dimensions waits in the Abyss (2026-11-09).
		GetWorld()->ServerTravel(Run->IsBackInAbyss() ? FString(AbyssGenerator_AF::AbyssMap) : AbyssGenerator_AF::GetDimensionMap(Run->GetRun().EnteredPortal.Dimension));
	}
}

void AGameMode_AF::TravelSoon(const FString& TargetMap, const FText& Message)
{
	if (bDiving)
	{
		return;
	}
	bDiving = true;
	BroadcastMessage(Message, DiveDelay + 0.5f);

	// The view fills with mist while the heroes still move, and stays so through the load (no cut between maps).
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController_AF* PlayerController = Cast<APlayerController_AF>(It->Get()))
		{
			PlayerController->ClientCoverWithMist(DiveDelay);
		}
	}

	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this, TargetMap]()
	{
		if (URunSubsystem_AF* Run = URunSubsystem_AF::Get(this))
		{
			Run->Checkpoint(GetAllHeroes());
		}
		GetWorld()->ServerTravel(TargetMap);
	}), FMath::Max(DiveDelay, 0.01f), false);
}

TArray<AHeroCharacter_AF*> AGameMode_AF::GetAllHeroes() const
{
	TArray<AHeroCharacter_AF*> Heroes;
	if (!GameState)
	{
		return Heroes;
	}

	for (const APlayerState* PlayerState : GameState->PlayerArray)
	{
		if (AHeroCharacter_AF* Hero = PlayerState ? PlayerState->GetPawn<AHeroCharacter_AF>() : nullptr)
		{
			Heroes.Add(Hero);
		}
	}
	return Heroes;
}

AHeroCharacter_AF* AGameMode_AF::SwitchHero(AHeroCharacter_AF* Hero, TSubclassOf<AHeroCharacter_AF> NewHeroClass, bool bForce)
{
	AController* Controller = Hero ? Hero->GetController() : nullptr;
	APlayerState_AF* PlayerState_AF = Hero ? Hero->GetPlayerState<APlayerState_AF>() : nullptr;
	if (!Controller || !PlayerState_AF || !NewHeroClass || Hero->GetClass() == NewHeroClass || !Hero->IsAlive() || bAttemptOver)
	{
		return nullptr;
	}

	APlayerController_AF* PlayerController = Cast<APlayerController_AF>(Controller);
	if (!bForce && Hero->IsEnemyNearby(SwitchEnemyDistance))
	{
		if (PlayerController)
		{
			PlayerController->ClientShowMessage(NSLOCTEXT("Afterform", "SwitchRefused", "Enemies are too close to change heroes."), 2.0f);
		}
		return nullptr;
	}

	// The new hero takes the old one's place; its PossessedBy grants the new kit.
	const FTransform SpawnTransform = Hero->GetActorTransform();
	const FRotator ViewRotation = Controller->GetControlRotation();
	PlayerState_AF->ResetHeroKit();
	Controller->UnPossess();
	Hero->Destroy();

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AHeroCharacter_AF* NewHero = GetWorld()->SpawnActor<AHeroCharacter_AF>(NewHeroClass, SpawnTransform, SpawnParameters);
	if (!NewHero)
	{
		UE_LOG(LogAfterform, Error, TEXT("Could not spawn hero %s."), *GetNameSafe(NewHeroClass));
		return nullptr;
	}

	Controller->Possess(NewHero);
	Controller->SetControlRotation(ViewRotation);
	if (URunSubsystem_AF* Run = URunSubsystem_AF::Get(this))
	{
		Run->RememberHero(PlayerState_AF, NewHeroClass);
	}
	if (PlayerController)
	{
		const FText Message = FText::Format(NSLOCTEXT("Afterform", "SwitchDone", "You are now {0}."), NewHero->GetDisplayName());
		PlayerController->ClientShowMessage(Message, 3.0f);
	}
	UE_LOG(LogAfterform, Log, TEXT("%s switched to %s."), *GetNameSafe(PlayerState_AF), *NewHero->GetDisplayName().ToString());
	return NewHero;
}

void AGameMode_AF::HandleHeroOutOfHealth(AHeroCharacter_AF* Hero)
{
	if (!Hero || bAttemptOver)
	{
		return;
	}
	URunSubsystem_AF::NoteStat(Hero->GetPlayerState(), EStat_AF::Death);

	// The Broken Halo takes the blow once per dimension: 1 health, a Shock of Return, and no second chance is spent.
	APlayerState_AF* HaloPlayer = Hero->GetPlayerState<APlayerState_AF>();
	if (HaloPlayer && HaloPlayer->TakeHaloSave())
	{
		if (URunSubsystem_AF* Run = URunSubsystem_AF::Get(this))
		{
			Run->NoteFall(HaloPlayer, EFall_AF::Halo);
		}
		Hero->ReviveAt(Hero->GetActorLocation(), 0.0f);
		if (UAbilitySystemComponent_AF* AbilitySystem = Hero->GetELAbilitySystem())
		{
			AbilitySystem->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), 1.0f);
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateReturnProtection), ReturnProtectionDuration);
		}
		if (Hero->GetStatusEffects())
		{
			Hero->GetStatusEffects()->HoldEffect(EStatusEffect_AF::Shock, 1);
		}
		BroadcastMessage(NSLOCTEXT("Afterform", "HaloBroke", "The Broken Halo takes the blow"), 2.0f);
		return;
	}

	const TArray<AHeroCharacter_AF*> Heroes = GetAllHeroes();
	const bool bSolo = Heroes.Num() <= 1;

	int32 LivingAllies = 0;
	for (const AHeroCharacter_AF* Other : Heroes)
	{
		if (Other && Other != Hero && Other->IsAlive())
		{
			++LivingAllies;
		}
	}

	if (bSolo)
	{
		const APlayerState_AF* PlayerState_AF = Hero->GetPlayerState<APlayerState_AF>();
		if (PlayerState_AF && !PlayerState_AF->IsSecondChanceUsed())
		{
			StartReturnProtocol(Hero);
		}
		else
		{
			EndAttempt();
		}
		return;
	}

	if (LivingAllies > 0)
	{
		StartSoulForm(Hero);
	}
	else
	{
		EndAttempt();
	}
}

void AGameMode_AF::StartReturnProtocol(AHeroCharacter_AF* Hero)
{
	if (URunSubsystem_AF* Run = URunSubsystem_AF::Get(this))
	{
		Run->NoteFall(Hero->GetPlayerState(), EFall_AF::SecondChance);
	}
	if (APlayerController_AF* PlayerController = Cast<APlayerController_AF>(Hero->GetController()))
	{
		PlayerController->ClientShowMessage(NSLOCTEXT("Afterform", "ReturnProtocolStart", "You fell... The Return Protocol is pulling you back."), ReturnDelay + 1.0f);
	}

	FTimerHandle ReturnHandle;
	TWeakObjectPtr<AHeroCharacter_AF> WeakHero(Hero);
	GetWorldTimerManager().SetTimer(ReturnHandle, FTimerDelegate::CreateUObject(this, &AGameMode_AF::FinishReturnProtocol, WeakHero), FMath::Max(ReturnDelay, 0.01f), false);
}

void AGameMode_AF::FinishReturnProtocol(TWeakObjectPtr<AHeroCharacter_AF> WeakHero)
{
	AHeroCharacter_AF* Hero = WeakHero.Get();
	APlayerState_AF* PlayerState_AF = Hero ? Hero->GetPlayerState<APlayerState_AF>() : nullptr;
	UAbilitySystemComponent_AF* AbilitySystem = Hero ? Hero->GetELAbilitySystem() : nullptr;
	if (!Hero || !PlayerState_AF || !AbilitySystem || bAttemptOver)
	{
		return;
	}

	Hero->ReviveAt(Hero->GetLastSafeLocation(), ReturnHealthFraction);

	// Brief protection.
	AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateReturnProtection), ReturnProtectionDuration);

	// Strong short debuff.
	FGameplayEffectSpecHandle WeaknessSpec = AbilitySystem->MakeOutgoingSpec(UReturnWeaknessEffect_AF::StaticClass(), 1.0f, AbilitySystem->MakeEffectContext());
	if (WeaknessSpec.IsValid())
	{
		WeaknessSpec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataDuration, ReturnWeaknessDuration);
		WeaknessSpec.Data->DynamicGrantedTags.AddTag(GameplayTags_AF::StateReturnWeakness);
		AbilitySystem->ApplyGameplayEffectSpecToSelf(*WeaknessSpec.Data.Get());
	}

	SpendSecondChance(Hero);

	// The Ash of the First Return: nothing can stun the hero for a moment.
	if (PlayerState_AF->HasArtifact(EArtifact_AF::AshOfFirstReturn))
	{
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateStandFirst), GameData_AF::GetArtifacts()->AshSeconds);
	}

	if (APlayerController_AF* PlayerController = Cast<APlayerController_AF>(Hero->GetController()))
	{
		PlayerController->ClientShowMessage(NSLOCTEXT("Afterform", "ReturnProtocolDone", "Second chance spent. Weakened for a while. The next death ends the attempt."), 5.0f);
	}
	UE_LOG(LogAfterform, Log, TEXT("Return Protocol used by %s."), *GetNameSafe(Hero));
}

void AGameMode_AF::SpendSecondChance(AHeroCharacter_AF* Hero)
{
	APlayerState_AF* PlayerState_AF = Hero->GetPlayerState<APlayerState_AF>();
	UAbilitySystemComponent_AF* AbilitySystem = Hero->GetELAbilitySystem();
	if (!PlayerState_AF || !AbilitySystem)
	{
		return;
	}

	// Minor scar until the end of the dimension: it lives on this map's player state and is not brought to the next
	// map once the dimension is left (URunSubsystem_AF::NoteBackInAbyss).
	FGameplayEffectSpecHandle ScarSpec = AbilitySystem->MakeOutgoingSpec(UReturnScarEffect_AF::StaticClass(), 1.0f, AbilitySystem->MakeEffectContext());
	if (ScarSpec.IsValid())
	{
		AbilitySystem->ApplyGameplayEffectSpecToSelf(*ScarSpec.Data.Get());
	}
	PlayerState_AF->ConsumeSecondChance();
}

void AGameMode_AF::StartSoulForm(AHeroCharacter_AF* Hero)
{
	if (URunSubsystem_AF* Run = URunSubsystem_AF::Get(this))
	{
		Run->NoteFall(Hero->GetPlayerState(), EFall_AF::Soul);
	}
	Hero->EnterSoulForm();

	if (SoulShellClass)
	{
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector ShellLocation = Hero->GetActorLocation() - FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight());
		if (ASoulShell_AF* Shell = GetWorld()->SpawnActor<ASoulShell_AF>(SoulShellClass, ShellLocation, FRotator::ZeroRotator, SpawnParameters))
		{
			Shell->SetOwnerHero(Hero);
		}
	}

	if (APlayerController_AF* PlayerController = Cast<APlayerController_AF>(Hero->GetController()))
	{
		PlayerController->ClientShowMessage(NSLOCTEXT("Afterform", "SoulFormStart", "Soul Form. An ally can restore you by holding Interact at your shell."), 6.0f);
	}
	TellTeam(ETeamEvent_AF::Fell, Hero->GetPlayerState());
}

void AGameMode_AF::EndAttempt()
{
	if (bAttemptOver)
	{
		return;
	}

	bAttemptOver = true;
	BroadcastMessage(NSLOCTEXT("Afterform", "AttemptOver", "The attempt is over. The Interworld calls you back..."), RestartDelay);

	URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	if (Run && Run->IsAttemptRunning())
	{
		bDefeatGoesHome = true;
		Run->FinishAttempt(EAttemptOutcome_AF::Defeat);
	}

	FTimerHandle RestartHandle;
	GetWorldTimerManager().SetTimer(RestartHandle, this, &AGameMode_AF::RestartAttempt, FMath::Max(RestartDelay, 0.01f), false);
	UE_LOG(LogAfterform, Log, TEXT("Attempt over, restarting in %.1f seconds."), RestartDelay);
}

void AGameMode_AF::RestartAttempt()
{
	// A map opened on its own, for level work and tests, simply starts over.
	GetWorld()->ServerTravel(bDefeatGoesHome ? FString(GameRoutes_AF::InterworldMap) : FString(TEXT("?Restart")), false);
}

void AGameMode_AF::BroadcastMessage(const FText& Message, float Duration) const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController_AF* PlayerController = Cast<APlayerController_AF>(It->Get()))
		{
			PlayerController->ClientShowMessage(Message, Duration);
		}
	}
}

void AGameMode_AF::TellTeam(ETeamEvent_AF Event, const APlayerState* Who, const APlayerState* Other) const
{
	if (!Who || bDiving)
	{
		return;
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController_AF* PlayerController = Cast<APlayerController_AF>(It->Get()))
		{
			PlayerController->ClientHearTeamEvent(Event, Who->GetPlayerName(), Who->GetPlayerId(), Other ? Other->GetPlayerName() : FString());
		}
	}
}
