// Enemies and the abyss (owner, 2026-11-07: "the AI does not see the abyss, it walks after the hero and falls"): an enemy
// whose hero stands across a rift walks to the edge and waits there, it does not walk over.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Core/DebugSubsystem_AF.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

namespace LedgeTestUtils_AF
{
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
		APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
		return Player ? Cast<AHeroCharacter_AF>(Player->GetPawn()) : nullptr;
	}

	/** What the test remembers between steps. */
	struct FState
	{
		TWeakObjectPtr<AEnemyCharacter_AF> Walker;
	};
}

using namespace LedgeTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FLedgeStep_AF, TFunction<void()>, Step);
bool FLedgeStep_AF::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLedgeTest_AF, "Afterform.Map.EnemiesKeepToTheGround",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLedgeTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Forge")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.5f));

	// The hero stands on the Slag Pits, a Chain Worker on the edge of the Anvil Plain across the rift (no bridge near).
	TSharedRef<FState> State = MakeShared<FState>();
	ADD_LATENT_AUTOMATION_COMMAND(FLedgeStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		UWorld* World = GetPlayWorld();
		if (!TestNotNull(TEXT("A hero plays"), Hero) || !World)
		{
			return;
		}
		if (UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(Hero))
		{
			Debug->SetGodMode(true);
		}
		Hero->SetActorLocation(FVector(-12000.0f, 2000.0f, -600.0f + Hero->GetSimpleCollisionHalfHeight() + 30.0f), false, nullptr, ETeleportType::TeleportPhysics);
		for (TActorIterator<AEnemyCharacter_AF> It(World); It; ++It)
		{
			if (It->IsAlive() && !It->IsBoss() && It->GetDisplayName().ToString() == TEXT("Chain Worker"))
			{
				State->Walker = *It;
				It->SetActorLocation(FVector(-6700.0f, 1000.0f, It->GetSimpleCollisionHalfHeight() + 30.0f), false, nullptr, ETeleportType::TeleportPhysics);
				It->GetCharacterMovement()->StopMovementImmediately();
				break;
			}
		}
		TestTrue(TEXT("A Chain Worker is on the Anvil Plain"), State->Walker.IsValid());
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(6.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FLedgeStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Walker = State->Walker.Get();
		if (!Walker)
		{
			return;
		}
		const FVector Where = Walker->GetActorLocation();
		// On ground: the Anvil Plain (0 m), a bridge or the Slag Pits (-6 m); never down in the rift.
		TestTrue(FString::Printf(TEXT("The enemy did not walk into the abyss (stands at %s)"), *Where.ToString()), Walker->IsAlive() && Where.Z > -1000.0f);
		TestTrue(TEXT("It stands on the ground"), Walker->GetCharacterMovement()->IsMovingOnGround());
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
