// The Silicon Terraces (GDD 15.9) in Play In Editor: Distortion (tiers, the veering dodge that never goes over an edge,
// delayed ability presses, the mirage field and the rift stabilizer), the Prismatic Walker's harmless false silhouettes,
// the Terrace Needlecaster's level volley (a hero on another terrace is safe), the Mirror Seed's copy, the Silicon
// Leaper's leap, the Cartographer's mirage field with a true and a false safe island, and the Obsidian Refractor's
// caught shots coming back from the side.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/HealthSet_AF.h"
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
#include "World/TelegraphActor_AF.h"

namespace SiliconTestUtils_AF
{
	/** Values shared between the latent steps. */
	struct FSiliconTestState
	{
		TWeakObjectPtr<AEnemyCharacter_AF> Walker;
		TWeakObjectPtr<AEnemyCharacter_AF> Needlecaster;
		TWeakObjectPtr<AEnemyCharacter_AF> Seed;
		TWeakObjectPtr<AEnemyCharacter_AF> Leaper;
		TWeakObjectPtr<AEnemyCharacter_AF> Cartographer;
		TWeakObjectPtr<AEnemyCharacter_AF> Refractor;
		FVector HeroStart = FVector::ZeroVector;
		float HeroHealth = 0.0f;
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

	/** The first living, real (not a decoy or a copy) enemy with this code. */
	static AEnemyCharacter_AF* FindByCode(const TCHAR* Code)
	{
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsAlive() && !It->IsDecoy() && !It->IsMirrorCopy() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == Code)
			{
				return *It;
			}
		}
		return nullptr;
	}

	/** Living enemies matching a condition. */
	static TArray<AEnemyCharacter_AF*> FindEnemies(TFunction<bool(const AEnemyCharacter_AF*)> Condition)
	{
		TArray<AEnemyCharacter_AF*> Result;
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsAlive() && !It->IsActorBeingDestroyed() && Condition(*It))
			{
				Result.Add(*It);
			}
		}
		return Result;
	}

	/** Telegraphs of one look shown now. */
	static TArray<ATelegraphActor_AF*> FindTelegraphs(ETelegraphStyle_AF Style)
	{
		TArray<ATelegraphActor_AF*> Result;
		for (TActorIterator<ATelegraphActor_AF> It(GetPlayWorld()); It; ++It)
		{
			if (!It->IsActorBeingDestroyed() && It->GetStyle() == Style)
			{
				Result.Add(*It);
			}
		}
		return Result;
	}

	static void StopAI(AEnemyCharacter_AF* Enemy)
	{
		if (AController* AIController = Enemy ? Enemy->GetController() : nullptr)
		{
			AIController->UnPossess();
		}
	}

	/** A plain hit from the hero on Target. */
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

	/** Puts a character on the ground (or at height FeetZ for its feet) at (X, Y), facing Yaw. */
	static void PutAt(ACharacterBase_AF* Character, float X, float Y, float Yaw, float FeetZ = 0.0f)
	{
		Character->SetActorLocationAndRotation(FVector(X, Y, FeetZ + Character->GetSimpleCollisionHalfHeight() + 20.0f), FRotator(0.0f, Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Character->GetCharacterMovement()->StopMovementImmediately();
	}

	/** Full health, no effects: a clean character for the next check. */
	static void ResetCharacter(ACharacterBase_AF* Character)
	{
		Character->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Character->GetMaxHealth());
		for (const EStatusEffect_AF Effect : UStatusEffectsComponent_AF::GetHandledEffects())
		{
			Character->GetStatusEffects()->ClearEffect(Effect);
		}
		FGameplayTagContainer Tags;
		Tags.AddTag(GameplayTags_AF::StateShockImmune);
		Tags.AddTag(GameplayTags_AF::StateShockDrain);
		Tags.AddTag(GameplayTags_AF::StateStunned);
		Character->GetAbilitySystemComponent()->RemoveActiveEffectsWithGrantedTags(Tags);
	}

	/** Yaw (degrees) from one point toward another. */
	static float YawTo(const FVector& From, const FVector& To)
	{
		return (To - From).Rotation().Yaw;
	}
}

using namespace SiliconTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FSiliconStep_AF, TFunction<void()>, Step);
bool FSiliconStep_AF::Update()
{
	Step();
	return true;
}

