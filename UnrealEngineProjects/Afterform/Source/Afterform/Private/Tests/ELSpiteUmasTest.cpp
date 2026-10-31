// Spite's and Umas's kits in Play In Editor (prototype kits, GDD 18.10 / 18.11):
// Spite - a dodge leaves a silhouette an enemy goes for (Trick, speed), Moka throws, Kumo spends all Trick on a big blast, the
// spring throws him back and traps an enemy, the doll draws an enemy, a false target sign turns an ally on the marked
// enemy, Final Joke bursts the decoys. Umas - Breath fills standing still and runs out moving, a shot without the scope is
// half as strong, a precision shot spends all Breath for up to x3, Relocate Cover hides him until he fires, the kit
// settles him, the drone marks enemies and breaks decoys, One Line keeps Breath from running out.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/ELHealthSet.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterData.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Characters/ELVoxelAnimator.h"
#include "Components/StaticMeshComponent.h"
#include "Core/ELGameMode.h"
#include "Core/ELGameplayTags.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Heroes/Spite/ELSpiteCharacter.h"
#include "Heroes/Umas/ELUmasCharacter.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/ELSpiteTricks.h"
#include "World/ELUmasGear.h"

namespace ELSpiteUmasTestUtils
{
	/** Values shared between the latent steps. */
	struct FSpiteUmasState
	{
		/** Workers[0] keeps its AI (it falls for the tricks); the others stand still. */
		TArray<TWeakObjectPtr<AELEnemyCharacter>> Workers;
		TWeakObjectPtr<AELEnemyCharacter> Herald;
		FVector HeroStart = FVector::ZeroVector;
		float HealthBefore = 0.0f;
		float ResourceBefore = 0.0f;
	};

	/** Free ground south of the start (nothing stands within 22 m) where every check happens. */
	static const FVector Spot(0.0f, -5000.0f, 0.0f);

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
		if (Character)
		{
			Character->SetActorLocationAndRotation(Spot + FVector(X, Y, Character->GetSimpleCollisionHalfHeight() + 20.0f), FRotator(0.0f, Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
			Character->GetCharacterMovement()->StopMovementImmediately();
		}
	}

	/** The hero at the spot looking along +X (the camera too: abilities face the camera). */
	static void PlaceHero(AELHeroCharacter* Hero)
	{
		PutAt(Hero, 0.0f, 0.0f, 0.0f);
		Hero->GetController()->SetControlRotation(FRotator(-5.0f, 0.0f, 0.0f));
	}

	/** Turns the camera so the crosshair rests on Target (shots fly to the crosshair; workers are shorter than heroes). */
	static void AimAt(AELHeroCharacter* Hero, const AActor* Target)
	{
		APlayerController* PlayerController = Cast<APlayerController>(Hero->GetController());
		if (PlayerController && Target)
		{
			FVector ViewLocation;
			FRotator ViewRotation;
			PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
			PlayerController->SetControlRotation((Target->GetActorLocation() - ViewLocation).Rotation());
		}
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

	/** Full health and posture. */
	static void Refresh(AELCharacterBase* Character)
	{
		if (Character)
		{
			SetAttribute(Character, UELHealthSet::GetHealthAttribute(), Character->GetMaxHealth());
			SetAttribute(Character, UELHealthSet::GetPostureAttribute(), Character->GetMaxPosture());
		}
	}

	/** The cooldowns of the hero are gone (each check starts ready). */
	static void ClearCooldowns(AELHeroCharacter* Hero)
	{
		Hero->GetAbilitySystemComponent()->RemoveActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(ELGameplayTags::Cooldown)));
	}

	/** How many actors of a class are in the world. */
	template <typename TActor>
	static int32 CountActors()
	{
		int32 Count = 0;
		for (TActorIterator<TActor> It(GetPlayWorld()); It; ++It)
		{
			++Count;
		}
		return Count;
	}

	/** The first actor of a class, or null. */
	template <typename TActor>
	static TActor* FirstActor()
	{
		TActorIterator<TActor> It(GetPlayWorld());
		return It ? *It : nullptr;
	}
}

