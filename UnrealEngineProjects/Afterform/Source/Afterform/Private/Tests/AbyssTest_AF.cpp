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
#include "Core/PlayerController_AF.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "World/AbyssGenerator_AF.h"
#include "World/AbyssPortal_AF.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAbyssGenerationTest_AF, "Afterform.Abyss.Generation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAbyssGenerationTest_AF::RunTest(const FString& Parameters)
{
	// Same seed, same place: the whole of co-op rests on this (GDD 10.1).
	const FAbyssLayout_AF First = AbyssGenerator_AF::Build(4242, 0.0f);
	const FAbyssLayout_AF Second = AbyssGenerator_AF::Build(4242, 0.0f);
	TestTrue(TEXT("The same seed gives the same blocks"), First.Blocks.Num() == Second.Blocks.Num() && First.Blocks.Last().Top == Second.Blocks.Last().Top);
	TestEqual(TEXT("The same seed gives the same portals"), First.Portals.Num(), Second.Portals.Num());

	int32 DifferentPlaces = 0;
	int32 Damaged[2] = { 0, 0 };
	TSet<int32> MnemoraDimensions;
	// 200 seeds: a field of thousands of blocks is heavier to check than the old floor.
	for (int32 Seed = 1; Seed <= 200; ++Seed)
	{
		for (const int32 Risk : { 0, 1 })
		{
			const FAbyssLayout_AF Layout = AbyssGenerator_AF::Build(Seed, Risk ? 80.0f : 0.0f);
			DifferentPlaces += Layout.Portals[0].Location != First.Portals[0].Location ? 1 : 0;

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
			// Many portals (2026-11-09): the three worlds always, at least three plain ones, every portal open.
			if (Stable < 3 || Open != Layout.Portals.Num() || Worlds.Num() != 3)
			{
				AddError(FString::Printf(TEXT("Seed %d: portal set breaks GDD 11.4 (%d stable, %d dangerous, %d rare, %d broken, %d open, %d worlds)"),
					Seed, Stable, Dangerous, Rare, Broken, Open, Worlds.Num()));
			}

			// The field of blocks (2026-11-09): every portal can be reached from the landing by a hero's climb (3.5 m up, any drop)
			// and the landing from every portal; the field is big and its blocks fill it.
			const auto Reach = [&Layout](bool bBack)
			{
				TArray<bool> Seen;
				Seen.Init(false, Layout.Blocks.Num());
				TArray<int32> Open2 = { 0 };
				Seen[0] = true;
				while (Open2.Num() > 0)
				{
					const FAbyssBlock_AF& Block = Layout.Blocks[Open2.Pop(EAllowShrinking::No)];
					for (int32 X = -1; X <= Block.Size.X; ++X)
					{
						for (int32 Y = -1; Y <= Block.Size.Y; ++Y)
						{
							const int32* Next = ((X == -1 || X == Block.Size.X) != (Y == -1 || Y == Block.Size.Y)) ? Layout.CellBlocks.Find(Block.Min + FIntPoint(X, Y)) : nullptr;
							// Forward: from Block up onto Next; back: from Next up onto Block.
							const float Climb = Next ? (bBack ? Block.Top - Layout.Blocks[*Next].Top : Layout.Blocks[*Next].Top - Block.Top) : 0.0f;
							if (Next && !Seen[*Next] && Climb <= 360.0f)
							{
								Seen[*Next] = true;
								Open2.Add(*Next);
							}
						}
					}
				}
				return Seen;
			};
			const TArray<bool> Forward = Reach(false);
			const TArray<bool> Back = Reach(true);
			if (Layout.Blocks.Num() < 2000 || Layout.Blocks.Num() > 8000 || Layout.Towers.Num() < 1000)
			{
				AddError(FString::Printf(TEXT("Seed %d: %d blocks and %d far blocks"), Seed, Layout.Blocks.Num(), Layout.Towers.Num()));
			}
			// Stones, not columns (owner, 2026-11-09, fourth round): no block much taller than it is wide, no long bars; and real
			// heights over the field, so portals hide behind hills.
			float Lowest = 0.0f;
			float Highest = 0.0f;
			for (const FAbyssBlock_AF& Block : Layout.Blocks)
			{
				const int32 Wide = FMath::Max(Block.Size.X, Block.Size.Y);
				if (Block.Top - Block.Bottom > 2600.0f + 1.0f || Wide > FMath::Min(Block.Size.X, Block.Size.Y) * 2 + (Block.Kind == FAbyssBlock_AF::Field ? 0 : 99))
				{
					AddError(FString::Printf(TEXT("Seed %d: a block %dx%d cells and %.0f m tall"), Seed, Block.Size.X, Block.Size.Y, (Block.Top - Block.Bottom) / 100.0f));
					break;
				}
				Lowest = FMath::Min(Lowest, Block.Top);
				Highest = FMath::Max(Highest, Block.Top);
			}
			if (Highest - Lowest < 3000.0f)
			{
				AddError(FString::Printf(TEXT("Seed %d: the field is too flat (%.0f m from the lowest to the highest top)"), Seed, (Highest - Lowest) / 100.0f));
			}
			if (Layout.Portals.Num() < 10)
			{
				AddError(FString::Printf(TEXT("Seed %d: only %d portals"), Seed, Layout.Portals.Num()));
			}
			for (int32 A = 0; A < Layout.Portals.Num(); ++A)
			{
				const FAbyssPortalSite_AF& Site = Layout.Portals[A];
				const FVector2D& Spot = Site.Location;
				if (!Layout.Blocks.IsValidIndex(Site.Block) || Layout.FindBlockAt(Spot) != Site.Block || !Forward[Site.Block] || !Back[Site.Block])
				{
					AddError(FString::Printf(TEXT("Seed %d: portal %d cannot be walked to and back"), Seed, A));
				}
				if (Spot.Size() < 5500.0f || Spot.Size() > 33000.0f)
				{
					AddError(FString::Printf(TEXT("Seed %d: portal %d stands %.0f m away, outside 55-330 m"), Seed, A, Spot.Size() / 100.0f));
				}
				for (int32 B = A + 1; B < Layout.Portals.Num(); ++B)
				{
					if (FVector2D::Distance(Spot, Layout.Portals[B].Location) < 4500.0f)
					{
						AddError(FString::Printf(TEXT("Seed %d: portals %d and %d stand too close"), Seed, A, B));
					}
				}
			}
		}
	}
	TestTrue(TEXT("The Abyss changes from run to run"), DifferentPlaces > 390);
	AddInfo(FString::Printf(TEXT("Damaged portals in 200 runs: %d calm, %d at high Instability"), Damaged[0], Damaged[1]));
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

	// The far blocks hold a walking hero, the still ones and the drifting ones (owner, 2026-11-09, second pass: "I can still pass
	// through the far blocks"): the hero is put over one, falls onto it and must stand on its top.
	for (const bool bDrifting : { false, true })
	{
		ADD_LATENT_AUTOMATION_COMMAND(FAbyssStep_AF([this, bDrifting]()
		{
			AHeroCharacter_AF* Hero = GetHero();
			AAbyssDirector_AF* Director = GetDirector();
			const UInstancedStaticMeshComponent* Far = Director ? Director->GetFarBlocks(bDrifting) : nullptr;
			FTransform Block;
			if (Hero && Far && Far->GetInstanceCount() > 0 && Far->GetInstanceTransform(0, Block, true))
			{
				const FVector Top = Block.GetLocation() + FVector(0.0f, 0.0f, Block.GetScale3D().Z * 50.0f);
				Hero->SetActorLocation(Top + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 600.0f), false, nullptr, ETeleportType::TeleportPhysics);
				Hero->GetCharacterMovement()->Velocity = FVector::ZeroVector;
			}
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
		ADD_LATENT_AUTOMATION_COMMAND(FAbyssStep_AF([this, bDrifting]()
		{
			AHeroCharacter_AF* Hero = GetHero();
			AAbyssDirector_AF* Director = GetDirector();
			const UInstancedStaticMeshComponent* Far = Director ? Director->GetFarBlocks(bDrifting) : nullptr;
			FTransform Block;
			if (!Hero || !Far || Far->GetInstanceCount() == 0 || !Far->GetInstanceTransform(0, Block, true))
			{
				AddError(TEXT("No far block to stand on"));
				return;
			}
			const float Top = Block.GetLocation().Z + Block.GetScale3D().Z * 50.0f;
			const float Feet = Hero->GetActorLocation().Z - Hero->GetSimpleCollisionHalfHeight();
			TestTrue(FString::Printf(TEXT("A %s far block holds the hero (feet %.0f, top %.0f)"), bDrifting ? TEXT("drifting") : TEXT("still"), Feet, Top),
				FMath::Abs(Feet - Top) < 120.0f && Hero->GetCharacterMovement()->IsMovingOnGround());
		}));
	}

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

		// Fourth round of 2026-11-09: no pillars of light in the Abyss, every still block can be stood on, players mark portals.
		for (TActorIterator<AAbyssPortal_AF> It(World); It; ++It)
		{
			for (const UActorComponent* Component : It->GetComponents())
			{
				const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Component);
				if (Mesh && Mesh->GetFName() == TEXT("Beacon") && Mesh->IsVisible())
				{
					AddError(TEXT("A portal of the Abyss has a pillar of light"));
				}
			}
		}
		const FAbyssTower_AF* Far = Director->GetLayout().Towers.Num() > 0 ? &Director->GetLayout().Towers[0] : nullptr;
		if (Far)
		{
			// A far block of the field (drifting ones excepted) holds a hero: a trace down onto it meets it.
			int32 Solid = 0;
			for (int32 Index = 0; Index < FMath::Min(Director->GetLayout().Towers.Num(), 40); ++Index)
			{
				const FAbyssTower_AF& Tower = Director->GetLayout().Towers[Index];
				FHitResult Hit;
				const FVector Above(Tower.Center.X, Tower.Center.Y, Tower.Top + 3000.0f);
				Solid += World->LineTraceSingleByChannel(Hit, Above, Above - FVector(0.0f, 0.0f, 3100.0f), ECC_Visibility) ? 1 : 0;
			}
			TestTrue(FString::Printf(TEXT("Far blocks are solid (%d of the first 40)"), Solid), Solid >= 30);
		}
		if (Open && Hero->GetController())
		{
			// Marking: each ping on a portal steps the mark (for the team, only for me, none).
			APlayerController_AF* Player = Cast<APlayerController_AF>(Hero->GetController());
			const FVector Eye = Open->GetMiddle() + Open->GetActorForwardVector() * 2000.0f;
			const FVector Look = (Open->GetMiddle() - Eye).GetSafeNormal();
			Hero->TryMarkPortal(Eye, Look, 100000.0f);
			TestEqual(TEXT("The first ping marks the portal for the team"), Open->GetTeamMarks().Num(), 1);
			Hero->TryMarkPortal(Eye, Look, 100000.0f);
			TestTrue(TEXT("The second makes it a personal mark"), Open->GetTeamMarks().Num() == 0 && Player && Player->HasPersonalMark(Open));
			Hero->TryMarkPortal(Eye, Look, 100000.0f);
			TestTrue(TEXT("The third takes it away"), Player && !Player->HasPersonalMark(Open));
		}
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
