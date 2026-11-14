// The Interworld hub (GDD 8.1, task PRG-02): a player starts in the Circle of Embodiment, chooses a hero, walks to the
// Immersion Edge on foot, jumps, and arrives on the next map as that hero. A fall off the side of the hub costs nothing.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Core/GameMode_AF.h"
#include "Core/RunSubsystem_AF.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/HeroSwitchPoint_AF.h"
#include "World/HubLabel_AF.h"
#include "World/ImmersionEdge_AF.h"

namespace InterworldTestUtils_AF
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
	static AHeroCharacter_AF* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AHeroCharacter_AF>(PlayerController->GetPawn()) : nullptr;
	}
}

using namespace InterworldTestUtils_AF;

/** Runs a lambda once as a latent step. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FHubStep_AF, TFunction<void()>, Step);
bool FHubStep_AF::Update()
{
	Step();
	return true;
}

/** Holds "forward" (north, toward the Edge) until the hero has gone past the end of the bridge. */
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FHubWalk_AF, FAutomationTestBase*, Test, double, StartTime);
bool FHubWalk_AF::Update()
{
	if (StartTime <= 0.0)
	{
		StartTime = FPlatformTime::Seconds();
	}
	AHeroCharacter_AF* Hero = GetHero();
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
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FHubDive_AF, FAutomationTestBase*, Test, double, StartTime);
bool FHubDive_AF::Update()
{
	if (StartTime <= 0.0)
	{
		StartTime = FPlatformTime::Seconds();
	}
	UWorld* World = GetPlayWorld();
	AHeroCharacter_AF* Hero = GetHero();
	if (World && Hero && World->GetMapName().Contains(TEXT("L_Abyss")) && World->HasBegunPlay())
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInterworldTest_AF, "Afterform.Map.Interworld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FInterworldTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Interworld")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));

	// The zones of GDD 8.1 and the choice of a hero.
	ADD_LATENT_AUTOMATION_COMMAND(FHubStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		UWorld* World = GetPlayWorld();
		if (!TestNotNull(TEXT("Hero in the hub"), Hero))
		{
			return;
		}
		TestTrue(TEXT("The player starts in the Circle of Embodiment"), FVector::Dist2D(Hero->GetActorLocation(), WalkStart) < 1000.0f);

		TArray<AHeroSwitchPoint_AF*> Pedestals;
		for (TActorIterator<AHeroSwitchPoint_AF> It(World); It; ++It)
		{
			Pedestals.Add(*It);
		}
		TestEqual(TEXT("Twelve hero pedestals"), Pedestals.Num(), 12);
		int32 Labels = 0;
		for (TActorIterator<AHubLabel_AF> It(World); It; ++It)
		{
			++Labels;
		}
		TestTrue(TEXT("The zones have names"), Labels >= 3);
		// Owner, 2026-11-12: no pedestals. The heroes rest about the place in their own bodies; the one the player wears is
		// not at its place, the others are, and each rests in a pose.
		int32 Resting = 0;
		int32 Posed = 0;
		for (const AHeroSwitchPoint_AF* Point : Pedestals)
		{
			TestTrue(TEXT("Every hero of the hub is a resident"), Point->IsResident());
			Resting += Point->IsTaken() ? 0 : 1;
			Posed += Point->GetRestPose().IsNone() ? 0 : 1;
			// Owner, 2026-11-14: the residents stood upright with their arms out, the resting clip never left its first frame.
			TestTrue(*FString::Printf(TEXT("%s goes into its resting pose"), *Point->GetHeroName().ToString()),
				Point->GetRestPose().IsNone() || Point->IsTaken() || Point->GetRestTime() > 0.0f);
			TestTrue(*FString::Printf(TEXT("%s is posed, not in the rest pose of its model (%s)"), *Point->GetHeroName().ToString(), *Point->DescribeResident()),
				Point->IsTaken() || Point->IsResidentPosed());
			AddInfo(FString::Printf(TEXT("Resident %s (%s): %s"), *Point->GetHeroName().ToString(), *Point->GetRestPose().ToString(), *Point->DescribeResident()));
			TestEqual(*FString::Printf(TEXT("%s is away only while somebody wears it"), *Point->GetHeroName().ToString()), Point->IsTaken(), Hero->IsA(Point->GetHeroClass()));
		}
		TestEqual(TEXT("Eleven heroes rest, the twelfth is the player"), Resting, 11);
		TestTrue(TEXT("Most of them sit, kneel, lean or watch"), Posed >= 9);
		int32 Edges = 0;
		for (TActorIterator<AImmersionEdge_AF> It(World); It; ++It)
		{
			++Edges;
		}
		TestEqual(TEXT("One Immersion Edge"), Edges, 1);
		int32 Dummies = 0;
		for (TActorIterator<AEnemyCharacter_AF> It(World); It; ++It)
		{
			Dummies += It->GetEnemyData() && It->GetEnemyData()->bEchoDummy ? 1 : 0;
		}
		TestTrue(TEXT("Echo dummies on the Trial Ground"), Dummies > 0);

		AHeroSwitchPoint_AF* Choice = nullptr;
		for (AHeroSwitchPoint_AF* Point : Pedestals)
		{
			if (Point->GetHeroName().ToString() == TEXT("Gwil"))
			{
				Choice = Point;
			}
			const AHeroCharacter_AF* Shell = Point->GetHeroClass() ? Point->GetHeroClass()->GetDefaultObject<AHeroCharacter_AF>() : nullptr;
			const UHeroData_AF* Data = Shell ? Shell->GetHeroData() : nullptr;
			TestTrue(*FString::Printf(TEXT("Card of %s is filled"), *Point->GetHeroName().ToString()),
				Data && !Data->WeaponNames.IsEmpty() && !Data->Style.IsEmpty() && !Data->NativeDimension.IsEmpty() && !Data->SoulFeature.IsEmpty());
		}
		AGameMode_AF* GameMode = World->GetAuthGameMode<AGameMode_AF>();
		if (TestNotNull(TEXT("Gwil's pedestal"), Choice) && TestNotNull(TEXT("Game mode"), GameMode))
		{
			TestNotNull(TEXT("The choice works in the hub"), GameMode->SwitchHero(Hero, Choice->GetHeroClass()));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));

	// The side of the bridge: a fall here is harmless, the hero comes back whole (GDD 8.1: the hub is safe).
	ADD_LATENT_AUTOMATION_COMMAND(FHubStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (TestNotNull(TEXT("Gwil"), Hero))
		{
			TestTrue(TEXT("The player is Gwil now"), Hero->GetClass()->GetName().Contains(TEXT("Gwil")));
			Hero->SetActorLocation(FVector(3500.0f, 7000.0f, -1000.0f), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FHubStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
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
	ADD_LATENT_AUTOMATION_COMMAND(FHubWalk_AF(this, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FHubDive_AF(this, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FHubStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (TestNotNull(TEXT("Hero on the next map"), Hero))
		{
			TestTrue(TEXT("The chosen hero came along"), Hero->GetClass()->GetName().Contains(TEXT("Gwil")));
			const URunSubsystem_AF* Run = URunSubsystem_AF::Get(Hero);
			TestTrue(TEXT("The jump fixed the seed of the attempt"), Run && Run->GetRun().Seed != 0);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
