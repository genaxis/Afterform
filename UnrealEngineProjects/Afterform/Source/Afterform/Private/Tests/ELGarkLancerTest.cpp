// Gark's and Lancer's kits in Play In Editor (prototype kits, GDD 18.5 / 18.8):
// Gark - thresholds (25% / elite 15% / boss never, Final Sentence 40%), Executioner's Step crosses to a wounded enemy and
// executes it for Sentence, the Mask sentences the enemy under the crosshair, Verdict spends all Sentence on a sweep that
// executes the wounded and hurts the rest. Lancer - tip hits give Impulse, Thrust Through Ash rushes and strikes the
// path, Hold the Line throws an enemy back and slows it, Thrown Raito pierces a line and pulls Lancer after it, Skyward
// Pierce strikes along the line and makes thrusts leave trails.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/ELHealthSet.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterData.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Core/ELGameMode.h"
#include "Core/ELGameplayTags.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Heroes/Gark/ELGarkCharacter.h"
#include "Heroes/Lancer/ELLancerCharacter.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/ELLancerLine.h"

namespace ELGarkLancerTestUtils
{
	/** Values shared between the latent steps. */
	struct FGarkLancerState
	{
		TArray<TWeakObjectPtr<AELEnemyCharacter>> Workers;
		TWeakObjectPtr<AELEnemyCharacter> Herald;
		TWeakObjectPtr<AELEnemyCharacter> Boss;
		FVector HeroStart = FVector::ZeroVector;
		float ResourceBefore = 0.0f;
		float HealthBefore = 0.0f;
		float OtherHealthBefore = 0.0f;
	};

	/** Free ground in the south-east of the arena where every check happens. */
	static const FVector Spot(6000.0f, -6000.0f, 0.0f);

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

