// The Interworld hub (GDD 8.1, task PRG-02): a player starts in the Circle of Embodiment, chooses a hero, walks to the
// Immersion Edge on foot, jumps, and arrives on the next map as that hero. A fall off the side of the hub costs nothing.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/ELCharacterData.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Core/ELGameMode.h"
#include "Core/ELRunSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/ELHeroSwitchPoint.h"
#include "World/ELHubLabel.h"
#include "World/ELImmersionEdge.h"

namespace ELInterworldTestUtils
{
	/** Y of the far end of the bridge (cm): past it there is only the rift. */
	static constexpr float BridgeEndY = 11500.0f;

	/** Start of the walk: the middle of the Circle of Embodiment. */
	static const FVector WalkStart(0.0f, -9500.0f, 320.0f);

	/** Longest walk from the Circle to the Edge (s). GDD 8: the hub prepares the run, it must not delay it. */
	static constexpr float WalkLimit = 40.0f;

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
}

using namespace ELInterworldTestUtils;

/** Runs a lambda once as a latent step. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELHubStep, TFunction<void()>, Step);
bool FELHubStep::Update()
{
	Step();
	return true;
}

/** Holds "forward" (north, toward the Edge) until the hero has gone past the end of the bridge. */
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FELHubWalk, FAutomationTestBase*, Test, double, StartTime);
bool FELHubWalk::Update()
{
	if (StartTime <= 0.0)
	{
		StartTime = FPlatformTime::Seconds();
	}
	AELHeroCharacter* Hero = GetHero();
	const double Walked = FPlatformTime::Seconds() - StartTime;
	if (!Hero)
	{
		// The world changed: the hero already went over the Edge.
		return true;
	}
	if (Hero->GetActorLocation().Y > BridgeEndY)
	{
		Test->AddInfo(FString::Printf(TEXT("Reached the end of the bridge after %.1f s"), Walked));
		Test->TestTrue(TEXT("The Edge is close to the Circle"), Walked < WalkLimit);
		return true;
	}
	if (Walked > WalkLimit)
	{
		Test->AddError(FString::Printf(TEXT("The walk stopped at %s: something blocks the way to the Edge"), *Hero->GetActorLocation().ToCompactString()));
		return true;
	}
	Hero->AddMovementInput(FVector(0.0f, 1.0f, 0.0f), 1.0f, true);
	return false;
}

/** Keeps walking until the first player stands in the Abyss, the map the Edge leads to. */
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FELHubDive, FAutomationTestBase*, Test, double, StartTime);
bool FELHubDive::Update()
{
	if (StartTime <= 0.0)
	{
		StartTime = FPlatformTime::Seconds();
	}
	UWorld* World = GetPlayWorld();
	AELHeroCharacter* Hero = GetHero();
	if (World && Hero && World->GetMapName().Contains(TEXT("L_ELAbyss")) && World->HasBegunPlay())
	{
		return true;
	}
	if (FPlatformTime::Seconds() - StartTime > 20.0)
	{
		Test->AddError(TEXT("The dive did not lead to the next map"));
		return true;
	}
	if (Hero)
	{
		Hero->AddMovementInput(FVector(0.0f, 1.0f, 0.0f), 1.0f, true);
	}
	return false;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELInterworldTest, "Afterform.Map.Interworld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELInterworldTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELInterworld")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));

	// The zones of GDD 8.1 and the choice of a hero.
	ADD_LATENT_AUTOMATION_COMMAND(FELHubStep([this]()
	{
		AELHeroCharacter* Hero = GetHero();
		UWorld* World = GetPlayWorld();
		if (!TestNotNull(TEXT("Hero in the hub"), Hero))
		{
			return;
		}
		TestTrue(TEXT("The player starts in the Circle of Embodiment"), FVector::Dist2D(Hero->GetActorLocation(), WalkStart) < 1000.0f);

		TArray<AELHeroSwitchPoint*> Pedestals;
		for (TActorIterator<AELHeroSwitchPoint> It(World); It; ++It)
		{
			Pedestals.Add(*It);
		}
		TestEqual(TEXT("Twelve hero pedestals"), Pedestals.Num(), 12);
		int32 Labels = 0;
		for (TActorIterator<AELHubLabel> It(World); It; ++It)
		{
			++Labels;
		}
		TestTrue(TEXT("The zones have names"), Labels >= 4);
		int32 Edges = 0;
		for (TActorIterator<AELImmersionEdge> It(World); It; ++It)
		{
			++Edges;
		}
		TestEqual(TEXT("One Immersion Edge"), Edges, 1);
		int32 Dummies = 0;
		for (TActorIterator<AELEnemyCharacter> It(World); It; ++It)
		{
			Dummies += It->GetEnemyData() && It->GetEnemyData()->bEchoDummy ? 1 : 0;
		}
		TestTrue(TEXT("Echo dummies on the Trial Ground"), Dummies > 0);

		AELHeroSwitchPoint* Choice = nullptr;
		for (AELHeroSwitchPoint* Point : Pedestals)
		{
			if (Point->GetHeroName().ToString() == TEXT("Gwil"))
			{
				Choice = Point;
			}
			const AELHeroCharacter* Shell = Point->GetHeroClass() ? Point->GetHeroClass()->GetDefaultObject<AELHeroCharacter>() : nullptr;
			const UELHeroData* Data = Shell ? Shell->GetHeroData() : nullptr;
			TestTrue(*FString::Printf(TEXT("Card of %s is filled"), *Point->GetHeroName().ToString()),
				Data && !Data->WeaponNames.IsEmpty() && !Data->Style.IsEmpty() && !Data->NativeDimension.IsEmpty() && !Data->SoulFeature.IsEmpty());
		}
		AELGameMode* GameMode = World->GetAuthGameMode<AELGameMode>();
		if (TestNotNull(TEXT("Gwil's pedestal"), Choice) && TestNotNull(TEXT("Game mode"), GameMode))
		{
			TestNotNull(TEXT("The choice works in the hub"), GameMode->SwitchHero(Hero, Choice->GetHeroClass()));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));

	// The side of the bridge: a fall here is harmless, the hero comes back whole (GDD 8.1: the hub is safe).
	ADD_LATENT_AUTOMATION_COMMAND(FELHubStep([this]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (TestNotNull(TEXT("Gwil"), Hero))
		{
			TestTrue(TEXT("The player is Gwil now"), Hero->GetClass()->GetName().Contains(TEXT("Gwil")));
			Hero->SetActorLocation(FVector(3500.0f, 7000.0f, -1000.0f), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELHubStep([this]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (TestNotNull(TEXT("Hero after the fall"), Hero))
		{
			TestTrue(TEXT("The hub gave the hero back"), Hero->GetActorLocation().Z > -500.0f);
			TestEqual(TEXT("The fall cost no health"), Hero->GetHealth(), Hero->GetMaxHealth());
			Hero->SetActorLocationAndRotation(WalkStart, FRotator(0.0f, 90.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
			Hero->GetCharacterMovement()->StopMovementImmediately();
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));

	// On foot, from the Circle to the Edge, then over it.
	ADD_LATENT_AUTOMATION_COMMAND(FELHubWalk(this, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELHubDive(this, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELHubStep([this]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (TestNotNull(TEXT("Hero on the next map"), Hero))
		{
			TestTrue(TEXT("The chosen hero came along"), Hero->GetClass()->GetName().Contains(TEXT("Gwil")));
			const UELRunSubsystem* Run = UELRunSubsystem::Get(Hero);
			TestTrue(TEXT("The jump fixed the seed of the attempt"), Run && Run->GetRun().Seed != 0);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
