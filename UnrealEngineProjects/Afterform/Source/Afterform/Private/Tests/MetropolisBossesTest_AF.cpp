// The Amber Metropolis bosses in Play In Editor (GDD 15.9):
// - Conductor of the Thirteenth Line: signal lanes warn and go live (a live lane hurts and builds Shock, a dark one is
//   safe), Schedule Change swaps live and safe lanes, Line Fault adds false signals that never go live, death clears them;
// - Mother Traffic Core: red punishes running, attacks follow the lit signal, green speeds the heroes up and brings dash
//   enemies, Intersection lights two signals, Network Overload seals the core and only a clean signal exposes it.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/SignalLanes_AF.h"

namespace MetropolisBossesTestUtils_AF
{
	/** Values shared between the latent steps. */
	struct FBossesTestState
	{
		TWeakObjectPtr<AEnemyCharacter_AF> Boss;
		TArray<int32> LastLive;
		float HealthBefore = 0.0f;
		int32 HoundsBefore = 0;
	};

	static UWorld* GetPlayWorld()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == EWorldType::PIE && Context.World())
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	static AHeroCharacter_AF* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AHeroCharacter_AF>(PlayerController->GetPawn()) : nullptr;
	}

	static TArray<AEnemyCharacter_AF*> FindAllByCode(const TCHAR* Code)
	{
		TArray<AEnemyCharacter_AF*> Result;
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsAlive() && !It->IsActorBeingDestroyed() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == Code)
			{
				Result.Add(*It);
			}
		}
		return Result;
	}

	static void StopAllAI()
	{
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (AController* AIController = It->GetController())
			{
				AIController->UnPossess();
			}
		}
	}

	/** Puts the hero on the ground at a world point. */
	static void PutHero(AHeroCharacter_AF* Hero, const FVector& Ground)
	{
		Hero->SetActorLocation(FVector(Ground.X, Ground.Y, Ground.Z + Hero->GetSimpleCollisionHalfHeight() + 20.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Hero->GetCharacterMovement()->StopMovementImmediately();
	}

	/** Full health and no effects for the hero. */
	static void ResetHero(AHeroCharacter_AF* Hero)
	{
		Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Hero->GetMaxHealth());
		for (const EStatusEffect_AF Effect : UStatusEffectsComponent_AF::GetHandledEffects())
		{
			Hero->GetStatusEffects()->ClearEffect(Effect);
		}
		FGameplayTagContainer Tags;
		Tags.AddTag(GameplayTags_AF::StateStunned);
		Tags.AddTag(GameplayTags_AF::StateShockImmune);
		Tags.AddTag(GameplayTags_AF::StateShockDrain);
		Hero->GetAbilitySystemComponent()->RemoveActiveEffectsWithGrantedTags(Tags);
	}

	/** A plain hit from the hero. */
	static void HeroHits(ACharacterBase_AF* Target, float Damage)
	{
		AHeroCharacter_AF* Hero = GetHero();
		UAbilitySystemComponent* Source = Hero ? Hero->GetAbilitySystemComponent() : nullptr;
		if (!Source || !Target)
		{
			return;
		}
		FGameplayEffectContextHandle Context = Source->MakeEffectContext();
		Context.AddInstigator(Hero, Hero);
		FGameplayEffectSpecHandle Spec = Source->MakeOutgoingSpec(UDamageEffect_AF::StaticClass(), 1.0f, Context);
		Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataDamage, Damage);
		Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataPosture, 0.0f);
		Source->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), Target->GetAbilitySystemComponent());
	}

	static void SetHealthFraction(ACharacterBase_AF* Character, float Fraction)
	{
		Character->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Character->GetMaxHealth() * Fraction);
	}

	/** Lanes in a state. */
	static TArray<int32> LanesIn(const ASignalLanes_AF* Lanes, ELaneState_AF State)
	{
		TArray<int32> Result;
		for (int32 Lane = 0; Lanes && Lane < Lanes->GetLaneCount(); ++Lane)
		{
			if (Lanes->GetLaneState(Lane) == State)
			{
				Result.Add(Lane);
			}
		}
		return Result;
	}

	/** Index of the boss's first attack bound to Signal, or INDEX_NONE. */
	static int32 FindAttackFor(const AEnemyCharacter_AF* Boss, ETrafficSignal_AF Signal, bool bSummon = false)
	{
		for (int32 Index = 0; Index < Boss->GetAttackCount(); ++Index)
		{
			const FEnemyAttack_AF& Attack = Boss->GetAttackAt(Index);
			if (Attack.RequiredSignal == Signal && (!bSummon || Attack.SummonData))
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}
}

