// End-to-end check of the test arena in Play In Editor: map, hero setup, enemy spawning,
// a real Hans attack, switching to Gwil, a Kasken arrow into a weak point, marking by aiming,
// and enemy AI hurting the hero through telegraphed attacks.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Abilities/AbilityMovement_AF.h"
#include "AbilitySystem/AbilitySet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Camera/PlayerCameraManager.h"
#include "Core/GameMode_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/PlayerState_AF.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Heroes/Gwil/GwilAbilities_AF.h"
#include "Heroes/Hans/HansAbilities_AF.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

namespace ArenaTestUtils_AF
{
	/** Values shared between the latent steps of the test. */
	struct FArenaTestState
	{
		TWeakObjectPtr<AEnemyCharacter_AF> AttackTarget;
		float TargetHealthBeforeAttack = 0.0f;

		/** Gwil's Focus right before a step that should change it. */
		float FocusBefore = 0.0f;
	};

	/** Returns the running PIE world, if any. */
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

	/** Returns the hero of the first player. */
	static AHeroCharacter_AF* GetHero(UWorld* World)
	{
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AHeroCharacter_AF>(PlayerController->GetPawn()) : nullptr;
	}

	/** Turns the first player's camera so the crosshair rests on Target's weak point. */
	static void AimAtWeakPoint(UWorld* World, const AEnemyCharacter_AF* Target)
	{
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		if (!PlayerController || !PlayerController->PlayerCameraManager || !Target)
		{
			return;
		}

		const FVector CameraLocation = PlayerController->PlayerCameraManager->GetCameraLocation();
		PlayerController->SetControlRotation((Target->GetWeakPointLocation() - CameraLocation).Rotation());
	}
}

using namespace ArenaTestUtils_AF;

/** Step 1: the hero is initialized, enemies exist; move the hero next to the frontline group and start a Nesk combo on one enemy. */
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FArenaAttackStep_AF, FAutomationTestBase*, Test, TSharedPtr<FArenaTestState>, State);
bool FArenaAttackStep_AF::Update()
{
	UWorld* World = GetPlayWorld();
	AHeroCharacter_AF* Hero = GetHero(World);
	if (!Test->TestNotNull(TEXT("PIE world is running"), World) || !Test->TestNotNull(TEXT("Hero is spawned and possessed"), Hero))
	{
		return true;
	}

	UAbilitySystemComponent_AF* AbilitySystem = Hero->GetELAbilitySystem();
	if (!Test->TestNotNull(TEXT("Hero ability system is initialized"), AbilitySystem))
	{
		return true;
	}

	Test->TestEqual(TEXT("Hero uses the Hans data asset"), Hero->GetDisplayName().ToString(), FString(TEXT("Hans")));
	Test->TestEqual(TEXT("Hero starts with full health"), Hero->GetHealth(), Hero->GetMaxHealth());
	Test->TestTrue(TEXT("Hero max health comes from data (120)"), FMath::IsNearlyEqual(Hero->GetMaxHealth(), 120.0f));
	Test->TestNotNull(TEXT("Primary attack is bound"), AbilitySystem->FindAbilitySpecByInputTag(GameplayTags_AF::InputTagAttackPrimary));
	Test->TestNotNull(TEXT("Heavy attack is bound"), AbilitySystem->FindAbilitySpecByInputTag(GameplayTags_AF::InputTagAttackHeavy));
	Test->TestNotNull(TEXT("Guard is bound"), AbilitySystem->FindAbilitySpecByInputTag(GameplayTags_AF::InputTagAttackSecondary));
	// Movement abilities live on ability keys (E), not on Shift (Shift = sprint).
	const FGameplayAbilitySpec* DodgeSpec = AbilitySystem->FindAbilitySpecByInputTag(GameplayTags_AF::InputTagAbilityOne);
	Test->TestTrue(TEXT("Dodge is bound to ability one (E)"), DodgeSpec && DodgeSpec->Ability && DodgeSpec->Ability->IsA<UAbilityDodge_AF>());
	Test->TestNull(TEXT("Nothing is bound to the old dodge input"), AbilitySystem->FindAbilitySpecByInputTag(GameplayTags_AF::InputTagDodge));

	int32 EnemyCount = 0;
	AEnemyCharacter_AF* Closest = nullptr;
	const FVector FrontlineCenter(0.0f, 6600.0f, 300.0f);
	for (TActorIterator<AEnemyCharacter_AF> It(World); It; ++It)
	{
		if (It->IsAlive())
		{
			++EnemyCount;
			if (!Closest || FVector::Dist(It->GetActorLocation(), FrontlineCenter) < FVector::Dist(Closest->GetActorLocation(), FrontlineCenter))
			{
				Closest = *It;
			}
		}
	}
	Test->TestEqual(TEXT("All spawners produced their waves (3 + 4 + 3 enemies + two elites + the mini-boss + the boss + the guardian)"), EnemyCount, 15);
	if (!Test->TestNotNull(TEXT("An enemy to attack exists"), Closest))
	{
		return true;
	}

	// Put the hero right in front of the enemy, aiming at it, and swing.
	const FVector EnemyLocation = Closest->GetActorLocation();
	const FVector HeroLocation = EnemyLocation + FVector(0.0f, -420.0f, 0.0f);
	const FRotator Aim = (EnemyLocation - HeroLocation).GetSafeNormal2D().Rotation();
	Hero->SetActorLocationAndRotation(HeroLocation, Aim, false, nullptr, ETeleportType::TeleportPhysics);
	Hero->GetController()->SetControlRotation(Aim);

	State->AttackTarget = Closest;
	State->TargetHealthBeforeAttack = Closest->GetHealth();
	Test->TestTrue(TEXT("Nesk combo starts"), AbilitySystem->TryActivateAbilityByClass(UAbilityHansNeskCombo_AF::StaticClass()));
	return true;
}

