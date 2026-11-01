// The whole loop of an attempt (GDD 9.1, 11.5, task PRG-04): portal, dimension, goal, exit, deeper, culmination, return.
// A second test ends the attempt with a defeat: it too leads home.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/ELHeroCharacter.h"
#include "Core/ELDebugSubsystem.h"
#include "Core/ELGameMode.h"
#include "Core/ELRunSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/ELAbyssDirector.h"
#include "World/ELAbyssPortal.h"
#include "World/ELDimensionGoal.h"
#include "World/ELHeroSwitchPoint.h"

namespace ELRunLoopTestUtils
{
	/** Fixed seed of the loop. */
	static constexpr int32 LoopSeed = 77;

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

	/** Returns the goal of the map. */
	static AELDimensionGoal* GetGoal()
	{
		UWorld* World = GetPlayWorld();
		for (TActorIterator<AELDimensionGoal> It(World); World && It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	/** Finds a portal by what it does; among equals, the first that is open. */
	static AELAbyssPortal* FindPortal(EELPortalAction Action)
	{
		UWorld* World = GetPlayWorld();
		for (TActorIterator<AELAbyssPortal> It(World); World && It; ++It)
		{
			if (It->GetSpec().Action == Action && It->GetState() == EELPortalState::Active)
			{
				return *It;
			}
		}
		return nullptr;
	}

	/** Stands the hero at a portal and holds F. */
	static void Use(AELAbyssPortal* Portal)
	{
		AELHeroCharacter* Hero = GetHero();
		if (Portal && Hero)
		{
			Portal->bHeldByTest = true;
			const FVector Spot = Portal->GetActorLocation() + Portal->GetActorForwardVector() * 500.0f + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 30.0f);
			Hero->SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
}

using namespace ELRunLoopTestUtils;

/** Runs a lambda once as a latent step. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELLoopStep, TFunction<void()>, Step);
bool FELLoopStep::Update()
{
	Step();
	return true;
}

/** Waits until a condition holds. */
DEFINE_LATENT_AUTOMATION_COMMAND_FOUR_PARAMETER(FELLoopWait, FAutomationTestBase*, Test, FString, What, TFunction<bool()>, Done, double, StartTime);
bool FELLoopWait::Update()
{
	if (StartTime <= 0.0)
	{
		StartTime = FPlatformTime::Seconds();
	}
	if (Done())
	{
		return true;
	}
	if (FPlatformTime::Seconds() - StartTime > 40.0)
	{
		Test->AddError(FString::Printf(TEXT("Waited too long: %s"), *What));
		return true;
	}
	return false;
}

/** The hero stands on a map, in a world that has begun play, and the map has its goal or is the hub. */
static TFunction<bool()> OnMap(const TCHAR* Part)
{
	const FString Wanted(Part);
	return [Wanted]()
	{
		UWorld* World = GetPlayWorld();
		return World && GetHero() && World->HasBegunPlay() && World->GetMapName().Contains(Wanted);
	};
}

/** Any dimension: the hero stands on a map with an active goal. */
static bool InDimension()
{
	const AELDimensionGoal* Goal = GetGoal();
	return GetHero() && Goal && Goal->GetPhase() == EELGoalPhase::Hunting;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELRunLoopTest, "Afterform.Map.RunLoop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELRunLoopTest::RunTest(const FString& Parameters)
{
	IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Run.Seed"));
	if (!TestNotNull(TEXT("Seed setting"), SeedVariable))
	{
		return false;
	}
	SeedVariable->Set(LoopSeed);

	// Dimensions already seen, by map name: an attempt never repeats one.
	TSharedRef<TSet<FString>> Seen = MakeShared<TSet<FString>>();

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELAbyss")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELLoopWait(this, TEXT("the portals of the Abyss"), []() { return FindPortal(EELPortalAction::Enter) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELLoopStep([]() { Use(FindPortal(EELPortalAction::Enter)); }));

	// One dimension of the attempt: the goal holds, the exit waits for it, the way on is taken.
	const auto PlayDimension = [this, Seen](int32 Depth)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FELLoopWait(this, FString::Printf(TEXT("dimension %d"), Depth), []() { return InDimension(); }, 0.0));
		ADD_LATENT_AUTOMATION_COMMAND(FELLoopStep([this, Seen, Depth]()
		{
			AELDimensionGoal* Goal = GetGoal();
			UWorld* World = GetPlayWorld();
			if (!Goal || !World)
			{
				return;
			}
			const FString Map = World->GetMapName();
			AddInfo(FString::Printf(TEXT("Dimension %d: %s, goal: %s"), Depth, *Map, *Goal->GetTargetName().ToString()));
			TestEqual(TEXT("The goal knows its depth"), Goal->GetDepth(), Depth);
			TestEqual(TEXT("The third dimension is the culmination"), Goal->IsCulmination(), Depth == UELRunSubsystem::DimensionsPerAttempt);
			TestFalse(TEXT("An attempt never repeats a dimension"), Seen->Contains(Map));
			Seen->Add(Map);
			TestNull(TEXT("No way out before the goal"), FindPortal(EELPortalAction::Return));
			int32 Pedestals = 0;
			for (TActorIterator<AELHeroSwitchPoint> It(World); It; ++It)
			{
				++Pedestals;
			}
			TestEqual(TEXT("No test pedestals during a run"), Pedestals, 0);
			Goal->ExitGatherTime = 0.5f;
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
		ADD_LATENT_AUTOMATION_COMMAND(FELLoopStep([]()
		{
			if (UELDebugSubsystem* Debug = UELDebugSubsystem::Get(GetPlayWorld()))
			{
				Debug->KillAllEnemies();
			}
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FELLoopWait(this, TEXT("the exit"), []() { return FindPortal(EELPortalAction::Return) != nullptr; }, 0.0));
		ADD_LATENT_AUTOMATION_COMMAND(FELLoopStep([this, Depth]()
		{
			const bool bLast = Depth == UELRunSubsystem::DimensionsPerAttempt;
			TestEqual(TEXT("The way deeper stands until the culmination"), FindPortal(EELPortalAction::Deeper) != nullptr, !bLast);
			Use(FindPortal(bLast ? EELPortalAction::Return : EELPortalAction::Deeper));
		}));
		// The world changes after the portal: the old goal must be gone before the next wait starts.
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.5f));
	};
	PlayDimension(1);
	PlayDimension(2);
	PlayDimension(3);

	ADD_LATENT_AUTOMATION_COMMAND(FELLoopWait(this, TEXT("the Interworld"), OnMap(TEXT("L_ELInterworld")), 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELLoopStep([this, SeedVariable]()
	{
		const UELRunSubsystem* Run = UELRunSubsystem::Get(GetHero());
		if (TestNotNull(TEXT("Run after the return"), Run))
		{
			TestFalse(TEXT("The return ended the attempt"), Run->IsAttemptRunning());
			TestEqual(TEXT("The attempt counts as a victory"), Run->GetLastOutcome(), EELAttemptOutcome::Victory);
			TestEqual(TEXT("Three dimensions passed"), Run->GetLastDepth(), 3);
		}
		SeedVariable->Set(0);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELRunDefeatTest, "Afterform.Map.RunDefeat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELRunDefeatTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELAbyss")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELLoopWait(this, TEXT("the portals of the Abyss"), []() { return FindPortal(EELPortalAction::Enter) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELLoopStep([]() { Use(FindPortal(EELPortalAction::Enter)); }));
	ADD_LATENT_AUTOMATION_COMMAND(FELLoopWait(this, TEXT("a dimension"), []() { return InDimension(); }, 0.0));

	// The first fall spends the second chance, the second ends the attempt.
	ADD_LATENT_AUTOMATION_COMMAND(FELLoopStep([]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELGameMode* GameMode = Hero ? Hero->GetWorld()->GetAuthGameMode<AELGameMode>() : nullptr;
		if (GameMode)
		{
			GameMode->HandleHeroOutOfHealth(Hero);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELLoopStep([]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELGameMode* GameMode = Hero ? Hero->GetWorld()->GetAuthGameMode<AELGameMode>() : nullptr;
		if (GameMode)
		{
			GameMode->HandleHeroOutOfHealth(Hero);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELLoopWait(this, TEXT("the Interworld after the defeat"), OnMap(TEXT("L_ELInterworld")), 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELLoopStep([this]()
	{
		const UELRunSubsystem* Run = UELRunSubsystem::Get(GetHero());
		if (TestNotNull(TEXT("Run after the defeat"), Run))
		{
			TestFalse(TEXT("The defeat ended the attempt"), Run->IsAttemptRunning());
			TestEqual(TEXT("The attempt counts as a defeat"), Run->GetLastOutcome(), EELAttemptOutcome::Defeat);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