using namespace MetropolisBossesTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FBossesStep_AF, TFunction<void()>, Step);
bool FBossesStep_AF::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMiniBossConductorTest_AF, "Afterform.Map.MiniBossConductor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMiniBossConductorTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_AmberMetropolis")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FBossesTestState> State = MakeShared<FBossesTestState>();
	auto Step = [this](TFunction<void()> Function) { ADD_LATENT_AUTOMATION_COMMAND(FBossesStep_AF(MoveTemp(Function))); };
	auto Wait = [this](float Seconds) { ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Seconds)); };

	// Route Marking: a field of 8 lanes; a new schedule warns three of them.
	Step([this, State]()
	{
		const TArray<AEnemyCharacter_AF*> Found = FindAllByCode(TEXT("MINIBOSSENEMY_1"));
		if (!TestEqual(TEXT("The Thirteenth Line has its Conductor"), Found.Num(), 1))
		{
			return;
		}
		AEnemyCharacter_AF* Conductor = Found[0];
		State->Boss = Conductor;
		StopAllAI();
		TestTrue(TEXT("The Conductor shows its voxel model"), Conductor->HasVoxelModel());
		TestTrue(TEXT("The Conductor is a mini-boss"), Conductor->IsBoss());
		ASignalLanes_AF* Lanes = Conductor->GetSignalLanes();
		if (!TestNotNull(TEXT("The Conductor lays its signal lanes"), Lanes))
		{
			return;
		}
		TestEqual(TEXT("Eight lanes"), Lanes->GetLaneCount(), 8);
		Lanes->StartSchedule();
		TestEqual(TEXT("Route Marking warns three lanes"), LanesIn(Lanes, ELaneState_AF::Warning).Num(), 3);

		// A safe lane first.
		AHeroCharacter_AF* Hero = GetHero();
		const TArray<int32> Dark = LanesIn(Lanes, ELaneState_AF::Dark);
		if (Hero && Dark.Num() > 0)
		{
			ResetHero(Hero);
			PutHero(Hero, Lanes->GetLaneCenter(Dark[0]));
			State->HealthBefore = Hero->GetHealth();
		}
		State->LastLive = LanesIn(Lanes, ELaneState_AF::Warning);
	});
	Wait(2.6f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Conductor = State->Boss.Get();
		ASignalLanes_AF* Lanes = Conductor ? Conductor->GetSignalLanes() : nullptr;
		if (!Hero || !Lanes)
		{
			return;
		}
		TestTrue(TEXT("The warned lanes went live"), LanesIn(Lanes, ELaneState_AF::Live) == State->LastLive);
		TestEqual(TEXT("A dark lane is safe"), Hero->GetHealth(), State->HealthBefore);
		PutHero(Hero, Lanes->GetLaneCenter(State->LastLive[0]));
		State->HealthBefore = Hero->GetHealth();
	});
	Wait(1.2f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Conductor = State->Boss.Get();
		if (!Hero || !Conductor)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("A live lane hurts (%.0f -> %.0f)"), State->HealthBefore, Hero->GetHealth()), Hero->GetHealth() < State->HealthBefore);
		TestTrue(TEXT("...and builds Shock"), Hero->GetStatusEffects()->GetBuildup(EStatusEffect_AF::Shock) > 0.0f || Hero->GetStatusEffects()->GetEffectTier(EStatusEffect_AF::Shock) > 0);
		ResetHero(Hero);
		PutHero(Hero, Conductor->GetActorLocation() + FVector(0.0f, 7000.0f, -Conductor->GetSimpleCollisionHalfHeight()));

		// Schedule Change.
		SetHealthFraction(Conductor, 0.6f);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AEnemyCharacter_AF* Conductor = State->Boss.Get();
		ASignalLanes_AF* Lanes = Conductor ? Conductor->GetSignalLanes() : nullptr;
		if (!Lanes)
		{
			return;
		}
		TestEqual(TEXT("Phase 2 (Schedule Change)"), Conductor->GetCurrentPhase(), 1);
		State->LastLive = LanesIn(Lanes, ELaneState_AF::Warning);
		TestEqual(TEXT("Four lanes warn"), State->LastLive.Num(), 4);
		Lanes->StartSchedule();
		const TArray<int32> Next = LanesIn(Lanes, ELaneState_AF::Warning);
		bool bSwapped = Next.Num() == 4;
		for (const int32 Lane : Next)
		{
			bSwapped &= !State->LastLive.Contains(Lane);
		}
		TestTrue(TEXT("The schedule swaps: the safe lanes go live, the live ones become safe"), bSwapped);

		// Line Fault.
		SetHealthFraction(Conductor, 0.3f);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Conductor = State->Boss.Get();
		ASignalLanes_AF* Lanes = Conductor ? Conductor->GetSignalLanes() : nullptr;
		if (!Lanes || !Hero)
		{
			return;
		}
		TestEqual(TEXT("Phase 3 (Line Fault)"), Conductor->GetCurrentPhase(), 2);
		Lanes->StartSchedule();
		const TArray<int32> False = LanesIn(Lanes, ELaneState_AF::FalseSignal);
		TestEqual(TEXT("Two false signals"), False.Num(), 2);
		TestEqual(TEXT("Three real warnings"), LanesIn(Lanes, ELaneState_AF::Warning).Num(), 3);
		if (False.Num() > 0)
		{
			ResetHero(Hero);
			PutHero(Hero, Lanes->GetLaneCenter(False[0]));
			State->HealthBefore = Hero->GetHealth();
			State->LastLive = False;
		}
	});
	Wait(3.0f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Conductor = State->Boss.Get();
		ASignalLanes_AF* Lanes = Conductor ? Conductor->GetSignalLanes() : nullptr;
		if (!Lanes || !Hero || State->LastLive.Num() == 0)
		{
			return;
		}
		TestTrue(TEXT("A false signal never goes live"), Lanes->GetLaneState(State->LastLive[0]) == ELaneState_AF::Dark);
		TestEqual(TEXT("Standing in a false lane is safe"), Hero->GetHealth(), State->HealthBefore);
		HeroHits(Conductor, 100000.0f);
	});
	Wait(0.3f);
	Step([this]()
	{
		int32 Fields = 0;
		for (TActorIterator<ASignalLanes_AF> It(GetPlayWorld()); It; ++It)
		{
			Fields += It->IsActorBeingDestroyed() ? 0 : 1;
		}
		TestEqual(TEXT("The lanes go dark with the Conductor"), Fields, 0);
	});

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBossTrafficCoreTest_AF, "Afterform.Map.BossTrafficCore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossTrafficCoreTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_AmberMetropolis")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FBossesTestState> State = MakeShared<FBossesTestState>();
	auto Step = [this](TFunction<void()> Function) { ADD_LATENT_AUTOMATION_COMMAND(FBossesStep_AF(MoveTemp(Function))); };
	auto Wait = [this](float Seconds) { ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Seconds)); };

	// Learning the Signals: one signal at a time. Red: a running hero is struck.
	Step([this, State]()
	{
		const TArray<AEnemyCharacter_AF*> Found = FindAllByCode(TEXT("BOSSENEMY_1"));
		AHeroCharacter_AF* Hero = GetHero();
		if (!TestEqual(TEXT("The intersection has its Mother Traffic Core"), Found.Num(), 1) || !Hero)
		{
			return;
		}
		AEnemyCharacter_AF* Core = Found[0];
		State->Boss = Core;
		StopAllAI();
		TestTrue(TEXT("The core is a boss"), Core->IsBoss());
		const uint8 Signals = Core->GetActiveSignals();
		TestTrue(TEXT("One signal is lit"), Signals != 0 && (Signals & (Signals - 1)) == 0);
		for (int32 Guard = 0; Guard < 3 && !Core->IsSignalLit(ETrafficSignal_AF::Red); ++Guard)
		{
			Core->AdvanceSignal();
		}
		TestTrue(TEXT("Red comes in turn"), Core->IsSignalLit(ETrafficSignal_AF::Red));
		const int32 RedAttack = FindAttackFor(Core, ETrafficSignal_AF::Red);
		const int32 YellowAttack = FindAttackFor(Core, ETrafficSignal_AF::Yellow);
		TestTrue(TEXT("Under red the red attack may be used"), RedAttack != INDEX_NONE && Core->IsAttackAllowed(RedAttack));
		TestFalse(TEXT("...the yellow one may not"), YellowAttack == INDEX_NONE || Core->IsAttackAllowed(YellowAttack));

		ResetHero(Hero);
		PutHero(Hero, Core->GetActorLocation() + FVector(2000.0f, 0.0f, -Core->GetSimpleCollisionHalfHeight()));
		Hero->GetAbilitySystemComponent()->AddLooseGameplayTag(GameplayTags_AF::StateSprinting);
		State->HealthBefore = Hero->GetHealth();
	});
	Wait(1.2f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Core = State->Boss.Get();
		if (!Hero || !Core)
		{
			return;
		}
		Hero->GetAbilitySystemComponent()->RemoveLooseGameplayTag(GameplayTags_AF::StateSprinting);
		TestTrue(FString::Printf(TEXT("Running under red hurts (%.0f -> %.0f)"), State->HealthBefore, Hero->GetHealth()), Hero->GetHealth() < State->HealthBefore);
		TestTrue(TEXT("...builds Shock"), Hero->GetStatusEffects()->GetBuildup(EStatusEffect_AF::Shock) > 0.0f || Hero->GetStatusEffects()->GetEffectTier(EStatusEffect_AF::Shock) > 0);
		TestTrue(TEXT("...and breaks the signal"), Core->IsSignalViolated());
		ResetHero(Hero);

		// Yellow, then green.
		Core->AdvanceSignal();
		TestTrue(TEXT("Yellow follows red"), Core->IsSignalLit(ETrafficSignal_AF::Yellow));
		Core->AdvanceSignal();
		TestTrue(TEXT("Green follows yellow"), Core->IsSignalLit(ETrafficSignal_AF::Green));
		State->HoundsBefore = FindAllByCode(TEXT("COMMONENEMY_4")).Num();
		const int32 Summon = FindAttackFor(Core, ETrafficSignal_AF::Green, true);
		Core->SetCombatTarget(Hero);
		TestTrue(TEXT("Under green the core calls dash enemies"), Summon != INDEX_NONE && Core->TryStartAttack(Summon));
	});
	Wait(1.6f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Core = State->Boss.Get();
		if (!Hero || !Core)
		{
			return;
		}
		TestTrue(TEXT("Green: a high-speed window for the hero"), Hero->HasGameplayTag(GameplayTags_AF::StateGreenWave));
		TestEqual(TEXT("Two Street Spark Hounds came"), FindAllByCode(TEXT("COMMONENEMY_4")).Num(), State->HoundsBefore + 2);

		// Intersection.
		SetHealthFraction(Core, 0.6f);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AEnemyCharacter_AF* Core = State->Boss.Get();
		if (!Core)
		{
			return;
		}
		TestEqual(TEXT("Phase 2 (Intersection)"), Core->GetCurrentPhase(), 1);
		const uint8 Signals = Core->GetActiveSignals();
		TestTrue(TEXT("Two signals at once"), Signals != 0 && (Signals & (Signals - 1)) != 0);

		// Network Overload.
		SetHealthFraction(Core, 0.3f);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AEnemyCharacter_AF* Core = State->Boss.Get();
		if (!Core)
		{
			return;
		}
		TestEqual(TEXT("Phase 3 (Network Overload)"), Core->GetCurrentPhase(), 2);
		TestTrue(TEXT("The core is sealed"), Core->HasGameplayTag(GameplayTags_AF::StateInvulnerable));

		// A broken signal leaves it sealed.
		Core->NotifySignalViolation();
		Core->AdvanceSignal();
		TestTrue(TEXT("After a broken signal the core stays sealed"), Core->HasGameplayTag(GameplayTags_AF::StateInvulnerable) && !Core->HasGameplayTag(GameplayTags_AF::StateOpen));

		// A clean one opens it (the green dash enemies are destroyed first, in case green is lit).
		for (AEnemyCharacter_AF* Hound : FindAllByCode(TEXT("COMMONENEMY_4")))
		{
			HeroHits(Hound, 10000.0f);
		}
		Core->AdvanceSignal();
		TestFalse(TEXT("A clean signal exposes the core"), Core->HasGameplayTag(GameplayTags_AF::StateInvulnerable));
		TestTrue(TEXT("...it is Open"), Core->HasGameplayTag(GameplayTags_AF::StateOpen));
		HeroHits(Core, 100000.0f);
		TestFalse(TEXT("The exposed core can be destroyed"), Core->IsAlive());
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Core = State->Boss.Get();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("The signals go out with the core"), !Core || Core->GetActiveSignals() == 0);
		TestFalse(TEXT("No high-speed window is left on the hero"), Hero->HasGameplayTag(GameplayTags_AF::StateGreenWave));
	});

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

