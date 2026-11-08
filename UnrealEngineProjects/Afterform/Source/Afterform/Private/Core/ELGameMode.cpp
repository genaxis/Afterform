#include "Core/ELGameMode.h"

#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "AbilitySystem/Effects/ELGameplayEffects.h"
#include "AbilitySystem/Attributes/ELHealthSet.h"
#include "Characters/ELHeroCharacter.h"
#include "Characters/ELStatusEffectsComponent.h"
#include "Core/ELGameplayTags.h"
#include "Core/ELPlayerController.h"
#include "Core/ELPlayerState.h"
#include "Core/ELRunSubsystem.h"
#include "Engine/World.h"
#include "Afterform.h"
#include "GameFramework/GameStateBase.h"
#include "TimerManager.h"
#include "UI/ELHUD.h"
#include "World/ELAbyssGenerator.h"
#include "World/ELSoulShell.h"

namespace ELGameRoutes
{
	/** Where an attempt ends. */
	static const TCHAR* InterworldMap = TEXT("/Game/Afterform/Maps/L_ELInterworld");
}

AELGameMode::AELGameMode()
{
	DefaultPawnClass = AELHeroCharacter::StaticClass();
	PlayerControllerClass = AELPlayerController::StaticClass();
	PlayerStateClass = AELPlayerState::StaticClass();
	HUDClass = AELHUD::StaticClass();
	SoulShellClass = AELSoulShell::StaticClass();
}

UClass* AELGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	const UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	UClass* Chosen = Run && InController ? Run->FindHero(InController->PlayerState) : nullptr;
	return Chosen ? Chosen : Super::GetDefaultPawnClassForController_Implementation(InController);
}

void AELGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	Super::HandleStartingNewPlayer_Implementation(NewPlayer);
	if (UELRunSubsystem* Run = UELRunSubsystem::Get(this))
	{
		AELPlayerState* ELPlayerState = NewPlayer ? NewPlayer->GetPlayerState<AELPlayerState>() : nullptr;
		AELHeroCharacter* Hero = NewPlayer ? Cast<AELHeroCharacter>(NewPlayer->GetPawn()) : nullptr;
		Run->RestorePlayer(ELPlayerState, Hero);
		if (Hero && Run->IsSecondChanceSpent(ELPlayerState))
		{
			SpendSecondChance(Hero);
		}
	}

	// GDD 22.13: a player whose thread was severed comes back as the hero left, and everyone is told.
	const APlayerState* Arrived = NewPlayer ? NewPlayer->PlayerState.Get() : nullptr;
	if (Arrived && SeveredKeys.Remove(UELRunSubsystem::GetPlayerKey(Arrived)) > 0)
	{
		BroadcastMessage(FText::Format(NSLOCTEXT("Afterform", "ThreadRestored", "{0} is back: the thread holds again"), FText::FromString(Arrived->GetPlayerName())), 4.0f);
	}
}

void AELGameMode::Logout(AController* Exiting)
{
	const APlayerController* Leaving = Cast<APlayerController>(Exiting);
	const APlayerState* Gone = Leaving ? Leaving->PlayerState.Get() : nullptr;
	if (Gone && !Leaving->IsLocalController())
	{
		// GDD 22.14: the hero was written down as it left (AELPlayerController::PawnLeavingGame); rejoining brings it back.
		SeveredKeys.Add(UELRunSubsystem::GetPlayerKey(Gone));
		BroadcastMessage(FText::Format(NSLOCTEXT("Afterform", "ThreadSevered", "{0}: the thread is severed. Rejoining brings the hero back as it left."), FText::FromString(Gone->GetPlayerName())), 5.0f);
	}
	Super::Logout(Exiting);
}

void AELGameMode::BeginFinale()
{
	UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	if (bDiving || !Run)
	{
		return;
	}
	Run->BeginFinale();
	TravelSoon(ELAbyssGenerator::GetDimensionMap(ELAbyssGenerator::HeartDimension), NSLOCTEXT("Afterform", "FinaleStarted", "The Heart of the Rift draws you in"));
}

