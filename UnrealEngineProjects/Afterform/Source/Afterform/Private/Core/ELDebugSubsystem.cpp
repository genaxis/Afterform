#include "Core/ELDebugSubsystem.h"

#include "AbilitySystem/Attributes/ELHealthSet.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/Effects/ELGameplayEffects.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterData.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Characters/ELStatusEffectsComponent.h"
#include "Core/ELGameplayTags.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "World/ELProjectile.h"
#include "World/ELTelegraphActor.h"

DEFINE_LOG_CATEGORY_STATIC(LogAfterformDebug, Log, All);

UELDebugSubsystem* UELDebugSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UELDebugSubsystem>() : nullptr;
}

bool UELDebugSubsystem::AreEnemiesFrozen(const UObject* WorldContext)
{
	const UELDebugSubsystem* Debug = Get(WorldContext);
	return Debug && Debug->bEnemiesFrozen;
}

bool UELDebugSubsystem::AreAbilitiesFree(const UObject* WorldContext)
{
	const UELDebugSubsystem* Debug = Get(WorldContext);
	return Debug && Debug->bAbilitiesFree;
}

bool UELDebugSubsystem::AreEnemyTelegraphsShown(const UObject* WorldContext)
{
	const UELDebugSubsystem* Debug = Get(WorldContext);
	return !Debug || Debug->bEnemyTelegraphsShown;
}

bool UELDebugSubsystem::AreHeroAttackAreasShown(const UObject* WorldContext)
{
	const UELDebugSubsystem* Debug = Get(WorldContext);
	return Debug && Debug->bHeroAttackAreasShown;
}

bool UELDebugSubsystem::IsCollisionShown(const UObject* WorldContext)
{
	const UELDebugSubsystem* Debug = Get(WorldContext);
	return Debug && Debug->bCollisionShown;
}

bool UELDebugSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	// Only worlds that play (a game or Play In Editor), never the editor's own world.
	const UWorld* World = Cast<UWorld>(Outer);
	return World && (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE);
}

AELHeroCharacter* UELDebugSubsystem::GetFirstHero() const
{
	UWorld* World = GetWorld();
	if (const APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr)
	{
		if (AELHeroCharacter* Hero = Cast<AELHeroCharacter>(PlayerController->GetPawn()))
		{
			return Hero;
		}
	}
	for (TActorIterator<AELHeroCharacter> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void UELDebugSubsystem::Report(const FString& Message)
{
	LastMessage = Message;
	LastMessageTime = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0f;
	UE_LOG(LogAfterformDebug, Display, TEXT("%s"), *Message);
}

void UELDebugSubsystem::SetEnemiesFrozen(bool bFrozen)
{
	bEnemiesFrozen = bFrozen;
	UWorld* World = GetWorld();
	if (!World || !bFrozen)
	{
		Report(bFrozen ? TEXT("Enemies frozen") : TEXT("Enemies resumed"));
		return;
	}
	// The fight stops at once: attacks in progress are cancelled (their telegraphs go), shots in flight vanish.
	for (TActorIterator<AELEnemyCharacter> It(World); It; ++It)
	{
		if (UAbilitySystemComponent* AbilitySystem = It->GetAbilitySystemComponent())
		{
			FGameplayTagContainer AttackTags(ELGameplayTags::AbilityEnemyAttack);
			AbilitySystem->CancelAbilities(&AttackTags);
		}
		It->GetCharacterMovement()->StopMovementImmediately();
	}
	for (TActorIterator<AELProjectile> It(World); It; ++It)
	{
		if (Cast<AELEnemyCharacter>(It->GetOwner()))
		{
			It->Destroy();
		}
	}
	Report(TEXT("Enemies frozen"));
}

void UELDebugSubsystem::SetGodMode(bool bEnabled)
{
	if (bGodMode == bEnabled)
	{
		return;
	}
	bGodMode = bEnabled;
	// The same invulnerability the game uses (State.Invulnerable): no damage, no negative effects.
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		if (UAbilitySystemComponent* AbilitySystem = It->GetAbilitySystemComponent())
		{
			if (bEnabled)
			{
				AbilitySystem->AddLooseGameplayTag(ELGameplayTags::StateInvulnerable, 1, EGameplayTagReplicationState::TagOnly);
			}
			else
			{
				AbilitySystem->RemoveLooseGameplayTag(ELGameplayTags::StateInvulnerable, 1, EGameplayTagReplicationState::TagOnly);
			}
		}
	}
	Report(bEnabled ? TEXT("God mode on") : TEXT("God mode off"));
}

void UELDebugSubsystem::SetAbilitiesFree(bool bFree)
{
	bAbilitiesFree = bFree;
	if (bFree)
	{
		RefillHeroes();
	}
	Report(bFree ? TEXT("Abilities free: no cooldowns, no costs") : TEXT("Abilities cost again"));
}

void UELDebugSubsystem::CycleTimeScale()
{
	SetTimeScale(TimeScale > 0.75f ? 0.5f : TimeScale > 0.375f ? 0.25f : 1.0f);
}

void UELDebugSubsystem::SetTimeScale(float Scale)
{
	TimeScale = FMath::Clamp(Scale, 0.05f, 4.0f);
	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), TimeScale);
	Report(FString::Printf(TEXT("Game speed x%.2f"), TimeScale));
}

