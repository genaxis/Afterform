#include "World/AbyssGenerator_AF.h"

#include "Math/RandomStream.h"

namespace AbyssRules_AF
{
	/** Nearest and farthest distance from the landing platform's middle to a portal's island, in cells (2026-11-09: a huge
	    Abyss, 150 to 310 m between the landing and a portal). */
	static constexpr int32 RingCells = 30;
	static constexpr int32 RingFarCells = 62;

	/** How far a stepping island on the way to a portal may stray from the straight line, in cells. */
	static constexpr int32 PathStrayCells = 7;

	/** Half width of a bridge in cells (a bridge is 2 x half + 1 wide). */
	static constexpr int32 BridgeHalfCells = 1;

	/** Odds of the optional portals of GDD 11.4, at no Instability and the extra odds of a damaged one when it runs high. */
	static constexpr float DangerousChance = 0.5f;
	static constexpr float RareChance = 0.35f;
	static constexpr float DamagedChance = 0.25f;
	static constexpr float DamagedChanceRisky = 0.6f;

	/** Risk, reward and Instability of one portal type (values of the prototype, Afterform_GameData, sheet PORTAL DATA). */
	struct FTypeRow
	{
		EPortalType_AF Type;
		int32 Risk;
		int32 Reward;
		int32 Instability;
	};

	static const FTypeRow Rows[] =
	{
		{ EPortalType_AF::Normal, 1, 1, 0 },
		{ EPortalType_AF::Elite, 3, 3, 5 },
		{ EPortalType_AF::Merchant, 1, 2, 0 },
		{ EPortalType_AF::Treasure, 2, 4, 5 },
		{ EPortalType_AF::Event, 2, 3, 5 },
		{ EPortalType_AF::Cursed, 4, 4, 10 },
		{ EPortalType_AF::Broken, 3, 3, 10 },
		{ EPortalType_AF::Unstable, 3, 3, 15 }
	};

	/** Fills a portal from its type and world. All three worlds have dimensions: Eydora three, Mnemora the Archive and the River, Nar-Kael the Entropy Engine. */
	static FPortalSpec_AF MakeSpec(EPortalWorld_AF World, EPortalType_AF Type, FRandomStream& Random)
	{
		FPortalSpec_AF Spec;
		Spec.World = World;
		Spec.Type = Type;
		Spec.Seed = Random.RandHelper(MAX_int32);
		for (const FTypeRow& Row : Rows)
		{
			if (Row.Type == Type)
			{
				Spec.RiskTier = Row.Risk;
				Spec.RewardTier = Row.Reward;
				Spec.InstabilityDelta = Row.Instability;
			}
		}
		// Every portal opens (owner, 2026-11-08: no dead portals in the Abyss).
		Spec.bActive = true;
		if (World == EPortalWorld_AF::Eydora)
		{
			Spec.Dimension = Random.RandHelper(AbyssGenerator_AF::EydoraDimensions);
		}
		else
		{
			// Mnemora's two dimensions follow a high bit of the portal's own seed (its low bits are always zero), Nar-Kael has one: no new random number is drawn, so old
			// seeds keep their layouts.
			Spec.Dimension = World == EPortalWorld_AF::Mnemora ? (((Spec.Seed >> 12) & 1) == 0 ? AbyssGenerator_AF::ArchiveDimension : AbyssGenerator_AF::RiverDimension)
				: AbyssGenerator_AF::EntropyDimension;
		}
		Spec.bHidden = false;
		return Spec;
	}

	/** The field of blocks: one candidate on every TowerStep cells, out to TowerReach cells from the middle. */
	static constexpr int32 TowerStep = 5;
	static constexpr int32 TowerReach = 115;
	static constexpr float TowerChance = 0.5f;

	/** Blocks that rise above the floor keep at least this many cells away from it: near the floor the void opens downward. */
	static constexpr int32 TallTowerClearCells = 12;