/** Step 2: the swing landed. */
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FArenaAttackResultStep_AF, FAutomationTestBase*, Test, TSharedPtr<FArenaTestState>, State);
bool FArenaAttackResultStep_AF::Update()
{
	const AEnemyCharacter_AF* Target = State->AttackTarget.Get();
	if (Test->TestNotNull(TEXT("Attacked enemy still exists"), Target))
	{
		Test->TestTrue(TEXT("Nesk strike damaged the enemy"), Target->GetHealth() < State->TargetHealthBeforeAttack);
	}

	const AHeroCharacter_AF* Hero = GetHero(GetPlayWorld());
	if (Hero)
	{
		Test->TestTrue(TEXT("Landing a hit grants Resolve"), Hero->GetResource() > 0.0f);
	}
	return true;
}

/** Step 3: switch to Gwil (forced: enemies are close), check his kit and step back from the wounded enemy. */
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FArenaSwitchToGwilStep_AF, FAutomationTestBase*, Test, TSharedPtr<FArenaTestState>, State);
bool FArenaSwitchToGwilStep_AF::Update()
{
	UWorld* World = GetPlayWorld();
	AHeroCharacter_AF* Hans = GetHero(World);
	AGameMode_AF* GameMode = World ? World->GetAuthGameMode<AGameMode_AF>() : nullptr;
	if (!Test->TestNotNull(TEXT("Hans still exists"), Hans) || !Test->TestNotNull(TEXT("Afterform game mode is running"), GameMode))
	{
		return true;
	}

	UClass* GwilClass = LoadClass<AHeroCharacter_AF>(nullptr, TEXT("/Game/Afterform/Blueprints/Characters/BP_HeroGwil.BP_HeroGwil_C"));
	if (!Test->TestNotNull(TEXT("BP_HeroGwil exists"), GwilClass))
	{
		return true;
	}

	AHeroCharacter_AF* Gwil = GameMode->SwitchHero(Hans, GwilClass, true);
	if (!Test->TestNotNull(TEXT("Hero switch produced Gwil"), Gwil))
	{
		return true;
	}
	Test->TestTrue(TEXT("The player now controls Gwil"), GetHero(World) == Gwil);

	UAbilitySystemComponent_AF* AbilitySystem = Gwil->GetELAbilitySystem();
	if (!Test->TestNotNull(TEXT("Gwil uses the player's ability system"), AbilitySystem))
	{
		return true;
	}

	Test->TestEqual(TEXT("Hero uses the Gwil data asset"), Gwil->GetDisplayName().ToString(), FString(TEXT("Gwil")));
	Test->TestEqual(TEXT("Gwil's resource is Focus"), Gwil->GetResourceName().ToString(), FString(TEXT("Focus")));
	Test->TestTrue(TEXT("Gwil max health comes from data (90)"), FMath::IsNearlyEqual(Gwil->GetMaxHealth(), 90.0f));
	Test->TestEqual(TEXT("Gwil starts with full health"), Gwil->GetHealth(), Gwil->GetMaxHealth());
	Test->TestNull(TEXT("Hans's Nesk combo was removed"), AbilitySystem->FindAbilitySpecFromClass(UAbilityHansNeskCombo_AF::StaticClass()));

	auto IsBoundTo = [AbilitySystem](const FGameplayTag& InputTag, const UClass* AbilityClass)
	{
		const FGameplayAbilitySpec* Spec = AbilitySystem->FindAbilitySpecByInputTag(InputTag);
		return Spec && Spec->Ability && Spec->Ability->IsA(AbilityClass);
	};
	Test->TestTrue(TEXT("LMB = Kasken shot"), IsBoundTo(GameplayTags_AF::InputTagAttackPrimary, UAbilityGwilQuickShot_AF::StaticClass()));
	Test->TestTrue(TEXT("Hold LMB = drawn shot"), IsBoundTo(GameplayTags_AF::InputTagAttackHeavy, UAbilityGwilChargedShot_AF::StaticClass()));
	Test->TestTrue(TEXT("RMB = scout's aim"), IsBoundTo(GameplayTags_AF::InputTagAttackSecondary, UAbilityGwilAim_AF::StaticClass()));
	Test->TestTrue(TEXT("V = kick"), IsBoundTo(GameplayTags_AF::InputTagAttackMelee, UAbilityGwilKick_AF::StaticClass()));

	// Pick a living enemy and stand 27 m in front of it.
	AEnemyCharacter_AF* Target = State->AttackTarget.Get();
	if (!Target || !Target->IsAlive())
	{
		Target = nullptr;
		for (TActorIterator<AEnemyCharacter_AF> It(World); It && !Target; ++It)
		{
			Target = It->IsAlive() ? *It : nullptr;
		}
	}
	if (!Test->TestNotNull(TEXT("An enemy to shoot exists"), Target))
	{
		return true;
	}

	const FVector GwilLocation = Target->GetActorLocation() + FVector(0.0f, -2700.0f, 0.0f);
	const FRotator Facing = (Target->GetActorLocation() - GwilLocation).GetSafeNormal2D().Rotation();
	Gwil->SetActorLocationAndRotation(GwilLocation, Facing, false, nullptr, ETeleportType::TeleportPhysics);
	Gwil->GetController()->SetControlRotation(Facing);
	State->AttackTarget = Target;
	return true;
}

