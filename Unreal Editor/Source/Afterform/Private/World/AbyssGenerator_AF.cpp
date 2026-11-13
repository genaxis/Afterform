#include "World/AbyssGenerator_AF.h"

#include "Math/RandomStream.h"

namespace AbyssRules_AF
{
	/** Radius of the walkable field of blocks, in cells (5 m each): about 320 m. */
	static constexpr int32 FieldRadius = 64;

	/** Half width of the landing block in cells: 7 x 7 cells, 35 m across. */
	static constexpr int32 LandingHalf = 3;

	/** A portal stands on its own 3 x 3 block (15 m), so the 14 m portal fits it. */
	static constexpr int32 PortalHalf = 1;

	/** Portals: how many, how close to the landing and to each other (cells). */
	static constexpr int32 MinPortals = 11;
	static constexpr int32 MaxPortals = 15;
	static constexpr int32 PortalNearCells = 12;
	static constexpr int32 PortalSpacingCells = 10;

	/** Height steps between a block and the one it is reached from (cm): a hero climbs 3.5 m, and the same 3.5 m back up (the hills are higher since 2026-11-09). */
	static constexpr float MaxStepUp = 350.0f;
	static constexpr float MaxStepDown = 350.0f;

	/**
	 * The land of the field: hills and valleys of about +-30 m over about 150 m, and each block's own jitter. Raised tables (mesas,
	 * MesaHeight more where the second noise is high) stand between the landing and the portals (owner, 2026-11-09, fourth round:
	 * heights, so the player really looks for the portals). The growth from the landing still keeps every step within a climb.
	 */
	static constexpr float HillHeight = 3000.0f;
	static constexpr float HillCells = 30.0f;
	static constexpr float BlockJitter = 320.0f;
	static constexpr float MesaHeight = 3200.0f;
	static constexpr float MesaCells = 22.0f;

	/**
	 * A block is a stone, not a column (owner, 2026-11-09, fourth round): its height is about its width (ThicknessPerWidth of the
	 * larger side, jittered by ThicknessJitter), never under MinThickness or over MaxThickness (cm). Its sides differ at most x2.
	 */
	static constexpr float ThicknessPerWidth = 1.1f;
	static constexpr float ThicknessJitter = 0.35f;
	static constexpr float MinThickness = 700.0f;
	static constexpr float MaxThickness = 2600.0f;

	/** Thickness of a block whose larger side is Cells long. */
	static float MakeThickness(int32 Cells, FRandomStream& Random)
	{
		const float Width = Cells * 500.0f * ThicknessPerWidth;
		return FMath::Clamp(Width * (1.0f + Random.FRandRange(-ThicknessJitter, ThicknessJitter)), MinThickness, MaxThickness);
	}

	/** Share of the field left empty: a few holes into the dark. */
	static constexpr float HoleChance = 0.03f;

	/** Odds of the scenarios of the extra portals (2026-11-09: many portals); the torn one grows with Instability. */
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

	/** Smooth value noise in -1..1 over the grid (the hills of the field); the same everywhere for one seed. */
	static float Noise(int32 Seed, float X, float Y)
	{
		const auto Corner = [Seed](int32 CX, int32 CY)
		{
			uint32 Hash = uint32(CX) * 73856093u ^ uint32(CY) * 19349663u ^ uint32(Seed) * 83492791u;
			Hash = (Hash ^ (Hash >> 13)) * 1274126177u;
			return float(Hash & 0xFFFF) / 32767.5f - 1.0f;
		};
		const auto Octave = [&Corner](float PX, float PY)
		{
			const int32 X0 = FMath::FloorToInt(PX);
			const int32 Y0 = FMath::FloorToInt(PY);
			const float TX = FMath::SmoothStep(0.0f, 1.0f, PX - X0);
			const float TY = FMath::SmoothStep(0.0f, 1.0f, PY - Y0);
			return FMath::Lerp(FMath::Lerp(Corner(X0, Y0), Corner(X0 + 1, Y0), TX), FMath::Lerp(Corner(X0, Y0 + 1), Corner(X0 + 1, Y0 + 1), TX), TY);
		};
		return Octave(X / HillCells, Y / HillCells) * 0.7f + Octave(X / (HillCells * 0.4f) + 17.0f, Y / (HillCells * 0.4f) + 5.0f) * 0.3f;
	}

