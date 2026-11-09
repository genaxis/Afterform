// The camera through a fight (owner, 2026-11-09: "the camera jumps somewhere or is covered by something for one frame when you
// strike or hit an enemy"). Hans fights the Chain Workers of the test arena for a few seconds; every frame the camera's place
// next to the hero is recorded: no frame may jump, and the camera may never sit inside the world or right on the hero.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Camera/PlayerCameraManager.h"
#include "Characters/CameraArm_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Core/DebugSubsystem_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/PlayerController_AF.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

namespace CameraSteadyUtils_AF
{
	/** What the recording gathered. */
	struct FSteadyState
	{
		/** The camera's offset from the hero last frame (the hero's own movement does not count as a jump). */
		FVector LastOffset = FVector::ZeroVector;
		bool bHasLast = false;

		/** The largest jump of one frame, in cm, and when it happened. */
		float WorstJump = 0.0f;
		double WorstTime = 0.0;

		/** Frames recorded, frames with the camera inside the still world, frames with the camera closer than 2 m to the hero. */
		int32 Frames = 0;
		int32 InsideWorld = 0;
		int32 OnTheHero = 0;

		/** Hits the hero landed (the fight really happened). */
		float EnemyHealthBefore = 0.0f;

		/** Real time the recording started. */
		double Start = 0.0;

		/** What each big jump looked like. */
		TArray<FString> Jumps;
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
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		return Controller ? Cast<AHeroCharacter_AF>(Controller->GetPawn()) : nullptr;
	}

	/** Health of every living enemy around the hero. */
	static float EnemyHealth(const AHeroCharacter_AF* Hero)
	{
		float Sum = 0.0f;
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			Sum += It->IsAlive() && FVector::Dist(It->GetActorLocation(), Hero->GetActorLocation()) < 2500.0f ? It->GetHealth() : 0.0f;
		}
		return Sum;
	}
}

using namespace CameraSteadyUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCameraSteadyStep_AF, TFunction<void()>, Step);
bool FCameraSteadyStep_AF::Update()
{
	Step();
	return true;
}

/** Strikes on and on and records the camera every frame until Seconds have passed. */
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FCameraSteadyRecord_AF, TSharedPtr<FSteadyState>, State, double, Seconds);
bool FCameraSteadyRecord_AF::Update()
{
	AHeroCharacter_AF* Hero = GetHero();
	APlayerController* Controller = Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr;
	if (!Hero || !Controller || !Controller->PlayerCameraManager)
	{
		return true;
	}
	const double Now = FPlatformTime::Seconds();
	if (State->Start <= 0.0)
	{
		State->Start = Now;
	}

	// Strike every few frames, turning a little now and then, as a player would.
	if (State->Frames % 6 == 0)
	{
		Hero->GetELAbilitySystem()->AbilityInputTagPressed(GameplayTags_AF::InputTagAttackPrimary);
		Hero->GetELAbilitySystem()->AbilityInputTagReleased(GameplayTags_AF::InputTagAttackPrimary);
	}
	if (State->Frames % 90 == 45)
	{
		Hero->GetELAbilitySystem()->AbilityInputTagPressed(GameplayTags_AF::InputTagAttackHeavy);
		Hero->GetELAbilitySystem()->AbilityInputTagReleased(GameplayTags_AF::InputTagAttackHeavy);
	}

	const FVector Camera = Controller->PlayerCameraManager->GetCameraLocation();
	const FVector Offset = Camera - Hero->GetActorLocation();
	if (State->bHasLast)
	{
		const float Jump = FVector::Dist(Offset, State->LastOffset);
		if (Jump > 150.0f && State->Jumps.Num() < 12)
		{
			const USpringArmComponent* Arm = Hero->GetCameraBoom();
			State->Jumps.Add(FString::Printf(TEXT("t %.2f: jump %.0f cm, offset %s -> %s, dt %.3f, hit stop %d, fixed %d, arm %.0f, rot %s"),
				Now - State->Start, Jump, *State->LastOffset.ToCompactString(), *Offset.ToCompactString(), Hero->GetWorld()->GetDeltaSeconds(),
				Hero->IsInHitStop() ? 1 : 0, Arm && Arm->IsCollisionFixApplied() ? 1 : 0, Arm ? Arm->TargetArmLength : 0.0f, *Controller->PlayerCameraManager->GetCameraRotation().ToCompactString()));
		}
		if (Jump > State->WorstJump)
		{
			State->WorstJump = Jump;
			State->WorstTime = Now - State->Start;
		}
	}
	State->LastOffset = Offset;
	State->bHasLast = true;
	++State->Frames;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(CameraSteadyTest_AF), false, Hero);
	State->InsideWorld += Hero->GetWorld()->OverlapAnyTestByObjectType(Camera, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(10.0f), Params) ? 1 : 0;
	State->OnTheHero += Offset.Size() < 200.0f ? 1 : 0;
	return Now - State->Start >= Seconds;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCameraSteadyTest_AF, "Deep.Map.CameraSteady",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCameraSteadyTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_TestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FSteadyState> State = MakeShared<FSteadyState>();
	ADD_LATENT_AUTOMATION_COMMAND(FCameraSteadyStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!TestNotNull(TEXT("A hero is playing"), Hero))
		{
			return;
		}
		TestTrue(TEXT("The hero's camera arm is the game's own"), Cast<UCameraArm_AF>(const_cast<USpringArmComponent*>(Hero->GetCameraBoom())) != nullptr);
		if (UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(GetPlayWorld()))
		{
			Debug->SetGodMode(true);
			Debug->SpawnEnemies(TEXT("ChainWorker"), 4);
		}
		State->EnemyHealthBefore = EnemyHealth(Hero);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FCameraSteadyRecord_AF(State, 6.0));
	ADD_LATENT_AUTOMATION_COMMAND(FCameraSteadyStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		UE_LOG(LogTemp, Display, TEXT("CameraSteady %s"), *FString::Printf(TEXT("%d frames, worst jump %.0f cm at %.2f s, %d frames inside the world, %d on the hero"),
			State->Frames, State->WorstJump, State->WorstTime, State->InsideWorld, State->OnTheHero));
		for (const FString& Jump : State->Jumps)
		{
			UE_LOG(LogTemp, Display, TEXT("CameraSteady %s"), *Jump);
		}
		TestTrue(TEXT("The fight happened (enemies lost health)"), EnemyHealth(Hero) < State->EnemyHealthBefore || State->EnemyHealthBefore <= 0.0f);
		// A frame may move the camera with the shake (up to 40 cm) and the follow; a jump of a meter and a half is a teleport.
		TestTrue(FString::Printf(TEXT("No frame jumps (worst %.0f cm)"), State->WorstJump), State->WorstJump < 150.0f);
		TestEqual(TEXT("The camera never sits inside the world"), State->InsideWorld, 0);
		TestEqual(TEXT("The camera never falls onto the hero"), State->OnTheHero, 0);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