	/** Places the void's blocks around the floor (2026-11-09). Its own random stream: the floor and portals of a seed do not change. */
	static void AddTowers(FAbyssLayout_AF& Layout, const TSet<FIntPoint>& Cells, int32 Seed)
	{
		using namespace AbyssGenerator_AF;
		FRandomStream Random(Seed * 7 + 1013);
		const auto NearFloor = [&Cells](const FIntPoint& Low, const FIntPoint& High, int32 Clear)
		{
			for (int32 Y = Low.Y - Clear; Y <= High.Y + Clear; ++Y)
			{
				for (int32 X = Low.X - Clear; X <= High.X + Clear; ++X)
				{
					if (Cells.Contains(FIntPoint(X, Y)))
					{
						return true;
					}
				}
			}
			return false;
		};

		for (int32 GridY = -TowerReach; GridY <= TowerReach; GridY += TowerStep)
		{
			for (int32 GridX = -TowerReach; GridX <= TowerReach; GridX += TowerStep)
			{
				if (GridX * GridX + GridY * GridY > TowerReach * TowerReach || Random.FRand() > TowerChance)
				{
					continue;
				}
				// Blocks of every size; a few above the floor rise like walls far off, most stand below it like a city seen from above.
				const FIntPoint Middle(GridX + Random.RandRange(-1, 1), GridY + Random.RandRange(-1, 1));
				const FIntPoint Half(Random.RandRange(1, 3), Random.RandRange(1, 3));
				const float Roll = Random.FRand();
				const float Top = Roll < 0.6f ? -Random.FRandRange(1500.0f, 9000.0f) : Roll < 0.88f ? Random.FRandRange(-1500.0f, 600.0f) : Random.FRandRange(2500.0f, 11000.0f);
				const int32 Clear = Top > 0.0f ? TallTowerClearCells : TowerClearCells;
				if (NearFloor(Middle - Half, Middle + Half, Clear))
				{
					continue;
				}
				FAbyssTower_AF Tower;
				Tower.Center = CellToWorld(Middle);
				Tower.HalfSize = (FVector2D(Half) + FVector2D(0.5f, 0.5f)) * CellSize;
				Tower.Top = Top;
				Tower.Bottom = Top - Random.FRandRange(6000.0f, 32000.0f);
				Layout.Towers.Add(Tower);
			}
		}

		// The floor stands on columns of uneven depth: from the side it is one more cluster of blocks.
		for (int32 Index = 0; Index < Layout.Cells.Num(); ++Index)
		{
			Layout.CellDepths.Add(Random.FRandRange(600.0f, 4200.0f));
		}
	}

	/** Adds a square of cells. */
	static void AddSquare(TSet<FIntPoint>& Cells, const FIntPoint& Center, int32 Half)
	{
		for (int32 Y = -Half; Y <= Half; ++Y)
		{
			for (int32 X = -Half; X <= Half; ++X)
			{
				Cells.Add(Center + FIntPoint(X, Y));
			}
		}
	}

	/** Lays a bridge from one cell to another. Steps go along one axis at a time, so its cells always touch by a side. */
	static void AddBridge(TSet<FIntPoint>& Cells, const FIntPoint& From, const FIntPoint& To)
	{
		FIntPoint Walker = From;
		FVector2D Exact(From);
		const FVector2D Step = (FVector2D(To) - FVector2D(From)).GetSafeNormal();
		AddSquare(Cells, Walker, BridgeHalfCells);
		for (int32 Guard = 0; Walker != To && Guard < 256; ++Guard)
		{
			Exact += Step;
			const FIntPoint Next(FMath::RoundToInt(Exact.X), FMath::RoundToInt(Exact.Y));
			if (Next.X != Walker.X)
			{
				Walker.X = Next.X;
				AddSquare(Cells, Walker, BridgeHalfCells);
			}
			if (Next.Y != Walker.Y)
			{
				Walker.Y = Next.Y;
				AddSquare(Cells, Walker, BridgeHalfCells);
			}
			if (FVector2D::Distance(FVector2D(Walker), FVector2D(To)) < 1.0)
			{
				break;
			}
		}
		AddSquare(Cells, To, BridgeHalfCells);
	}
}

FVector2D AbyssGenerator_AF::CellToWorld(const FIntPoint& Cell)
{
	return FVector2D(Cell) * CellSize;
}

