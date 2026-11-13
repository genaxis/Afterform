// A whole attempt without hands, to prove a built game (task PRG-09): tests live in the editor, and only a built game shows that everything
// it loads by name was cooked. Afterform.Debug.SmokeRun walks from the hub over the Edge, through the Abyss and three dimensions and home,
// logs each step as "SMOKE" and quits; exit code 0 means it came home. Not in shipping builds.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Afterform.h"
#include "Characters/HeroCharacter_AF.h"
#include "Containers/Ticker.h"
#include "Core/DebugSubsystem_AF.h"
#include "Core/PlayerState_AF.h"
#include "Core/RunSubsystem_AF.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CoreDelegates.h"
#include "UnrealClient.h"
#include "World/AbyssPortal_AF.h"
#include "World/DimensionGoal_AF.h"
#include "World/ImmersionEdge_AF.h"
#include "World/RewardShard_AF.h"

namespace SmokeRun_AF
{
	/** Seconds between two looks at the game. */
	static constexpr float StepSeconds = 0.5f;

	/** Seconds one place may take before the run counts as stuck. */
	static constexpr double StuckSeconds = 150.0;

	/** Seconds the player would look around on a new map: long enough for a picture to mean something. */
	static constexpr double LookSeconds = 3.0;

	/** The ticker, while the walk runs. */
	static FTSTicker::FDelegateHandle Ticker;

	/** Name of the place the walk is at: a map and its stage. */
	static FString Place;

	/** Real time when that place began. */
	static double PlaceStart = 0.0;

	/** Number of the next picture. */
	static int32 ShotNumber = 1;

	/** True once this place's exit is taken: the portal needs its time. */
	static bool bLeaving = false;

	/** Moves to a new place and logs it. */
	static void Arrive(const FString& NewPlace)
	{
		if (Place != NewPlace)
		{
			Place = NewPlace;
			PlaceStart = FPlatformTime::Seconds();
			bLeaving = false;
			UE_LOG(LogAfterform, Display, TEXT("SMOKE at %s"), *NewPlace);
		}
	}

	/** Seconds spent at the current place. */
	static double SecondsHere()
	{
		return FPlatformTime::Seconds() - PlaceStart;
	}