	/** Height of the land at a cell (cm, not yet lowered to the landing): the hills, and a mesa where the second noise is high. */
	static float Land(int32 Seed, float X, float Y)
	{
		// A mesa rises with steep but climbable sides (the growth of the field turns them into stairs).
		const float Mesa = FMath::SmoothStep(0.15f, 0.4f, Noise(Seed * 31 + 7, X * HillCells / MesaCells, Y * HillCells / MesaCells));
		return Noise(Seed, X, Y) * HillHeight + Mesa * MesaHeight;
	}

	/** Far blocks: one in twelve drifts this far up and down (cm). */
	static constexpr float DriftReach = 900.0f;

	/** Hanging cubes of one square, their sizes (m), circles and ways up and down (cm), and how high over the ground they go. */
	static constexpr int32 MinFloaters = 3;
	static constexpr int32 MaxFloaters = 5;
	static constexpr float FloaterClearance = 900.0f;
	static constexpr float FloaterSky = 34000.0f;

	/** What stands on a block of the field and how tall it is (cm): a portal on its base and on the landing (the way home). */
	static constexpr float PortalRoom = 1700.0f;
}

FTransform FAbyssTower_AF::GetTransform(float Time) const
{
	const float Lift = Drift > 0.0f ? FMath::Sin(Time * Rate + Phase) * Drift : 0.0f;
	return FTransform(FRotator::ZeroRotator, FVector(Center.X, Center.Y, (Top + Bottom) * 0.5f + Lift), FVector(HalfSize.X / 50.0f, HalfSize.Y / 50.0f, (Top - Bottom) / 100.0f));
}

FTransform FAbyssFloater_AF::GetTransform(float Time) const
{
	const float Angle = Phase + Time * 2.0f * PI / Period;
	const FVector Where = Home + FVector(FMath::Cos(Angle) * Orbit, FMath::Sin(Angle) * Orbit, FMath::Sin(Angle * 1.7f + Phase) * Bob);
	return FTransform(FRotator(0.0f, Yaw + Time * 360.0f / (Period * 1.5f), 0.0f), Where, HalfSize / 50.0f);
}

FIntPoint AbyssGenerator_AF::GetChunkAt(const FVector2D& Where)
{
	// A square holds the cells Chunk * ChunkCells .. + ChunkCells - 1; a cell's middle is at Cell * CellSize.
	return FIntPoint(FMath::FloorToInt((Where.X / CellSize + 0.5f) / ChunkCells), FMath::FloorToInt((Where.Y / CellSize + 0.5f) / ChunkCells));
}

float AbyssGenerator_AF::GetLandHeight(int32 Seed, const FVector2D& Where)
{
	return AbyssRules_AF::Land(Seed, Where.X / CellSize, Where.Y / CellSize) - AbyssRules_AF::Land(Seed, 0.0f, 0.0f);
}

