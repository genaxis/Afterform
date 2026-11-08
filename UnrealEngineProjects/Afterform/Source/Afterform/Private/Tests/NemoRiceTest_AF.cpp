// Nemo's and Rice's kits in Play In Editor (prototype kits, GDD 18.6 / 18.9):
// Nemo - C switches the protocol (and the keys' abilities), Vex bolts make a cell every 3 hits, a switch right after a hit
// gives the protocol bonus to the next hit, the heavy Spek cut spends a cell on an energy arc, Servo Step blinks through an
// enemy and leaves a false copy (Unseen), True Line breaks decoys and computes real enemies, Shell Overload fills the cells.
// Rice - shots heat the pistols, a pause after hot fire gives a critical cold release, 100 Heat jams them, Jet Shift
// dashes (and hovers in the air), Crossfire sprays a fan, Amber Burst spends the Heat on 8 shots, Amber Rain lifts him.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Abilities/GameplayAbility_AF.h"
#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Core/GameMode_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Heroes/Nemo/NemoAbilities_AF.h"
#include "Heroes/Nemo/NemoCharacter_AF.h"
#include "Heroes/Rice/RiceCharacter_AF.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/Afterimage_AF.h"
#include "World/LancerLine_AF.h"

namespace NemoRiceTestUtils_AF
{
	/** Values shared between the latent steps. */
	struct FNemoRiceState
	{
		TArray<TWeakObjectPtr<AEnemyCharacter_AF>> Workers;
		TWeakObjectPtr<AEnemyCharacter_AF> Herald;
		FVector HeroStart = FVector::ZeroVector;
		float HealthBefore = 0.0f;
		float OtherHealthBefore = 0.0f;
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

	static AHeroCharacter_AF* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AHeroCharacter_AF>(PlayerController->GetPawn()) : nullptr;
	}

	/** Switches the player to the hero of a blueprint (as a pedestal does). */
	static void SwitchTo(const TCHAR* BlueprintPath)
	{
		UWorld* World = GetPlayWorld();
		AGameMode_AF* GameMode = World ? World->GetAuthGameMode<AGameMode_AF>() : nullptr;
		UClass* HeroClass = LoadClass<AHeroCharacter_AF>(nullptr, BlueprintPath);
		if (GameMode && HeroClass && GetHero())
		{
			GameMode->SwitchHero(GetHero(), HeroClass, true);
		}
	}