	/** Takes a picture of what the player sees. */
	static void Shoot(const FString& Name)
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Smoke%02d_%s"), ShotNumber++, *Name), false, false);
	}

	/** Ends the walk and the game. */
	static void Finish(bool bPassed, const FString& Why)
	{
		UE_LOG(LogAfterform, Display, TEXT("SMOKE %s: %s"), bPassed ? TEXT("PASSED") : TEXT("FAILED"), *Why);
		FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
	}

	/** Stands the hero at a spot. */
	static void StandAt(AHeroCharacter_AF* Hero, const FVector& Spot)
	{
		Hero->SetActorLocation(Spot + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 30.0f), false, nullptr, ETeleportType::TeleportPhysics);
	}

	/** Uses the open portal of this kind; false when none stands. */
	static bool UsePortal(UWorld* World, AHeroCharacter_AF* Hero, EPortalAction_AF Action)
	{
		for (TActorIterator<AAbyssPortal_AF> It(World); It; ++It)
		{
			if (It->GetSpec().Action == Action && It->GetState() == EPortalState_AF::Active)
			{
				It->bHeldByTest = true;
				StandAt(Hero, It->GetActorLocation() + It->GetActorForwardVector() * 500.0f);
				return true;
			}
		}
		return false;
	}

	/** One dimension: the goal falls, a free reward is taken, then the way on. */
	static void WalkDimension(UWorld* World, AHeroCharacter_AF* Hero, ADimensionGoal_AF* Goal)
	{
		const FString Map = World->GetMapName();
		if (Goal->GetPhase() == EGoalPhase_AF::Hunting)
		{
			Arrive(FString::Printf(TEXT("%s, depth %d, goal %s"), *Map, Goal->GetDepth(), *Goal->GetTargetName().ToString()));
			if (SecondsHere() >= LookSeconds)
			{
				Shoot(TEXT("Dimension") + FString::FromInt(Goal->GetDepth()));
				Goal->ExitGatherTime = 0.5f;
				if (UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(World))
				{
					Debug->KillAllEnemies();
				}
				PlaceStart = FPlatformTime::Seconds();
			}
			return;
		}
		if (Goal->GetPhase() != EGoalPhase_AF::Open)
		{
			return;
		}

		const APlayerState_AF* Player = Hero->GetPlayerState<APlayerState_AF>();
		Arrive(FString::Printf(TEXT("%s, exits open"), *Map));
		if (bLeaving || SecondsHere() < LookSeconds)
		{
			return;
		}
		if (Player && !Goal->HasTakenChoice(Player))
		{
			for (TActorIterator<ARewardShard_AF> It(World); It; ++It)
			{
				if (It->GetOffer().bFreeChoice)
				{
					It->bHeldByTest = true;
					StandAt(Hero, It->GetActorLocation());
					return;
				}
			}
		}
		Shoot(TEXT("Exits") + FString::FromInt(Goal->GetDepth()));
		const FWallet_AF Wallet = Player ? Player->GetWallet() : FWallet_AF();
		UE_LOG(LogAfterform, Display, TEXT("SMOKE leaves with %d Echoes, %d artifacts, Tempo %d, Instability %.0f"), Wallet.Echoes, Player ? Player->GetArtifacts().Num() : 0, Goal->GetTempo(), Goal->GetInstability());
		for (TActorIterator<ARewardShard_AF> It(World); It; ++It)
		{
			It->bHeldByTest = false;
		}
		if (!UsePortal(World, Hero, EPortalAction_AF::ToAbyss) && !UsePortal(World, Hero, EPortalAction_AF::Return))
		{
			Finish(false, TEXT("no exit stands"));
		}
		bLeaving = true;
		PlaceStart = FPlatformTime::Seconds();
	}

	/** One look at the game. */
	static bool Step(float DeltaSeconds)
	{
		UWorld* World = nullptr;
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			World = Context.WorldType == EWorldType::Game ? Context.World() : World;
		}
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		AHeroCharacter_AF* Hero = Controller ? Cast<AHeroCharacter_AF>(Controller->GetPawn()) : nullptr;
		if (!Hero)
		{
			return true;
		}
		if (SecondsHere() > StuckSeconds)
		{
			Finish(false, FString::Printf(TEXT("stuck at %s"), *Place));
			return false;
		}
		if (UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(World))
		{
			Debug->SetGodMode(true);
		}

		const URunSubsystem_AF* Run = URunSubsystem_AF::Get(World);
		const FString Map = World->GetMapName();
		if (Map.Contains(TEXT("L_Interworld")))
		{
			if (Run && Run->GetLastOutcome() != EAttemptOutcome_AF::None)
			{
				Arrive(TEXT("home"));
				if (SecondsHere() >= LookSeconds)
				{
					Shoot(TEXT("Home"));
					const FWallet_AF Banked = Run->GetBanked(Controller->PlayerState);
					Finish(Run->GetLastOutcome() == EAttemptOutcome_AF::Victory, FString::Printf(TEXT("depth %d, banked %d Echoes"), Run->GetLastDepth(), Banked.Echoes));
					return false;
				}
				return true;
			}
			Arrive(TEXT("hub"));
			if (SecondsHere() >= LookSeconds)
			{
				Shoot(TEXT("Hub"));
				for (TActorIterator<AImmersionEdge_AF> It(World); It; ++It)
				{
					Hero->SetActorLocation(It->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
				}
				PlaceStart = FPlatformTime::Seconds();
			}
			return true;
		}
		if (Map.Contains(TEXT("L_Abyss")))
		{
			// Every dimension leads back here (2026-11-09): the next portal while the route lasts, then the way home.
			const int32 Depth = Run ? Run->GetRun().RouteDepth : 0;
			Arrive(FString::Printf(TEXT("Abyss, after %d dimensions"), Depth));
			if (SecondsHere() >= LookSeconds && !bLeaving)
			{
				const bool bHome = Run && Run->IsAttemptRunning() && Run->IsRouteComplete();
				if (UsePortal(World, Hero, bHome ? EPortalAction_AF::Return : EPortalAction_AF::Enter))
				{
					Shoot(TEXT("Abyss") + FString::FromInt(Depth));
					bLeaving = true;
					PlaceStart = FPlatformTime::Seconds();
				}
			}
			return true;
		}
		for (TActorIterator<ADimensionGoal_AF> It(World); It; ++It)
		{
			WalkDimension(World, Hero, *It);
			break;
		}
		return true;
	}

	/** Starts the walk. */
	static void Start()
	{
		Place = TEXT("start");
		PlaceStart = FPlatformTime::Seconds();
		UE_LOG(LogAfterform, Display, TEXT("SMOKE started"));
		Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&Step), StepSeconds);
	}

	/** The console command. */
	static FAutoConsoleCommand Command(TEXT("Afterform.Debug.SmokeRun"), TEXT("Walks a whole attempt without hands, then quits; exit code 0 = it came home."), FConsoleCommandDelegate::CreateStatic(&Start));
}

#endif