void UELDebugSubsystem::RefillHeroes()
{
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		AELHeroCharacter* Hero = *It;
		UAbilitySystemComponent* AbilitySystem = Hero->GetAbilitySystemComponent();
		if (!AbilitySystem || !Hero->IsAlive())
		{
			continue;
		}
		bool bFound = false;
		AbilitySystem->SetNumericAttributeBase(UELHealthSet::GetHealthAttribute(), Hero->GetMaxHealth());
		AbilitySystem->SetNumericAttributeBase(UELHealthSet::GetPostureAttribute(), Hero->GetMaxPosture());
		const float MaxResource = AbilitySystem->GetGameplayAttributeValue(UELResourceSet::GetMaxResourceAttribute(), bFound);
		if (bFound)
		{
			AbilitySystem->SetNumericAttributeBase(UELResourceSet::GetResourceAttribute(), MaxResource);
		}
		const float MaxCharge = AbilitySystem->GetGameplayAttributeValue(UELResourceSet::GetMaxUltimateChargeAttribute(), bFound);
		if (bFound)
		{
			AbilitySystem->SetNumericAttributeBase(UELResourceSet::GetUltimateChargeAttribute(), MaxCharge);
		}
		if (UELStatusEffectsComponent* Effects = Hero->GetStatusEffects())
		{
			for (const EELStatusEffect Effect : UELStatusEffectsComponent::GetHandledEffects())
			{
				Effects->ClearEffect(Effect);
			}
		}
		AbilitySystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(ELGameplayTags::Cooldown));
	}
	Report(TEXT("Heroes refilled"));
}

void UELDebugSubsystem::KillAllEnemies()
{
	TArray<AELEnemyCharacter*> Living;
	for (TActorIterator<AELEnemyCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsAlive())
		{
			Living.Add(*It);
		}
	}
	int32 Killed = 0;
	for (AELEnemyCharacter* Enemy : Living)
	{
		UAbilitySystemComponent* AbilitySystem = IsValid(Enemy) && Enemy->IsAlive() ? Enemy->GetAbilitySystemComponent() : nullptr;
		if (!AbilitySystem)
		{
			continue;
		}
		// Anchors, seals and armor do not protect it: the blow is unblockable and the invulnerability is lifted.
		AbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateInvulnerable, 0, EGameplayTagReplicationState::TagOnly);
		FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(UELDamageEffect::StaticClass(), 1.0f, AbilitySystem->MakeEffectContext());
		if (Spec.IsValid())
		{
			Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataDamage, 1000000.0f);
			Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataPosture, 0.0f);
			Spec.Data->AddDynamicAssetTag(ELGameplayTags::DamageTypeUnblockable);
			AbilitySystem->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
			++Killed;
		}
	}
	Report(FString::Printf(TEXT("Killed %d enemies"), Killed));
}

TArray<AELEnemyCharacter*> UELDebugSubsystem::GetBosses() const
{
	TArray<AELEnemyCharacter*> Bosses;
	for (TActorIterator<AELEnemyCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsBoss() && !It->IsDecoy() && It->IsAlive())
		{
			Bosses.Add(*It);
		}
	}
	Bosses.Sort([](const AELEnemyCharacter& A, const AELEnemyCharacter& B) { return A.GetDisplayName().ToString() < B.GetDisplayName().ToString(); });
	return Bosses;
}

