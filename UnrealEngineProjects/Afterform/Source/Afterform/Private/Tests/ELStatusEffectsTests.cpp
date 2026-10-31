// Automated checks of the negative effects (GDD 14.12: Burning, Poison, Weakening, Bleeding):
// buildup and tiers, refresh rules, damage over time and its cap, the dodge roll, Weakening and its source, healing cut,
// Bleeding that hurts only while active, bursts at tier III and calms down to tier I.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "AbilitySystem/Effects/ELGameplayEffects.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELStatusEffectsComponent.h"
#include "Core/ELGameplayTags.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

namespace ELStatusTestUtils
{
	/** Empty playing game world, destroyed at the end of the scope (same as the combat tests). */
	struct FScopedStatusWorld
	{
		UWorld* World = nullptr;

		FScopedStatusWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("ELStatusTestWorld"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->GetWorldSettings()->NotifyBeginPlay();
		}

		~FScopedStatusWorld()
		{
			World->EndPlay(EEndPlayReason::Destroyed);
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		/** Spawns an enemy far from the others (Burning III must not spread between test subjects by accident). */
		AELEnemyCharacter* Spawn(float X) const
		{
			FActorSpawnParameters Parameters;
			Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			return World->SpawnActor<AELEnemyCharacter>(AELEnemyCharacter::StaticClass(), FVector(X, 0.0f, 100.0f), FRotator::ZeroRotator, Parameters);
		}
	};

	/** Runs the status component of a character for Seconds (one big step, as the world does not tick in tests). */
	static void Advance(AELCharacterBase* Character, float Seconds)
	{
		UELStatusEffectsComponent* Effects = Character->GetStatusEffects();
		Effects->TickComponent(Seconds, LEVELTICK_All, &Effects->PrimaryComponentTick);
	}

