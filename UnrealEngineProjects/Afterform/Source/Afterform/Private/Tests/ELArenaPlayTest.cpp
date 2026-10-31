// End-to-end check of the test arena in Play In Editor: map, hero setup, enemy spawning,
// a real Hans attack, switching to Gwil, a Kasken arrow into a weak point, marking by aiming,
// and enemy AI hurting the hero through telegraphed attacks.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Abilities/ELAbilityMovement.h"
#include "AbilitySystem/ELAbilitySet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Camera/PlayerCameraManager.h"
#include "Core/ELGameMode.h"
#include "Core/ELGameplayTags.h"
#include "Core/ELPlayerState.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Heroes/Gwil/ELGwilAbilities.h"
#include "Heroes/Hans/ELHansAbilities.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

namespace ELArenaTestUtils
{
	/** Values shared between the latent steps of the test. */
	struct FArenaTestState
	{
		TWeakObjectPtr<AELEnemyCharacter> AttackTarget;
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
	static AELHeroCharacter* GetHero(UWorld* World)
	{
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AELHeroCharacter>(PlayerController->GetPawn()) : nullptr;
	}

	/** Turns the first player's camera so the crosshair rests on Target's weak point. */
	static void AimAtWeakPoint(UWorld* World, const AELEnemyCharacter* Target)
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

using namespace ELArenaTestUtils;

/** Step 1: the hero is initialized, enemies exist; move the hero next to the frontline group and start a Nesk combo on one enemy. */
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FELArenaAttackStep, FAutomationTestBase*, Test, TSharedPtr<FArenaTestState>, State);
bool FELArenaAttackStep::Update()
{
	UWorld* World = GetPlayWorld();
	AELHeroCharacter* Hero = GetHero(World);
	if (!Test->TestNotNull(TEXT("PIE world is running"), World) || !Test->TestNotNull(TEXT("Hero is spawned and possessed"), Hero))
	{
		return true;
	}

	UELAbilitySystemComponent* AbilitySystem = Hero->GetELAbilitySystem();
	if (!Test->TestNotNull(TEXT("Hero ability system is initialized"), AbilitySystem))
	{
		return true;
	}

	Test->TestEqual(TEXT("Hero uses the Hans data asset"), Hero->GetDisplayName().ToString(), FString(TEXT("Hans")));
	Test->TestEqual(TEXT("Hero starts with full health"), Hero->GetHealth(), Hero->GetMaxHealth());
	Test->TestTrue(TEXT("Hero max health comes from data (120)"), FMath::IsNearlyEqual(Hero->GetMaxHealth(), 120.0f));
	Test->TestNotNull(TEXT("Primary attack is bound"), AbilitySystem->FindAbilitySpecByInputTag(ELGameplayTags::InputTagAttackPrimary));
	Test->TestNotNull(TEXT("Heavy attack is bound"), AbilitySystem->FindAbilitySpecByInputTag(ELGameplayTags::InputTagAttackHeavy));
	Test->TestNotNull(TEXT("Guard is bound"), AbilitySystem->FindAbilitySpecByInputTag(ELGameplayTags::InputTagAttackSecondary));
	// Movement abilities live on ability keys (E), not on Shift (Shift = sprint).
	const FGameplayAbilitySpec* DodgeSpec = AbilitySystem->FindAbilitySpecByInputTag(ELGameplayTags::InputTagAbilityOne);
	Test->TestTrue(TEXT("Dodge is bound to ability one (E)"), DodgeSpec && DodgeSpec->Ability && DodgeSpec->Ability->IsA<UELAbilityDodge>());
	Test->TestNull(TEXT("Nothing is bound to the old dodge input"), AbilitySystem->FindAbilitySpecByInputTag(ELGameplayTags::InputTagDodge));

	int32 EnemyCount = 0;
	AELEnemyCharacter* Closest = nullptr;
	const FVector FrontlineCenter(0.0f, 6600.0f, 300.0f);
	for (TActorIterator<AELEnemyCharacter> It(World); It; ++It)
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
	Test->TestTrue(TEXT("Nesk combo starts"), AbilitySystem->TryActivateAbilityByClass(UELAbilityHansNeskCombo::StaticClass()));
	return true;
}

/** Step 2: the swing landed. */
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FELArenaAttackResultStep, FAutomationTestBase*, Test, TSharedPtr<FArenaTestState>, State);
bool FELArenaAttackResultStep::Update()
{
	const AELEnemyCharacter* Target = State->AttackTarget.Get();
	if (Test->TestNotNull(TEXT("Attacked enemy still exists"), Target))
	{
		Test->TestTrue(TEXT("Nesk strike damaged the enemy"), Target->GetHealth() < State->TargetHealthBeforeAttack);
	}

	const AELHeroCharacter* Hero = GetHero(GetPlayWorld());
	if (Hero)
	{
		Test->TestTrue(TEXT("Landing a hit grants Resolve"), Hero->GetResource() > 0.0f);
	}
	return true;
}

