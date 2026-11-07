// Movement check in Play In Editor on the test arena: climbing onto a crate, vaulting a fence, refusing a wall that is
// too high, sprint / walk speeds, a ping, and the baked animation clips of heroes and enemies.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterData.h"
#include "Characters/ELEnemyCharacter.h"
#include "Core/ELDebugSubsystem.h"
#include "Characters/ELHeroCharacter.h"
#include "Characters/ELVoxelAnimator.h"
#include "Components/CapsuleComponent.h"
#include "Core/ELGameplayTags.h"
#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/ELPingMarker.h"

namespace ELMovementTestUtils
{
	/** Values shared between the latent steps. */
	struct FMovementTestState
	{
		/** Bounds of the obstacle the current step climbs (center and half size). */
		FVector ObstacleCenter = FVector::ZeroVector;
		FVector ObstacleExtent = FVector::ZeroVector;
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
	static AELHeroCharacter* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AELHeroCharacter>(PlayerController->GetPawn()) : nullptr;
	}

	/** Finds a static mesh actor of the arena by its label (CreateTestContent.py names them). */
	static AActor* FindObstacle(UWorld* World, const FString& Label)
	{
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			if (It->GetActorLabel() == Label)
			{
				return *It;
			}
		}
		return nullptr;
	}

	/** Puts the hero on the ground in front of the obstacle's -Y face, facing +Y, and remembers the obstacle bounds. */
	static bool PlaceBefore(AELHeroCharacter* Hero, AActor* Obstacle, FMovementTestState& State)
	{
		if (!Hero || !Obstacle)
		{
			return false;
		}
		Obstacle->GetActorBounds(false, State.ObstacleCenter, State.ObstacleExtent);
		const float Radius = Hero->GetCapsuleComponent()->GetScaledCapsuleRadius();
		const float HalfHeight = Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector Spot(State.ObstacleCenter.X, State.ObstacleCenter.Y - State.ObstacleExtent.Y - Radius - 90.0f, HalfHeight + 5.0f);
		Hero->GetCharacterMovement()->StopMovementImmediately();
		Hero->SetActorLocationAndRotation(Spot, FRotator(0.0f, 90.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Hero->GetController()->SetControlRotation(FRotator(0.0f, 90.0f, 0.0f));
		return true;
	}
}

using namespace ELMovementTestUtils;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELMovementStep, TFunction<void()>, Step);
bool FELMovementStep::Update()
{
	Step();
	return true;
}

