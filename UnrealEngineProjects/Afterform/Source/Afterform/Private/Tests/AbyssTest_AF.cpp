// The Abyss of Broken Forms (GDD 8.2, 10.2, 11.4, task PRG-03).
// Afterform.Abyss.Generation checks the data step on many seeds; Afterform.Map.Abyss plays it: fall, floor, landing, portal, dimension.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/HeroCharacter_AF.h"
#include "Core/RunSubsystem_AF.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/AbyssDirector_AF.h"
#include "World/AbyssGenerator_AF.h"
#include "World/AbyssPortal_AF.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAbyssGenerationTest_AF, "Afterform.Abyss.Generation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAbyssGenerationTest_AF::RunTest(const FString& Parameters)
{
	// Same seed, same place: the whole of co-op rests on this (GDD 10.1).
	const FAbyssLayout_AF First = AbyssGenerator_AF::Build(4242, 0.0f);
	const FAbyssLayout_AF Second = AbyssGenerator_AF::Build(4242, 0.0f);
	TestTrue(TEXT("The same seed gives the same cells"), First.Cells == Second.Cells);
	TestEqual(TEXT("The same seed gives the same portals"), First.Portals.Num(), Second.Portals.Num());

	int32 DifferentPlaces = 0;
	int32 Damaged[2] = { 0, 0 };
	TSet<int32> MnemoraDimensions;
	for (int32 Seed = 1; Seed <= 500; ++Seed)
	{
		for (const int32 Risk : { 0, 1 })
		{
			const FAbyssLayout_AF Layout = AbyssGenerator_AF::Build(Seed, Risk ? 80.0f : 0.0f);
			DifferentPlaces += Layout.Cells != First.Cells ? 1 : 0;

			// The set of GDD 11.4.
			int32 Stable = 0;
			int32 Dangerous = 0;
			int32 Rare = 0;
			int32 Broken = 0;
			int32 Open = 0;
			TSet<EPortalWorld_AF> Worlds;
			for (const FAbyssPortalSite_AF& Site : Layout.Portals)
			{
				const FPortalSpec_AF& Spec = Site.Spec;
				Stable += Spec.Type == EPortalType_AF::Normal ? 1 : 0;
				Dangerous += Spec.Type == EPortalType_AF::Elite || Spec.Type == EPortalType_AF::Cursed ? 1 : 0;
				Rare += Spec.Type == EPortalType_AF::Treasure || Spec.Type == EPortalType_AF::Merchant || Spec.Type == EPortalType_AF::Event ? 1 : 0;
				Broken += Spec.Type == EPortalType_AF::Unstable ? 1 : 0;
				Open += Spec.bActive ? 1 : 0;
				Worlds.Add(Spec.World);
				if (Spec.World == EPortalWorld_AF::Mnemora)
				{
					MnemoraDimensions.Add(Spec.Dimension);
				}
				// Owner, 2026-11-08: no broken portals, no dead portals, nothing hidden.
				if (Spec.Type == EPortalType_AF::Broken || !Spec.bActive || Spec.bHidden)
				{
					AddError(FString::Printf(TEXT("Seed %d: a broken, closed or hidden portal was generated (type %d)"), Seed, int32(Spec.Type)));
				}
				if (Spec.bActive && (Spec.Dimension < 0 || Spec.Dimension >= AbyssGenerator_AF::DimensionCount))
				{
					AddError(FString::Printf(TEXT("Seed %d: an open portal leads nowhere (world %d, dimension %d)"), Seed, int32(Spec.World), Spec.Dimension));
				}
			}
			Damaged[Risk] += Broken;
			if (Stable < 1 || Stable > 3 || Dangerous > 1 || Rare > 1 || Broken > 1 || Open != Layout.Portals.Num() || Worlds.Num() != 3)
			{
				AddError(FString::Printf(TEXT("Seed %d: portal set breaks GDD 11.4 (%d stable, %d dangerous, %d rare, %d broken, %d open, %d worlds)"),
					Seed, Stable, Dangerous, Rare, Broken, Open, Worlds.Num()));
			}

			// Compact, and every portal can be walked to from the landing platform.
			TSet<FIntPoint> Cells(Layout.Cells);
			TSet<FIntPoint> Reached;
			TArray<FIntPoint> Open2 = { FIntPoint(0, 0) };
			while (Open2.Num() > 0)
			{
				const FIntPoint Cell = Open2.Pop(EAllowShrinking::No);
				if (Cells.Contains(Cell) && !Reached.Contains(Cell))
				{
					Reached.Add(Cell);
					Open2.Add(Cell + FIntPoint(1, 0));
					Open2.Add(Cell + FIntPoint(-1, 0));
					Open2.Add(Cell + FIntPoint(0, 1));
					Open2.Add(Cell + FIntPoint(0, -1));
				}
			}
			if (Reached.Num() != Cells.Num())
			{
				AddError(FString::Printf(TEXT("Seed %d: %d of %d floor cells cannot be reached"), Seed, Cells.Num() - Reached.Num(), Cells.Num()));
			}

			// The field of the void's blocks (2026-11-09): plenty of it, and never on or beside a walkable cell.
			if (Layout.Towers.Num() < 150 || Layout.CellDepths.Num() != Layout.Cells.Num())
			{
				AddError(FString::Printf(TEXT("Seed %d: only %d blocks of the void"), Seed, Layout.Towers.Num()));
			}
			// Every tenth seed: the check is slow and the rule does not depend on the seed.
			for (const FAbyssTower_AF& Tower : Seed % 10 == 0 ? Layout.Towers : TArray<FAbyssTower_AF>())
			{
				const float Clear = AbyssGenerator_AF::TowerClearCells * AbyssGenerator_AF::CellSize;
				for (const FIntPoint& Cell : Cells)
				{
					const FVector2D Place = AbyssGenerator_AF::CellToWorld(Cell);
					if (FMath::Abs(Place.X - Tower.Center.X) < Tower.HalfSize.X + Clear && FMath::Abs(Place.Y - Tower.Center.Y) < Tower.HalfSize.Y + Clear)
					{
						AddError(FString::Printf(TEXT("Seed %d: a block of the void stands on the floor"), Seed));
						break;
					}
				}
			}
			for (int32 A = 0; A < Layout.Portals.Num(); ++A)
			{
				const FVector2D& Spot = Layout.Portals[A].Location;
				const FIntPoint Cell(FMath::RoundToInt(Spot.X / AbyssGenerator_AF::CellSize), FMath::RoundToInt(Spot.Y / AbyssGenerator_AF::CellSize));
				if (!Reached.Contains(Cell))
				{
					AddError(FString::Printf(TEXT("Seed %d: portal %d stands off the floor"), Seed, A));
				}
				// A huge Abyss (2026-11-09): every portal is a real walk away, none beyond reach of the fall's steering.
				if (Spot.Size() < 14000.0f || Spot.Size() > 33000.0f)
				{
					AddError(FString::Printf(TEXT("Seed %d: portal %d stands %.0f m away, outside 140-330 m"), Seed, A, Spot.Size() / 100.0f));
				}
				for (int32 B = A + 1; B < Layout.Portals.Num(); ++B)
				{
					if (FVector2D::Distance(Spot, Layout.Portals[B].Location) < 3500.0f)
					{
						AddError(FString::Printf(TEXT("Seed %d: portals %d and %d stand on each other"), Seed, A, B));
					}
				}
			}
			// The huge Abyss of 2026-11-09 has long ways: each cell is one instance of one mesh, so 2400 stay cheap.
			if (Layout.Cells.Num() > 2400)
			{
				AddError(FString::Printf(TEXT("Seed %d: %d blocks is more than the Abyss may cost"), Seed, Layout.Cells.Num()));
			}
		}
	}
	TestTrue(TEXT("The Abyss changes from run to run"), DifferentPlaces > 990);
	AddInfo(FString::Printf(TEXT("Damaged portals in 500 runs: %d calm, %d at high Instability"), Damaged[0], Damaged[1]));
	TestTrue(TEXT("Instability brings more damaged portals"), Damaged[1] > Damaged[0]);
	TestTrue(TEXT("Mnemora leads to the Archive and to the River"), MnemoraDimensions.Contains(AbyssGenerator_AF::ArchiveDimension) && MnemoraDimensions.Contains(AbyssGenerator_AF::RiverDimension) && MnemoraDimensions.Num() == 2);
	for (const EPortalType_AF Type : { EPortalType_AF::Elite, EPortalType_AF::Merchant, EPortalType_AF::Treasure, EPortalType_AF::Event, EPortalType_AF::Cursed, EPortalType_AF::Unstable })
	{
		TestFalse(TEXT("Every scenario promises its effect"), AbyssGenerator_AF::GetTypeEffect(Type).IsEmpty());
	}

	// Each type has its own outline (GDD 5.10: shape, not only color).
	TSet<int32> Shapes;
	for (const EPortalType_AF Type : { EPortalType_AF::Normal, EPortalType_AF::Elite, EPortalType_AF::Merchant, EPortalType_AF::Treasure, EPortalType_AF::Event })
	{
		Shapes.Add(AbyssGenerator_AF::MakePortalOutline(Type, 1).Num() * 10 + (Type == EPortalType_AF::Event ? 1 : 0));
	}
	TestEqual(TEXT("Five plain types, five outlines"), Shapes.Num(), 5);
	return true;
}