/** Step 3: switch to Gwil (forced: enemies are close), check his kit and step back from the wounded enemy. */
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FELArenaSwitchToGwilStep, FAutomationTestBase*, Test, TSharedPtr<FArenaTestState>, State);
bool FELArenaSwitchToGwilStep::Update()
{
	UWorld* World = GetPlayWorld();
	AELHeroCharacter* Hans = GetHero(World);
	AELGameMode* GameMode = World ? World->GetAuthGameMode<AELGameMode>() : nullptr;
	if (!Test->TestNotNull(TEXT("Hans still exists"), Hans) || !Test->TestNotNull(TEXT("Afterform game mode is running"), GameMode))
	{
		return true;
	}

	UClass* GwilClass = LoadClass<AELHeroCharacter>(nullptr, TEXT("/Game/Afterform/Blueprints/Characters/BP_ELHeroGwil.BP_ELHeroGwil_C"));
	if (!Test->TestNotNull(TEXT("BP_ELHeroGwil exists"), GwilClass))
	{
		return true;
	}

	AELHeroCharacter* Gwil = GameMode->SwitchHero(Hans, GwilClass, true);
	if (!Test->TestNotNull(TEXT("Hero switch produced Gwil"), Gwil))
	{
		return true;
	}
	Test->TestTrue(TEXT("The player now controls Gwil"), GetHero(World) == Gwil);

	UELAbilitySystemComponent* AbilitySystem = Gwil->GetELAbilitySystem();
	if (!Test->TestNotNull(TEXT("Gwil uses the player's ability system"), AbilitySystem))
	{
		return true;
	}

	Test->TestEqual(TEXT("Hero uses the Gwil data asset"), Gwil->GetDisplayName().ToString(), FString(TEXT("Gwil")));
	Test->TestEqual(TEXT("Gwil's resource is Focus"), Gwil->GetResourceName().ToString(), FString(TEXT("Focus")));
	Test->TestTrue(TEXT("Gwil max health comes from data (90)"), FMath::IsNearlyEqual(Gwil->GetMaxHealth(), 90.0f));
	Test->TestEqual(TEXT("Gwil starts with full health"), Gwil->GetHealth(), Gwil->GetMaxHealth());
	Test->TestNull(TEXT("Hans's Nesk combo was removed"), AbilitySystem->FindAbilitySpecFromClass(UELAbilityHansNeskCombo::StaticClass()));

	auto IsBoundTo = [AbilitySystem](const FGameplayTag& InputTag, const UClass* AbilityClass)
	{
		const FGameplayAbilitySpec* Spec = AbilitySystem->FindAbilitySpecByInputTag(InputTag);
		return Spec && Spec->Ability && Spec->Ability->IsA(AbilityClass);
	};
	Test->TestTrue(TEXT("LMB = Kasken shot"), IsBoundTo(ELGameplayTags::InputTagAttackPrimary, UELAbilityGwilQuickShot::StaticClass()));
	Test->TestTrue(TEXT("Hold LMB = drawn shot"), IsBoundTo(ELGameplayTags::InputTagAttackHeavy, UELAbilityGwilChargedShot::StaticClass()));
	Test->TestTrue(TEXT("RMB = scout's aim"), IsBoundTo(ELGameplayTags::InputTagAttackSecondary, UELAbilityGwilAim::StaticClass()));
	Test->TestTrue(TEXT("V = kick"), IsBoundTo(ELGameplayTags::InputTagAttackMelee, UELAbilityGwilKick::StaticClass()));

	// Pick a living enemy and stand 27 m in front of it.
	AELEnemyCharacter* Target = State->AttackTarget.Get();
	if (!Target || !Target->IsAlive())
	{
		Target = nullptr;
		for (TActorIterator<AELEnemyCharacter> It(World); It && !Target; ++It)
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
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELArenaGwilAimStep, TSharedPtr<FArenaTestState>, State);
bool FELArenaGwilAimStep::Update()
{
	AimAtWeakPoint(GetPlayWorld(), State->AttackTarget.Get());
	return true;
}

/** Step 5: shoot a Kasken arrow at the weak point. */
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FELArenaGwilShootStep, FAutomationTestBase*, Test, TSharedPtr<FArenaTestState>, State);
bool FELArenaGwilShootStep::Update()
{
	AELHeroCharacter* Gwil = GetHero(GetPlayWorld());
	const AELEnemyCharacter* Target = State->AttackTarget.Get();
	if (!Test->TestNotNull(TEXT("Gwil exists before shooting"), Gwil) || !Test->TestNotNull(TEXT("Target exists before shooting"), Target))
	{
		return true;
	}

	State->TargetHealthBeforeAttack = Target->GetHealth();
	State->FocusBefore = Gwil->GetResource();

	// Without a held button the shot is released at once.
	Test->TestTrue(TEXT("Kasken shot starts"), Gwil->GetELAbilitySystem()->TryActivateAbilityByClass(UELAbilityGwilQuickShot::StaticClass()));
	return true;
}

/** Step 6: the arrow struck the weak point; then hold RMB (through the real input path) to aim at the enemy. */
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FELArenaGwilShotResultStep, FAutomationTestBase*, Test, TSharedPtr<FArenaTestState>, State);
bool FELArenaGwilShotResultStep::Update()
{
	UWorld* World = GetPlayWorld();
	AELHeroCharacter* Gwil = GetHero(World);
	const AELEnemyCharacter* Target = State->AttackTarget.Get();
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
	Gwil->GetELAbilitySystem()->AbilityInputTagPressed(ELGameplayTags::InputTagAttackSecondary);
	return true;
}