FAbyssChunk_AF AbyssGenerator_AF::BuildChunk(const FAbyssLayout_AF& Field, const FIntPoint& Chunk)
{
	using namespace AbyssRules_AF;

	FAbyssChunk_AF Result;
	const int32 Seed = Field.Seed;
	FRandomStream Random(int32(HashCombine(HashCombine(GetTypeHash(Seed), GetTypeHash(Chunk.X)), GetTypeHash(Chunk.Y))));
	Result.Look = Random.RandHelper(FloaterLooks);
	const FIntPoint FirstCell(Chunk.X * ChunkCells, Chunk.Y * ChunkCells);

	// The blocks: one to each 3 x 3 cells, as large as its place or smaller, so no two touch. Mostly large: from above the
	// far field reads as one broken ground, not as scattered cubes (owner, 2026-11-12).
	const int32 Sides[] = { 1, 2, 2, 3, 3, 3 };
	for (int32 GridY = 0; GridY < ChunkCells / 3; ++GridY)
	{
		for (int32 GridX = 0; GridX < ChunkCells / 3; ++GridX)
		{
			// Every draw is made for every place, so a block never depends on whether its neighbor was left out.
			const int32 Side = Sides[Random.RandHelper(UE_ARRAY_COUNT(Sides))];
			const int32 Other = FMath::Clamp(Side + Random.RandRange(-1, 1), 1, 3);
			const float Lift = Random.FRandRange(-600.0f, 900.0f);
			const float Thickness = MakeThickness(FMath::Max(Side, Other), Random);
			const bool bDrifts = Random.FRand() < 1.0f / 12.0f;
			const float Phase = Random.FRandRange(0.0f, 2.0f * PI);
			const float Rate = Random.FRandRange(0.12f, 0.17f);
			const bool bEmpty = Random.FRand() > 0.92f;

			const FIntPoint Cell = FirstCell + FIntPoint(GridX * 3 + 1, GridY * 3 + 1);
			if (bEmpty || Cell.X * Cell.X + Cell.Y * Cell.Y <= FMath::Square(FieldRadius + 2))
			{
				continue;
			}
			FAbyssTower_AF Tower;
			Tower.Center = CellToWorld(Cell);
			Tower.HalfSize = FVector2D(Side, Other) * CellSize * 0.5f;
			Tower.Top = GetLandHeight(Seed, Tower.Center) + Lift;
			Tower.Bottom = Tower.Top - Thickness;
			Tower.Drift = bDrifts ? DriftReach : 0.0f;
			Tower.Phase = Phase;
			Tower.Rate = Rate;
			Result.Blocks.Add(Tower);
		}
	}

	// The cubes in the air. Each keeps to its own round patch of this square, so no two meet; and each flies above everything
	// that stands under its patch (the blocks of the field with their portals, the far blocks at the top of their drift).
	const FVector2D Low = CellToWorld(FirstCell) - FVector2D(CellSize * 0.5f);
	const int32 Count = Random.RandRange(MinFloaters, MaxFloaters);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FAbyssFloater_AF Floater;
		const float Size = Random.FRandRange(2.0f, 9.0f) * 100.0f;
		Floater.HalfSize = FVector(Size, Size * Random.FRandRange(0.6f, 1.0f), Size * Random.FRandRange(0.45f, 0.8f)) * 0.5f;
		Floater.Orbit = Random.FRandRange(300.0f, 1100.0f);
		Floater.Bob = Random.FRandRange(200.0f, 700.0f);
		Floater.Phase = Random.FRandRange(0.0f, 2.0f * PI);
		Floater.Period = Random.FRandRange(70.0f, 160.0f) * (Random.FRand() < 0.5f ? 1.0f : -1.0f);
		Floater.Yaw = Random.FRandRange(0.0f, 360.0f);
		const float High = FMath::Square(Random.FRand());
		const float Reach = Floater.GetReach() + 60.0f;

		bool bPlaced = false;
		FVector2D Where = FVector2D::ZeroVector;
		for (int32 Try = 0; Try < 10 && !bPlaced; ++Try)
		{
			Where = Low + FVector2D(Random.FRandRange(Reach, ChunkSize - Reach), Random.FRandRange(Reach, ChunkSize - Reach));
			bPlaced = true;
			for (const FAbyssFloater_AF& Other : Result.Floaters)
			{
				bPlaced &= FVector2D::Distance(Where, FVector2D(Other.Home)) > Reach + Other.GetReach() + 60.0f;
			}
		}
		if (!bPlaced)
		{
			continue;
		}

		// The highest thing under the patch.
		float Ceiling = GetLandHeight(Seed, Where);
		for (const FAbyssTower_AF& Tower : Result.Blocks)
		{
			if (FMath::Abs(Tower.Center.X - Where.X) <= Reach + Tower.HalfSize.X && FMath::Abs(Tower.Center.Y - Where.Y) <= Reach + Tower.HalfSize.Y)
			{
				Ceiling = FMath::Max(Ceiling, Tower.Top + Tower.Drift);
			}
		}
		const FIntPoint From(FMath::FloorToInt((Where.X - Reach) / CellSize + 0.5f), FMath::FloorToInt((Where.Y - Reach) / CellSize + 0.5f));
		const FIntPoint To(FMath::FloorToInt((Where.X + Reach) / CellSize + 0.5f), FMath::FloorToInt((Where.Y + Reach) / CellSize + 0.5f));
		for (int32 CellY = From.Y; CellY <= To.Y; ++CellY)
		{
			for (int32 CellX = From.X; CellX <= To.X; ++CellX)
			{
				if (const int32* Found = Field.CellBlocks.Find(FIntPoint(CellX, CellY)))
				{
					const FAbyssBlock_AF& Block = Field.Blocks[*Found];
					Ceiling = FMath::Max(Ceiling, Block.Top + (Block.Kind == FAbyssBlock_AF::Field ? 0.0f : PortalRoom));
				}
			}
		}
		Floater.Home = FVector(Where.X, Where.Y, Ceiling + FloaterClearance + Floater.Bob + Floater.HalfSize.Z + High * FloaterSky);
		Result.Floaters.Add(Floater);
	}
	return Result;
}