/** Step 4 (repeated): put the crosshair on the weak point. Repeated because turning the camera also moves it. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FArenaGwilAimStep_AF, TSharedPtr<FArenaTestState>, State);
bool FArenaGwilAimStep_AF::Update()
{
	AimAtWeakPoint(GetPlayWorld(), State->AttackTarget.Get());
	return true;
}

/** Step 5: shoot a Kasken arrow at the weak point. */
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FArenaGwilShootStep_AF, FAutomationTestBase*, Test, TSharedPtr<FArenaTestState>, State);
bool FArenaGwilShootStep_AF::Update()
{
	AHeroCharacter_AF* Gwil = GetHero(GetPlayWorld());
	const AEnemyCharacter_AF* Target = State->AttackTarget.Get();
	if (!Test->TestNotNull(TEXT("Gwil exists before shooting"), Gwil) || !Test->TestNotNull(TEXT("Target exists before shooting"), Target))
	{
		return true;
	}

	State->TargetHealthBeforeAttack = Target->GetHealth();
	State->FocusBefore = Gwil->GetResource();

	// Without a held button the shot is released at once.
	Test->TestTrue(TEXT("Kasken shot starts"), Gwil->GetELAbilitySystem()->TryActivateAbilityByClass(UAbilityGwilQuickShot_AF::StaticClass()));
	return true;
}

/** Step 6: the arrow struck the weak point; then hold RMB (through the real input path) to aim at the enemy. */
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FArenaGwilShotResultStep_AF, FAutomationTestBase*, Test, TSharedPtr<FArenaTestState>, State);
bool FArenaGwilShotResultStep_AF::Update()
{
	UWorld* World = GetPlayWorld();
	AHeroCharacter_AF* Gwil = GetHero(World);
	const AEnemyCharacter_AF* Target = State->AttackTarget.Get();
	if (!Test->TestNotNull(TEXT("Gwil exists after shooting"), Gwil) || !Test->TestNotNull(TEXT("Target exists after shooting"), Target))
	{
		return true;
	}

	const float HealthLost = State->TargetHealthBeforeAttack - Target->GetHealth();
	Test->TestTrue(TEXT("Kasken arrow damaged the enemy"), HealthLost > 0.0f);
	Test->TestTrue(FString::Printf(TEXT("Arrow hit the weak point for double damage (lost %.1f, expected 18)"), HealthLost), FMath::IsNearlyEqual(HealthLost, 18.0f, 0.5f) || !Target->IsAlive());
	Test->TestTrue(FString::Printf(TEXT("Weak point hit granted Focus (%.0f -> %.0f)"), State->FocusBefore, Gwil->GetResource()), Gwil->GetResource() >= State->FocusBefore + 12.0f);

	State->FocusBefore = Gwil->GetResource();
	AimAtWeakPoint(World, Target);
	Gwil->GetELAbilitySystem()->AbilityInputTagPressed(GameplayTags_AF::InputTagAttackSecondary);
	return true;
}

