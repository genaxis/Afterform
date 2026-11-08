#include "World/ELAbyssGenerator.h"

#include "Math/RandomStream.h"

namespace ELAbyssRules
{
	/** Distance from the landing platform's middle to a portal's island, in cells. */
	static constexpr int32 RingCells = 15;

	/** How far an island may wander along or across the ring, in cells. */
	static constexpr int32 RingJitterCells = 2;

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
		EELPortalType Type;
		int32 Risk;
		int32 Reward;
		int32 Instability;
	};

	static const FTypeRow Rows[] =
	{
		{ EELPortalType::Normal, 1, 1, 0 },
		{ EELPortalType::Elite, 3, 3, 5 },
		{ EELPortalType::Merchant, 1, 2, 0 },
		{ EELPortalType::Treasure, 2, 4, 5 },
		{ EELPortalType::Event, 2, 3, 5 },
		{ EELPortalType::Cursed, 4, 4, 10 },
		{ EELPortalType::Broken, 3, 3, 10 },
		{ EELPortalType::Unstable, 3, 3, 15 }
	};

	/** Fills a portal from its type and world. All three worlds have dimensions: Eydora three, Mnemora the Archive and the River, Nar-Kael the Entropy Engine. */
	static FELPortalSpec MakeSpec(EELPortalWorld World, EELPortalType Type, FRandomStream& Random)
	{
		FELPortalSpec Spec;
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
		if (World == EELPortalWorld::Eydora)
		{
			Spec.Dimension = Random.RandHelper(ELAbyssGenerator::EydoraDimensions);
		}
		else
		{
			// Mnemora's two dimensions follow a high bit of the portal's own seed (its low bits are always zero), Nar-Kael has one: no new random number is drawn, so old
			// seeds keep their layouts.
			Spec.Dimension = World == EELPortalWorld::Mnemora ? (((Spec.Seed >> 12) & 1) == 0 ? ELAbyssGenerator::ArchiveDimension : ELAbyssGenerator::RiverDimension)
				: ELAbyssGenerator::EntropyDimension;
		}
		Spec.bHidden = false;
		return Spec;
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

FVector2D ELAbyssGenerator::CellToWorld(const FIntPoint& Cell)
{
	return FVector2D(Cell) * CellSize;
}

FELAbyssLayout ELAbyssGenerator::Build(int32 Seed, float Instability)
{
	using namespace ELAbyssRules;

	FRandomStream Random(Seed);
	FELAbyssLayout Layout;

	// The set of GDD 11.4: the three worlds stand as stable portals, the optional ones come on top.
	TArray<FELPortalSpec> Specs;
	Specs.Add(MakeSpec(EELPortalWorld::Eydora, EELPortalType::Normal, Random));
	Specs.Add(MakeSpec(EELPortalWorld::Mnemora, EELPortalType::Normal, Random));
	Specs.Add(MakeSpec(EELPortalWorld::NarKael, EELPortalType::Normal, Random));

	const EELPortalWorld AnyWorld[] = { EELPortalWorld::Eydora, EELPortalWorld::Mnemora, EELPortalWorld::NarKael };
	if (Random.FRand() < DangerousChance)
	{
		Specs.Add(MakeSpec(AnyWorld[Random.RandHelper(3)], Random.FRand() < 0.6f ? EELPortalType::Elite : EELPortalType::Cursed, Random));
	}
	if (Random.FRand() < RareChance)
	{
		const EELPortalType Rare[] = { EELPortalType::Treasure, EELPortalType::Merchant, EELPortalType::Event };
		Specs.Add(MakeSpec(AnyWorld[Random.RandHelper(3)], Rare[Random.RandHelper(3)], Random));
	}
	if (Random.FRand() < (Instability >= RiskyInstability ? DamagedChanceRisky : DamagedChance))
	{
		// The damaged slot is always the torn portal now: a broken one promised nothing (owner, 2026-11-08). Its old draw stays,
		// so the seeds keep their layouts.
		const EELPortalWorld DamagedWorld = AnyWorld[Random.RandHelper(3)];
		Random.FRand();
		Specs.Add(MakeSpec(DamagedWorld, EELPortalType::Unstable, Random));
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
		const int32 Reach = RingCells + Random.RandRange(0, RingJitterCells);
		const FIntPoint Island(FMath::RoundToInt(Direction.X * Reach), FMath::RoundToInt(Direction.Y * Reach));
		AddSquare(Cells, Island, IslandHalfCells);
		AddBridge(Cells, FIntPoint(FMath::RoundToInt(Direction.X * LandingHalfCells), FMath::RoundToInt(Direction.Y * LandingHalfCells)), Island);

		// The portal stands on the far side of its island, its face toward the landing platform.
		FELAbyssPortalSite Site;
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
	return Layout;
}

FString ELAbyssGenerator::GetDimensionMap(int32 Dimension)
{
	switch (Dimension)
	{
	// The open dimensions of 2026-11-07; L_ELAmberMetropolis and L_ELSiliconTerraces stay the testers' arenas.
	case 1:
		return TEXT("/Game/Afterform/Maps/L_ELAmber");
	case 2:
		return TEXT("/Game/Afterform/Maps/L_ELSilicon");
	case 3:
		// The first dimension of Mnemora (2026-11-07).
		return TEXT("/Game/Afterform/Maps/L_ELArchive");
	case 4:
		// The first dimension of Nar-Kael (2026-11-08).
		return TEXT("/Game/Afterform/Maps/L_ELEntropy");
	case 5:
		// The second dimension of Mnemora (2026-11-08).
		return TEXT("/Game/Afterform/Maps/L_ELRiver");
	case 9:
		// The finale (GDD 26.4).
		return TEXT("/Game/Afterform/Maps/L_ELHeart");
	default:
		// The Forge as a dimension of its own since 2026-11-07 (L_ELTestArena stays the testers' arena).
		return TEXT("/Game/Afterform/Maps/L_ELForge");
	}
}

FText ELAbyssGenerator::GetDimensionName(int32 Dimension)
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

EELPortalWorld ELAbyssGenerator::GetDimensionWorld(int32 Dimension)
{
	return Dimension == ArchiveDimension || Dimension == RiverDimension ? EELPortalWorld::Mnemora : Dimension == EntropyDimension ? EELPortalWorld::NarKael : EELPortalWorld::Eydora;
}

FText ELAbyssGenerator::GetWorldName(EELPortalWorld World)
{
	switch (World)
	{
	case EELPortalWorld::Mnemora:
		return NSLOCTEXT("Afterform", "WorldMnemora", "Mnemora");
	case EELPortalWorld::NarKael:
		return NSLOCTEXT("Afterform", "WorldNarKael", "Nar-Kael");
	default:
		return NSLOCTEXT("Afterform", "WorldEydora", "Eydora");
	}
}

FText ELAbyssGenerator::GetTypeName(EELPortalType Type)
{
	switch (Type)
	{
	case EELPortalType::Elite:
		return NSLOCTEXT("Afterform", "PortalElite", "Elite");
	case EELPortalType::Merchant:
		return NSLOCTEXT("Afterform", "PortalMerchant", "Merchant");
	case EELPortalType::Treasure:
		return NSLOCTEXT("Afterform", "PortalTreasure", "Treasure");
	case EELPortalType::Event:
		return NSLOCTEXT("Afterform", "PortalEvent", "Event");
	case EELPortalType::Cursed:
		return NSLOCTEXT("Afterform", "PortalCursed", "Cursed");
	case EELPortalType::Broken:
		return NSLOCTEXT("Afterform", "PortalBroken", "Broken");
	case EELPortalType::Unstable:
		return NSLOCTEXT("Afterform", "PortalUnstable", "Unstable");
	default:
		return NSLOCTEXT("Afterform", "PortalNormal", "Combat");
	}
}

FText ELAbyssGenerator::GetTypeEffect(EELPortalType Type)
{
	// Portals with meaning (owner, 2026-11-08): every scenario changes its dimension in a way the card can promise.
	switch (Type)
	{
	case EELPortalType::Elite:
		return NSLOCTEXT("Afterform", "PortalEffectElite", "Enemies: health x1.5, blows +25%; richer artifacts");
	case EELPortalType::Merchant:
		return NSLOCTEXT("Afterform", "PortalEffectMerchant", "Shop: prices -30%, a fourth artifact");
	case EELPortalType::Treasure:
		return NSLOCTEXT("Afterform", "PortalEffectTreasure", "Echoes x1.5, one more artifact to choose");
	case EELPortalType::Event:
		return NSLOCTEXT("Afterform", "PortalEffectEvent", "A fallen obelisk: raise it for a gift");
	case EELPortalType::Cursed:
		return NSLOCTEXT("Afterform", "PortalEffectCursed", "Blood Debt: blows +20%, healing halved; rich reward");
	case EELPortalType::Unstable:
		return NSLOCTEXT("Afterform", "PortalEffectUnstable", "A rule of Nar-Kael holds the whole dimension");
	default:
		return FText::GetEmpty();
	}
}

TArray<FVector2D> ELAbyssGenerator::MakePortalOutline(EELPortalType Type, int32 Seed)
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
	case EELPortalType::Elite:
		return Polygon(4, 45.0f);
	case EELPortalType::Merchant:
		return Polygon(3, 90.0f);
	case EELPortalType::Event:
		return Polygon(4, 90.0f);
	case EELPortalType::Treasure:
	{
		TArray<FVector2D> Points = Polygon(10, 90.0f);
		for (int32 Index = 1; Index < Points.Num(); Index += 2)
		{
			Points[Index] *= 0.45f;
		}
		return Points;
	}
	case EELPortalType::Cursed:
	{
		TArray<FVector2D> Points = Polygon(24, 0.0f);
		for (int32 Index = 1; Index < Points.Num(); Index += 2)
		{
			Points[Index] *= 1.2f;
		}
		return Points;
	}
	case EELPortalType::Unstable:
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

bool ELAbyssGenerator::HasOutlineSegment(EELPortalType Type, int32 Seed, int32 Segment)
{
	if (Type != EELPortalType::Broken)
	{
		return true;
	}
	// Same answer for the same segment on every machine.
	FRandomStream Random(Seed + Segment * 7919);
	return Random.FRand() > 0.35f;
}