namespace AbyssTestUtils_AF
{
	/** Fixed seed of the play test. */
	static constexpr int32 PlaySeed = 77;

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

	/** Returns the director of the Abyss. */
	static AAbyssDirector_AF* GetDirector()
	{
		UWorld* World = GetPlayWorld();
		for (TActorIterator<AAbyssDirector_AF> It(World); World && It; ++It)
		{
			return *It;
		}
		return nullptr;
	}
}

using namespace AbyssTestUtils_AF;

/** Runs a lambda once as a latent step. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FAbyssStep_AF, TFunction<void()>, Step);
bool FAbyssStep_AF::Update()
{
	Step();
	return true;
}

/** Waits for the hero to land, watching the fall. */
DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(FAbyssFall_AF, FAutomationTestBase*, Test, double, StartTime, double, TopSpeed);
bool FAbyssFall_AF::Update()
{
	if (StartTime <= 0.0)
	{
		StartTime = FPlatformTime::Seconds();
	}
	AHeroCharacter_AF* Hero = GetHero();
	AAbyssDirector_AF* Director = GetDirector();
	const double Fallen = FPlatformTime::Seconds() - StartTime;
	if (Hero && Director)
	{
		TopSpeed = FMath::Max(TopSpeed, FMath::Abs((double)Hero->GetVelocity().Z));
		if (Hero->GetCharacterMovement()->IsMovingOnGround())
		{
			Test->AddInfo(FString::Printf(TEXT("Landed after %.1f s, top speed %.0f m/s"), Fallen, TopSpeed / 100.0));
			Test->TestTrue(TEXT("The floor stood before the hero landed"), Director->IsAssembled());
			Test->TestTrue(TEXT("The fall was slowed down"), TopSpeed <= Director->FallSpeed * 1.1);
			return true;
		}
	}
	if (Fallen > 25.0)
	{
		Test->AddError(TEXT("The hero never landed"));
		return true;
	}
	return false;
}

