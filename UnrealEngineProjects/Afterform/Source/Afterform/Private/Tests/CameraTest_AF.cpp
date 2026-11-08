// The hero camera (GDD 4.2, the "gold standard" stage 2) in Play In Editor: pitch limits, enemies and allies never pull
// the camera in, the camera pulls back and rises in a boss's arena and comes back outside it, an Awakening widens the view.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Components/CapsuleComponent.h"
#include "Core/DebugSubsystem_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/PlayerController_AF.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

namespace CameraTestUtils_AF
{
	/** Values shared between the latent steps. */
	struct FCameraTestState
	{
		float DefaultSocketZ = 0.0f;
		float DefaultFieldOfView = 0.0f;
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

	static APlayerController_AF* GetPlayerController()
	{
		UWorld* World = GetPlayWorld();
		return World ? Cast<APlayerController_AF>(World->GetFirstPlayerController()) : nullptr;
	}

	static AHeroCharacter_AF* GetHero()
	{
		APlayerController_AF* PlayerController = GetPlayerController();
		return PlayerController ? Cast<AHeroCharacter_AF>(PlayerController->GetPawn()) : nullptr;
	}

	static void MoveHero(const FVector& Location)
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Hero->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
			Hero->GetCharacterMovement()->StopMovementImmediately();
		}
	}
}

using namespace CameraTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCameraStep_AF, TFunction<void()>, Step);
bool FCameraStep_AF::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCameraTest_AF, "Afterform.Map.Camera",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCameraTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_SiliconTerraces")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FCameraTestState> State = MakeShared<FCameraTestState>();

	// Limits and collision rules; the fight is frozen so nothing disturbs the camera checks.
	ADD_LATENT_AUTOMATION_COMMAND(FCameraStep_AF([this, State]()
	{
		APlayerController_AF* PlayerController = GetPlayerController();
		AHeroCharacter_AF* Hero = GetHero();
		if (!TestNotNull(TEXT("A hero is playing"), Hero) || !PlayerController)
		{
			return;
		}
		if (UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(GetPlayWorld()))
		{
			Debug->SetEnemiesFrozen(true);
		}
		TestEqual(TEXT("The camera looks down at most 70 degrees"), PlayerController->PlayerCameraManager->ViewPitchMin, APlayerController_AF::CameraPitchMin);
		TestEqual(TEXT("...and up at most 40"), PlayerController->PlayerCameraManager->ViewPitchMax, APlayerController_AF::CameraPitchMax);
		TestEqual(TEXT("The hero's body never pulls a camera in"), Hero->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Camera), ECR_Ignore);
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			TestEqual(TEXT("Enemy bodies never pull the camera in"), It->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Camera), ECR_Ignore);
			break;
		}
		TestTrue(TEXT("The camera boom tests collision with the level"), Hero->GetCameraBoom()->bDoCollisionTest);
		State->DefaultSocketZ = Hero->GetCameraBoom()->SocketOffset.Z;
		State->DefaultFieldOfView = Hero->GetFollowCamera()->FieldOfView;
		// Far from every boss: the normal distance.
		MoveHero(FVector(0.0f, -9000.0f, 400.0f));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FCameraStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("Outside an arena the camera keeps its distance (%.0f of %.0f)"), Hero->GetCameraBoom()->TargetArmLength, Hero->GetDefaultArmLength()),
			FMath::IsNearlyEqual(Hero->GetCameraBoom()->TargetArmLength, Hero->GetDefaultArmLength(), Hero->GetDefaultArmLength() * 0.05f));
		// Into Saint Parallax's hall (a boss arena).
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsBoss() && !It->IsDecoy() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == TEXT("BOSSENEMY_3"))
			{
				MoveHero(It->GetHomeLocation() + FVector(0.0f, 0.0f, 400.0f));
			}
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FCameraStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("In a boss arena the camera pulls back (%.0f of %.0f)"), Hero->GetCameraBoom()->TargetArmLength, Hero->GetDefaultArmLength()),
			Hero->GetCameraBoom()->TargetArmLength > Hero->GetDefaultArmLength() * 1.3f);
		TestTrue(TEXT("...and rises"), Hero->GetCameraBoom()->SocketOffset.Z > State->DefaultSocketZ + 100.0f);
		MoveHero(FVector(0.0f, -9000.0f, 400.0f));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FCameraStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("Out of the arena it comes back (%.0f)"), Hero->GetCameraBoom()->TargetArmLength), Hero->GetCameraBoom()->TargetArmLength < Hero->GetDefaultArmLength() * 1.08f);

		// An Awakening widens the view for a moment.
		if (UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(GetPlayWorld()))
		{
			Debug->RefillHeroes();
		}
		Hero->GetELAbilitySystem()->AbilityInputTagPressed(GameplayTags_AF::InputTagUltimate);
		Hero->GetELAbilitySystem()->AbilityInputTagReleased(GameplayTags_AF::InputTagUltimate);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.45f));
	ADD_LATENT_AUTOMATION_COMMAND(FCameraStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("The Awakening started"), Hero->GetELAbilitySystem()->IsAwakened());
		TestTrue(FString::Printf(TEXT("...and the view widened (%.1f, normal %.1f)"), Hero->GetFollowCamera()->FieldOfView, State->DefaultFieldOfView),
			Hero->GetFollowCamera()->FieldOfView > State->DefaultFieldOfView + 4.0f);
		if (UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(GetPlayWorld()))
		{
			Debug->SetEnemiesFrozen(false);
		}
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