/** Holds "forward" on the hero for Duration seconds (like keeping W pressed). */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELMoveForwardStep, float, Duration);
bool FELMoveForwardStep::Update()
{
	if (AELHeroCharacter* Hero = GetHero())
	{
		Hero->AddMovementInput(FVector(0.0f, 1.0f, 0.0f), 1.0f);
	}
	return FPlatformTime::Seconds() - StartTime >= Duration;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELMovementTest, "Afterform.Map.MovementAndPing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELMovementTest::RunTest(const FString& Parameters)
{
	// Baked clips: every hero and enemy data asset has its animations (Afterform.BakeAnimations).
	for (const TCHAR* Path : { TEXT("/Game/Afterform/Data/Heroes/DA_ELHeroHans.DA_ELHeroHans"), TEXT("/Game/Afterform/Data/Heroes/DA_ELHeroGwil.DA_ELHeroGwil") })
	{
		const UELHeroData* Data = LoadObject<UELHeroData>(nullptr, Path);
		TestTrue(FString::Printf(TEXT("%s has idle, jog and climb clips"), Path), Data && Data->Animations.Contains(ELVoxelClips::Idle)
			&& Data->Animations.Contains(ELVoxelClips::Jog) && Data->Animations.Contains(ELVoxelClips::Mantle));
		TestTrue(FString::Printf(TEXT("%s has the Awakening, reaction and landing clips"), Path), Data && Data->Animations.Contains(ELVoxelClips::Awaken)
			&& Data->Animations.Contains(ELVoxelClips::HitReact) && Data->Animations.Contains(ELVoxelClips::HitStagger) && Data->Animations.Contains(ELVoxelClips::Land));
	}
	// Each hero has a motion for each of its skills.
	const UELHeroData* HansData = LoadObject<UELHeroData>(nullptr, TEXT("/Game/Afterform/Data/Heroes/DA_ELHeroHans.DA_ELHeroHans"));
	TestTrue(TEXT("Hans has Anvil Strike, Bridge and Sundering motions"), HansData && HansData->Animations.Contains(ELVoxelClips::SkillAnvil)
		&& HansData->Animations.Contains(ELVoxelClips::SkillBridge) && HansData->Animations.Contains(ELVoxelClips::SkillSunder));
	const UELHeroData* GwilData = LoadObject<UELHeroData>(nullptr, TEXT("/Game/Afterform/Data/Heroes/DA_ELHeroGwil.DA_ELHeroGwil"));
	TestTrue(TEXT("Gwil has Ebb, Dexo and Snare motions"), GwilData && GwilData->Animations.Contains(ELVoxelClips::SkillEbb)
		&& GwilData->Animations.Contains(ELVoxelClips::SkillDexo) && GwilData->Animations.Contains(ELVoxelClips::SkillSnare));
	for (const TCHAR* Name : { TEXT("ChainWorker"), TEXT("ForgeOverseer"), TEXT("FurnaceShooter"), TEXT("SparkRunner"), TEXT("ChainHerald"), TEXT("ChainWarden"), TEXT("TalosVarlo"), TEXT("Tarvel"), TEXT("AnchorAcolyte"), TEXT("HookExecutioner"),
		TEXT("AmberBruiser"), TEXT("VoltSpearman"), TEXT("SignalMoth"), TEXT("StreetSparkHound"), TEXT("TerminalWarden"), TEXT("GlassLineSniper"),
		TEXT("PrismaticWalker"), TEXT("TerraceNeedlecaster"), TEXT("MirrorSeed"), TEXT("SiliconLeaper"), TEXT("Cartographer"), TEXT("ObsidianRefractor"),
		TEXT("Architect"), TEXT("SaintParallax") })
	{
		const FString Path = FString::Printf(TEXT("/Game/Afterform/Data/Enemies/DA_ELEnemy%s.DA_ELEnemy%s"), Name, Name);
		const UELEnemyData* Data = LoadObject<UELEnemyData>(nullptr, *Path);
		TestTrue(FString::Printf(TEXT("%s has a voxel model"), Name), Data && Data->BodyModel);
		TestTrue(FString::Printf(TEXT("%s has walk, windup and attack clips"), Name), Data && Data->Animations.Contains(ELVoxelClips::Walk)
			&& Data->Animations.Contains(ELVoxelClips::WindupSlam) && Data->Animations.Contains(ELVoxelClips::Punch)
			&& Data->Animations.Contains(ELVoxelClips::HitReact) && Data->Animations.Contains(ELVoxelClips::HitStagger));
	}

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELTestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FMovementTestState> State = MakeShared<FMovementTestState>();

	// Enemies show their voxel models instead of the placeholder cylinders.
	ADD_LATENT_AUTOMATION_COMMAND(FELMovementStep([this]()
	{
		int32 WithModel = 0;
		int32 Total = 0;
		for (TActorIterator<AELEnemyCharacter> It(GetPlayWorld()); It; ++It)
		{
			++Total;
			WithModel += It->HasVoxelModel() ? 1 : 0;
		}
		TestTrue(TEXT("Enemies were spawned"), Total > 0);
		TestEqual(TEXT("Every enemy uses its voxel model"), WithModel, Total);
	}));

	// One climbing case: place the hero, check what the search finds, press jump, check where the hero ended.
	auto Climb = [this, State](const TCHAR* Label, bool bClimbable, bool bExpectVault)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FELMovementStep([this, State, Label, bClimbable, bExpectVault]()
		{
			AELHeroCharacter* Hero = GetHero();
			if (!TestTrue(FString::Printf(TEXT("%s: hero placed in front"), Label), PlaceBefore(Hero, FindObstacle(GetPlayWorld(), Label), *State)))
			{
				return;
			}
			FELMantleTarget Target;
			const bool bFound = Hero->FindMantleTarget(520.0f, Target);
			TestEqual(FString::Printf(TEXT("%s: climbable"), Label), bFound, bClimbable);
			if (bFound)
			{
				TestEqual(FString::Printf(TEXT("%s: vault (thin) or climb on top"), Label), Target.bVault, bExpectVault);
			}
			Hero->GetELAbilitySystem()->AbilityInputTagPressed(ELGameplayTags::InputTagJump);
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.25f));
		ADD_LATENT_AUTOMATION_COMMAND(FELMovementStep([this, Label, bClimbable]()
		{
			if (AELHeroCharacter* Hero = GetHero())
			{
				Hero->GetELAbilitySystem()->AbilityInputTagReleased(ELGameplayTags::InputTagJump);
				if (bClimbable)
				{
					TestTrue(FString::Printf(TEXT("%s: the hero is climbing"), Label), Hero->HasGameplayTag(ELGameplayTags::StateMantling));
				}
			}
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.3f));
		ADD_LATENT_AUTOMATION_COMMAND(FELMovementStep([this, State, Label, bClimbable, bExpectVault]()
		{
			AELHeroCharacter* Hero = GetHero();
			if (!Hero)
			{
				return;
			}
			const FVector Feet = Hero->GetActorLocation() - FVector(0.0f, 0.0f, Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
			const float Top = State->ObstacleCenter.Z + State->ObstacleExtent.Z;
			const float FarFace = State->ObstacleCenter.Y + State->ObstacleExtent.Y;
			const float NearFace = State->ObstacleCenter.Y - State->ObstacleExtent.Y;
			TestFalse(FString::Printf(TEXT("%s: climbing is over"), Label), Hero->HasGameplayTag(ELGameplayTags::StateMantling));

			// Regression (bug 2026-10-28): after a climb the hero must walk again at full jog speed, not stay "flying" slowly.
			const UCharacterMovementComponent* Movement = Hero->GetCharacterMovement();
			TestTrue(FString::Printf(TEXT("%s: back on the feet (movement mode %d)"), Label, int32(Movement->MovementMode.GetValue())),
				Movement->MovementMode == MOVE_Walking || Movement->MovementMode == MOVE_Falling);
			TestTrue(FString::Printf(TEXT("%s: a normal run after climbing, not the slow flying pace (max speed %.0f)"), Label, Movement->GetMaxSpeed()),
				Movement->GetMaxSpeed() >= Hero->GetBaseMoveSpeed() * AELHeroCharacter::MomentumStartScale * 0.95f);
			if (!bClimbable)
			{
				TestTrue(FString::Printf(TEXT("%s: the hero stayed in front (feet %.0f, wall top %.0f)"), Label, Feet.Z, Top), Feet.Z < Top - 100.0f && Hero->GetActorLocation().Y < NearFace);
			}
			else if (bExpectVault)
			{
				TestTrue(FString::Printf(TEXT("%s: the hero landed behind it (Y %.0f, far face %.0f)"), Label, Hero->GetActorLocation().Y, FarFace), Hero->GetActorLocation().Y > FarFace);
			}
			else
			{
				TestTrue(FString::Printf(TEXT("%s: the hero stands on top (feet %.0f, top %.0f)"), Label, Feet.Z, Top), FMath::Abs(Feet.Z - Top) < 60.0f);
			}
		}));
	};
	Climb(TEXT("CrateLow"), true, false);
	Climb(TEXT("CrateTall"), true, false);
	Climb(TEXT("Fence"), true, true);
	Climb(TEXT("WallTooHigh"), false, false);

	// Pace (2026-11-02): no run key; a run starts below the jog and builds up to the old sprint; N walks slower.
	ADD_LATENT_AUTOMATION_COMMAND(FELMovementStep([this]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		Hero->GetCharacterMovement()->StopMovementImmediately();
		Hero->SetActorLocation(FVector(0.0f, -900.0f, 400.0f), false, nullptr, ETeleportType::TeleportPhysics);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELMovementStep([this]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (Hero)
		{
			TestTrue(FString::Printf(TEXT("A run starts below the jog (%.0f)"), Hero->GetCharacterMovement()->MaxWalkSpeed),
				Hero->GetCharacterMovement()->MaxWalkSpeed < Hero->GetBaseMoveSpeed() * 0.9f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELMovementStep([this]()
	{
		if (AELHeroCharacter* Hero = GetHero())
		{
			Hero->InputWalkToggle();
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FELMovementStep([this]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("N: walk mode on"), Hero->IsWalkMode());
		TestTrue(TEXT("Walk is slower than jog"), Hero->GetCharacterMovement()->MaxWalkSpeed < Hero->GetBaseMoveSpeed() * 0.6f);
		Hero->InputWalkToggle();

		// Ping: look at the ground ahead and press the middle mouse button.
		Hero->GetController()->SetControlRotation(FRotator(-25.0f, 90.0f, 0.0f));
		Hero->InputPing();
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FELMovementStep([this]()
	{
		AELHeroCharacter* Hero = GetHero();
		TestFalse(TEXT("N again: back to jog"), Hero && Hero->IsWalkMode());
		int32 Pings = 0;
		for (TActorIterator<AELPingMarker> It(GetPlayWorld()); It; ++It)
		{
			++Pings;
		}
		TestEqual(TEXT("The ping placed one marker"), Pings, 1);
	}));

	// Movement of 2026-11-02 (the Deadlock way): the run builds up, the dash and the second jump spend stamina, the slide.
	TSharedPtr<FVector> Start = MakeShared<FVector>();
	TSharedPtr<float> StaminaBefore = MakeShared<float>(0.0f);
	ADD_LATENT_AUTOMATION_COMMAND(FELMovementStep([]()
	{
		// An open stretch of the arena (the spot of the Nemo and Rice test): nothing stops a long run north. The arena's
		// enemies stand still, so a Chain Worker walking into the hero never cuts the run short.
		if (AELHeroCharacter* Hero = GetHero())
		{
			if (UELDebugSubsystem* Debug = UELDebugSubsystem::Get(Hero))
			{
				Debug->SetEnemiesFrozen(true);
			}
			Hero->SetActorLocation(FVector(0.0f, -5000.0f, 400.0f), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FELMoveForwardStep(2.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FELMovementStep([this, Start, StaminaBefore]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("A long run builds up to a sprint (momentum %.2f, speed limit %.0f)"), Hero->GetRunMomentum(), Hero->GetCharacterMovement()->MaxWalkSpeed),
			Hero->GetRunMomentum() > 0.9f && Hero->IsSprinting() && Hero->GetCharacterMovement()->MaxWalkSpeed > Hero->GetBaseMoveSpeed() * 1.3f);
		Hero->GetCharacterMovement()->StopMovementImmediately();
		Hero->SetActorLocation(FVector(0.0f, -900.0f, 400.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Hero->GetController()->SetControlRotation(FRotator(0.0f, 90.0f, 0.0f));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FELMovementStep([this, Start, StaminaBefore]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		*Start = Hero->GetActorLocation();
		*StaminaBefore = Hero->GetStamina();
		TestTrue(TEXT("Stamina is full at rest"), FMath::IsNearlyEqual(Hero->GetStamina(), AELHeroCharacter::MaxStamina, 0.01f));
		Hero->GetELAbilitySystem()->AbilityInputTagPressed(ELGameplayTags::InputTagDash);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FELMovementStep([this, Start, StaminaBefore]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		Hero->GetELAbilitySystem()->AbilityInputTagReleased(ELGameplayTags::InputTagDash);
		const float Moved = FVector::Dist2D(Hero->GetActorLocation(), *Start);
		TestTrue(FString::Printf(TEXT("Shift dashes ahead (moved %.0f cm)"), Moved), Moved > 1500.0f);
		TestTrue(FString::Printf(TEXT("The dash cost one stamina (%.2f left)"), Hero->GetStamina()), Hero->GetStamina() < *StaminaBefore - 0.75f);
		Hero->GetELAbilitySystem()->AbilityInputTagPressed(ELGameplayTags::InputTagJump);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FELMovementStep([this, StaminaBefore]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		Hero->GetELAbilitySystem()->AbilityInputTagReleased(ELGameplayTags::InputTagJump);
		TestTrue(TEXT("The first jump is in the air"), Hero->GetCharacterMovement()->IsFalling());
		*StaminaBefore = Hero->GetStamina();
		Hero->GetELAbilitySystem()->AbilityInputTagPressed(ELGameplayTags::InputTagJump);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.15f));
	ADD_LATENT_AUTOMATION_COMMAND(FELMovementStep([this, StaminaBefore]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		Hero->GetELAbilitySystem()->AbilityInputTagReleased(ELGameplayTags::InputTagJump);
		TestTrue(FString::Printf(TEXT("The second jump lifts the hero again (vertical speed %.0f)"), Hero->GetVelocity().Z), Hero->GetVelocity().Z > 600.0f);
		TestTrue(FString::Printf(TEXT("The second jump cost one stamina (%.2f left)"), Hero->GetStamina()), Hero->GetStamina() < *StaminaBefore - 0.75f);
		TestFalse(TEXT("Only one second jump per flight"), Hero->CanAirJump());
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELMovementStep([this]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("Landing gives the second jump back"), Hero->GetCharacterMovement()->IsMovingOnGround());
		Hero->SetActorLocation(FVector(0.0f, -900.0f, 400.0f), false, nullptr, ETeleportType::TeleportPhysics);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELMoveForwardStep(0.8f));
	ADD_LATENT_AUTOMATION_COMMAND(FELMovementStep([this]()
	{
		// Ctrl while still running: heroes stop sharply now, a slide from a stop would not start.
		if (AELHeroCharacter* Hero = GetHero())
		{
			Hero->AddMovementInput(FVector(0.0f, 1.0f, 0.0f), 1.0f);
			Hero->GetELAbilitySystem()->AbilityInputTagPressed(ELGameplayTags::InputTagSlide);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELMoveForwardStep(0.15f));
	ADD_LATENT_AUTOMATION_COMMAND(FELMovementStep([this]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		Hero->GetELAbilitySystem()->AbilityInputTagReleased(ELGameplayTags::InputTagSlide);
		TestTrue(TEXT("Ctrl out of a run slides"), Hero->HasGameplayTag(ELGameplayTags::StateSliding));
		TestTrue(FString::Printf(TEXT("The slide is faster than the run (%.0f)"), Hero->GetVelocity().Size2D()), Hero->GetVelocity().Size2D() > Hero->GetBaseMoveSpeed());
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