void AELGameMode::BeginDive(const FString& TargetMap)
{
	TravelSoon(TargetMap, NSLOCTEXT("Afterform", "DiveStarted", "The Abyss takes you"));
}

void AELGameMode::BeginPortalTravel(const FString& TargetMap)
{
	TravelSoon(TargetMap, NSLOCTEXT("Afterform", "PortalStarted", "The portal opens"));
}

void AELGameMode::BeginReturnHome()
{
	TravelSoon(ELGameRoutes::InterworldMap, NSLOCTEXT("Afterform", "ReturnStarted", "The Interworld calls you back"));
}

void AELGameMode::BeginResume()
{
	UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	if (!bDiving && Run && Run->ResumeAttempt())
	{
		// At once, without storing heroes: the heroes of the hub have nothing to do with the attempt.
		bDiving = true;
		GetWorld()->ServerTravel(ELAbyssGenerator::GetDimensionMap(Run->GetRun().EnteredPortal.Dimension));
	}
}

void AELGameMode::TravelSoon(const FString& TargetMap, const FText& Message)
{
	if (bDiving)
	{
		return;
	}
	bDiving = true;
	BroadcastMessage(Message, DiveDelay + 0.5f);

	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this, TargetMap]()
	{
		if (UELRunSubsystem* Run = UELRunSubsystem::Get(this))
		{
			Run->Checkpoint(GetAllHeroes());
		}
		GetWorld()->ServerTravel(TargetMap);
	}), FMath::Max(DiveDelay, 0.01f), false);
}

TArray<AELHeroCharacter*> AELGameMode::GetAllHeroes() const
{
	TArray<AELHeroCharacter*> Heroes;
	if (!GameState)
	{
		return Heroes;
	}

	for (const APlayerState* PlayerState : GameState->PlayerArray)
	{
		if (AELHeroCharacter* Hero = PlayerState ? PlayerState->GetPawn<AELHeroCharacter>() : nullptr)
		{
			Heroes.Add(Hero);
		}
	}
	return Heroes;
}

AELHeroCharacter* AELGameMode::SwitchHero(AELHeroCharacter* Hero, TSubclassOf<AELHeroCharacter> NewHeroClass, bool bForce)
{
	AController* Controller = Hero ? Hero->GetController() : nullptr;
	AELPlayerState* ELPlayerState = Hero ? Hero->GetPlayerState<AELPlayerState>() : nullptr;
	if (!Controller || !ELPlayerState || !NewHeroClass || Hero->GetClass() == NewHeroClass || !Hero->IsAlive() || bAttemptOver)
	{
		return nullptr;
	}

	AELPlayerController* PlayerController = Cast<AELPlayerController>(Controller);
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
	ELPlayerState->ResetHeroKit();
	Controller->UnPossess();
	Hero->Destroy();

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AELHeroCharacter* NewHero = GetWorld()->SpawnActor<AELHeroCharacter>(NewHeroClass, SpawnTransform, SpawnParameters);
	if (!NewHero)
	{
		UE_LOG(LogAfterform, Error, TEXT("Could not spawn hero %s."), *GetNameSafe(NewHeroClass));
		return nullptr;
	}

	Controller->Possess(NewHero);
	Controller->SetControlRotation(ViewRotation);
	if (UELRunSubsystem* Run = UELRunSubsystem::Get(this))
	{
		Run->RememberHero(ELPlayerState, NewHeroClass);
	}
	if (PlayerController)
	{
		const FText Message = FText::Format(NSLOCTEXT("Afterform", "SwitchDone", "You are now {0}."), NewHero->GetDisplayName());
		PlayerController->ClientShowMessage(Message, 3.0f);
	}
	UE_LOG(LogAfterform, Log, TEXT("%s switched to %s."), *GetNameSafe(ELPlayerState), *NewHero->GetDisplayName().ToString());
	return NewHero;
}