	static AELHeroCharacter* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AELHeroCharacter>(PlayerController->GetPawn()) : nullptr;
	}

	/** Switches the player to the hero of a blueprint (as a pedestal does). */
	static void SwitchTo(const TCHAR* BlueprintPath)
	{
		UWorld* World = GetPlayWorld();
		AELGameMode* GameMode = World ? World->GetAuthGameMode<AELGameMode>() : nullptr;
		UClass* HeroClass = LoadClass<AELHeroCharacter>(nullptr, BlueprintPath);
		if (GameMode && HeroClass && GetHero())
		{
			GameMode->SwitchHero(GetHero(), HeroClass, true);
		}
	}

	/** Puts a character on the ground at the spot + (X, Y), facing Yaw. */
	static void PutAt(AELCharacterBase* Character, float X, float Y, float Yaw)
	{
		Character->SetActorLocationAndRotation(Spot + FVector(X, Y, Character->GetSimpleCollisionHalfHeight() + 20.0f), FRotator(0.0f, Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Character->GetCharacterMovement()->StopMovementImmediately();
	}

	/** The hero at the spot looking along +X (the camera too: abilities face the camera). */
	static void PlaceHero(AELHeroCharacter* Hero)
	{
		PutAt(Hero, 0.0f, 0.0f, 0.0f);
		Hero->GetController()->SetControlRotation(FRotator(-5.0f, 0.0f, 0.0f));
	}

	/** Presses and releases an ability key of the hero. */
	static void Press(AELHeroCharacter* Hero, const FGameplayTag& InputTag)
	{
		Hero->GetELAbilitySystem()->AbilityInputTagPressed(InputTag);
		Hero->GetELAbilitySystem()->AbilityInputTagReleased(InputTag);
	}

	static void SetAttribute(AELCharacterBase* Character, const FGameplayAttribute& Attribute, float Value)
	{
		Character->GetAbilitySystemComponent()->SetNumericAttributeBase(Attribute, Value);
	}

	/** Full health and posture, or a share of the health. */
	static void SetHealthShare(AELCharacterBase* Character, float Share)
	{
		SetAttribute(Character, UELHealthSet::GetHealthAttribute(), Character->GetMaxHealth() * Share);
		SetAttribute(Character, UELHealthSet::GetPostureAttribute(), Character->GetMaxPosture());
	}

	static float GetResource(const AELHeroCharacter* Hero)
	{
		return Hero->GetResource();
	}
}

using namespace ELGarkLancerTestUtils;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELGarkLancerStep, TFunction<void()>, Step);
bool FELGarkLancerStep::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELGarkLancerTest, "Afterform.Map.GarkLancer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELGarkLancerTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELTestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FGarkLancerState> State = MakeShared<FGarkLancerState>();
	auto Step = [this](TFunction<void()> Function) { ADD_LATENT_AUTOMATION_COMMAND(FELGarkLancerStep(MoveTemp(Function))); };
	auto Wait = [this](float Seconds) { ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Seconds)); };

	// The enemies stand still; Gark takes the field.
	Step([this, State]()
	{
		for (TActorIterator<AELEnemyCharacter> It(GetPlayWorld()); It; ++It)
		{
			if (AController* AIController = It->GetController())
			{
				AIController->UnPossess();
			}
			if (!It->IsAlive())
			{
				continue;
			}
			if (It->IsBoss() && !State->Boss.IsValid())
			{
				State->Boss = *It;
			}
			else if (It->IsElite() && !State->Herald.IsValid())
			{
				State->Herald = *It;
			}
			else if (!It->IsBoss() && !It->IsElite() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == TEXT("ENEMY_001"))
			{
				State->Workers.Add(*It);
			}
		}
		TestTrue(TEXT("Enough enemies for the checks"), State->Workers.Num() >= 3 && State->Herald.IsValid() && State->Boss.IsValid());
		SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_ELHeroGark.BP_ELHeroGark_C"));
	});
	Wait(0.5f);

	// ---------- Gark ----------
	Step([this, State]()
	{
		AELHeroCharacter* Gark = GetHero();
		if (!TestTrue(TEXT("Gark is playing"), Gark && Gark->IsA<AELGarkCharacter>()) || State->Workers.Num() < 3)
		{
			return;
		}
		TestTrue(TEXT("Gark has his model (a taller capsule fits him)"), Gark->GetSimpleCollisionHalfHeight() > 300.0f);
		for (const FGameplayTag& InputTag : TArray<FGameplayTag>{ ELGameplayTags::InputTagAbilityTwo.GetTag(), ELGameplayTags::InputTagAbilityThree.GetTag(), ELGameplayTags::InputTagSpecial.GetTag(), ELGameplayTags::InputTagUltimate.GetTag() })
		{
			TestNotNull(FString::Printf(TEXT("Gark has an ability on %s"), *InputTag.ToString()), Gark->GetELAbilitySystem()->FindAbilitySpecByInputTag(InputTag));
		}
		// Thresholds: an ordinary enemy 25%, an elite 15%, a boss never.
		TestEqual(TEXT("Ordinary enemy: executed below 25%"), Gark->GetExecutionThreshold(State->Workers[0].Get()), 0.25f);
		TestEqual(TEXT("Elite: below 15%"), Gark->GetExecutionThreshold(State->Herald.Get()), 0.15f);
		TestEqual(TEXT("A boss is never executed"), Gark->GetExecutionThreshold(State->Boss.Get()), 0.0f);

		// Q - Executioner's Step: a worker 9 m ahead at 20% health.
		PlaceHero(Gark);
		SetAttribute(Gark, UELResourceSet::GetResourceAttribute(), 0.0f);
		AELEnemyCharacter* Victim = State->Workers[0].Get();
		PutAt(Victim, 900.0f, 0.0f, 180.0f);
		SetHealthShare(Victim, 0.2f);
		State->HeroStart = Gark->GetActorLocation();
		Press(Gark, ELGameplayTags::InputTagAbilityTwo);
	});
	Wait(1.0f);
	Step([this, State]()
	{
		AELHeroCharacter* Gark = GetHero();
		AELEnemyCharacter* Victim = State->Workers.Num() > 0 ? State->Workers[0].Get() : nullptr;
		if (!Gark || !Victim)
		{
			return;
		}
		const float Crossed = Gark->GetActorLocation().X - State->HeroStart.X;
		TestTrue(FString::Printf(TEXT("Executioner's Step crosses to the victim (%.0f cm)"), Crossed), Crossed > 300.0f);
		TestFalse(TEXT("...and executes it"), Victim->IsAlive());
		TestTrue(FString::Printf(TEXT("An execution gives Sentence (%.0f)"), GetResource(Gark)), GetResource(Gark) >= 20.0f);

		// X - Mask of the Condemned on the worker straight ahead.
		PlaceHero(Gark);
		AELEnemyCharacter* Condemned = State->Workers[1].Get();
		PutAt(Condemned, 1500.0f, 0.0f, 180.0f);
		SetHealthShare(Condemned, 1.0f);
		Press(Gark, ELGameplayTags::InputTagAbilityThree);
	});
	Wait(0.4f);
	Step([this, State]()
	{
		AELHeroCharacter* Gark = GetHero();
		AELEnemyCharacter* Condemned = State->Workers[1].Get();
		if (!Gark || !Condemned)
		{
			return;
		}
		TestTrue(TEXT("The Mask sentences the enemy under the crosshair"), Condemned->HasGameplayTag(ELGameplayTags::StateSentenced));
		TestEqual(TEXT("...its threshold is 10% higher"), Gark->GetExecutionThreshold(Condemned), 0.35f);

		// C - Verdict with 80 Sentence: one worker at 20% (executed), one at full health (hurt).
		PlaceHero(Gark);
		AELEnemyCharacter* Wounded = State->Workers[2].Get();
		PutAt(Wounded, 0.0f, 500.0f, -90.0f);
		SetHealthShare(Wounded, 0.2f);
		PutAt(Condemned, 0.0f, -550.0f, 90.0f);
		SetHealthShare(Condemned, 1.0f);
		State->OtherHealthBefore = Condemned->GetHealth();
		SetAttribute(Gark, UELResourceSet::GetResourceAttribute(), 80.0f);
		Press(Gark, ELGameplayTags::InputTagSpecial);
	});
	Wait(1.2f);
	Step([this, State]()
	{
		AELHeroCharacter* Gark = GetHero();
		AELEnemyCharacter* Wounded = State->Workers[2].Get();
		AELEnemyCharacter* Condemned = State->Workers[1].Get();
		if (!Gark || !Wounded || !Condemned)
		{
			return;
		}
		TestFalse(TEXT("Verdict executes the wounded"), Wounded->IsAlive());
		TestTrue(FString::Printf(TEXT("...and hurts the others (%.0f -> %.0f)"), State->OtherHealthBefore, Condemned->GetHealth()), Condemned->GetHealth() < State->OtherHealthBefore - 20.0f);
		// All 80 are spent; what is left is earned by the sweep itself: 20 for the execution, 10 for the hit on the
		// enemy still under the Mask.
		TestTrue(FString::Printf(TEXT("...spending all Sentence (%.0f earned back by the sweep)"), GetResource(Gark)), GetResource(Gark) <= 30.5f);

		// Z - Final Sentence: thresholds rise.
		SetAttribute(Gark, UELResourceSet::GetUltimateChargeAttribute(), Gark->GetMaxUltimateCharge());
		Press(Gark, ELGameplayTags::InputTagUltimate);
	});
	Wait(0.4f);
	Step([this, State]()
	{
		AELHeroCharacter* Gark = GetHero();
		AELEnemyCharacter* Condemned = State->Workers[1].Get();
		if (!Gark || !Condemned)
		{
			return;
		}
		TestTrue(TEXT("Final Sentence awakens"), Gark->HasGameplayTag(ELGameplayTags::StateAwakeningLastSentence));
		TestEqual(TEXT("...ordinary enemies below 40% (+10% sentenced)"), Gark->GetExecutionThreshold(Condemned), 0.5f);
		TestEqual(TEXT("...elites below 25%"), Gark->GetExecutionThreshold(State->Herald.Get()), 0.25f);
		TestEqual(TEXT("...still no boss"), Gark->GetExecutionThreshold(State->Boss.Get()), 0.0f);
		SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_ELHeroLancer.BP_ELHeroLancer_C"));
	});
	Wait(0.5f);

	// ---------- Lancer ----------
	Step([this, State]()
	{
		AELHeroCharacter* Lancer = GetHero();
		AELEnemyCharacter* Target = State->Workers[1].Get();
		if (!TestTrue(TEXT("Lancer is playing"), Lancer && Lancer->IsA<AELLancerCharacter>()) || !Target)
		{
			return;
		}
		// LMB from the tip of the spear: an enemy 8 m ahead.
		PlaceHero(Lancer);
		SetAttribute(Lancer, UELResourceSet::GetResourceAttribute(), 0.0f);
		PutAt(Target, 800.0f, 0.0f, 180.0f);
		SetHealthShare(Target, 1.0f);
		State->HealthBefore = Target->GetHealth();
		Press(Lancer, ELGameplayTags::InputTagAttackPrimary);
	});
	Wait(0.8f);
	Step([this, State]()
	{
		AELHeroCharacter* Lancer = GetHero();
		AELEnemyCharacter* Target = State->Workers[1].Get();
		if (!Lancer || !Target)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("A thrust reaches 8 m (%.0f -> %.0f)"), State->HealthBefore, Target->GetHealth()), Target->GetHealth() < State->HealthBefore);
		TestTrue(FString::Printf(TEXT("...and a tip hit gives Impulse (%.0f)"), GetResource(Lancer)), GetResource(Lancer) >= 8.0f);

		// Q - Thrust Through Ash: the enemy 6 m ahead is on the path.
		PlaceHero(Lancer);
		PutAt(Target, 600.0f, 0.0f, 180.0f);
		State->HealthBefore = Target->GetHealth();
		State->HeroStart = Lancer->GetActorLocation();
		Press(Lancer, ELGameplayTags::InputTagAbilityTwo);
	});
	Wait(0.8f);
	Step([this, State]()
	{
		AELHeroCharacter* Lancer = GetHero();
		AELEnemyCharacter* Target = State->Workers[1].Get();
		if (!Lancer || !Target)
		{
			return;
		}
		const float Rush = Lancer->GetActorLocation().X - State->HeroStart.X;
		TestTrue(FString::Printf(TEXT("Thrust Through Ash rushes ahead (%.0f cm)"), Rush), Rush > 500.0f);
		TestTrue(FString::Printf(TEXT("...striking the enemy on the path (%.0f -> %.0f)"), State->HealthBefore, Target->GetHealth()), Target->GetHealth() < State->HealthBefore);

		// X - Hold the Line: the line appears ahead; an enemy put on it is thrown back and slowed.
		PlaceHero(Lancer);
		SetAttribute(Lancer, UELResourceSet::GetResourceAttribute(), 60.0f);
		PutAt(Target, 2000.0f, 2000.0f, 180.0f);
		Press(Lancer, ELGameplayTags::InputTagAbilityThree);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AELHeroCharacter* Lancer = GetHero();
		AELEnemyCharacter* Target = State->Workers[1].Get();
		AELLancerLine* Line = nullptr;
		for (TActorIterator<AELLancerLine> It(GetPlayWorld()); It; ++It)
		{
			Line = It->Mode == EELLancerLineMode::Barrier ? *It : Line;
		}
		if (!TestNotNull(TEXT("Hold the Line draws a barrier"), Line) || !Lancer || !Target)
		{
			return;
		}
		TestTrue(TEXT("...in front of Lancer"), Line->IsOnLine(Spot + FVector(450.0f, 0.0f, 0.0f), 50.0f));
		PutAt(Target, 450.0f, 0.0f, 180.0f);
	});
	Wait(0.4f);
	Step([this, State]()
	{
		AELHeroCharacter* Lancer = GetHero();
		AELEnemyCharacter* Target = State->Workers[1].Get();
		if (!Lancer || !Target)
		{
			return;
		}
		TestTrue(TEXT("An enemy on the line is slowed"), Target->HasGameplayTag(ELGameplayTags::StateSlowed));
		TestTrue(FString::Printf(TEXT("...and thrown back (%.0f cm ahead of Lancer)"), Target->GetActorLocation().X - Spot.X), Target->GetActorLocation().X - Spot.X > 500.0f);

		// C - Thrown Raito: two enemies on the line at 9 and 15 m.
		PlaceHero(Lancer);
		SetAttribute(Lancer, UELResourceSet::GetResourceAttribute(), 60.0f);
		AELEnemyCharacter* Far = State->Herald.Get();
		PutAt(Target, 900.0f, 0.0f, 180.0f);
		PutAt(Far, 1500.0f, 0.0f, 180.0f);
		SetHealthShare(Target, 1.0f);
		SetHealthShare(Far, 1.0f);
		State->HealthBefore = Target->GetHealth();
		State->OtherHealthBefore = Far->GetHealth();
		State->HeroStart = Lancer->GetActorLocation();
		Press(Lancer, ELGameplayTags::InputTagSpecial);
	});
	Wait(1.0f);
	Step([this, State]()
	{
		AELHeroCharacter* Lancer = GetHero();
		AELEnemyCharacter* Target = State->Workers[1].Get();
		AELEnemyCharacter* Far = State->Herald.Get();
		if (!Lancer || !Target || !Far)
		{
			return;
		}
		TestTrue(TEXT("Raito pierces the first enemy"), Target->GetHealth() < State->HealthBefore);
		TestTrue(TEXT("...and the one behind it"), Far->GetHealth() < State->OtherHealthBefore);
		const float Pull = Lancer->GetActorLocation().X - State->HeroStart.X;
		TestTrue(FString::Printf(TEXT("Lancer follows the spear (%.0f cm)"), Pull), Pull > 600.0f);

		// Z - Skyward Pierce: the dragon strikes along the line; then a thrust leaves a trail.
		PlaceHero(Lancer);
		PutAt(Far, 1800.0f, 0.0f, 180.0f);
		SetHealthShare(Far, 1.0f);
		State->OtherHealthBefore = Far->GetHealth();
		SetAttribute(Lancer, UELResourceSet::GetUltimateChargeAttribute(), Lancer->GetMaxUltimateCharge());
		Press(Lancer, ELGameplayTags::InputTagUltimate);
	});
	Wait(1.0f);
	Step([this, State]()
	{
		AELHeroCharacter* Lancer = GetHero();
		AELEnemyCharacter* Far = State->Herald.Get();
		if (!Lancer || !Far)
		{
			return;
		}
		TestTrue(TEXT("Skyward Pierce awakens"), Lancer->HasGameplayTag(ELGameplayTags::StateAwakeningSkyPierce));
		TestTrue(TEXT("...and the dive strikes the enemy 18 m ahead"), Far->GetHealth() < State->OtherHealthBefore);
		Press(Lancer, ELGameplayTags::InputTagAttackPrimary);
	});
	Wait(0.5f);
	Step([this]()
	{
		bool bTrail = false;
		for (TActorIterator<AELLancerLine> It(GetPlayWorld()); It; ++It)
		{
			bTrail |= It->Mode == EELLancerLineMode::Trail;
		}
		TestTrue(TEXT("During Skyward Pierce a thrust leaves a trail of light"), bTrail);
	});

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