using namespace ELSpiteUmasTestUtils;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELSpiteUmasStep, TFunction<void()>, Step);
bool FELSpiteUmasStep::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELSpiteUmasTest, "Afterform.Map.SpiteUmas",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELSpiteUmasTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELTestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FSpiteUmasState> State = MakeShared<FSpiteUmasState>();
	auto Step = [this](TFunction<void()> Function) { ADD_LATENT_AUTOMATION_COMMAND(FELSpiteUmasStep(MoveTemp(Function))); };
	auto Wait = [this](float Seconds) { ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Seconds)); };

	// Every enemy stands still except one worker; Spite takes the field.
	Step([this, State]()
	{
		for (TActorIterator<AELEnemyCharacter> It(GetPlayWorld()); It; ++It)
		{
			if (!It->IsAlive() || It->IsBoss())
			{
				if (AController* AIController = It->GetController())
				{
					AIController->UnPossess();
				}
				continue;
			}
			const bool bWorker = !It->IsElite() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == TEXT("ENEMY_001");
			if (It->IsElite() && !State->Herald.IsValid())
			{
				State->Herald = *It;
			}
			else if (bWorker)
			{
				State->Workers.Add(*It);
			}
			if (State->Workers.Num() != 1 || !bWorker)
			{
				if (AController* AIController = It->GetController())
				{
					AIController->UnPossess();
				}
			}
		}
		TestTrue(TEXT("Enough enemies for the checks"), State->Workers.Num() >= 3 && State->Herald.IsValid());
		SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_ELHeroSpite.BP_ELHeroSpite_C"));
	});
	Wait(0.5f);

	// ---------- Spite ----------
	// E: the silhouette stays where he stood; the worker with its AI goes for it.
	Step([this, State]()
	{
		AELHeroCharacter* Spite = GetHero();
		if (!TestTrue(TEXT("Spite is playing"), Spite && Spite->IsA<AELSpiteCharacter>()) || State->Workers.Num() < 3)
		{
			return;
		}
		PlaceHero(Spite);
		SetAttribute(Spite, UELResourceSet::GetResourceAttribute(), 0.0f);
		PutAt(State->Workers[0].Get(), 1150.0f, 0.0f, 180.0f);
		for (int32 Index = 1; Index < 3; ++Index)
		{
			PutAt(State->Workers[Index].Get(), 2000.0f, 2000.0f - 900.0f * Index, 180.0f);
		}
		PutAt(State->Herald.Get(), -2000.0f, 2000.0f, 0.0f);
		Press(Spite, ELGameplayTags::InputTagAbilityOne);
	});
	Wait(0.25f);
	Step([this, State]()
	{
		const AELSpiteDecoy* Decoy = FirstActor<AELSpiteDecoy>();
		TestNotNull(TEXT("The dodge leaves a false silhouette"), Decoy);
		TestTrue(TEXT("...and the enemy goes for it, not for Spite"), Decoy && State->Workers[0]->GetCombatTarget() == Decoy);
	});
	Wait(1.5f);
	Step([this, State]()
	{
		AELHeroCharacter* Spite = GetHero();
		if (!Spite)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("An enemy that fell for it gives Trick (%.0f)"), Spite->GetResource()), Spite->GetResource() >= 1.0f);
		TestEqual(TEXT("The silhouette is gone"), CountActors<AELSpiteDecoy>(), 0);

		// LMB: three throws at a still worker 9 m ahead (the third is a trick). The one with its AI waits out of reach.
		PutAt(State->Workers[0].Get(), 3000.0f, -3000.0f, 0.0f);
		PlaceHero(Spite);
		Refresh(Spite);
		AELEnemyCharacter* Target = State->Workers[1].Get();
		PutAt(Target, 900.0f, 0.0f, 180.0f);
		Refresh(Target);
		State->HealthBefore = Target->GetHealth();
		AimAt(Spite, Target);
	});
	for (int32 Throw = 0; Throw < 3; ++Throw)
	{
		Wait(0.7f);
		Step([State]()
		{
			if (AELHeroCharacter* Spite = GetHero())
			{
				AimAt(Spite, State->Workers[1].Get());
				Press(Spite, ELGameplayTags::InputTagAttackPrimary);
			}
		});
	}
	Wait(0.9f);
	Step([this, State]()
	{
		AELHeroCharacter* Spite = GetHero();
		AELEnemyCharacter* Target = State->Workers[1].Get();
		if (!Spite || !Target)
		{
			return;
		}
		const float Dealt = State->HealthBefore - Target->GetHealth();
		TestTrue(FString::Printf(TEXT("Moka's throws hit (%.1f, each is 8.1)"), Dealt), Dealt >= 24.0f || !Target->IsAlive());

		// Hold LMB: Kumo with all 5 charges on the elite 10 m ahead.
		PutAt(Target, 2000.0f, 2000.0f, 180.0f);
		PlaceHero(Spite);
		AELEnemyCharacter* Herald = State->Herald.Get();
		PutAt(Herald, 1000.0f, 0.0f, 180.0f);
		Refresh(Herald);
		State->HealthBefore = Herald->GetHealth();
		AimAt(Spite, Herald);
		SetAttribute(Spite, UELResourceSet::GetResourceAttribute(), 5.0f);
	});
	Wait(0.15f);
	Step([State]()
	{
		if (AELHeroCharacter* Spite = GetHero())
		{
			AimAt(Spite, State->Herald.Get());
			Press(Spite, ELGameplayTags::InputTagAttackHeavy);
		}
	});
	Wait(2.0f);
	Step([this, State]()
	{
		AELHeroCharacter* Spite = GetHero();
		AELEnemyCharacter* Herald = State->Herald.Get();
		if (!Spite || !Herald)
		{
			return;
		}
		const float Dealt = State->HealthBefore - Herald->GetHealth();
		TestTrue(FString::Printf(TEXT("Kumo with 5 charges deals double (%.1f)"), Dealt), Dealt >= 30.0f);
		TestTrue(TEXT("...and slows"), Herald->HasGameplayTag(ELGameplayTags::StateSlowed));
		TestEqual(TEXT("...and spends all Trick"), Spite->GetResource(), 0.0f);

		// Q: the spring throws Spite back and stays on the ground.
		PutAt(Herald, -2000.0f, 2000.0f, 0.0f);
		PlaceHero(Spite);
		State->HeroStart = Spite->GetActorLocation();
		Press(Spite, ELGameplayTags::InputTagAbilityTwo);
	});
	Wait(0.4f);
	Step([this, State]()
	{
		AELHeroCharacter* Spite = GetHero();
		if (!Spite)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("The spring throws Spite up and back (%.0f up)"), Spite->GetActorLocation().Z - State->HeroStart.Z), Spite->GetActorLocation().Z > State->HeroStart.Z + 100.0f && Spite->GetActorLocation().X < State->HeroStart.X - 150.0f);
		TestEqual(TEXT("...the box stays"), CountActors<AELSpiteSpring>(), 1);
		PutAt(State->Workers[2].Get(), 0.0f, 0.0f, 180.0f);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AELHeroCharacter* Spite = GetHero();
		AELEnemyCharacter* Caught = State->Workers[2].Get();
		if (!Spite || !Caught)
		{
			return;
		}
		TestTrue(TEXT("An enemy on the box is stunned"), Caught->HasGameplayTag(ELGameplayTags::StateStunned));
		TestEqual(TEXT("...the box is used up"), CountActors<AELSpiteSpring>(), 0);
		TestTrue(FString::Printf(TEXT("...and gives Trick (%.0f)"), Spite->GetResource()), Spite->GetResource() >= 1.0f);
		PutAt(Caught, 2000.0f, -2000.0f, 180.0f);
	});
	Wait(1.2f);

	// X: the doll draws the worker with its AI.
	Step([this, State]()
	{
		AELHeroCharacter* Spite = GetHero();
		if (!Spite)
		{
			return;
		}
		PlaceHero(Spite);
		Refresh(Spite);
		PutAt(State->Workers[0].Get(), 2350.0f, 0.0f, 180.0f);
		Press(Spite, ELGameplayTags::InputTagAbilityThree);
	});
	Wait(0.7f);
	Step([this, State]()
	{
		AELSpiteDecoy* Doll = FirstActor<AELSpiteDecoy>();
		TestTrue(TEXT("Wrong Gift leaves a doll"), Doll && Doll->GetKind() == EELSpiteDecoyKind::Puppet);
		TestTrue(TEXT("...that the enemy goes for"), Doll && State->Workers[0]->GetCombatTarget() == Doll);
		if (Doll)
		{
			// C: done with the doll; the sign goes on a worker right next to the one with its AI.
			Doll->Detonate(1.0f);
		}
		TestEqual(TEXT("A burst doll is gone"), CountActors<AELSpiteDecoy>(), 0);
		AELHeroCharacter* Spite = GetHero();
		AELEnemyCharacter* Marked = State->Workers[1].Get();
		PlaceHero(Spite);
		PutAt(Marked, 1000.0f, 0.0f, 180.0f);
		Refresh(Marked);
		State->HealthBefore = Marked->GetHealth();
		PutAt(State->Workers[0].Get(), 1000.0f, 420.0f, -90.0f);
		AimAt(Spite, Marked);
	});
	Wait(0.15f);
	Step([State]()
	{
		if (AELHeroCharacter* Spite = GetHero())
		{
			AimAt(Spite, State->Workers[1].Get());
			Press(Spite, ELGameplayTags::InputTagSpecial);
		}
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AELEnemyCharacter* Marked = State->Workers[1].Get();
		TestTrue(TEXT("Target Error marks the enemy under the crosshair"), Marked->HasGameplayTag(ELGameplayTags::StateTargetError));
	});
	Wait(4.0f);
	Step([this, State]()
	{
		AELHeroCharacter* Spite = GetHero();
		AELEnemyCharacter* Marked = State->Workers[1].Get();
		if (!Spite || !Marked)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("Its ally turns on it: the blows hurt it (%.0f -> %.0f)"), State->HealthBefore, Marked->GetHealth()), Marked->GetHealth() < State->HealthBefore);

		// Z: Final Joke bursts a doll left in the field.
		PutAt(State->Workers[0].Get(), -2000.0f, -2000.0f, 0.0f);
		PlaceHero(Spite);
		Refresh(Spite);
		ClearCooldowns(Spite);
		Press(Spite, ELGameplayTags::InputTagAbilityThree);
	});
	Wait(0.7f);
	Step([this, State]()
	{
		AELHeroCharacter* Spite = GetHero();
		TestEqual(TEXT("A doll stands before the joke"), CountActors<AELSpiteDecoy>(), 1);
		SetAttribute(Spite, UELResourceSet::GetUltimateChargeAttribute(), Spite->GetMaxUltimateCharge());
		Press(Spite, ELGameplayTags::InputTagUltimate);
	});
	Wait(0.4f);
	Step([this, State]()
	{
		AELHeroCharacter* Spite = GetHero();
		TestTrue(TEXT("Final Joke awakens"), Spite->HasGameplayTag(ELGameplayTags::StateAwakeningFinalJoke));
		TestEqual(TEXT("...and every decoy bursts"), CountActors<AELSpiteDecoy>(), 0);

		// From here on nothing walks: the last worker loses its AI too.
		if (AController* AIController = State->Workers[0]->GetController())
		{
			AIController->UnPossess();
		}
		SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_ELHeroUmas.BP_ELHeroUmas_C"));
	});
	Wait(0.5f);

	// ---------- Umas ----------
	Step([this, State]()
	{
		AELHeroCharacter* Umas = GetHero();
		if (!TestTrue(TEXT("Umas is playing"), Umas && Umas->IsA<AELUmasCharacter>()))
		{
			return;
		}
		TestFalse(TEXT("Spite's Awakening does not follow into the next hero"), Umas->HasGameplayTag(ELGameplayTags::StateAwakeningFinalJoke));
		PlaceHero(Umas);
		SetAttribute(Umas, UELResourceSet::GetResourceAttribute(), 0.0f);
		AELEnemyCharacter* Target = State->Herald.Get();
		PutAt(Target, 1500.0f, 0.0f, 180.0f);
		Refresh(Target);
		// Behind him, out of the line of the piercing shots.
		for (int32 Index = 0; Index < 3; ++Index)
		{
			PutAt(State->Workers[Index].Get(), -2000.0f, 2000.0f - 900.0f * Index, 180.0f);
			Refresh(State->Workers[Index].Get());
		}
		AimAt(Umas, Target);
	});
	Wait(2.0f);
	Step([this, State]()
	{
		AELHeroCharacter* Umas = GetHero();
		AELEnemyCharacter* Target = State->Herald.Get();
		if (!Umas || !Target)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("Breath fills standing still (%.0f)"), Umas->GetResource()), Umas->GetResource() >= 15.0f);
		TestEqual(TEXT("Umas's model is out: the drone is on his back"), Umas->GetVoxelAnimator()->GetWeaponComponents().Num(), 3);

		// LMB without the scope: half damage, +30% as the first shot after a stop.
		Refresh(Target);
		State->HealthBefore = Target->GetHealth();
		AimAt(Umas, Target);
		Press(Umas, ELGameplayTags::InputTagAttackPrimary);
	});
	Wait(1.1f);
	Step([this, State]()
	{
		AELHeroCharacter* Umas = GetHero();
		AELEnemyCharacter* Target = State->Herald.Get();
		if (!Umas || !Target)
		{
			return;
		}
		const float Dealt = State->HealthBefore - Target->GetHealth();
		TestTrue(FString::Printf(TEXT("A shot from the hip is weak (%.1f, without the scope 11 x 1.3 x armor)"), Dealt), Dealt > 5.0f && Dealt < 20.0f);

		// RMB + LMB with 100 Breath: the precision shot.
		SetAttribute(Umas, UELResourceSet::GetResourceAttribute(), 100.0f);
		Umas->GetELAbilitySystem()->AbilityInputTagPressed(ELGameplayTags::InputTagAttackSecondary);
	});
	Wait(0.5f);
	Step([this, State]()
	{
		AELHeroCharacter* Umas = GetHero();
		AELEnemyCharacter* Target = State->Herald.Get();
		if (!Umas || !Target)
		{
			return;
		}
		TestTrue(TEXT("RMB raises the scope"), Umas->HasGameplayTag(ELGameplayTags::StateAiming));
		Refresh(Target);
		State->HealthBefore = Target->GetHealth();
		AimAt(Umas, Target);
		Press(Umas, ELGameplayTags::InputTagAttackPrimary);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AELHeroCharacter* Umas = GetHero();
		AELEnemyCharacter* Target = State->Herald.Get();
		if (!Umas || !Target)
		{
			return;
		}
		const float Dealt = State->HealthBefore - Target->GetHealth();
		TestTrue(FString::Printf(TEXT("The precision shot deals x3 (%.1f)"), Dealt), Dealt >= 50.0f);
		TestTrue(FString::Printf(TEXT("...and spends all Breath (%.0f left)"), Umas->GetResource()), Umas->GetResource() < 15.0f);
		Umas->GetELAbilitySystem()->AbilityInputTagReleased(ELGameplayTags::InputTagAttackSecondary);
	});
	Wait(1.0f);

	// Q: the slide after a precision shot is the long one; enemies lose him until he fires.
	Step([this, State]()
	{
		AELHeroCharacter* Umas = GetHero();
		if (!Umas)
		{
			return;
		}
		PutAt(State->Herald.Get(), 1800.0f, -1500.0f, 180.0f);
		PlaceHero(Umas);
		State->HeroStart = Umas->GetActorLocation();
		Press(Umas, ELGameplayTags::InputTagAbilityTwo);
	});
	Wait(0.7f);
	Step([this, State]()
	{
		AELHeroCharacter* Umas = GetHero();
		if (!Umas)
		{
			return;
		}
		const float Slide = Umas->GetActorLocation().X - State->HeroStart.X;
		TestTrue(FString::Printf(TEXT("Relocate Cover slides far after a precision shot (%.0f cm)"), Slide), Slide > 1050.0f);
		TestTrue(TEXT("...and enemies lose him"), Umas->HasGameplayTag(ELGameplayTags::StateUnseen));
		Press(Umas, ELGameplayTags::InputTagAttackPrimary);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AELHeroCharacter* Umas = GetHero();
		if (!Umas)
		{
			return;
		}
		TestFalse(TEXT("A shot gives him away"), Umas->HasGameplayTag(ELGameplayTags::StateUnseen));

		// Moving costs Breath.
		SetAttribute(Umas, UELResourceSet::GetResourceAttribute(), 60.0f);
		PlaceHero(Umas);
		Umas->LaunchCharacter(FVector(0.0f, 0.0f, 2000.0f), false, true);
	});
	Wait(0.6f);
	Step([this, State]()
	{
		AELHeroCharacter* Umas = GetHero();
		if (!Umas)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("Breath runs out in motion (%.0f)"), Umas->GetResource()), Umas->GetResource() < 55.0f);
	});
	Wait(1.2f);

	// X: the kit settles him.
	Step([this, State]()
	{
		AELHeroCharacter* Umas = GetHero();
		if (!Umas)
		{
			return;
		}
		PlaceHero(Umas);
		Press(Umas, ELGameplayTags::InputTagAbilityThree);
	});
	Wait(0.6f);
	Step([this, State]()
	{
		AELHeroCharacter* Umas = GetHero();
		if (!Umas)
		{
			return;
		}
		TestEqual(TEXT("Gibson stands on the ground"), CountActors<AELUmasKit>(), 1);
		TestTrue(TEXT("...and Umas is settled by it"), Umas->HasGameplayTag(ELGameplayTags::StatePositioned));
		PutAt(Umas, 1500.0f, 0.0f, 0.0f);
	});
	Wait(0.6f);
	Step([this, State]()
	{
		AELHeroCharacter* Umas = GetHero();
		if (!Umas)
		{
			return;
		}
		TestFalse(TEXT("Away from the kit he is not"), Umas->HasGameplayTag(ELGameplayTags::StatePositioned));

		// C: the drone over a real enemy and a false one, 15 m ahead.
		PlaceHero(Umas);
		AELEnemyCharacter* Real = State->Workers[1].Get();
		AELEnemyCharacter* Decoy = State->Workers[2].Get();
		if (!TestTrue(TEXT("The workers are alive for the drone"), Real && Decoy))
		{
			return;
		}
		Decoy->SetDecoy();
		PutAt(Real, 1500.0f, 300.0f, 180.0f);
		PutAt(Decoy, 1500.0f, -300.0f, 180.0f);
		Umas->GetController()->SetControlRotation(FRotator(-12.0f, 0.0f, 0.0f));
	});
	Wait(0.15f);
	Step([]()
	{
		if (AELHeroCharacter* Umas = GetHero())
		{
			Press(Umas, ELGameplayTags::InputTagSpecial);
		}
	});
	Wait(1.6f);
	Step([this, State]()
	{
		AELHeroCharacter* Umas = GetHero();
		if (!Umas)
		{
			return;
		}
		AELEnemyCharacter* Real = State->Workers[1].Get();
		AELEnemyCharacter* Decoy = State->Workers[2].Get();
		const AELUmasDrone* Drone = FirstActor<AELUmasDrone>();
		if (TestNotNull(TEXT("Exima is out"), Drone))
		{
			AddInfo(FString::Printf(TEXT("Drone hovers at %s"), *Drone->GetActorLocation().ToString()));
		}
		TestTrue(TEXT("...the enemy under it is marked"), Real && Real->HasGameplayTag(ELGameplayTags::StateMarked));
		TestTrue(TEXT("...the false one is broken"), !Decoy || !Decoy->IsAlive());
		bool bBackDroneHidden = false;
		for (const UStaticMeshComponent* Weapon : Umas->GetVoxelAnimator()->GetWeaponComponents())
		{
			bBackDroneHidden |= Weapon->GetStaticMesh() && Weapon->GetStaticMesh()->GetName().Contains(TEXT("Exima")) && !Weapon->IsVisible();
		}
		TestTrue(TEXT("...and the drone is gone from his back"), bBackDroneHidden);

		// Z: One Line.
		SetAttribute(Umas, UELResourceSet::GetResourceAttribute(), 60.0f);
		SetAttribute(Umas, UELResourceSet::GetUltimateChargeAttribute(), Umas->GetMaxUltimateCharge());
		Press(Umas, ELGameplayTags::InputTagUltimate);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AELHeroCharacter* Umas = GetHero();
		if (!Umas)
		{
			return;
		}
		TestTrue(TEXT("One Line awakens"), Umas->HasGameplayTag(ELGameplayTags::StateAwakeningOneLine));
		State->ResourceBefore = Umas->GetResource();
		Umas->LaunchCharacter(FVector(0.0f, 0.0f, 2000.0f), false, true);
	});
	Wait(0.5f);
	Step([this, State]()
	{
		AELHeroCharacter* Umas = GetHero();
		TestTrue(TEXT("...and Breath does not run out in motion"), Umas && Umas->GetResource() >= State->ResourceBefore - 0.5f);
	});

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
