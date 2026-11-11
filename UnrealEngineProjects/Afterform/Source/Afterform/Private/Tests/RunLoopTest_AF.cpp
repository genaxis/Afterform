// The whole loop of an attempt (GDD 9.1, 11.5, task PRG-04): portal, dimension, goal, exit, deeper, culmination, return.
// A second test ends the attempt with a defeat: it too leads home.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/HeroCharacter_AF.h"
#include "Core/DebugSubsystem_AF.h"
#include "Core/GameMode_AF.h"
#include "Core/PlayerState_AF.h"
#include "Core/RunSubsystem_AF.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/AbyssDirector_AF.h"
#include "World/AbyssPortal_AF.h"
#include "World/DimensionGoal_AF.h"
#include "World/HeroSwitchPoint_AF.h"

namespace RunLoopTestUtils_AF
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
	static AHeroCharacter_AF* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AHeroCharacter_AF>(PlayerController->GetPawn()) : nullptr;
	}

	/** Returns the goal of the map. */
	static ADimensionGoal_AF* GetGoal()
	{
		UWorld* World = GetPlayWorld();
		for (TActorIterator<ADimensionGoal_AF> It(World); World && It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	/** Finds a portal by what it does; among equals, the first that is open. */
	static AAbyssPortal_AF* FindPortal(EPortalAction_AF Action)
	{
		UWorld* World = GetPlayWorld();
		for (TActorIterator<AAbyssPortal_AF> It(World); World && It; ++It)
		{
			if (It->GetSpec().Action == Action && It->GetState() == EPortalState_AF::Active)
			{
				return *It;
			}
		}
		return nullptr;
	}

	/** Stands the hero at a portal and holds F. */
	static void Use(AAbyssPortal_AF* Portal)
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (Portal && Hero)
		{
			Portal->bHeldByTest = true;
			const FVector Spot = Portal->GetActorLocation() + Portal->GetActorForwardVector() * 500.0f + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 30.0f);
			Hero->SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
}

using namespace RunLoopTestUtils_AF;

/** Runs a lambda once as a latent step. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FLoopStep_AF, TFunction<void()>, Step);
bool FLoopStep_AF::Update()
{
	Step();
	return true;
}

/** Waits until a condition holds. */
DEFINE_LATENT_AUTOMATION_COMMAND_FOUR_PARAMETER(FLoopWait_AF, FAutomationTestBase*, Test, FString, What, TFunction<bool()>, Done, double, StartTime);
bool FLoopWait_AF::Update()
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
	const ADimensionGoal_AF* Goal = GetGoal();
	return GetHero() && Goal && Goal->GetPhase() == EGoalPhase_AF::Hunting;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRunLoopTest_AF, "Afterform.Map.RunLoop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRunLoopTest_AF::RunTest(const FString& Parameters)
{
	IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Run.Seed"));
	if (!TestNotNull(TEXT("Seed setting"), SeedVariable))
	{
		return false;
	}
	SeedVariable->Set(LoopSeed);

	// Dimensions already seen, by map name: an attempt never repeats one.
	TSharedRef<TSet<FString>> Seen = MakeShared<TSet<FString>>();

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Abyss")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FLoopWait_AF(this, TEXT("the portals of the Abyss"), []() { return FindPortal(EPortalAction_AF::Enter) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FLoopStep_AF([]() { Use(FindPortal(EPortalAction_AF::Enter)); }));

	// One dimension of the attempt: the goal holds, the exit waits for it, the way on is taken.
	const auto PlayDimension = [this, Seen](int32 Depth)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FLoopWait_AF(this, FString::Printf(TEXT("dimension %d"), Depth), []() { return InDimension(); }, 0.0));
		ADD_LATENT_AUTOMATION_COMMAND(FLoopStep_AF([this, Seen, Depth]()
		{
			ADimensionGoal_AF* Goal = GetGoal();
			UWorld* World = GetPlayWorld();
			if (!Goal || !World)
			{
				return;
			}
			const FString Map = World->GetMapName();
			AddInfo(FString::Printf(TEXT("Dimension %d: %s, goal: %s"), Depth, *Map, *Goal->GetTargetName().ToString()));
			TestEqual(TEXT("The goal knows its depth"), Goal->GetDepth(), Depth);
			TestEqual(TEXT("The third dimension is the culmination"), Goal->IsCulmination(), Depth == URunSubsystem_AF::DimensionsPerAttempt);
			TestFalse(TEXT("An attempt never repeats a dimension"), Seen->Contains(Map));
			Seen->Add(Map);
			TestNull(TEXT("No way out before the goal"), FindPortal(EPortalAction_AF::Return));
			int32 Pedestals = 0;
			for (TActorIterator<AHeroSwitchPoint_AF> It(World); It; ++It)
			{
				++Pedestals;
			}
			TestEqual(TEXT("No test pedestals during a run"), Pedestals, 0);
			Goal->ExitGatherTime = 0.5f;
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
		ADD_LATENT_AUTOMATION_COMMAND(FLoopStep_AF([]()
		{
			if (UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(GetPlayWorld()))
			{
				Debug->KillAllEnemies();
			}
		}));
		// 2026-11-09: one exit, back to the Abyss; the next choice is made there.
		ADD_LATENT_AUTOMATION_COMMAND(FLoopWait_AF(this, TEXT("the exit"), []() { return FindPortal(EPortalAction_AF::ToAbyss) != nullptr; }, 0.0));
		ADD_LATENT_AUTOMATION_COMMAND(FLoopStep_AF([this]()
		{
			TestNull(TEXT("No way home inside a dimension"), FindPortal(EPortalAction_AF::Return));
			TestNull(TEXT("No way straight deeper"), FindPortal(EPortalAction_AF::Deeper));
			Use(FindPortal(EPortalAction_AF::ToAbyss));
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.5f));
		ADD_LATENT_AUTOMATION_COMMAND(FLoopWait_AF(this, TEXT("back in the Abyss"), []() { return GetPlayWorld() && GetPlayWorld()->GetMapName().Contains(TEXT("L_Abyss")) && FindPortal(EPortalAction_AF::Return) != nullptr; }, 0.0));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
		ADD_LATENT_AUTOMATION_COMMAND(FLoopStep_AF([this, Depth]()
		{
			const bool bLast = Depth == URunSubsystem_AF::DimensionsPerAttempt;
			int32 Spent = 0;
			for (TActorIterator<AAbyssPortal_AF> It(GetPlayWorld()); It; ++It)
			{
				Spent += It->GetSpec().bSpent ? 1 : 0;
			}
			const AHeroCharacter_AF* Hero = GetHero();
			TestTrue(TEXT("Back in the Abyss the hero stands on the floor"), Hero && Hero->GetCharacterMovement()->IsMovingOnGround());
			TestEqual(TEXT("A portal stays open until the culmination"), FindPortal(EPortalAction_AF::Enter) != nullptr, !bLast);
			TestTrue(TEXT("The portals already taken are dark"), bLast ? Spent >= Depth : Spent == Depth);
			Use(FindPortal(bLast ? EPortalAction_AF::Return : EPortalAction_AF::Enter));
		}));
		// The world changes after the portal: the old goal must be gone before the next wait starts.
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.5f));
	};
	PlayDimension(1);
	PlayDimension(2);
	PlayDimension(3);

	ADD_LATENT_AUTOMATION_COMMAND(FLoopWait_AF(this, TEXT("the Interworld"), OnMap(TEXT("L_Interworld")), 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FLoopStep_AF([this, SeedVariable]()
	{
		const URunSubsystem_AF* Run = URunSubsystem_AF::Get(GetHero());
		if (TestNotNull(TEXT("Run after the return"), Run))
		{
			TestFalse(TEXT("The return ended the attempt"), Run->IsAttemptRunning());
			TestEqual(TEXT("The attempt counts as a victory"), Run->GetLastOutcome(), EAttemptOutcome_AF::Victory);
			TestEqual(TEXT("Three dimensions passed"), Run->GetLastDepth(), 3);
		}
		SeedVariable->Set(0);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRunDefeatTest_AF, "Afterform.Map.RunDefeat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRunDefeatTest_AF::RunTest(const FString& Parameters)
{
	// The hero's full health in the Abyss and in the first dimension, before any fall.
	TSharedRef<float> AbyssHealth = MakeShared<float>(0.0f);
	TSharedRef<float> WholeHealth = MakeShared<float>(0.0f);
	const auto Fall = []()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AGameMode_AF* GameMode = Hero ? Hero->GetWorld()->GetAuthGameMode<AGameMode_AF>() : nullptr;
		if (GameMode)
		{
			GameMode->HandleHeroOutOfHealth(Hero);
		}
	};
	const auto IsChanceSpent = []()
	{
		const AHeroCharacter_AF* Hero = GetHero();
		const APlayerState_AF* Player = Hero ? Hero->GetPlayerState<APlayerState_AF>() : nullptr;
		return Player && Player->IsSecondChanceUsed();
	};

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Abyss")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FLoopWait_AF(this, TEXT("the portals of the Abyss"), []() { return FindPortal(EPortalAction_AF::Enter) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FLoopStep_AF([AbyssHealth]()
	{
		*AbyssHealth = GetHero() ? GetHero()->GetMaxHealth() : 0.0f;
		Use(FindPortal(EPortalAction_AF::Enter));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FLoopWait_AF(this, TEXT("a dimension"), []() { return InDimension(); }, 0.0));

	// GDD 14.16: the first fall of a dimension spends the second chance and leaves a scar until the dimension ends.
	ADD_LATENT_AUTOMATION_COMMAND(FLoopStep_AF([this, WholeHealth, Fall, IsChanceSpent]()
	{
		*WholeHealth = GetHero() ? GetHero()->GetMaxHealth() : 0.0f;
		TestFalse(TEXT("A dimension starts with the second chance whole"), IsChanceSpent());
		if (ADimensionGoal_AF* Goal = GetGoal())
		{
			Goal->ExitGatherTime = 0.5f;
		}
		Fall();
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FLoopStep_AF([this, WholeHealth, IsChanceSpent]()
	{
		const AHeroCharacter_AF* Hero = GetHero();
		if (!TestTrue(TEXT("The Return Protocol brought the hero back"), Hero && Hero->IsAlive()))
		{
			return;
		}
		TestTrue(TEXT("The first fall spends the second chance"), IsChanceSpent());
		TestTrue(TEXT("The fall leaves a scar on the health"), *WholeHealth > 0.0f && Hero->GetMaxHealth() < *WholeHealth * 0.95f);
		if (UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(GetPlayWorld()))
		{
			Debug->KillAllEnemies();
		}
	}));

	// The dimension ends at its exit: back in the Abyss the scar is gone, and the next dimension has its own second chance.
	ADD_LATENT_AUTOMATION_COMMAND(FLoopWait_AF(this, TEXT("the exit"), []() { return FindPortal(EPortalAction_AF::ToAbyss) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FLoopStep_AF([]() { Use(FindPortal(EPortalAction_AF::ToAbyss)); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FLoopWait_AF(this, TEXT("back in the Abyss"), []() { return GetPlayWorld() && GetPlayWorld()->GetMapName().Contains(TEXT("L_Abyss")) && FindPortal(EPortalAction_AF::Enter) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FLoopStep_AF([this, AbyssHealth, IsChanceSpent]()
	{
		const AHeroCharacter_AF* Hero = GetHero();
		const URunSubsystem_AF* Run = URunSubsystem_AF::Get(Hero);
		if (!TestTrue(TEXT("The hero is back in the Abyss"), Hero && Run))
		{
			return;
		}
		TestFalse(TEXT("The Abyss holds no fall against the hero"), IsChanceSpent());
		TestFalse(TEXT("The run's record forgot the fall"), Run->IsSecondChanceSpent(Hero->GetPlayerState()));
		TestTrue(TEXT("The scar ended with the dimension"), FMath::IsNearlyEqual(Hero->GetMaxHealth(), *AbyssHealth, 0.5f));
		Use(FindPortal(EPortalAction_AF::Enter));
	}));
	// The world changes after the portal: the old goal must be gone before the next wait starts.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FLoopWait_AF(this, TEXT("the next dimension"), []() { return InDimension(); }, 0.0));

	// There the first fall spends the new second chance, the second ends the attempt.
	ADD_LATENT_AUTOMATION_COMMAND(FLoopStep_AF([this, Fall, IsChanceSpent]()
	{
		TestFalse(TEXT("The next dimension gives a new second chance"), IsChanceSpent());
		Fall();
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FLoopStep_AF([this, Fall, IsChanceSpent]()
	{
		TestTrue(TEXT("The new second chance is spent in its turn"), IsChanceSpent());
		Fall();
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FLoopWait_AF(this, TEXT("the Interworld after the defeat"), OnMap(TEXT("L_Interworld")), 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FLoopStep_AF([this]()
	{
		const URunSubsystem_AF* Run = URunSubsystem_AF::Get(GetHero());
		if (TestNotNull(TEXT("Run after the defeat"), Run))
		{
			TestFalse(TEXT("The defeat ended the attempt"), Run->IsAttemptRunning());
			TestEqual(TEXT("The attempt counts as a defeat"), Run->GetLastOutcome(), EAttemptOutcome_AF::Defeat);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