/** Polls a condition every frame until it is true or Timeout seconds have passed. */
DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(FSiliconWaitFor_AF, TFunction<bool()>, Condition, float, Timeout, double, StartTime);
bool FSiliconWaitFor_AF::Update()
{
	if (StartTime <= 0.0)
	{
		StartTime = FPlatformTime::Seconds();
	}
	return Condition() || FPlatformTime::Seconds() - StartTime >= Timeout;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSiliconTerracesTest_AF, "Afterform.Map.SiliconTerraces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSiliconTerracesTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_SiliconTerraces")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FSiliconTestState> State = MakeShared<FSiliconTestState>();

	// The roster stands on the terraces, with voxel models; the AI is stopped so every check is controlled.
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this, State]()
	{
		struct FExpected { const TCHAR* Code; const TCHAR* Name; bool bElite; };
		for (const FExpected& Expected : { FExpected{ TEXT("COMMONENEMY_10"), TEXT("Prismatic Walker"), false }, FExpected{ TEXT("COMMONENEMY_11"), TEXT("Terrace Needlecaster"), false },
			FExpected{ TEXT("COMMONENEMY_12"), TEXT("Mirror Seed"), false }, FExpected{ TEXT("COMMONENEMY_13"), TEXT("Silicon Leaper"), false },
			FExpected{ TEXT("ELITEENEMY_5"), TEXT("Cartographer of Mirages"), true }, FExpected{ TEXT("ELITEENEMY_6"), TEXT("Obsidian Refractor"), true } })
		{
			const AEnemyCharacter_AF* Enemy = FindByCode(Expected.Code);
			if (TestNotNull(FString::Printf(TEXT("The Terraces have a %s"), Expected.Name), Enemy))
			{
				TestTrue(FString::Printf(TEXT("The %s shows its voxel model"), Expected.Name), Enemy->HasVoxelModel());
				TestEqual(FString::Printf(TEXT("The %s is elite: %d"), Expected.Name, Expected.bElite), Enemy->IsElite(), Expected.bElite);
			}
		}
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			StopAI(*It);
			It->SetCombatTarget(nullptr);
		}
		State->Walker = FindByCode(TEXT("COMMONENEMY_10"));
		State->Needlecaster = FindByCode(TEXT("COMMONENEMY_11"));
		State->Seed = FindByCode(TEXT("COMMONENEMY_12"));
		State->Leaper = FindByCode(TEXT("COMMONENEMY_13"));
		State->Cartographer = FindByCode(TEXT("ELITEENEMY_5"));
		State->Refractor = FindByCode(TEXT("ELITEENEMY_6"));
		// Everybody out of the way of the checks below.
		float ParkX = -9000.0f;
		for (const TWeakObjectPtr<AEnemyCharacter_AF>& Enemy : { State->Walker, State->Needlecaster, State->Seed, State->Leaper, State->Cartographer, State->Refractor })
		{
			if (Enemy.IsValid())
			{
				PutAt(Enemy.Get(), ParkX, -10000.0f, 90.0f);
				ParkX += 1500.0f;
			}
		}
	}));

	// Distortion tiers: I veers dodges by 20 degrees, II by 30 and delays ability presses by 0.2 s.
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!TestNotNull(TEXT("A hero is playing"), Hero))
		{
			return;
		}
		ResetCharacter(Hero);
		Hero->GetStatusEffects()->AddBuildup(EStatusEffect_AF::Distortion, 150.0f, nullptr);
		TestEqual(TEXT("150 buildup is Distortion I"), Hero->GetStatusEffects()->GetEffectTier(EStatusEffect_AF::Distortion), 1);
		TestEqual(TEXT("Distortion I: dodges veer 20 degrees"), UStatusEffectsComponent_AF::GetDodgeVeer(Hero->GetAbilitySystemComponent()), 20.0f);
		TestEqual(TEXT("Distortion I: no delay yet"), UStatusEffectsComponent_AF::GetInputDelay(Hero->GetAbilitySystemComponent()), 0.0f);
		Hero->GetStatusEffects()->AddBuildup(EStatusEffect_AF::Distortion, 100.0f, nullptr);
		TestEqual(TEXT("250 buildup is Distortion II"), Hero->GetStatusEffects()->GetEffectTier(EStatusEffect_AF::Distortion), 2);
		TestTrue(TEXT("Distortion II: abilities start 0.2 s late"), FMath::IsNearlyEqual(UStatusEffectsComponent_AF::GetInputDelay(Hero->GetAbilitySystemComponent()), 0.2f));

		// A dodge on open sand, no steering: backwards (-Y), veered 30 degrees to the right (+X).
		PutAt(Hero, 0.0f, -6000.0f, 90.0f);
		State->HeroStart = Hero->GetActorLocation();
		TestTrue(TEXT("The hero dodges"), Hero->GetELAbilitySystem()->TryActivateAbilitiesByTag(FGameplayTagContainer(GameplayTags_AF::AbilityDodge)));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		const FVector Moved = Hero->GetActorLocation() - State->HeroStart;
		const float Angle = FMath::RadiansToDegrees(FMath::Atan2(Moved.X, -Moved.Y));
		TestTrue(FString::Printf(TEXT("The distorted dodge veered ~30 degrees off course (%.1f, moved %.0f cm)"), Angle, Moved.Size2D()),
			Moved.Size2D() > 600.0f && FMath::Abs(Angle - 30.0f) < 8.0f);

		// Near the east edge of the sand the right veer would end over the abyss: it veers left instead.
		PutAt(Hero, 10000.0f, -6000.0f, 90.0f);
		State->HeroStart = Hero->GetActorLocation();
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this, State]()
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			State->HeroStart = Hero->GetActorLocation();
			// The first dodge is still recovering (3.5-5 s since 2026-11-07): this one only checks where it goes.
			Hero->GetELAbilitySystem()->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(GameplayTags_AF::CooldownDodge));
			TestTrue(TEXT("The hero dodges near the edge"), Hero->GetELAbilitySystem()->TryActivateAbilitiesByTag(FGameplayTagContainer(GameplayTags_AF::AbilityDodge)));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.8f));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		const FVector Moved = Hero->GetActorLocation() - State->HeroStart;
		TestTrue(FString::Printf(TEXT("Near the edge the dodge veered away from the abyss (moved X %.0f)"), Moved.X), Moved.X < -300.0f);
		TestTrue(FString::Printf(TEXT("...and the hero stays on the ground (z %.0f)"), Hero->GetActorLocation().Z), Hero->GetActorLocation().Z > 0.0f);

		// Delayed ability: Distortion II holds a dodge press for 0.2 s.
		PutAt(Hero, 0.0f, -6000.0f, 90.0f);
		Hero->GetStatusEffects()->AddBuildup(EStatusEffect_AF::Distortion, 100.0f, nullptr);
		Hero->GetELAbilitySystem()->AbilityInputTagPressed(GameplayTags_AF::InputTagAbilityOne);
		Hero->GetELAbilitySystem()->AbilityInputTagReleased(GameplayTags_AF::InputTagAbilityOne);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.08f));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this]()
	{
		if (const AHeroCharacter_AF* Hero = GetHero())
		{
			TestTrue(TEXT("Distortion: the dodge press waits"), Hero->GetELAbilitySystem()->HasDelayedActivation());
			TestFalse(TEXT("...the dodge has not started yet"), Hero->HasGameplayTag(GameplayTags_AF::StateDodging));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.45f));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("...then it starts late (the dodge cooldown runs)"), Hero->GetELAbilitySystem()->GetCooldownRemaining(GameplayTags_AF::CooldownDodge) > 0.0f);
	}));
	// Let the late dodge finish before moving the hero.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		// The rift stabilizer drains Distortion.
		ResetCharacter(Hero);
		PutAt(Hero, -3900.0f, -1200.0f, 90.0f);
		Hero->GetStatusEffects()->AddBuildup(EStatusEffect_AF::Distortion, 250.0f, nullptr);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		const float Left = Hero->GetStatusEffects()->GetBuildup(EStatusEffect_AF::Distortion);
		TestTrue(FString::Printf(TEXT("The rift stabilizer drains Distortion (%.0f of 250 left)"), Left), Left < 100.0f);
		TestEqual(TEXT("...and the tier falls with it"), Hero->GetStatusEffects()->GetEffectTier(EStatusEffect_AF::Distortion), 0);

		// The mirage field builds it up.
		ResetCharacter(Hero);
		PutAt(Hero, -6600.0f, -6000.0f, 90.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Walker = State->Walker.Get();
		if (!Hero || !Walker)
		{
			return;
		}
		TestTrue(TEXT("The mirage field builds up Distortion"), Hero->GetStatusEffects()->GetBuildup(EStatusEffect_AF::Distortion) > 0.0f);

		// Prismatic Walker: in a fight it leaves false silhouettes.
		ResetCharacter(Hero);
		PutAt(Hero, 0.0f, -4000.0f, -90.0f);
		PutAt(Walker, 0.0f, -7000.0f, 90.0f);
		Walker->SetCombatTarget(Hero);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconWaitFor_AF([]()
	{
		return FindEnemies([](const AEnemyCharacter_AF* Enemy) { return Enemy->IsDecoy() && !Enemy->IsBoss(); }).Num() > 0;
	}, 4.0f, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Walker = State->Walker.Get();
		const TArray<AEnemyCharacter_AF*> Decoys = FindEnemies([](const AEnemyCharacter_AF* Enemy) { return Enemy->IsDecoy() && !Enemy->IsBoss(); });
		if (!TestTrue(TEXT("The Walker left a false silhouette within 4 s"), Decoys.Num() > 0) || !Hero || !Walker)
		{
			return;
		}
		AEnemyCharacter_AF* Decoy = Decoys[0];
		TestTrue(TEXT("The decoy looks like the Walker (same data)"), Decoy->GetEnemyData() == Walker->GetEnemyData());
		TestEqual(TEXT("The decoy has 1 health"), Decoy->GetMaxHealth(), 1.0f);
		Walker->SetCombatTarget(nullptr);

		// Its strike is a pale warning that deals nothing.
		StopAI(Decoy);
		PutAt(Decoy, 0.0f, -5500.0f, 90.0f);
		PutAt(Hero, 0.0f, -5500.0f + 330.0f, -90.0f);
		Decoy->SetCombatTarget(Hero);
		State->HeroHealth = Hero->GetHealth();
		TestTrue(TEXT("The decoy starts its sweep"), Decoy->TryStartAttack(0));
		TestTrue(TEXT("Its warning is the pale false style"), FindTelegraphs(ETelegraphStyle_AF::FalseDanger).Num() > 0);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestEqual(TEXT("The false silhouette's strike deals nothing"), Hero->GetHealth(), State->HeroHealth);
		for (AEnemyCharacter_AF* Decoy : FindEnemies([](const AEnemyCharacter_AF* Enemy) { return Enemy->IsDecoy() && !Enemy->IsBoss(); }))
		{
			HeroHits(Decoy, 1.0f);
			TestFalse(TEXT("Any hit shatters a decoy"), Decoy->IsAlive());
		}

		// Terrace Needlecaster: a volley of three needles along one line.
		AEnemyCharacter_AF* Needlecaster = State->Needlecaster.Get();
		if (!Needlecaster)
		{
			return;
		}
		ResetCharacter(Hero);
		PutAt(Needlecaster, 3000.0f, -9000.0f, 90.0f);
		PutAt(Hero, 3000.0f, -6000.0f, -90.0f);
		Needlecaster->SetCombatTarget(Hero);
		State->HeroHealth = Hero->GetHealth();
		TestTrue(TEXT("The Needlecaster starts its volley"), Needlecaster->TryStartAttack(0));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Needlecaster = State->Needlecaster.Get();
		if (!Hero || !Needlecaster)
		{
			return;
		}
		const float Lost = State->HeroHealth - Hero->GetHealth();
		TestTrue(FString::Printf(TEXT("All three needles hit (%.1f health lost, 5 each)"), Lost), Lost >= 13.0f);

		// From the sand, the level needles hit the face of the middle terrace: a hero up there is safe.
		ResetCharacter(Hero);
		PutAt(Needlecaster, 0.0f, -1500.0f, 90.0f);
		PutAt(Hero, 0.0f, 2700.0f, -90.0f, 600.0f);
	}));
	// The volley's cooldown runs out (2.4 s after windup, recovery and the volley).
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Needlecaster = State->Needlecaster.Get();
		if (!Hero || !Needlecaster)
		{
			return;
		}
		Needlecaster->SetCombatTarget(Hero);
		Needlecaster->FaceLocation(Hero->GetActorLocation());
		State->HeroHealth = Hero->GetHealth();
		TestTrue(TEXT("The Needlecaster shoots at the terrace"), Needlecaster->TryStartAttack(0));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Needlecaster = State->Needlecaster.Get();
		AEnemyCharacter_AF* Seed = State->Seed.Get();
		AEnemyCharacter_AF* Leaper = State->Leaper.Get();
		if (!Hero || !Needlecaster || !Seed || !Leaper)
		{
			return;
		}
		TestEqual(TEXT("A hero on the terrace above is out of the level volley"), Hero->GetHealth(), State->HeroHealth);
		PutAt(Needlecaster, -7500.0f, -10000.0f, 90.0f);

		// Mirror Seed: a weak glassy copy of the nearest ally (the Leaper beside it).
		ResetCharacter(Hero);
		PutAt(Hero, 4000.0f, -4000.0f, -90.0f);
		PutAt(Seed, 4000.0f, -7500.0f, 90.0f);
		PutAt(Leaper, 6000.0f, -7500.0f, 90.0f);
		Seed->SetCombatTarget(Hero);
		TestTrue(TEXT("The Seed has an ally to reflect"), Seed->FindMirrorTarget(5000.0f) == Leaper);
		TestTrue(TEXT("The Seed starts its reflection"), Seed->TryStartAttack(0));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Seed = State->Seed.Get();
		AEnemyCharacter_AF* Leaper = State->Leaper.Get();
		if (!Hero || !Seed || !Leaper)
		{
			return;
		}
		const TArray<AEnemyCharacter_AF*> Copies = FindEnemies([](const AEnemyCharacter_AF* Enemy) { return Enemy->IsMirrorCopy(); });
		if (TestEqual(TEXT("One mirror copy rose"), Copies.Num(), 1))
		{
			TestTrue(TEXT("It is a copy of the Leaper"), Copies[0]->GetEnemyData() == Leaper->GetEnemyData());
			TestTrue(FString::Printf(TEXT("It is weak: %.1f of the Leaper's %.0f health"), Copies[0]->GetMaxHealth(), Leaper->GetMaxHealth()),
				FMath::IsNearlyEqual(Copies[0]->GetMaxHealth(), Leaper->GetMaxHealth() * 0.35f, 0.5f));
		}
		HeroHits(Seed, 10000.0f);
		TestFalse(TEXT("The Seed is dead"), Seed->IsAlive());

		// Silicon Leaper: a landing marker under the hero, the leap lands on it with Distortion.
		ResetCharacter(Hero);
		PutAt(Leaper, 3000.0f, -7000.0f, 90.0f);
		PutAt(Hero, 3000.0f, -5000.0f, -90.0f);
		Leaper->SetCombatTarget(Hero);
		State->HeroHealth = Hero->GetHealth();
		TestTrue(TEXT("The Leaper starts its leap"), Leaper->TryStartAttack(0));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this]()
	{
		TestEqual(TEXT("The Seed's copies broke with it"), FindEnemies([](const AEnemyCharacter_AF* Enemy) { return Enemy->IsMirrorCopy(); }).Num(), 0);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Leaper = State->Leaper.Get();
		AEnemyCharacter_AF* Cartographer = State->Cartographer.Get();
		if (!Hero || !Leaper || !Cartographer)
		{
			return;
		}
		const float Distance = FVector::Dist2D(Leaper->GetActorLocation(), Hero->GetActorLocation());
		TestTrue(FString::Printf(TEXT("The Leaper leapt onto the hero (%.0f cm away now)"), Distance), Distance < 900.0f);
		TestTrue(TEXT("The leap hurt the hero"), Hero->GetHealth() < State->HeroHealth);
		TestTrue(TEXT("...and built up Distortion"), Hero->GetStatusEffects()->GetBuildup(EStatusEffect_AF::Distortion) > 0.0f);
		PutAt(Leaper, -6000.0f, -10000.0f, 90.0f);

		// Cartographer of Mirages: a field on the hero with a true and a false safe island.
		ResetCharacter(Hero);
		PutAt(Cartographer, 0.0f, -2500.0f, -90.0f);
		PutAt(Hero, 0.0f, -6000.0f, 90.0f);
		Cartographer->SetCombatTarget(Hero);
		State->HeroHealth = Hero->GetHealth();
		TestTrue(TEXT("The Cartographer draws its mirage map"), Cartographer->TryStartAttack(0));
		TestEqual(TEXT("One true safe island"), FindTelegraphs(ETelegraphStyle_AF::SafeIsland).Num(), 1);
		TestEqual(TEXT("One false safe island"), FindTelegraphs(ETelegraphStyle_AF::FalseIsland).Num(), 1);
		// The hero steps onto the true island.
		const TArray<ATelegraphActor_AF*> Safe = FindTelegraphs(ETelegraphStyle_AF::SafeIsland);
		if (Safe.Num() == 1)
		{
			PutAt(Hero, Safe[0]->GetActorLocation().X, Safe[0]->GetActorLocation().Y, 90.0f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Cartographer = State->Cartographer.Get();
		if (!Hero || !Cartographer)
		{
			return;
		}
		TestEqual(TEXT("On the true island the mirage field does not hit"), Hero->GetHealth(), State->HeroHealth);
		TestEqual(TEXT("The islands are gone after the strike"), FindTelegraphs(ETelegraphStyle_AF::SafeIsland).Num(), 0);
	}));
	// The map's cooldown (3.5 s after windup and recovery) runs out.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(5.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Cartographer = State->Cartographer.Get();
		if (!Hero || !Cartographer)
		{
			return;
		}
		// Again, and this time the hero trusts the false island.
		ResetCharacter(Hero);
		PutAt(Hero, 0.0f, -6000.0f, 90.0f);
		State->HeroHealth = Hero->GetHealth();
		TestTrue(TEXT("The Cartographer draws its map again"), Cartographer->TryStartAttack(0));
		const TArray<ATelegraphActor_AF*> False = FindTelegraphs(ETelegraphStyle_AF::FalseIsland);
		if (TestEqual(TEXT("A false island again"), False.Num(), 1))
		{
			PutAt(Hero, False[0]->GetActorLocation().X, False[0]->GetActorLocation().Y, 90.0f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Cartographer = State->Cartographer.Get();
		AEnemyCharacter_AF* Refractor = State->Refractor.Get();
		if (!Hero || !Cartographer || !Refractor)
		{
			return;
		}
		TestTrue(TEXT("The false island is a trap: the field hits"), Hero->GetHealth() < State->HeroHealth);
		TestTrue(TEXT("...with Distortion"), Hero->GetStatusEffects()->GetBuildup(EStatusEffect_AF::Distortion) > 0.0f);
		PutAt(Cartographer, -4500.0f, -10000.0f, 90.0f);

		// Obsidian Refractor: shots into the front of its shield are caught (at most 3), shots into its back are not.
		ResetCharacter(Hero);
		PutAt(Refractor, 3000.0f, -8000.0f, 90.0f);
		PutAt(Hero, 3000.0f, -4500.0f, -90.0f);
		const FVector IntoFront(0.0f, -1.0f, 0.0f);
		TestFalse(TEXT("A shot into its back gets through"), Refractor->TryRefract(-IntoFront));
		for (int32 Shot = 0; Shot < 3; ++Shot)
		{
			TestTrue(TEXT("A shot into the shield is caught"), Refractor->TryRefract(IntoFront));
		}
		TestFalse(TEXT("The shield holds at most 3"), Refractor->TryRefract(IntoFront));
		TestEqual(TEXT("3 refracted shots stored"), Refractor->GetRefractCharges(), 3);
		TestTrue(TEXT("Now the side shot may be used"), Refractor->IsAttackAllowed(1));
		Refractor->SetCombatTarget(Hero);
		State->HeroHealth = Hero->GetHealth();
		TestTrue(TEXT("The Refractor sends them back"), Refractor->TryStartAttack(1));
		const TArray<ATelegraphActor_AF*> Lines = FindTelegraphs(ETelegraphStyle_AF::Danger);
		if (TestEqual(TEXT("One side line"), Lines.Num(), 1))
		{
			const float FromRefractor = FVector::Dist2D(Lines[0]->GetActorLocation(), Refractor->GetActorLocation());
			const float SideYaw = FMath::Abs(FRotator::NormalizeAxis(Lines[0]->GetActorRotation().Yaw - YawTo(Refractor->GetActorLocation(), Hero->GetActorLocation())));
			TestTrue(FString::Printf(TEXT("The line comes from beside the hero, not from the Refractor (%.0f cm from it, %.0f degrees across)"), FromRefractor, SideYaw),
				FromRefractor > 2500.0f && FMath::Abs(SideYaw - 90.0f) < 10.0f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FSiliconStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Refractor = State->Refractor.Get();
		if (!Hero || !Refractor)
		{
			return;
		}
		const float Lost = State->HeroHealth - Hero->GetHealth();
		TestTrue(FString::Printf(TEXT("Every caught shot came back in the strike (%.1f health lost, 8 per shot)"), Lost), Lost >= 20.0f);
		TestEqual(TEXT("The shield is empty again"), Refractor->GetRefractCharges(), 0);
		TestFalse(TEXT("Without caught shots the side shot waits"), Refractor->IsAttackAllowed(1));
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