void AELGameMode::HandleHeroOutOfHealth(AELHeroCharacter* Hero)
{
	if (!Hero || bAttemptOver)
	{
		return;
	}

	// The Broken Halo takes the blow once per dimension: 1 health, a Shock of Return, and no second chance is spent.
	AELPlayerState* HaloPlayer = Hero->GetPlayerState<AELPlayerState>();
	if (HaloPlayer && HaloPlayer->TakeHaloSave())
	{
		if (UELRunSubsystem* Run = UELRunSubsystem::Get(this))
		{
			Run->NoteFall(HaloPlayer, EELFall::Halo);
		}
		Hero->ReviveAt(Hero->GetActorLocation(), 0.0f);
		if (UELAbilitySystemComponent* AbilitySystem = Hero->GetELAbilitySystem())
		{
			AbilitySystem->SetNumericAttributeBase(UELHealthSet::GetHealthAttribute(), 1.0f);
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateReturnProtection), ReturnProtectionDuration);
		}
		if (Hero->GetStatusEffects())
		{
			Hero->GetStatusEffects()->HoldEffect(EELStatusEffect::Shock, 1);
		}
		BroadcastMessage(NSLOCTEXT("Afterform", "HaloBroke", "The Broken Halo takes the blow"), 2.0f);
		return;
	}

	const TArray<AELHeroCharacter*> Heroes = GetAllHeroes();
	const bool bSolo = Heroes.Num() <= 1;

	int32 LivingAllies = 0;
	for (const AELHeroCharacter* Other : Heroes)
	{
		if (Other && Other != Hero && Other->IsAlive())
		{
			++LivingAllies;
		}
	}

	if (bSolo)
	{
		const AELPlayerState* ELPlayerState = Hero->GetPlayerState<AELPlayerState>();
		if (ELPlayerState && !ELPlayerState->IsSecondChanceUsed())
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

void AELGameMode::StartReturnProtocol(AELHeroCharacter* Hero)
{
	if (UELRunSubsystem* Run = UELRunSubsystem::Get(this))
	{
		Run->NoteFall(Hero->GetPlayerState(), EELFall::SecondChance);
	}
	if (AELPlayerController* PlayerController = Cast<AELPlayerController>(Hero->GetController()))
	{
		PlayerController->ClientShowMessage(NSLOCTEXT("Afterform", "ReturnProtocolStart", "You fell... The Return Protocol is pulling you back."), ReturnDelay + 1.0f);
	}

	FTimerHandle ReturnHandle;
	TWeakObjectPtr<AELHeroCharacter> WeakHero(Hero);
	GetWorldTimerManager().SetTimer(ReturnHandle, FTimerDelegate::CreateUObject(this, &AELGameMode::FinishReturnProtocol, WeakHero), FMath::Max(ReturnDelay, 0.01f), false);
}

void AELGameMode::FinishReturnProtocol(TWeakObjectPtr<AELHeroCharacter> WeakHero)
{
	AELHeroCharacter* Hero = WeakHero.Get();
	AELPlayerState* ELPlayerState = Hero ? Hero->GetPlayerState<AELPlayerState>() : nullptr;
	UELAbilitySystemComponent* AbilitySystem = Hero ? Hero->GetELAbilitySystem() : nullptr;
	if (!Hero || !ELPlayerState || !AbilitySystem || bAttemptOver)
	{
		return;
	}

	Hero->ReviveAt(Hero->GetLastSafeLocation(), ReturnHealthFraction);

	// Brief protection.
	AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateReturnProtection), ReturnProtectionDuration);

	// Strong short debuff.
	FGameplayEffectSpecHandle WeaknessSpec = AbilitySystem->MakeOutgoingSpec(UELReturnWeaknessEffect::StaticClass(), 1.0f, AbilitySystem->MakeEffectContext());
	if (WeaknessSpec.IsValid())
	{
		WeaknessSpec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataDuration, ReturnWeaknessDuration);
		WeaknessSpec.Data->DynamicGrantedTags.AddTag(ELGameplayTags::StateReturnWeakness);
		AbilitySystem->ApplyGameplayEffectSpecToSelf(*WeaknessSpec.Data.Get());
	}

	SpendSecondChance(Hero);

	// The Ash of the First Return: nothing can stun the hero for a moment.
	if (ELPlayerState->HasArtifact(EELArtifact::AshOfFirstReturn))
	{
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateStandFirst), ELArtifacts::AshSeconds);
	}

	if (AELPlayerController* PlayerController = Cast<AELPlayerController>(Hero->GetController()))
	{
		PlayerController->ClientShowMessage(NSLOCTEXT("Afterform", "ReturnProtocolDone", "Second chance spent. Weakened for a while. The next death ends the attempt."), 5.0f);
	}
	UE_LOG(LogAfterform, Log, TEXT("Return Protocol used by %s."), *GetNameSafe(Hero));
}