void UELDebugSubsystem::TeleportToNextBoss()
{
	AELHeroCharacter* Hero = GetFirstHero();
	const TArray<AELEnemyCharacter*> Bosses = GetBosses();
	if (!Hero || Bosses.Num() == 0)
	{
		Report(TEXT("No living boss on this map"));
		return;
	}
	BossCursor = (BossCursor + 1) % Bosses.Num();
	const AELEnemyCharacter* Boss = Bosses[BossCursor];

	// 30 m from the boss on the side of the hero, on the ground found there.
	FVector Away = (Hero->GetActorLocation() - Boss->GetActorLocation()).GetSafeNormal2D();
	if (Away.IsNearlyZero())
	{
		Away = -Boss->GetActorForwardVector();
	}
	FVector Spot = Boss->GetActorLocation() + Away * 3000.0f;
	FHitResult Ground;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ELDebugTeleport), false, Hero);
	if (GetWorld()->LineTraceSingleByObjectType(Ground, Spot + FVector(0.0f, 0.0f, 5000.0f), Spot - FVector(0.0f, 0.0f, 20000.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
	{
		Spot = Ground.ImpactPoint;
	}
	Hero->SetActorLocationAndRotation(Spot + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 50.0f), (-Away).Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
	Hero->GetCharacterMovement()->StopMovementImmediately();
	if (APlayerController* PlayerController = Cast<APlayerController>(Hero->GetController()))
	{
		PlayerController->SetControlRotation(FRotator(-10.0f, (-Away).Rotation().Yaw, 0.0f));
	}
	Report(FString::Printf(TEXT("Teleported to %s (%d / %d)"), *Boss->GetDisplayName().ToString(), BossCursor + 1, Bosses.Num()));
}

void UELDebugSubsystem::SpawnEnemies(const FString& DataName, int32 Count)
{
	AELHeroCharacter* Hero = GetFirstHero();
	const FString Path = FString::Printf(TEXT("/Game/Afterform/Data/Enemies/DA_ELEnemy%s.DA_ELEnemy%s"), *DataName, *DataName);
	UELEnemyData* Data = LoadObject<UELEnemyData>(nullptr, *Path);
	if (!Hero || !Data)
	{
		Report(FString::Printf(TEXT("No enemy data %s"), *Path));
		return;
	}
	Count = FMath::Clamp(Count, 1, 20);
	const FVector Front = Hero->GetActorLocation() + Hero->GetActorForwardVector().GetSafeNormal2D() * 2500.0f;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		// A small circle in front of the hero, facing it.
		const float Angle = 2.0f * PI * Index / Count;
		const FVector Location = Front + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * (Count > 1 ? 600.0f : 0.0f) + FVector(0.0f, 0.0f, 400.0f);
		const FTransform SpawnTransform((Hero->GetActorLocation() - Location).GetSafeNormal2D().Rotation(), Location);
		if (AELEnemyCharacter* Enemy = GetWorld()->SpawnActorDeferred<AELEnemyCharacter>(AELEnemyCharacter::StaticClass(), SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn))
		{
			Enemy->SetEnemyData(Data);
			Enemy->FinishSpawning(SpawnTransform);
		}
	}
	Report(FString::Printf(TEXT("Spawned %d x %s"), Count, *Data->DisplayName.ToString()));
}

void UELDebugSubsystem::SetBossPhase(int32 Number)
{
	AELHeroCharacter* Hero = GetFirstHero();
	AELEnemyCharacter* Nearest = nullptr;
	for (AELEnemyCharacter* Boss : GetBosses())
	{
		if (Boss->GetPhaseCount() > 0 && (!Nearest || !Hero || FVector::Dist(Boss->GetActorLocation(), Hero->GetActorLocation()) < FVector::Dist(Nearest->GetActorLocation(), Hero->GetActorLocation())))
		{
			Nearest = Boss;
		}
	}
	if (!Nearest)
	{
		Report(TEXT("No boss with phases on this map"));
		return;
	}
	const int32 Index = Number - 1;
	if (Index <= Nearest->GetCurrentPhase() || Index >= Nearest->GetPhaseCount())
	{
		Report(FString::Printf(TEXT("%s is in phase %d of %d; phases only go forward"), *Nearest->GetDisplayName().ToString(), Nearest->GetCurrentPhase() + 1, Nearest->GetPhaseCount()));
		return;
	}
	// Just under the phase's threshold: the boss's own phase check starts it (and every phase in between) next tick.
	const float Health = Nearest->GetMaxHealth() * Nearest->GetPhase(Index)->StartsBelowHealth - 1.0f;
	Nearest->GetAbilitySystemComponent()->SetNumericAttributeBase(UELHealthSet::GetHealthAttribute(), FMath::Max(Health, 1.0f));
	Report(FString::Printf(TEXT("%s -> phase %d"), *Nearest->GetDisplayName().ToString(), Number));
}

TArray<UELDebugSubsystem::FPanelLine> UELDebugSubsystem::GetPanelLines() const
{
	auto Switch = [](const TCHAR* Key, const TCHAR* Label, bool bOn, const TCHAR* OnText = TEXT("ON"), const TCHAR* OffText = TEXT("OFF"))
	{
		return FPanelLine{ Key, Label, bOn ? OnText : OffText, bOn };
	};
	TArray<FPanelLine> Lines;
	Lines.Add(Switch(TEXT("1"), TEXT("Freeze enemies (stop the fight)"), bEnemiesFrozen));
	Lines.Add(Switch(TEXT("2"), TEXT("God mode"), bGodMode));
	Lines.Add(Switch(TEXT("3"), TEXT("No cooldowns, no costs"), bAbilitiesFree));
	Lines.Add(Switch(TEXT("4"), TEXT("Enemy telegraphs"), bEnemyTelegraphsShown, TEXT("SHOWN"), TEXT("HIDDEN")));
	Lines.Add(Switch(TEXT("5"), TEXT("Hero attack areas"), bHeroAttackAreasShown, TEXT("SHOWN"), TEXT("HIDDEN")));
	Lines.Add(Switch(TEXT("6"), TEXT("Capsules and weak points"), bCollisionShown, TEXT("SHOWN"), TEXT("HIDDEN")));
	Lines.Add(FPanelLine{ TEXT("7"), TEXT("Game speed"), FString::Printf(TEXT("x%.2f"), TimeScale), TimeScale < 0.99f });
	Lines.Add(FPanelLine{ TEXT("8"), TEXT("Refill heroes"), TEXT(""), false });
	Lines.Add(FPanelLine{ TEXT("9"), TEXT("Kill all enemies"), TEXT(""), false });
	Lines.Add(FPanelLine{ TEXT("0"), TEXT("Teleport to the next boss"), TEXT(""), false });
	return Lines;
}

void UELDebugSubsystem::HandlePanelKey(int32 Digit)
{
	switch (Digit)
	{
	case 1: SetEnemiesFrozen(!bEnemiesFrozen); break;
	case 2: SetGodMode(!bGodMode); break;
	case 3: SetAbilitiesFree(!bAbilitiesFree); break;
	case 4: SetEnemyTelegraphsShown(!bEnemyTelegraphsShown); Report(bEnemyTelegraphsShown ? TEXT("Enemy telegraphs shown") : TEXT("Enemy telegraphs hidden")); break;
	case 5: SetHeroAttackAreasShown(!bHeroAttackAreasShown); Report(bHeroAttackAreasShown ? TEXT("Hero attack areas shown") : TEXT("Hero attack areas hidden")); break;
	case 6: SetCollisionShown(!bCollisionShown); Report(bCollisionShown ? TEXT("Collision shown") : TEXT("Collision hidden")); break;
	case 7: CycleTimeScale(); break;
	case 8: RefillHeroes(); break;
	case 9: KillAllEnemies(); break;
	case 0: TeleportToNextBoss(); break;
	default: break;
	}
}

#if !UE_BUILD_SHIPPING
namespace ELDebugCommands
{
	/** Runs Action on the debug subsystem of the world the command was typed in. */
	static void WithDebug(UWorld* World, TFunctionRef<void(UELDebugSubsystem&)> Action)
	{
		if (UELDebugSubsystem* Debug = UELDebugSubsystem::Get(World))
		{
			Action(*Debug);
		}
		else
		{
			UE_LOG(LogAfterformDebug, Warning, TEXT("Afterform.Debug commands work only while the game is running (Play In Editor or a game)."));
		}
	}

	/** An on/off switch: no argument toggles, 0 / 1 sets. */
	static bool ReadSwitch(const TArray<FString>& Args, bool bCurrent)
	{
		return Args.Num() > 0 ? FCString::Atoi(*Args[0]) != 0 : !bCurrent;
	}

	static FAutoConsoleCommandWithWorldAndArgs Panel(TEXT("Afterform.Debug.Panel"), TEXT("Opens or closes the debug panel (also F1)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			WithDebug(World, [&](UELDebugSubsystem& Debug) { Debug.SetPanelOpen(ReadSwitch(Args, Debug.IsPanelOpen())); });
		}));
	static FAutoConsoleCommandWithWorldAndArgs Freeze(TEXT("Afterform.Debug.Freeze"), TEXT("Stops (1) or resumes (0) the fight: enemy AI, attacks and boss mechanics. No argument toggles."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			WithDebug(World, [&](UELDebugSubsystem& Debug) { Debug.SetEnemiesFrozen(ReadSwitch(Args, Debug.GetEnemiesFrozen())); });
		}));
	static FAutoConsoleCommandWithWorldAndArgs God(TEXT("Afterform.Debug.God"), TEXT("God mode for the heroes (1 / 0, no argument toggles)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			WithDebug(World, [&](UELDebugSubsystem& Debug) { Debug.SetGodMode(ReadSwitch(Args, Debug.GetGodMode())); });
		}));
	static FAutoConsoleCommandWithWorldAndArgs Free(TEXT("Afterform.Debug.Free"), TEXT("Abilities without cooldowns and costs (1 / 0, no argument toggles)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			WithDebug(World, [&](UELDebugSubsystem& Debug) { Debug.SetAbilitiesFree(ReadSwitch(Args, Debug.GetAbilitiesFree())); });
		}));
	static FAutoConsoleCommandWithWorldAndArgs Telegraphs(TEXT("Afterform.Debug.Telegraphs"), TEXT("Shows (1) or hides (0) enemy telegraphs. No argument toggles."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			WithDebug(World, [&](UELDebugSubsystem& Debug) { Debug.SetEnemyTelegraphsShown(ReadSwitch(Args, Debug.GetEnemyTelegraphsShown())); });
		}));
	static FAutoConsoleCommandWithWorldAndArgs HeroAreas(TEXT("Afterform.Debug.HeroAreas"), TEXT("Draws (1) or stops drawing (0) the areas of hero melee hits."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			WithDebug(World, [&](UELDebugSubsystem& Debug) { Debug.SetHeroAttackAreasShown(ReadSwitch(Args, Debug.GetHeroAttackAreasShown())); });
		}));
	static FAutoConsoleCommandWithWorldAndArgs Collision(TEXT("Afterform.Debug.Collision"), TEXT("Draws (1) or stops drawing (0) capsules and weak points."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			WithDebug(World, [&](UELDebugSubsystem& Debug) { Debug.SetCollisionShown(ReadSwitch(Args, Debug.GetCollisionShown())); });
		}));
	static FAutoConsoleCommandWithWorldAndArgs Speed(TEXT("Afterform.Debug.Speed"), TEXT("Game speed: a value (0.25, 0.5, 1...) or, without one, the next of 1 / 0.5 / 0.25."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			WithDebug(World, [&](UELDebugSubsystem& Debug)
			{
				if (Args.Num() > 0)
				{
					Debug.SetTimeScale(FCString::Atof(*Args[0]));
				}
				else
				{
					Debug.CycleTimeScale();
				}
			});
		}));
	static FAutoConsoleCommandWithWorldAndArgs Refill(TEXT("Afterform.Debug.Refill"), TEXT("Heroes: full health, resource and ultimate, no effects, no cooldowns."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			WithDebug(World, [](UELDebugSubsystem& Debug) { Debug.RefillHeroes(); });
		}));
	static FAutoConsoleCommandWithWorldAndArgs KillAll(TEXT("Afterform.Debug.KillAll"), TEXT("Kills every living enemy."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			WithDebug(World, [](UELDebugSubsystem& Debug) { Debug.KillAllEnemies(); });
		}));
	static FAutoConsoleCommandWithWorldAndArgs NextBoss(TEXT("Afterform.Debug.NextBoss"), TEXT("Teleports the hero to the next living boss of the map."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			WithDebug(World, [](UELDebugSubsystem& Debug) { Debug.TeleportToNextBoss(); });
		}));
	static FAutoConsoleCommandWithWorldAndArgs Spawn(TEXT("Afterform.Debug.Spawn"), TEXT("Spawns enemies in front of the hero: Afterform.Debug.Spawn <Name> [Count], Name = the part after DA_ELEnemy (e.g. AmberBruiser)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			WithDebug(World, [&](UELDebugSubsystem& Debug)
			{
				if (Args.Num() == 0)
				{
					UE_LOG(LogAfterformDebug, Warning, TEXT("Usage: Afterform.Debug.Spawn <Name> [Count]"));
					return;
				}
				Debug.SpawnEnemies(Args[0], Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 1);
			});
		}));
	static FAutoConsoleCommandWithWorldAndArgs BossPhase(TEXT("Afterform.Debug.BossPhase"), TEXT("Moves the nearest boss to phase N (1-based, only forward): Afterform.Debug.BossPhase <N>."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			WithDebug(World, [&](UELDebugSubsystem& Debug) { Debug.SetBossPhase(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 2); });
		}));
}
#endif