FAbyssLayout_AF AbyssGenerator_AF::Build(int32 Seed, float Instability)
{
	using namespace AbyssRules_AF;

	FRandomStream Random(Seed);
	FAbyssLayout_AF Layout;

	// The set of GDD 11.4: the three worlds stand as stable portals, the optional ones come on top.
	TArray<FPortalSpec_AF> Specs;
	Specs.Add(MakeSpec(EPortalWorld_AF::Eydora, EPortalType_AF::Normal, Random));
	Specs.Add(MakeSpec(EPortalWorld_AF::Mnemora, EPortalType_AF::Normal, Random));
	Specs.Add(MakeSpec(EPortalWorld_AF::NarKael, EPortalType_AF::Normal, Random));

	const EPortalWorld_AF AnyWorld[] = { EPortalWorld_AF::Eydora, EPortalWorld_AF::Mnemora, EPortalWorld_AF::NarKael };
	if (Random.FRand() < DangerousChance)
	{
		Specs.Add(MakeSpec(AnyWorld[Random.RandHelper(3)], Random.FRand() < 0.6f ? EPortalType_AF::Elite : EPortalType_AF::Cursed, Random));
	}
	if (Random.FRand() < RareChance)
	{
		const EPortalType_AF Rare[] = { EPortalType_AF::Treasure, EPortalType_AF::Merchant, EPortalType_AF::Event };
		Specs.Add(MakeSpec(AnyWorld[Random.RandHelper(3)], Rare[Random.RandHelper(3)], Random));
	}
	if (Random.FRand() < (Instability >= RiskyInstability ? DamagedChanceRisky : DamagedChance))
	{
		// The damaged slot is always the torn portal now: a broken one promised nothing (owner, 2026-11-08). Its old draw stays,
		// so the seeds keep their layouts.
		const EPortalWorld_AF DamagedWorld = AnyWorld[Random.RandHelper(3)];
		Random.FRand();
		Specs.Add(MakeSpec(DamagedWorld, EPortalType_AF::Unstable, Random));
	}

	// The places around the landing platform are shuffled, so the portals move from run to run (GDD 8.2).
	const int32 Sites = Specs.Num();
	const float Start = Random.FRandRange(0.0f, 360.0f);
	for (int32 Index = Sites - 1; Index > 0; --Index)
	{
		Specs.Swap(Index, Random.RandHelper(Index + 1));
	}

	TSet<FIntPoint> Cells;
	const FIntPoint Middle(0, 0);
	AddSquare(Cells, Middle, LandingHalfCells);
	for (int32 Index = 0; Index < Sites; ++Index)
	{
		const float Angle = FMath::DegreesToRadians(Start + Index * 360.0f / Sites);
		const FVector2D Direction(FMath::Cos(Angle), FMath::Sin(Angle));
		const int32 Reach = Random.RandRange(RingCells, RingFarCells);
		const FIntPoint Island(FMath::RoundToInt(Direction.X * Reach), FMath::RoundToInt(Direction.Y * Reach));
		AddSquare(Cells, Island, IslandHalfCells);

		// The way out is long and not straight: one or two stepping islands off the line, bridges between them.
		const FVector2D Across(-Direction.Y, Direction.X);
		FIntPoint From(FMath::RoundToInt(Direction.X * LandingHalfCells), FMath::RoundToInt(Direction.Y * LandingHalfCells));
		const int32 Steps = Reach > (RingCells + RingFarCells) / 2 ? 2 : 1;
		for (int32 Step = 1; Step <= Steps; ++Step)
		{
			const float Along = LandingHalfCells + (Reach - LandingHalfCells) * Step / (Steps + 1.0f);
			const FVector2D Spot = Direction * Along + Across * Random.RandRange(-PathStrayCells, PathStrayCells);
			const FIntPoint Stepping(FMath::RoundToInt(Spot.X), FMath::RoundToInt(Spot.Y));
			AddSquare(Cells, Stepping, IslandHalfCells + Random.RandRange(0, 1));
			AddBridge(Cells, From, Stepping);
			From = Stepping;
		}
		AddBridge(Cells, From, Island);

		// The portal stands on the far side of its island, its face toward the landing platform.
		FAbyssPortalSite_AF Site;
		Site.Spec = Specs[Index];
		Site.Location = CellToWorld(Island) + Direction * (IslandHalfCells * CellSize * 0.6f);
		Site.Yaw = FMath::RadiansToDegrees(Angle) + 180.0f;
		Layout.Portals.Add(Site);
	}

	// A few corners of the landing platform are gone: it should look assembled, not poured.
	for (const FIntPoint Corner : { FIntPoint(1, 1), FIntPoint(1, -1), FIntPoint(-1, 1), FIntPoint(-1, -1) })
	{
		if (Random.FRand() < 0.6f)
		{
			Cells.Remove(Corner * LandingHalfCells);
		}
	}

	// A stable order: the landing platform first, then outward. This is also the order the pieces arrive in.
	Layout.Cells = Cells.Array();
	Layout.Cells.Sort([](const FIntPoint& A, const FIntPoint& B)
	{
		const int32 DistanceA = A.X * A.X + A.Y * A.Y;
		const int32 DistanceB = B.X * B.X + B.Y * B.Y;
		return DistanceA != DistanceB ? DistanceA < DistanceB : (A.X != B.X ? A.X < B.X : A.Y < B.Y);
	});
	for (const FIntPoint& Cell : Layout.Cells)
	{
		for (const FIntPoint Side : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
		{
			if (!Cells.Contains(Cell + Side))
			{
				Layout.RimCells.Add(Cell);
			}
		}
	}
	AddTowers(Layout, Cells, Seed);
	return Layout;
}

FString AbyssGenerator_AF::GetDimensionMap(int32 Dimension)
{
	switch (Dimension)
	{
	// The open dimensions of 2026-11-07; L_AmberMetropolis and L_SiliconTerraces stay the testers' arenas.
	case 1:
		return TEXT("/Game/Afterform/Maps/L_Amber");
	case 2:
		return TEXT("/Game/Afterform/Maps/L_Silicon");
	case 3:
		// The first dimension of Mnemora (2026-11-07).
		return TEXT("/Game/Afterform/Maps/L_Archive");
	case 4:
		// The first dimension of Nar-Kael (2026-11-08).
		return TEXT("/Game/Afterform/Maps/L_Entropy");
	case 5:
		// The second dimension of Mnemora (2026-11-08).
		return TEXT("/Game/Afterform/Maps/L_River");
	case 9:
		// The finale (GDD 26.4).
		return TEXT("/Game/Afterform/Maps/L_Heart");
	default:
		// The Forge as a dimension of its own since 2026-11-07 (L_TestArena stays the testers' arena).
		return TEXT("/Game/Afterform/Maps/L_Forge");
	}
}

FText AbyssGenerator_AF::GetDimensionName(int32 Dimension)
{
	switch (Dimension)
	{
	case 0:
		return NSLOCTEXT("Afterform", "DimensionForge", "Forge of Heavenly Chains");
	case 1:
		return NSLOCTEXT("Afterform", "DimensionAmber", "Amber Metropolis");
	case 2:
		return NSLOCTEXT("Afterform", "DimensionSilicon", "Silicon Terraces");
	case 3:
		return NSLOCTEXT("Afterform", "DimensionArchive", "Archive of the Nameless");
	case 4:
		return NSLOCTEXT("Afterform", "DimensionEntropy", "Entropy Engine");
	case 5:
		return NSLOCTEXT("Afterform", "DimensionRiver", "River of Captured Faces");
	case 9:
		return NSLOCTEXT("Afterform", "DimensionHeart", "Heart of the Rift");
	default:
		return NSLOCTEXT("Afterform", "DimensionNone", "not open yet");
	}
}

EPortalWorld_AF AbyssGenerator_AF::GetDimensionWorld(int32 Dimension)
{
	return Dimension == ArchiveDimension || Dimension == RiverDimension ? EPortalWorld_AF::Mnemora : Dimension == EntropyDimension ? EPortalWorld_AF::NarKael : EPortalWorld_AF::Eydora;
}

FText AbyssGenerator_AF::GetWorldName(EPortalWorld_AF World)
{
	switch (World)
	{
	case EPortalWorld_AF::Mnemora:
		return NSLOCTEXT("Afterform", "WorldMnemora", "Mnemora");
	case EPortalWorld_AF::NarKael:
		return NSLOCTEXT("Afterform", "WorldNarKael", "Nar-Kael");
	default:
		return NSLOCTEXT("Afterform", "WorldEydora", "Eydora");
	}
}

FText AbyssGenerator_AF::GetTypeName(EPortalType_AF Type)
{
	switch (Type)
	{
	case EPortalType_AF::Elite:
		return NSLOCTEXT("Afterform", "PortalElite", "Elite");
	case EPortalType_AF::Merchant:
		return NSLOCTEXT("Afterform", "PortalMerchant", "Merchant");
	case EPortalType_AF::Treasure:
		return NSLOCTEXT("Afterform", "PortalTreasure", "Treasure");
	case EPortalType_AF::Event:
		return NSLOCTEXT("Afterform", "PortalEvent", "Event");
	case EPortalType_AF::Cursed:
		return NSLOCTEXT("Afterform", "PortalCursed", "Cursed");
	case EPortalType_AF::Broken:
		return NSLOCTEXT("Afterform", "PortalBroken", "Broken");
	case EPortalType_AF::Unstable:
		return NSLOCTEXT("Afterform", "PortalUnstable", "Unstable");
	default:
		return NSLOCTEXT("Afterform", "PortalNormal", "Combat");
	}
}

FText AbyssGenerator_AF::GetTypeEffect(EPortalType_AF Type)
{
	// Portals with meaning (owner, 2026-11-08): every scenario changes its dimension in a way the card can promise.
	switch (Type)
	{
	case EPortalType_AF::Elite:
		return NSLOCTEXT("Afterform", "PortalEffectElite", "Enemies: health x1.5, blows +25%; richer artifacts");
	case EPortalType_AF::Merchant:
		return NSLOCTEXT("Afterform", "PortalEffectMerchant", "Shop: prices -30%, a fourth artifact");
	case EPortalType_AF::Treasure:
		return NSLOCTEXT("Afterform", "PortalEffectTreasure", "Echoes x1.5, one more artifact to choose");
	case EPortalType_AF::Event:
		return NSLOCTEXT("Afterform", "PortalEffectEvent", "A fallen obelisk: raise it for a gift");
	case EPortalType_AF::Cursed:
		return NSLOCTEXT("Afterform", "PortalEffectCursed", "Blood Debt: blows +20%, healing halved; rich reward");
	case EPortalType_AF::Unstable:
		return NSLOCTEXT("Afterform", "PortalEffectUnstable", "A rule of Nar-Kael holds the whole dimension");
	default:
		return FText::GetEmpty();
	}
}

TArray<FVector2D> AbyssGenerator_AF::MakePortalOutline(EPortalType_AF Type, int32 Seed)
{
	const auto Polygon = [](int32 Corners, float StartDegrees)
	{
		TArray<FVector2D> Points;
		for (int32 Index = 0; Index < Corners; ++Index)
		{
			const float Angle = FMath::DegreesToRadians(StartDegrees + Index * 360.0f / Corners);
			Points.Add(FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)));
		}
		return Points;
	};

	FRandomStream Random(Seed);
	switch (Type)
	{
	case EPortalType_AF::Elite:
		return Polygon(4, 45.0f);
	case EPortalType_AF::Merchant:
		return Polygon(3, 90.0f);
	case EPortalType_AF::Event:
		return Polygon(4, 90.0f);
	case EPortalType_AF::Treasure:
	{
		TArray<FVector2D> Points = Polygon(10, 90.0f);
		for (int32 Index = 1; Index < Points.Num(); Index += 2)
		{
			Points[Index] *= 0.45f;
		}
		return Points;
	}
	case EPortalType_AF::Cursed:
	{
		TArray<FVector2D> Points = Polygon(24, 0.0f);
		for (int32 Index = 1; Index < Points.Num(); Index += 2)
		{
			Points[Index] *= 1.2f;
		}
		return Points;
	}
	case EPortalType_AF::Unstable:
	{
		TArray<FVector2D> Points = Polygon(24, 0.0f);
		for (FVector2D& Point : Points)
		{
			Point *= Random.FRandRange(0.78f, 1.14f);
		}
		return Points;
	}
	default:
		return Polygon(24, 0.0f);
	}
}

bool AbyssGenerator_AF::HasOutlineSegment(EPortalType_AF Type, int32 Seed, int32 Segment)
{
	if (Type != EPortalType_AF::Broken)
	{
		return true;
	}
	// Same answer for the same segment on every machine.
	FRandomStream Random(Seed + Segment * 7919);
	return Random.FRand() > 0.35f;
}