void AELGameMode::SpendSecondChance(AELHeroCharacter* Hero)
{
	AELPlayerState* ELPlayerState = Hero->GetPlayerState<AELPlayerState>();
	UELAbilitySystemComponent* AbilitySystem = Hero->GetELAbilitySystem();
	if (!ELPlayerState || !AbilitySystem)
	{
		return;
	}

	// Minor scar until the end of the dimension.
	FGameplayEffectSpecHandle ScarSpec = AbilitySystem->MakeOutgoingSpec(UELReturnScarEffect::StaticClass(), 1.0f, AbilitySystem->MakeEffectContext());
	FActiveGameplayEffectHandle ScarHandle;
	if (ScarSpec.IsValid())
	{
		ScarHandle = AbilitySystem->ApplyGameplayEffectSpecToSelf(*ScarSpec.Data.Get());
	}
	ELPlayerState->ConsumeSecondChance(ScarHandle);
}

void AELGameMode::StartSoulForm(AELHeroCharacter* Hero)
{
	if (UELRunSubsystem* Run = UELRunSubsystem::Get(this))
	{
		Run->NoteFall(Hero->GetPlayerState(), EELFall::Soul);
	}
	Hero->EnterSoulForm();

	if (SoulShellClass)
	{
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector ShellLocation = Hero->GetActorLocation() - FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight());
		if (AELSoulShell* Shell = GetWorld()->SpawnActor<AELSoulShell>(SoulShellClass, ShellLocation, FRotator::ZeroRotator, SpawnParameters))
		{
			Shell->SetOwnerHero(Hero);
		}
	}

	if (AELPlayerController* PlayerController = Cast<AELPlayerController>(Hero->GetController()))
	{
		PlayerController->ClientShowMessage(NSLOCTEXT("Afterform", "SoulFormStart", "Soul Form. An ally can restore you by holding Interact at your shell."), 6.0f);
	}
}

void AELGameMode::EndAttempt()
{
	if (bAttemptOver)
	{
		return;
	}

	bAttemptOver = true;
	BroadcastMessage(NSLOCTEXT("Afterform", "AttemptOver", "The attempt is over. The Interworld calls you back..."), RestartDelay);

	UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	if (Run && Run->IsAttemptRunning())
	{
		bDefeatGoesHome = true;
		Run->FinishAttempt(EELAttemptOutcome::Defeat);
	}

	FTimerHandle RestartHandle;
	GetWorldTimerManager().SetTimer(RestartHandle, this, &AELGameMode::RestartAttempt, FMath::Max(RestartDelay, 0.01f), false);
	UE_LOG(LogAfterform, Log, TEXT("Attempt over, restarting in %.1f seconds."), RestartDelay);
}

void AELGameMode::RestartAttempt()
{
	// A map opened on its own, for level work and tests, simply starts over.
	GetWorld()->ServerTravel(bDefeatGoesHome ? FString(ELGameRoutes::InterworldMap) : FString(TEXT("?Restart")), false);
}

void AELGameMode::BroadcastMessage(const FText& Message, float Duration) const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AELPlayerController* PlayerController = Cast<AELPlayerController>(It->Get()))
		{
			PlayerController->ClientShowMessage(Message, Duration);
		}
	}
}