/** Step 7: keeping the crosshair on the enemy marked it for the team and granted Focus; release RMB. */
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FELArenaGwilMarkStep, FAutomationTestBase*, Test, TSharedPtr<FArenaTestState>, State);
bool FELArenaGwilMarkStep::Update()
{
	AELHeroCharacter* Gwil = GetHero(GetPlayWorld());
	const AELEnemyCharacter* Target = State->AttackTarget.Get();
	if (!Test->TestNotNull(TEXT("Gwil exists while aiming"), Gwil))
	{
		return true;
	}

	Test->TestTrue(TEXT("Holding RMB puts Gwil into the aim stance"), Gwil->HasGameplayTag(ELGameplayTags::StateAiming));
	if (Target && Target->IsAlive())
	{
		Test->TestTrue(TEXT("Aiming at the enemy marked it"), Target->IsMarked());
		Test->TestTrue(FString::Printf(TEXT("Marking granted Focus (%.0f -> %.0f)"), State->FocusBefore, Gwil->GetResource()), Gwil->GetResource() >= State->FocusBefore + 5.0f);
	}

	Gwil->GetELAbilitySystem()->AbilityInputTagReleased(ELGameplayTags::InputTagAttackSecondary);
	return true;
}

/** Step 8: releasing RMB ended the aim stance. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELArenaGwilAimReleasedStep, FAutomationTestBase*, Test);
bool FELArenaGwilAimReleasedStep::Update()
{
	if (const AELHeroCharacter* Gwil = GetHero(GetPlayWorld()))
	{
		Test->TestFalse(TEXT("Releasing RMB ends the aim stance"), Gwil->HasGameplayTag(ELGameplayTags::StateAiming));
	}
	return true;
}

/** Last step: after standing among enemies for a while, their telegraphed attacks hurt the hero. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELArenaEnemyPressureStep, FAutomationTestBase*, Test);
bool FELArenaEnemyPressureStep::Update()
{
	const AELHeroCharacter* Hero = GetHero(GetPlayWorld());
	if (!Test->TestNotNull(TEXT("Hero still exists"), Hero))
	{
		return true;
	}

	const AELPlayerState* ELPlayerState = Hero->GetPlayerState<AELPlayerState>();
	const bool bHurt = Hero->GetHealth() < Hero->GetMaxHealth() || (ELPlayerState && ELPlayerState->IsSecondChanceUsed()) || !Hero->IsAlive();
	Test->TestTrue(TEXT("Enemy AI attacked and damaged the hero"), bHurt);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELArenaPlayTest, "Afterform.Map.TestArenaPlay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELArenaPlayTest::RunTest(const FString& Parameters)
{
	// The Return Tree example set must carry its node tag, otherwise unlocking it would do nothing.
	const UELAbilitySet* NodeSet = LoadObject<UELAbilitySet>(nullptr, TEXT("/Game/Afterform/Data/AbilitySets/DA_ELAbilitySetHansA01.DA_ELAbilitySetHansA01"));
	if (TestNotNull(TEXT("RT_HANS_A01 ability set exists"), NodeSet))
	{
		TestTrue(TEXT("RT_HANS_A01 ability set grants ReturnTree.Hans.A01"), NodeSet->GrantedTags.HasTagExact(ELGameplayTags::ReturnTreeHansA01));
	}

	const UELAbilitySet* GwilNodeSet = LoadObject<UELAbilitySet>(nullptr, TEXT("/Game/Afterform/Data/AbilitySets/DA_ELAbilitySetGwilA01.DA_ELAbilitySetGwilA01"));
	if (TestNotNull(TEXT("RT_GWIL_A01 ability set exists"), GwilNodeSet))
	{
		TestTrue(TEXT("RT_GWIL_A01 ability set grants ReturnTree.Gwil.A01"), GwilNodeSet->GrantedTags.HasTagExact(ELGameplayTags::ReturnTreeGwilA01));
	}

	TSharedPtr<FArenaTestState> State = MakeShared<FArenaTestState>();
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELTestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELArenaAttackStep(this, State));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FELArenaAttackResultStep(this, State));
	ADD_LATENT_AUTOMATION_COMMAND(FELArenaSwitchToGwilStep(this, State));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELArenaGwilAimStep(State));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.15f));
	ADD_LATENT_AUTOMATION_COMMAND(FELArenaGwilAimStep(State));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.15f));
	ADD_LATENT_AUTOMATION_COMMAND(FELArenaGwilAimStep(State));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.1f));
	ADD_LATENT_AUTOMATION_COMMAND(FELArenaGwilShootStep(this, State));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELArenaGwilShotResultStep(this, State));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.8f));
	ADD_LATENT_AUTOMATION_COMMAND(FELArenaGwilMarkStep(this, State));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FELArenaGwilAimReleasedStep(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(8.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELArenaEnemyPressureStep(this));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