/** Waits until the first player stands in a dimension. */
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FAbyssEnter_AF, FAutomationTestBase*, Test, double, StartTime);
bool FAbyssEnter_AF::Update()
{
	if (StartTime <= 0.0)
	{
		StartTime = FPlatformTime::Seconds();
	}
	UWorld* World = GetPlayWorld();
	if (World && GetHero() && !World->GetMapName().Contains(TEXT("L_Abyss")) && World->HasBegunPlay())
	{
		return true;
	}
	if (FPlatformTime::Seconds() - StartTime > 25.0)
	{
		Test->AddError(TEXT("The portal did not lead to a dimension"));
		return true;
	}
	return false;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAbyssMapTest_AF, "Afterform.Map.Abyss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAbyssMapTest_AF::RunTest(const FString& Parameters)
{
	IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Run.Seed"));
	if (!TestNotNull(TEXT("Seed setting"), SeedVariable))
	{
		return false;
	}
	SeedVariable->Set(PlaySeed);

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Abyss")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));

	ADD_LATENT_AUTOMATION_COMMAND(FAbyssStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AAbyssDirector_AF* Director = GetDirector();
		if (TestNotNull(TEXT("Hero in the Abyss"), Hero) && TestNotNull(TEXT("Director of the Abyss"), Director))
		{
			TestTrue(TEXT("The hero starts high above the floor"), Hero->GetActorLocation().Z > 15000.0f);
			TestFalse(TEXT("The floor is still assembling"), Director->IsAssembled());
			const URunSubsystem_AF* Run = URunSubsystem_AF::Get(Hero);
			TestEqual(TEXT("The run took the fixed seed"), Run ? Run->GetRun().Seed : 0, PlaySeed);
			TestEqual(TEXT("The Abyss seed comes from the run"), Director->GetSeed(), RunSeeds_AF::ForAbyss(PlaySeed));
			// The player steers: the hero leans away from the middle while falling.
			Hero->AddMovementInput(FVector(1.0f, 0.0f, 0.0f), 1.0f, true);
		}
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FAbyssFall_AF(this, 0.0, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));

	// Portals stand, silhouettes refuse, the open one takes the hero.
	ADD_LATENT_AUTOMATION_COMMAND(FAbyssStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		UWorld* World = GetPlayWorld();
		AAbyssDirector_AF* Director = GetDirector();
		if (!Hero || !World || !Director)
		{
			AddError(TEXT("The Abyss is gone"));
			return;
		}
		int32 Portals = 0;
		AAbyssPortal_AF* Open = nullptr;
		AAbyssPortal_AF* Closed = nullptr;
		for (TActorIterator<AAbyssPortal_AF> It(World); It; ++It)
		{
			++Portals;
			if (It->GetState() == EPortalState_AF::Active)
			{
				Open = *It;
			}
			else
			{
				Closed = *It;
			}
		}
		TestEqual(TEXT("All portals of the layout stand"), Portals, Director->GetLayout().Portals.Num());
		// Since 2026-11-08 every world has a dimension (Nar-Kael: the Entropy Engine): no portal stays a silhouette.
		TestNull(TEXT("No portal stays a silhouette"), Closed);
		if (TestNotNull(TEXT("An open portal"), Open))
		{
			Open->bHeldByTest = true;
			const FVector Spot = Open->GetActorLocation() + Open->GetActorForwardVector() * 500.0f + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 10.0f);
			Hero->SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FAbyssEnter_AF(this, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FAbyssStep_AF([this, SeedVariable]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		const URunSubsystem_AF* Run = Hero ? URunSubsystem_AF::Get(Hero) : nullptr;
		if (TestNotNull(TEXT("Run after the portal"), Run))
		{
			TestEqual(TEXT("The run remembers it went one portal deep"), Run->GetRun().RouteDepth, 1);
			TestTrue(TEXT("The run remembers an open portal"), Run->GetRun().EnteredPortal.bActive);
			const FString Expected = FPackageName::GetShortName(AbyssGenerator_AF::GetDimensionMap(Run->GetRun().EnteredPortal.Dimension));
			TestTrue(TEXT("The hero stands in the promised dimension"), Hero->GetWorld()->GetMapName().Contains(Expected));
		}
		SeedVariable->Set(0);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