	/** Plain weapon hit from Source to Target, like abilities deal it. */
	static void Hit(AELCharacterBase* Source, AELCharacterBase* Target, float Damage)
	{
		UAbilitySystemComponent* SourceAbilitySystem = Source->GetAbilitySystemComponent();
		FGameplayEffectContextHandle Context = SourceAbilitySystem->MakeEffectContext();
		Context.AddInstigator(Source, Source);
		FGameplayEffectSpecHandle Spec = SourceAbilitySystem->MakeOutgoingSpec(UELDamageEffect::StaticClass(), 1.0f, Context);
		Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataDamage, Damage);
		Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataPosture, 0.0f);
		SourceAbilitySystem->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), Target->GetAbilitySystemComponent());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELStatusEffectsTest, "Afterform.Combat.StatusEffects",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELStatusEffectsTest::RunTest(const FString& Parameters)
{
	using namespace ELStatusTestUtils;
	FScopedStatusWorld TestWorld;

	AELEnemyCharacter* Burned = TestWorld.Spawn(0.0f);
	AELEnemyCharacter* Weakened = TestWorld.Spawn(5000.0f);
	AELEnemyCharacter* Curser = TestWorld.Spawn(10000.0f);
	if (!TestNotNull(TEXT("Test characters spawned"), Burned) || !Weakened || !Curser || !TestNotNull(TEXT("Characters have status effects"), Burned->GetStatusEffects()))
	{
		return false;
	}
	UELStatusEffectsComponent* Fire = Burned->GetStatusEffects();

	// ---------- Buildup and tiers: 100 / 200 / 300 = I / II / III ----------
	Fire->AddBuildup(EELStatusEffect::Burning, 60.0f);
	TestEqual(TEXT("60 buildup: no tier yet"), Fire->GetEffectTier(EELStatusEffect::Burning), 0);
	TestEqual(TEXT("Buildup is stored"), Fire->GetBuildup(EELStatusEffect::Burning), 60.0f);
	Fire->AddBuildup(EELStatusEffect::Burning, 50.0f);
	TestEqual(TEXT("110 buildup: Burning I"), Fire->GetEffectTier(EELStatusEffect::Burning), 1);
	TestTrue(TEXT("Burning I tag"), Burned->HasGameplayTag(ELGameplayTags::StatusBurningTier1));
	Fire->AddBuildup(EELStatusEffect::Burning, 500.0f);
	TestEqual(TEXT("Buildup never exceeds 300"), Fire->GetBuildup(EELStatusEffect::Burning), 300.0f);
	TestEqual(TEXT("300 buildup: Burning III"), Fire->GetEffectTier(EELStatusEffect::Burning), 3);
	TestFalse(TEXT("Only one tier at a time"), Burned->HasGameplayTag(ELGameplayTags::StatusBurningTier1));

	// ---------- Damage over time: Burning III = 7 per second ----------
	const float HealthBefore = Burned->GetHealth();
	Advance(Burned, 1.0f);
	TestTrue(FString::Printf(TEXT("Burning III deals 7 per second (dealt %.2f)"), HealthBefore - Burned->GetHealth()),
		FMath::IsNearlyEqual(HealthBefore - Burned->GetHealth(), 7.0f, 0.01f));

	// ---------- Cap: Burning III + Poison III together at most 1.35x the strongest (7 * 1.35 = 9.45) ----------
	Fire->AddBuildup(EELStatusEffect::Poison, 300.0f);
	TestEqual(TEXT("Poison III"), Fire->GetEffectTier(EELStatusEffect::Poison), 3);
	TestTrue(TEXT("Burning makes Poison tick faster (synergy shown)"), Fire->HasSynergy(EELStatusEffect::Poison));
	const float HealthBeforeBoth = Burned->GetHealth();
	Advance(Burned, 2.0f);
	const float DealtBoth = HealthBeforeBoth - Burned->GetHealth();
	TestTrue(FString::Printf(TEXT("Two effects stay under the cap of 9.45 per second (dealt %.2f in 2 s)"), DealtBoth), DealtBoth <= 18.9f + 0.01f && DealtBoth > 14.0f);

	// ---------- Healing is cut by poison (III: -50%) ----------
	TestTrue(TEXT("Poison III halves healing"), FMath::IsNearlyEqual(UELStatusEffectsComponent::GetHealingMultiplier(Burned->GetAbilitySystemComponent()), 0.5f));

	// ---------- A dodge roll lowers Burning by one tier (Burning II+ flares up once first) ----------
	const float HealthBeforeRoll = Burned->GetHealth();
	Fire->NotifyDodge();
	TestEqual(TEXT("Roll: Burning III -> II"), Fire->GetEffectTier(EELStatusEffect::Burning), 2);
	TestTrue(TEXT("Rolling while burning fans one extra fire tick"), Burned->GetHealth() < HealthBeforeRoll);
	Fire->NotifyDodge();
	TestEqual(TEXT("A second roll right away does not lower it again (once per 2 s)"), Fire->GetEffectTier(EELStatusEffect::Burning), 2);

	// ---------- Cleansing removes an effect completely ----------
	Fire->ClearEffect(EELStatusEffect::Poison);
	TestEqual(TEXT("Cleansed poison"), Fire->GetEffectTier(EELStatusEffect::Poison), 0);
	TestEqual(TEXT("Cleansed poison buildup"), Fire->GetBuildup(EELStatusEffect::Poison), 0.0f);

	// ---------- Weakening II: deals 25% less, takes 10% more ----------
	Weakened->GetStatusEffects()->AddBuildup(EELStatusEffect::Weakening, 200.0f, Curser);
	TestEqual(TEXT("Weakening II"), Weakened->GetStatusEffects()->GetEffectTier(EELStatusEffect::Weakening), 2);
	const float WeakenedHealth = Weakened->GetHealth();
	Hit(Curser, Weakened, 10.0f);
	TestTrue(FString::Printf(TEXT("Weakened target takes 11 from a 10 hit (took %.2f)"), WeakenedHealth - Weakened->GetHealth()),
		FMath::IsNearlyEqual(WeakenedHealth - Weakened->GetHealth(), 11.0f, 0.01f));
	const float CurserHealth = Curser->GetHealth();
	Hit(Weakened, Curser, 10.0f);
	TestTrue(FString::Printf(TEXT("Weakened attacker deals 7.5 with a 10 hit (dealt %.2f)"), CurserHealth - Curser->GetHealth()),
		FMath::IsNearlyEqual(CurserHealth - Curser->GetHealth(), 7.5f, 0.01f));

	// ---------- Weakening ends when its source dies (GDD 14.13: destroy the source) ----------
	Hit(Weakened, Curser, 1000.0f);
	TestFalse(TEXT("The curser is dead"), Curser->IsAlive());
	Advance(Weakened, 0.1f);
	TestEqual(TEXT("Weakening is gone with its source"), Weakened->GetStatusEffects()->GetEffectTier(EELStatusEffect::Weakening), 0);

	// ---------- Bleeding: hurts only while active, bursts at III, calm lowers it (not below I) ----------
	AELEnemyCharacter* Bleeder = TestWorld.Spawn(15000.0f);
	AELEnemyCharacter* Cutter = TestWorld.Spawn(20000.0f);
	if (TestNotNull(TEXT("Bleeding test characters"), Bleeder) && Cutter)
	{
		UELStatusEffectsComponent* Wounds = Bleeder->GetStatusEffects();
		UAbilitySystemComponent* BleederAbilitySystem = Bleeder->GetAbilitySystemComponent();
		Wounds->AddBuildup(EELStatusEffect::Bleeding, 200.0f, Cutter);
		TestEqual(TEXT("Bleeding II"), Wounds->GetEffectTier(EELStatusEffect::Bleeding), 2);
		TestTrue(TEXT("Bleeding II tag"), Bleeder->HasGameplayTag(ELGameplayTags::StatusBleedingTier2));

		float Before = Bleeder->GetHealth();
		Advance(Bleeder, 1.0f);
		TestEqual(TEXT("Standing still, the wounds do not hurt"), Bleeder->GetHealth(), Before);

		BleederAbilitySystem->AddLooseGameplayTag(ELGameplayTags::StateAttacking);
		TestTrue(TEXT("Attacking counts as activity"), Wounds->IsActiveForBleeding());
		Before = Bleeder->GetHealth();
		Advance(Bleeder, 1.0f);
		TestTrue(FString::Printf(TEXT("Attacking with Bleeding II: 3 per second (took %.2f)"), Before - Bleeder->GetHealth()),
			FMath::IsNearlyEqual(Before - Bleeder->GetHealth(), 3.0f, 0.01f));
		TestTrue(TEXT("Bleeding II cuts healing by 20%"), FMath::IsNearlyEqual(UELStatusEffectsComponent::GetHealingMultiplier(BleederAbilitySystem), 0.8f));

		Before = Bleeder->GetHealth();
		Wounds->NotifyDodge();
		TestTrue(FString::Printf(TEXT("A dash opens the wounds: one tick (took %.2f)"), Before - Bleeder->GetHealth()),
			FMath::IsNearlyEqual(Before - Bleeder->GetHealth(), 1.5f, 0.01f));

		// Bleeding III: a hit taken bursts the wounds, but not twice within 2 s.
		Wounds->AddBuildup(EELStatusEffect::Bleeding, 100.0f, Cutter);
		TestEqual(TEXT("Bleeding III"), Wounds->GetEffectTier(EELStatusEffect::Bleeding), 3);
		Before = Bleeder->GetHealth();
		Hit(Cutter, Bleeder, 10.0f);
		TestTrue(FString::Printf(TEXT("A hit on Bleeding III bursts: 10 + 8 (took %.2f)"), Before - Bleeder->GetHealth()),
			FMath::IsNearlyEqual(Before - Bleeder->GetHealth(), 18.0f, 0.01f));
		Before = Bleeder->GetHealth();
		Hit(Cutter, Bleeder, 10.0f);
		TestTrue(FString::Printf(TEXT("The next hit within 2 s does not burst (took %.2f)"), Before - Bleeder->GetHealth()),
			FMath::IsNearlyEqual(Before - Bleeder->GetHealth(), 10.0f, 0.01f));

		// Open wounds take poison faster (+20%).
		Wounds->AddBuildup(EELStatusEffect::Poison, 50.0f, Cutter);
		TestTrue(FString::Printf(TEXT("Poison buildup +20%% on open wounds (%.1f)"), Wounds->GetBuildup(EELStatusEffect::Poison)),
			FMath::IsNearlyEqual(Wounds->GetBuildup(EELStatusEffect::Poison), 60.0f, 0.01f));
		Wounds->AddBuildup(EELStatusEffect::Poison, 50.0f, Cutter);
		TestTrue(TEXT("Bleeding + Poison synergy shown"), Wounds->HasSynergy(EELStatusEffect::Bleeding));
		Wounds->ClearEffect(EELStatusEffect::Poison);

		// Calm: 3 s without activity lower it one tier, but never below I (a bandage is still needed).
		BleederAbilitySystem->RemoveLooseGameplayTag(ELGameplayTags::StateAttacking);
		Advance(Bleeder, 3.1f);
		TestEqual(TEXT("Calm: Bleeding III -> II"), Wounds->GetEffectTier(EELStatusEffect::Bleeding), 2);
		Advance(Bleeder, 3.1f);
		TestEqual(TEXT("Calm: Bleeding II -> I"), Wounds->GetEffectTier(EELStatusEffect::Bleeding), 1);
		Advance(Bleeder, 3.1f);
		TestEqual(TEXT("Calm alone does not remove Bleeding I"), Wounds->GetEffectTier(EELStatusEffect::Bleeding), 1);
	}

	// ---------- Death clears every effect ----------
	Hit(Weakened, Burned, 1000.0f);
	Advance(Burned, 0.1f);
	TestEqual(TEXT("A dead character no longer burns"), Fire->GetEffectTier(EELStatusEffect::Burning), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