/** Step 7: keeping the crosshair on the enemy marked it for the team and granted Focus; release RMB. */
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FArenaGwilMarkStep_AF, FAutomationTestBase*, Test, TSharedPtr<FArenaTestState>, State);
bool FArenaGwilMarkStep_AF::Update()
{
	AHeroCharacter_AF* Gwil = GetHero(GetPlayWorld());
	const AEnemyCharacter_AF* Target = State->AttackTarget.Get();
	if (!Test->TestNotNull(TEXT("Gwil exists while aiming"), Gwil))
	{
		return true;
	}

	Test->TestTrue(TEXT("Holding RMB puts Gwil into the aim stance"), Gwil->HasGameplayTag(GameplayTags_AF::StateAiming));
	if (Target && Target->IsAlive())
	{
		Test->TestTrue(TEXT("Aiming at the enemy marked it"), Target->IsMarked());
		Test->TestTrue(FString::Printf(TEXT("Marking granted Focus (%.0f -> %.0f)"), State->FocusBefore, Gwil->GetResource()), Gwil->GetResource() >= State->FocusBefore + 5.0f);
	}

	Gwil->GetELAbilitySystem()->AbilityInputTagReleased(GameplayTags_AF::InputTagAttackSecondary);
	return true;
}

/** Step 8: releasing RMB ended the aim stance. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FArenaGwilAimReleasedStep_AF, FAutomationTestBase*, Test);
bool FArenaGwilAimReleasedStep_AF::Update()
{
	if (const AHeroCharacter_AF* Gwil = GetHero(GetPlayWorld()))
	{
		Test->TestFalse(TEXT("Releasing RMB ends the aim stance"), Gwil->HasGameplayTag(GameplayTags_AF::StateAiming));
	}
	return true;
}

/** Last step: after standing among enemies for a while, their telegraphed attacks hurt the hero. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FArenaEnemyPressureStep_AF, FAutomationTestBase*, Test);
bool FArenaEnemyPressureStep_AF::Update()
{
	const AHeroCharacter_AF* Hero = GetHero(GetPlayWorld());
	if (!Test->TestNotNull(TEXT("Hero still exists"), Hero))
	{
		return true;
	}

	const APlayerState_AF* PlayerState_AF = Hero->GetPlayerState<APlayerState_AF>();
	const bool bHurt = Hero->GetHealth() < Hero->GetMaxHealth() || (PlayerState_AF && PlayerState_AF->IsSecondChanceUsed()) || !Hero->IsAlive();
	Test->TestTrue(TEXT("Enemy AI attacked and damaged the hero"), bHurt);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaPlayTest_AF, "Afterform.Map.TestArenaPlay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FArenaPlayTest_AF::RunTest(const FString& Parameters)
{
	// The Return Tree example set must carry its node tag, otherwise unlocking it would do nothing.
	const UAbilitySet_AF* NodeSet = LoadObject<UAbilitySet_AF>(nullptr, TEXT("/Game/Afterform/Data/AbilitySets/DA_AbilitySetHansA01.DA_AbilitySetHansA01"));
	if (TestNotNull(TEXT("RT_HANS_A01 ability set exists"), NodeSet))
	{
		TestTrue(TEXT("RT_HANS_A01 ability set grants ReturnTree.Hans.A01"), NodeSet->GrantedTags.HasTagExact(GameplayTags_AF::ReturnTreeHansA01));
	}

	const UAbilitySet_AF* GwilNodeSet = LoadObject<UAbilitySet_AF>(nullptr, TEXT("/Game/Afterform/Data/AbilitySets/DA_AbilitySetGwilA01.DA_AbilitySetGwilA01"));
	if (TestNotNull(TEXT("RT_GWIL_A01 ability set exists"), GwilNodeSet))
	{
		TestTrue(TEXT("RT_GWIL_A01 ability set grants ReturnTree.Gwil.A01"), GwilNodeSet->GrantedTags.HasTagExact(GameplayTags_AF::ReturnTreeGwilA01));
	}

	TSharedPtr<FArenaTestState> State = MakeShared<FArenaTestState>();
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_TestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FArenaAttackStep_AF(this, State));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FArenaAttackResultStep_AF(this, State));
	ADD_LATENT_AUTOMATION_COMMAND(FArenaSwitchToGwilStep_AF(this, State));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FArenaGwilAimStep_AF(State));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.15f));
	ADD_LATENT_AUTOMATION_COMMAND(FArenaGwilAimStep_AF(State));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.15f));
	ADD_LATENT_AUTOMATION_COMMAND(FArenaGwilAimStep_AF(State));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.1f));
	ADD_LATENT_AUTOMATION_COMMAND(FArenaGwilShootStep_AF(this, State));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FArenaGwilShotResultStep_AF(this, State));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.8f));
	ADD_LATENT_AUTOMATION_COMMAND(FArenaGwilMarkStep_AF(this, State));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FArenaGwilAimReleasedStep_AF(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(8.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FArenaEnemyPressureStep_AF(this));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