// Aspect of Lumar: Amber Chain - the domain overloads repeated actions (a short-out locks the key), Network Drain seals
// the heart with amber nodes and drinks the resource, the Amber Cascade charges, an Awakening breaks it, it strikes.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuardianLumarTest_AF, "Afterform.Map.GuardianLumar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGuardianLumarTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_AmberMetropolis")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FBossesTestState> State = MakeShared<FBossesTestState>();
	auto Step = [this](TFunction<void()> Function) { ADD_LATENT_AUTOMATION_COMMAND(FBossesStep_AF(MoveTemp(Function))); };
	auto Wait = [this](float Seconds) { ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Seconds)); };
	const int32 DodgeSlot = AHeroCharacter_AF::GetOverloadSlot(GameplayTags_AF::InputTagAbilityOne);

	// Places the hero in the domain, beside the heart, looking along -X (a dodge goes sideways, staying inside).
	auto PlaceInDomain = [State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Lumar = State->Boss.Get();
		if (Hero && Lumar)
		{
			PutHero(Hero, Lumar->GetActorLocation() + FVector(0.0f, -1300.0f, -Lumar->GetSimpleCollisionHalfHeight()));
			Hero->SetActorRotation(FRotator(0.0f, 180.0f, 0.0f));
			Hero->GetController()->SetControlRotation(FRotator(0.0f, 180.0f, 0.0f));
		}
	};
	auto Dodge = []()
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			// The test presses faster than a dodge recovers (3.5-5 s since 2026-11-07): only the key's load matters here.
			Hero->GetELAbilitySystem()->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(GameplayTags_AF::CooldownDodge));
			Hero->GetELAbilitySystem()->AbilityInputTagPressed(GameplayTags_AF::InputTagAbilityOne);
			Hero->GetELAbilitySystem()->AbilityInputTagReleased(GameplayTags_AF::InputTagAbilityOne);
		}
	};

	Step([this, State, PlaceInDomain]()
	{
		const TArray<AEnemyCharacter_AF*> Found = FindAllByCode(TEXT("GUARDIANENEMY_1"));
		AHeroCharacter_AF* Hero = GetHero();
		if (!TestEqual(TEXT("The Metropolis has its Guardian"), Found.Num(), 1) || !Hero)
		{
			return;
		}
		AEnemyCharacter_AF* Lumar = Found[0];
		State->Boss = Lumar;
		StopAllAI();
		TestTrue(TEXT("Lumar is a Dimension Guardian"), Lumar->IsGuardian());
		TestTrue(TEXT("Lumar holds an Amber Domain"), Lumar->HasAmberDomain());
		ResetHero(Hero);
		PlaceInDomain();
	});
	Wait(0.3f);
	// Four dashes in a row: 30 load each - the fourth shorts the key out.
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Step([PlaceInDomain, Dodge]() { PlaceInDomain(); Dodge(); });
		Wait(0.9f);
	}
	Step([this, State, DodgeSlot, PlaceInDomain, Dodge]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("The hero is in the Amber Domain"), Hero->HasGameplayTag(GameplayTags_AF::StateAmberDomain));
		TestTrue(FString::Printf(TEXT("Three dashes loaded the dash key (%.0f)"), Hero->GetSlotOverload(DodgeSlot)), Hero->GetSlotOverload(DodgeSlot) >= 80.0f);
		State->HealthBefore = Hero->GetHealth();
		PlaceInDomain();
		Dodge();
	});
	Wait(0.9f);
	Step([this, State, DodgeSlot, PlaceInDomain, Dodge]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("The fourth dash shorts the key out: it is locked"), Hero->IsSlotLocked(DodgeSlot));
		TestTrue(FString::Printf(TEXT("...with a backlash (%.0f -> %.0f)"), State->HealthBefore, Hero->GetHealth()), Hero->GetHealth() < State->HealthBefore);
		PlaceInDomain();
		Dodge();
	});
	Wait(0.15f);
	Step([this, State, DodgeSlot]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("The key is still locked"), Hero->IsSlotLocked(DodgeSlot));
		TestFalse(TEXT("A locked key does not start its ability"), Hero->HasGameplayTag(GameplayTags_AF::StateDodging));

		// Network Drain.
		if (AEnemyCharacter_AF* Lumar = State->Boss.Get())
		{
			SetHealthFraction(Lumar, 0.6f);
		}
		ResetHero(Hero);
		Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UResourceSet_AF::GetResourceAttribute(), 50.0f);
	});
	Wait(2.0f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Lumar = State->Boss.Get();
		if (!Hero || !Lumar)
		{
			return;
		}
		TestEqual(TEXT("Phase 2 (Network Drain)"), Lumar->GetCurrentPhase(), 1);
		TestEqual(TEXT("Three amber nodes"), Lumar->GetAnchorsAlive(), 3);
		TestTrue(TEXT("The nodes seal the heart"), Lumar->HasGameplayTag(GameplayTags_AF::StateInvulnerable));
		TestTrue(FString::Printf(TEXT("The domain drinks the resource (%.1f of 50)"), Hero->GetResource()), Hero->GetResource() < 45.0f);
		for (AEnemyCharacter_AF* Node : FindAllByCode(TEXT("GUARDIANENEMY_1_NODE")))
		{
			HeroHits(Node, 1000.0f);
		}
	});
	Wait(4.3f);
	Step([this, State]()
	{
		AEnemyCharacter_AF* Lumar = State->Boss.Get();
		if (!Lumar)
		{
			return;
		}
		TestFalse(TEXT("Breaking the nodes unseals the heart"), Lumar->HasGameplayTag(GameplayTags_AF::StateInvulnerable));
		SetHealthFraction(Lumar, 0.3f);
	});
	Wait(1.2f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Lumar = State->Boss.Get();
		if (!Hero || !Lumar)
		{
			return;
		}
		TestEqual(TEXT("Phase 3 (Amber Chain)"), Lumar->GetCurrentPhase(), 2);
		TestTrue(FString::Printf(TEXT("The cascade charges (%.1f)"), Lumar->GetCascadeCharge()), Lumar->GetCascadeCharge() > 0.0f);
		// The Awakening breaks it.
		Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UResourceSet_AF::GetUltimateChargeAttribute(), 100.0f);
		Hero->GetELAbilitySystem()->AbilityInputTagPressed(GameplayTags_AF::InputTagUltimate);
		Hero->GetELAbilitySystem()->AbilityInputTagReleased(GameplayTags_AF::InputTagUltimate);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Lumar = State->Boss.Get();
		if (!Hero || !Lumar)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("Hans awakens in the domain (charge %.0f, domain %d)"), Hero->GetUltimateCharge(), Hero->HasGameplayTag(GameplayTags_AF::StateAmberDomain) ? 1 : 0), Hero->HasGameplayTag(GameplayTags_AF::StateAwakeningChain));
		TestTrue(TEXT("An Awakening in the domain breaks the cascade"), Lumar->GetCascadeCharge() < 1.0f);
		TestTrue(TEXT("...and exposes the heart"), Lumar->HasGameplayTag(GameplayTags_AF::StateOpen));
	});
	Wait(4.0f);
	Step([State]()
	{
		if (AEnemyCharacter_AF* Lumar = State->Boss.Get())
		{
			Lumar->SetCascadeCharge(100.0f);
		}
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			ResetHero(Hero);
			State->HealthBefore = Hero->GetHealth();
		}
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AEnemyCharacter_AF* Lumar = State->Boss.Get();
		TestTrue(TEXT("A full charge shows the cascade's warning"), Lumar && Lumar->IsCascadeFiring());
	});
	Wait(2.2f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Lumar = State->Boss.Get();
		if (!Hero || !Lumar)
		{
			return;
		}
		const float Loss = State->HealthBefore - Hero->GetHealth();
		TestTrue(FString::Printf(TEXT("The cascade strikes the hero who did not dodge (lost %.1f)"), Loss), Loss >= 25.0f);
		TestFalse(TEXT("After the strike the charge starts again"), Lumar->IsCascadeFiring());
		HeroHits(Lumar, 100000.0f);
	});
	Wait(0.3f);
	Step([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		TestTrue(TEXT("The domain ends with the Guardian"), Hero && !Hero->HasGameplayTag(GameplayTags_AF::StateAmberDomain));
	});

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