FVector2D AbyssGenerator_AF::CellToWorld(const FIntPoint& Cell)
{
	return FVector2D(Cell) * CellSize;
}

FVector2D FAbyssBlock_AF::GetCenter() const
{
	return (FVector2D(Min) + FVector2D(Size - FIntPoint(1, 1)) * 0.5f) * AbyssGenerator_AF::CellSize;
}

FVector2D FAbyssBlock_AF::GetHalfSize() const
{
	return FVector2D(Size) * AbyssGenerator_AF::CellSize * 0.5f;
}

int32 FAbyssLayout_AF::FindBlockAt(const FVector2D& Where) const
{
	const FIntPoint Cell(FMath::RoundToInt(Where.X / AbyssGenerator_AF::CellSize), FMath::RoundToInt(Where.Y / AbyssGenerator_AF::CellSize));
	const int32* Found = CellBlocks.Find(Cell);
	return Found ? *Found : INDEX_NONE;
}

FAbyssLayout_AF AbyssGenerator_AF::Build(int32 Seed, float Instability)
{
	using namespace AbyssRules_AF;

	FRandomStream Random(Seed);
	FAbyssLayout_AF Layout;
	Layout.Seed = Seed;

	// The portals (2026-11-09: many of them): the three worlds always, then a crowd of every scenario.
	TArray<FPortalSpec_AF> Specs;
	Specs.Add(MakeSpec(EPortalWorld_AF::Eydora, EPortalType_AF::Normal, Random));
	Specs.Add(MakeSpec(EPortalWorld_AF::Mnemora, EPortalType_AF::Normal, Random));
	Specs.Add(MakeSpec(EPortalWorld_AF::NarKael, EPortalType_AF::Normal, Random));
	const EPortalWorld_AF AnyWorld[] = { EPortalWorld_AF::Eydora, EPortalWorld_AF::Mnemora, EPortalWorld_AF::NarKael };
	const EPortalType_AF Kinds[] = { EPortalType_AF::Normal, EPortalType_AF::Normal, EPortalType_AF::Normal, EPortalType_AF::Elite, EPortalType_AF::Elite,
		EPortalType_AF::Merchant, EPortalType_AF::Treasure, EPortalType_AF::Event, EPortalType_AF::Cursed };
	const int32 Count = Random.RandRange(MinPortals, MaxPortals);
	const float Torn = Instability >= RiskyInstability ? DamagedChanceRisky : DamagedChance;
	while (Specs.Num() < Count)
	{
		const EPortalWorld_AF World = AnyWorld[Random.RandHelper(3)];
		const EPortalType_AF Type = Random.FRand() < Torn * 0.4f ? EPortalType_AF::Unstable : Kinds[Random.RandHelper(UE_ARRAY_COUNT(Kinds))];
		Specs.Add(MakeSpec(World, Type, Random));
	}
	for (int32 Index = Specs.Num() - 1; Index > 0; --Index)
	{
		Specs.Swap(Index, Random.RandHelper(Index + 1));
	}

	// Where they stand: spread over the field, never close to each other, each facing the landing.
	TArray<FIntPoint> PortalCells;
	for (int32 Index = 0; Index < Specs.Num(); ++Index)
	{
		for (int32 Try = 0; Try < 60; ++Try)
		{
			const float Angle = Random.FRandRange(0.0f, 2.0f * PI);
			const float Reach = FMath::Sqrt(Random.FRandRange(float(PortalNearCells * PortalNearCells), float(FMath::Square(FieldRadius - 6))));
			const FIntPoint Cell(FMath::RoundToInt(FMath::Cos(Angle) * Reach), FMath::RoundToInt(FMath::Sin(Angle) * Reach));
			bool bFree = true;
			for (const FIntPoint& Other : PortalCells)
			{
				bFree &= (Other - Cell).Size() >= PortalSpacingCells;
			}
			if (bFree)
			{
				PortalCells.Add(Cell);
				FAbyssPortalSite_AF Site;
				Site.Spec = Specs[Index];
				Site.Location = CellToWorld(Cell);
				Site.Yaw = FMath::RadiansToDegrees(FMath::Atan2(-float(Cell.Y), -float(Cell.X)));
				Layout.Portals.Add(Site);
				break;
			}
		}
	}

	// The field: blocks packed edge to edge, the landing first, then the portal blocks, then everything else.
	const auto AddBlock = [&Layout](const FIntPoint& Min, const FIntPoint& Size, uint8 Kind)
	{
		FAbyssBlock_AF Block;
		Block.Min = Min;
		Block.Size = Size;
		Block.Kind = Kind;
		const int32 Index = Layout.Blocks.Add(Block);
		for (int32 Y = 0; Y < Size.Y; ++Y)
		{
			for (int32 X = 0; X < Size.X; ++X)
			{
				Layout.CellBlocks.Add(Min + FIntPoint(X, Y), Index);
			}
		}
		return Index;
	};
	const auto IsFree = [&Layout](const FIntPoint& Min, const FIntPoint& Size, const TSet<FIntPoint>& Holes)
	{
		for (int32 Y = 0; Y < Size.Y; ++Y)
		{
			for (int32 X = 0; X < Size.X; ++X)
			{
				const FIntPoint Cell = Min + FIntPoint(X, Y);
				if (Layout.CellBlocks.Contains(Cell) || Holes.Contains(Cell) || Cell.X * Cell.X + Cell.Y * Cell.Y > FieldRadius * FieldRadius)
				{
					return false;
				}
			}
		}
		return true;
	};
	AddBlock(FIntPoint(-LandingHalf, -LandingHalf), FIntPoint(LandingHalf * 2 + 1, LandingHalf * 2 + 1), FAbyssBlock_AF::Landing);
	for (int32 Index = 0; Index < Layout.Portals.Num(); ++Index)
	{
		Layout.Portals[Index].Block = AddBlock(PortalCells[Index] - FIntPoint(PortalHalf, PortalHalf), FIntPoint(PortalHalf * 2 + 1, PortalHalf * 2 + 1), FAbyssBlock_AF::PortalBase);
	}
	TArray<FIntPoint> Order;
	for (int32 Y = -FieldRadius; Y <= FieldRadius; ++Y)
	{
		for (int32 X = -FieldRadius; X <= FieldRadius; ++X)
		{
			if (X * X + Y * Y <= FieldRadius * FieldRadius)
			{
				Order.Add(FIntPoint(X, Y));
			}
		}
	}
	for (int32 Index = Order.Num() - 1; Index > 0; --Index)
	{
		Order.Swap(Index, Random.RandHelper(Index + 1));
	}
	TSet<FIntPoint> Holes;
	const int32 Sizes[] = { 1, 2, 2, 2, 3, 3 };
	for (const FIntPoint& Cell : Order)
	{
		if (Layout.CellBlocks.Contains(Cell) || Holes.Contains(Cell))
		{
			continue;
		}
		if (Cell.Size() > LandingHalf + 8 && Random.FRand() < HoleChance)
		{
			Holes.Add(Cell);
			continue;
		}
		// One side drawn, the other within one cell of it: squares and short slabs, no long bars.
		const int32 Side = Sizes[Random.RandHelper(UE_ARRAY_COUNT(Sizes))];
		FIntPoint Size(Side, FMath::Clamp(Side + Random.RandRange(-1, 1), 1, 3));
		if (Random.FRand() < 0.5f)
		{
			Size = FIntPoint(Size.Y, Size.X);
		}
		while (!IsFree(Cell, Size, Holes) && (Size.X > 1 || Size.Y > 1))
		{
			Size = Size.X >= Size.Y ? FIntPoint(Size.X - 1, Size.Y) : FIntPoint(Size.X, Size.Y - 1);
		}
		if (IsFree(Cell, Size, Holes))
		{
			AddBlock(Cell, Size, FAbyssBlock_AF::Field);
		}
	}

	// Heights: grown out from the landing so every block is reached from the one before it within a hero's climb; the hills of
	// the noise pull the heights, each block adds its own jitter.
	const auto Target = [Seed](const FVector2D& Where)
	{
		return GetLandHeight(Seed, Where);
	};
	TArray<bool> Done;
	Done.Init(false, Layout.Blocks.Num());
	TArray<int32> Queue = { 0 };
	Layout.Blocks[0].Top = 0.0f;
	Done[0] = true;
	for (int32 Head = 0; Head < Queue.Num(); ++Head)
	{
		const FAbyssBlock_AF Parent = Layout.Blocks[Queue[Head]];
		TArray<int32> Next;
		for (int32 X = -1; X <= Parent.Size.X; ++X)
		{
			for (int32 Y = -1; Y <= Parent.Size.Y; ++Y)
			{
				const bool bEdge = (X == -1 || X == Parent.Size.X) != (Y == -1 || Y == Parent.Size.Y);
				const int32* Found = bEdge ? Layout.CellBlocks.Find(Parent.Min + FIntPoint(X, Y)) : nullptr;
				if (Found && !Done[*Found])
				{
					Next.AddUnique(*Found);
				}
			}
		}
		for (const int32 Child : Next)
		{
			FAbyssBlock_AF& Block = Layout.Blocks[Child];
			const float Wanted = Target(Block.GetCenter()) + Random.FRandRange(-BlockJitter, BlockJitter);
			Block.Top = FMath::GridSnap(FMath::Clamp(Wanted, Parent.Top - MaxStepDown, Parent.Top + MaxStepUp), 50.0f);
			Block.Parent = Queue[Head];
			Done[Child] = true;
			Queue.Add(Child);
		}
	}
	for (int32 Index = 0; Index < Layout.Blocks.Num(); ++Index)
	{
		FAbyssBlock_AF& Block = Layout.Blocks[Index];
		if (!Done[Index])
		{
			Block.Top = FMath::GridSnap(Target(Block.GetCenter()), 50.0f);
		}
		Block.Bottom = Block.Top - MakeThickness(FMath::Max(Block.Size.X, Block.Size.Y), Random);
	}
	for (FAbyssPortalSite_AF& Site : Layout.Portals)
	{
		Site.Height = Layout.Blocks[Site.Block].Top;
	}

	// Beyond the field the far blocks go on without end: BuildChunk makes them square by square (owner, 2026-11-12).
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