	/** Puts a character on the ground at the spot + (X, Y), facing Yaw. */
	static void PutAt(ACharacterBase_AF* Character, float X, float Y, float Yaw)
	{
		Character->SetActorLocationAndRotation(Spot + FVector(X, Y, Character->GetSimpleCollisionHalfHeight() + 20.0f), FRotator(0.0f, Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Character->GetCharacterMovement()->StopMovementImmediately();
	}

	/** The hero at the spot looking along +X (the camera too: abilities face the camera). */
	static void PlaceHero(AHeroCharacter_AF* Hero)
	{
		PutAt(Hero, 0.0f, 0.0f, 0.0f);
		Hero->GetController()->SetControlRotation(FRotator(-5.0f, 0.0f, 0.0f));
	}

	/** Turns the camera so the crosshair rests on Target (the shots fly to the crosshair; workers are shorter than heroes). */
	static void AimAtPoint(AHeroCharacter_AF* Hero, const FVector& Point)
	{
		APlayerController* PlayerController = Cast<APlayerController>(Hero->GetController());
		if (!PlayerController)
		{
			return;
		}
		FVector ViewLocation;
		FRotator ViewRotation;
		PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
		PlayerController->SetControlRotation((Point - ViewLocation).Rotation());
	}

	static void AimAt(AHeroCharacter_AF* Hero, const AActor* Target)
	{
		if (Target)
		{
			AimAtPoint(Hero, Target->GetActorLocation());
		}
	}

	/** Presses and releases an ability key of the hero. */
	static void Press(AHeroCharacter_AF* Hero, const FGameplayTag& InputTag)
	{
		Hero->GetELAbilitySystem()->AbilityInputTagPressed(InputTag);
		Hero->GetELAbilitySystem()->AbilityInputTagReleased(InputTag);
	}

	static void SetAttribute(ACharacterBase_AF* Character, const FGameplayAttribute& Attribute, float Value)
	{
		Character->GetAbilitySystemComponent()->SetNumericAttributeBase(Attribute, Value);
	}

	/** Full health and posture. */
	static void Refresh(ACharacterBase_AF* Character)
	{
		SetAttribute(Character, UHealthSet_AF::GetHealthAttribute(), Character->GetMaxHealth());
		SetAttribute(Character, UHealthSet_AF::GetPostureAttribute(), Character->GetMaxPosture());
	}

	/** True when the ability the HUD shows on InputTag is of class AbilityClass (the current protocol's). */
	static bool ShowsAbility(AHeroCharacter_AF* Hero, const FGameplayTag& InputTag, const UClass* AbilityClass)
	{
		const FGameplayAbilitySpec* Spec = Hero->GetELAbilitySystem()->FindAbilitySpecByInputTag(InputTag);
		return Spec && Spec->Ability && Spec->Ability->IsA(AbilityClass);
	}
}

using namespace NemoRiceTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FNemoRiceStep_AF, TFunction<void()>, Step);
bool FNemoRiceStep_AF::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNemoRiceTest_AF, "Afterform.Map.NemoRice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FNemoRiceTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_TestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FNemoRiceState> State = MakeShared<FNemoRiceState>();
	auto Step = [this](TFunction<void()> Function) { ADD_LATENT_AUTOMATION_COMMAND(FNemoRiceStep_AF(MoveTemp(Function))); };
	auto Wait = [this](float Seconds) { ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Seconds)); };

	// The enemies stand still; Nemo takes the field.
	Step([this, State]()
	{
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (AController* AIController = It->GetController())
			{
				AIController->UnPossess();
			}
			if (!It->IsAlive() || It->IsBoss())
			{
				continue;
			}
			if (It->IsElite() && !State->Herald.IsValid())
			{
				State->Herald = *It;
			}
			else if (!It->IsElite() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == TEXT("ENEMY_001"))
			{
				State->Workers.Add(*It);
			}
		}
		TestTrue(TEXT("Enough enemies for the checks"), State->Workers.Num() >= 3 && State->Herald.IsValid());
		SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_HeroNemo.BP_HeroNemo_C"));
	});
	Wait(0.5f);

	// ---------- Nemo ----------
	Step([this, State]()
	{
		AHeroCharacter_AF* Nemo = GetHero();
		if (!TestTrue(TEXT("Nemo is playing"), Nemo && Nemo->IsA<ANemoCharacter_AF>()) || State->Workers.Num() < 3)
		{
			return;
		}
		TestTrue(TEXT("Nemo starts with Spek on LMB"), ShowsAbility(Nemo, GameplayTags_AF::InputTagAttackPrimary, UAbilityNemoSpekCombo_AF::StaticClass()));
		TestTrue(TEXT("...and the parry on RMB"), ShowsAbility(Nemo, GameplayTags_AF::InputTagAttackSecondary, UAbilityNemoParry_AF::StaticClass()));
		PlaceHero(Nemo);
		Press(Nemo, GameplayTags_AF::InputTagSpecial);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Nemo = GetHero();
		if (!Nemo)
		{
			return;
		}
		TestTrue(TEXT("C switches to Vex"), Nemo->HasGameplayTag(GameplayTags_AF::StateVexMode));
		TestTrue(TEXT("...LMB is now the blaster"), ShowsAbility(Nemo, GameplayTags_AF::InputTagAttackPrimary, UAbilityNemoVexShot_AF::StaticClass()));
		TestTrue(TEXT("...RMB aims"), ShowsAbility(Nemo, GameplayTags_AF::InputTagAttackSecondary, UAbilityNemoVexAim_AF::StaticClass()));
		TestFalse(TEXT("No protocol bonus without a hit"), Nemo->HasGameplayTag(GameplayTags_AF::StateProtocolSurge));

		// Vex: three bolts at a worker 10 m ahead make a cell.
		SetAttribute(Nemo, UResourceSet_AF::GetResourceAttribute(), 0.0f);
		AEnemyCharacter_AF* Target = State->Workers[0].Get();
		PutAt(Target, 1000.0f, 0.0f, 180.0f);
		Refresh(Target);
		State->HealthBefore = Target->GetHealth();
		AimAt(Nemo, Target);
	});
	for (int32 Shot = 0; Shot < 3; ++Shot)
	{
		Wait(0.35f);
		Step([State]()
		{
			if (AHeroCharacter_AF* Nemo = GetHero())
			{
				AimAt(Nemo, State->Workers[0].Get());
				Press(Nemo, GameplayTags_AF::InputTagAttackPrimary);
			}
		});
	}
	Wait(0.4f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Nemo = GetHero();
		AEnemyCharacter_AF* Target = State->Workers[0].Get();
		if (!Nemo || !Target)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("Vex bolts hit (%.0f -> %.0f)"), State->HealthBefore, Target->GetHealth()), Target->GetHealth() <= State->HealthBefore - 14.0f);
		TestEqual(TEXT("...three hits make a cell"), Nemo->GetResource(), 1.0f);

		// Right after the hits: switch back to Spek with the protocol bonus.
		Press(Nemo, GameplayTags_AF::InputTagSpecial);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Nemo = GetHero();
		AEnemyCharacter_AF* Target = State->Workers[0].Get();
		if (!Nemo || !Target)
		{
			return;
		}
		TestFalse(TEXT("C switches back to Spek"), Nemo->HasGameplayTag(GameplayTags_AF::StateVexMode));
		TestTrue(TEXT("...with the protocol bonus (a hit just landed)"), Nemo->HasGameplayTag(GameplayTags_AF::StateProtocolSurge));
		PlaceHero(Nemo);
		PutAt(Target, 420.0f, 0.0f, 180.0f);
		Refresh(Target);
		State->HealthBefore = Target->GetHealth();
		Press(Nemo, GameplayTags_AF::InputTagAttackPrimary);
	});
	Wait(0.6f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Nemo = GetHero();
		AEnemyCharacter_AF* Target = State->Workers[0].Get();
		if (!Nemo || !Target)
		{
			return;
		}
		const float Dealt = State->HealthBefore - Target->GetHealth();
		// A plain first cut deals 10 x 0.9 (the worker's armor) = 9; with the bonus 13.5.
		TestTrue(FString::Printf(TEXT("The first Spek cut carries the bonus (%.1f, a plain cut is 9)"), Dealt), Dealt >= 12.5f);
		TestFalse(TEXT("...and spends it"), Nemo->HasGameplayTag(GameplayTags_AF::StateProtocolSurge));

		// Hold LMB in Spek: the heavy cut sends an energy arc to an enemy 9 m ahead (out of the saber's reach).
		PlaceHero(Nemo);
		SetAttribute(Nemo, UResourceSet_AF::GetResourceAttribute(), 1.0f);
		PutAt(Target, 900.0f, 0.0f, 180.0f);
		Refresh(Target);
		State->HealthBefore = Target->GetHealth();
		Press(Nemo, GameplayTags_AF::InputTagAttackHeavy);
	});
	// The cut lands ~0.45 s after the press; the red line stays 0.35 s.
	Wait(0.6f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Nemo = GetHero();
		AEnemyCharacter_AF* Target = State->Workers[0].Get();
		if (!Nemo || !Target)
		{
			return;
		}
		bool bFlash = false;
		for (TActorIterator<ALancerLine_AF> It(GetPlayWorld()); It; ++It)
		{
			bFlash |= It->Mode == ELancerLineMode_AF::Flash;
		}
		TestTrue(FString::Printf(TEXT("The energy arc reaches 9 m (%.0f -> %.0f)"), State->HealthBefore, Target->GetHealth()), Target->GetHealth() < State->HealthBefore);
		TestTrue(TEXT("...and is seen as a red line"), bFlash);
		TestEqual(TEXT("...for one cell"), Nemo->GetResource(), 0.0f);
	});
	Wait(0.5f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Nemo = GetHero();
		AEnemyCharacter_AF* Target = State->Workers[0].Get();
		if (!Nemo || !Target)
		{
			return;
		}
		// Q - Servo Step through a worker 4 m ahead.
		PlaceHero(Nemo);
		PutAt(Target, 400.0f, 0.0f, 180.0f);
		State->HeroStart = Nemo->GetActorLocation();
		Press(Nemo, GameplayTags_AF::InputTagAbilityTwo);
	});
	Wait(0.1f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Nemo = GetHero();
		if (!Nemo)
		{
			return;
		}
		TestTrue(TEXT("Servo Step makes Nemo unseen"), Nemo->HasGameplayTag(GameplayTags_AF::StateUnseen));
		bool bCopy = false;
		for (TActorIterator<AAfterimage_AF> It(GetPlayWorld()); It; ++It)
		{
			bCopy = true;
		}
		TestTrue(TEXT("...and leaves a false copy"), bCopy);
	});
	Wait(0.5f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Nemo = GetHero();
		if (!Nemo)
		{
			return;
		}
		const float Crossed = Nemo->GetActorLocation().X - State->HeroStart.X;
		TestTrue(FString::Printf(TEXT("...blinking through the enemy (%.0f cm)"), Crossed), Crossed > 550.0f);

		// X - True Line: a decoy breaks, a real enemy is computed.
		PlaceHero(Nemo);
		SetAttribute(Nemo, UResourceSet_AF::GetResourceAttribute(), 1.0f);
		AEnemyCharacter_AF* Decoy = State->Workers[2].Get();
		AEnemyCharacter_AF* Real = State->Workers[1].Get();
		Decoy->SetDecoy();
		PutAt(Decoy, 800.0f, 600.0f, 180.0f);
		PutAt(Real, 900.0f, -600.0f, 180.0f);
		Refresh(Real);
		Press(Nemo, GameplayTags_AF::InputTagAbilityThree);
	});
	Wait(0.4f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Nemo = GetHero();
		AEnemyCharacter_AF* Decoy = State->Workers[2].Get();
		AEnemyCharacter_AF* Real = State->Workers[1].Get();
		if (!Nemo || !Real)
		{
			return;
		}
		TestTrue(TEXT("True Line breaks the decoy"), !Decoy || !Decoy->IsAlive());
		TestTrue(TEXT("...and computes the real enemy"), Real->HasGameplayTag(GameplayTags_AF::StateComputed));
		TestEqual(TEXT("...for one cell"), Nemo->GetResource(), 0.0f);

		// Z - Shell Overload fills the cells.
		SetAttribute(Nemo, UResourceSet_AF::GetUltimateChargeAttribute(), Nemo->GetMaxUltimateCharge());
		Press(Nemo, GameplayTags_AF::InputTagUltimate);
	});
	Wait(0.4f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Nemo = GetHero();
		if (!Nemo)
		{
			return;
		}
		TestTrue(TEXT("Shell Overload awakens"), Nemo->HasGameplayTag(GameplayTags_AF::StateAwakeningShellOverload));
		TestEqual(TEXT("...with every cell full"), Nemo->GetResource(), 5.0f);
		SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_HeroRice.BP_HeroRice_C"));
	});
	Wait(0.5f);

	// ---------- Rice ----------
	Step([this, State]()
	{
		AHeroCharacter_AF* Rice = GetHero();
		AEnemyCharacter_AF* Target = State->Workers[1].Get();
		if (!TestTrue(TEXT("Rice is playing"), Rice && Rice->IsA<ARiceCharacter_AF>()) || !Target)
		{
			return;
		}
		TestFalse(TEXT("Nemo's protocol does not follow into the next hero"), Rice->HasGameplayTag(GameplayTags_AF::StateVexMode));
		// Nemo's last targets leave the field (one would stand in the line of fire and push Rice aside).
		for (const int32 Index : { 0, 2 })
		{
			if (AEnemyCharacter_AF* Worker = State->Workers[Index].Get())
			{
				PutAt(Worker, 3000.0f, Index == 0 ? 3000.0f : -3000.0f, 180.0f);
			}
		}
		// A shot at 10 m heats the pistols.
		PlaceHero(Rice);
		SetAttribute(Rice, UResourceSet_AF::GetResourceAttribute(), 0.0f);
		PutAt(Target, 1000.0f, 0.0f, 180.0f);
		Refresh(Target);
		State->HealthBefore = Target->GetHealth();
		AimAt(Rice, Target);
	});
	Wait(0.15f);
	Step([State]()
	{
		if (AHeroCharacter_AF* Rice = GetHero())
		{
			AimAt(Rice, State->Workers[1].Get());
			Press(Rice, GameplayTags_AF::InputTagAttackPrimary);
		}
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Rice = GetHero();
		AEnemyCharacter_AF* Target = State->Workers[1].Get();
		if (!Rice || !Target)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("A pistol shot hits (%.0f -> %.0f)"), State->HealthBefore, Target->GetHealth()), Target->GetHealth() < State->HealthBefore);
		TestTrue(FString::Printf(TEXT("...and heats the pistols (%.1f)"), Rice->GetResource()), Rice->GetResource() >= 3.0f);

		// Hot fire, then a pause: the cold release.
		SetAttribute(Rice, UResourceSet_AF::GetResourceAttribute(), 72.0f);
		Press(Rice, GameplayTags_AF::InputTagAttackPrimary);
	});
	Wait(1.0f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Rice = GetHero();
		AEnemyCharacter_AF* Target = State->Workers[1].Get();
		if (!Rice || !Target)
		{
			return;
		}
		TestTrue(TEXT("A pause after hot fire gives the cold release"), Rice->HasGameplayTag(GameplayTags_AF::StateColdRelease));
		TestTrue(FString::Printf(TEXT("...the pistols cool in the pause (%.0f)"), Rice->GetResource()), Rice->GetResource() < 76.0f);
		Refresh(Target);
		State->HealthBefore = Target->GetHealth();
		Press(Rice, GameplayTags_AF::InputTagAttackPrimary);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Rice = GetHero();
		AEnemyCharacter_AF* Target = State->Workers[1].Get();
		if (!Rice || !Target)
		{
			return;
		}
		const float Dealt = State->HealthBefore - Target->GetHealth();
		// A plain shot deals 6 x 0.9 (the worker's armor) = 5.4; a critical one 8.6.
		TestTrue(FString::Printf(TEXT("The cold release shot is critical (%.1f, a plain shot is 5.4)"), Dealt), Dealt >= 8.0f);
		TestFalse(TEXT("...and spends the release"), Rice->HasGameplayTag(GameplayTags_AF::StateColdRelease));

		// 100 Heat jams the pistols.
		SetAttribute(Rice, UResourceSet_AF::GetResourceAttribute(), 98.0f);
		Press(Rice, GameplayTags_AF::InputTagAttackPrimary);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Rice = GetHero();
		AEnemyCharacter_AF* Target = State->Workers[1].Get();
		if (!Rice || !Target)
		{
			return;
		}
		TestTrue(TEXT("100 Heat overheats the pistols"), Rice->HasGameplayTag(GameplayTags_AF::StateOverheated));
		State->HealthBefore = Target->GetHealth();
		Press(Rice, GameplayTags_AF::InputTagAttackPrimary);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Rice = GetHero();
		AEnemyCharacter_AF* Target = State->Workers[1].Get();
		if (!Rice || !Target)
		{
			return;
		}
		TestEqual(TEXT("...and jammed pistols do not fire"), Target->GetHealth(), State->HealthBefore);

		// Q - Jet Shift on the ground.
		PlaceHero(Rice);
		State->HeroStart = Rice->GetActorLocation();
		Press(Rice, GameplayTags_AF::InputTagAbilityTwo);
	});
	Wait(0.6f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Rice = GetHero();
		if (!Rice)
		{
			return;
		}
		const float Dash = Rice->GetActorLocation().X - State->HeroStart.X;
		TestTrue(FString::Printf(TEXT("Jet Shift dashes ahead (%.0f cm)"), Dash), Dash > 650.0f);
		// In the air: the dash ends in a hover (the cooldown is lifted for the second dash).
		Rice->GetAbilitySystemComponent()->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(GameplayTags_AF::CooldownSkillQ));
		PlaceHero(Rice);
		Rice->LaunchCharacter(FVector(0.0f, 0.0f, 2400.0f), false, true);
	});
	Wait(0.2f);
	Step([]()
	{
		if (AHeroCharacter_AF* Rice = GetHero())
		{
			Press(Rice, GameplayTags_AF::InputTagAbilityTwo);
		}
	});
	Wait(0.45f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Rice = GetHero();
		if (!Rice)
		{
			return;
		}
		TestTrue(TEXT("...in the air it ends in a hover"), Rice->HasGameplayTag(GameplayTags_AF::StateHovering));
	});
	Wait(1.5f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Rice = GetHero();
		AEnemyCharacter_AF* Left = State->Workers[1].Get();
		AEnemyCharacter_AF* Right = State->Workers[0].Get();
		if (!Rice || !Left || !Right)
		{
			return;
		}
		// X - Crossfire: two workers 30 degrees to each side, 9 m away.
		PlaceHero(Rice);
		SetAttribute(Rice, UResourceSet_AF::GetResourceAttribute(), 0.0f);
		PutAt(Left, 780.0f, -450.0f, 150.0f);
		PutAt(Right, 780.0f, 450.0f, 210.0f);
		Refresh(Left);
		Refresh(Right);
		State->HealthBefore = Left->GetHealth();
		State->OtherHealthBefore = Right->GetHealth();
		AimAtPoint(Rice, FVector(Spot.X + 780.0f, Spot.Y, Left->GetActorLocation().Z));
	});
	Wait(0.15f);
	Step([State]()
	{
		AHeroCharacter_AF* Rice = GetHero();
		AEnemyCharacter_AF* Left = State->Workers[1].Get();
		if (Rice && Left)
		{
			AimAtPoint(Rice, FVector(Spot.X + 780.0f, Spot.Y, Left->GetActorLocation().Z));
			Press(Rice, GameplayTags_AF::InputTagAbilityThree);
		}
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Rice = GetHero();
		AEnemyCharacter_AF* Left = State->Workers[1].Get();
		AEnemyCharacter_AF* Right = State->Workers[0].Get();
		if (!Rice || !Left || !Right)
		{
			return;
		}
		TestTrue(TEXT("Crossfire hits the enemy on the left"), Left->GetHealth() < State->HealthBefore);
		TestTrue(TEXT("...and the one on the right"), Right->GetHealth() < State->OtherHealthBefore);
		TestTrue(FString::Printf(TEXT("...bringing 30 Heat (%.0f)"), Rice->GetResource()), Rice->GetResource() >= 25.0f);

		// C - Amber Burst at 90 Heat on the elite 10 m ahead.
		PlaceHero(Rice);
		AEnemyCharacter_AF* Herald = State->Herald.Get();
		PutAt(Left, 2000.0f, 2000.0f, 180.0f);
		PutAt(Right, 2000.0f, -2000.0f, 180.0f);
		PutAt(Herald, 1000.0f, 0.0f, 180.0f);
		Refresh(Herald);
		State->HealthBefore = Herald->GetHealth();
		AimAt(Rice, Herald);
	});
	Wait(0.15f);
	Step([State]()
	{
		if (AHeroCharacter_AF* Rice = GetHero())
		{
			AimAt(Rice, State->Herald.Get());
			SetAttribute(Rice, UResourceSet_AF::GetResourceAttribute(), 90.0f);
			Press(Rice, GameplayTags_AF::InputTagSpecial);
		}
	});
	Wait(1.3f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Rice = GetHero();
		AEnemyCharacter_AF* Herald = State->Herald.Get();
		if (!Rice || !Herald)
		{
			return;
		}
		const float Dealt = State->HealthBefore - Herald->GetHealth();
		TestTrue(FString::Printf(TEXT("Amber Burst at 90 Heat deals a lot (%.0f)"), Dealt), Dealt >= 60.0f || !Herald->IsAlive());
		TestTrue(FString::Printf(TEXT("...and empties the Heat (%.0f)"), Rice->GetResource()), Rice->GetResource() < 1.0f);

		// Z - Amber Rain lifts Rice.
		PlaceHero(Rice);
		State->HeroStart = Rice->GetActorLocation();
		SetAttribute(Rice, UResourceSet_AF::GetUltimateChargeAttribute(), Rice->GetMaxUltimateCharge());
		Press(Rice, GameplayTags_AF::InputTagUltimate);
	});
	Wait(1.5f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Rice = GetHero();
		if (!Rice)
		{
			return;
		}
		TestTrue(TEXT("Amber Rain awakens"), Rice->HasGameplayTag(GameplayTags_AF::StateAwakeningAmberRain));
		const float Lift = Rice->GetActorLocation().Z - State->HeroStart.Z;
		TestTrue(FString::Printf(TEXT("...and holds Rice in the air (%.0f cm up)"), Lift), Lift > 250.0f && Rice->HasGameplayTag(GameplayTags_AF::StateHovering));
	});

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
