#pragma once

#include "CoreMinimal.h"
#include "World/AbyssTypes_AF.h"

/** Portal placed on a block of the Abyss. */
struct FAbyssPortalSite_AF
{
	/** What the portal promises. */
	FPortalSpec_AF Spec;

	/** Foot of the portal in cm (the middle of its block). */
	FVector2D Location = FVector2D::ZeroVector;

	/** Height of the top of its block in cm. */
	float Height = 0.0f;

	/** Yaw of the portal: it faces the landing block. */
	float Yaw = 0.0f;

	/** Index of its block in FAbyssLayout_AF::Blocks. */
	int32 Block = INDEX_NONE;
};

/** One stone block of the field (2026-11-09): a column of cells with a flat top a hero walks on. */
struct FAbyssBlock_AF
{
	/** Kinds of blocks: the landing, a portal's base, the rest of the field. */
	static constexpr uint8 Field = 0;
	static constexpr uint8 Landing = 1;
	static constexpr uint8 PortalBase = 2;

	/** First cell (the lowest X and Y) and the size in cells. */
	FIntPoint Min = FIntPoint::ZeroValue;
	FIntPoint Size = FIntPoint(1, 1);

	/** Heights of the top and the bottom in cm (the landing's top is 0). */
	float Top = 0.0f;
	float Bottom = -10000.0f;

	/** One of the kinds above. */
	uint8 Kind = Field;

	/** The block it was reached from when the heights were grown (within a hero's climb); INDEX_NONE for the landing. */
	int32 Parent = INDEX_NONE;

	/** Middle in cm. */
	AFTERFORM_API FVector2D GetCenter() const;

	/** Half of its width along X and Y in cm. */
	AFTERFORM_API FVector2D GetHalfSize() const;
};

/** A block of the far field: walkable like the field (owner, 2026-11-09: every block that stands still can be stood on), only farther from the portals. */
struct FAbyssTower_AF
{
	/** Middle in cm. */
	FVector2D Center = FVector2D::ZeroVector;

	/** Half width along X and Y in cm. */
	FVector2D HalfSize = FVector2D::ZeroVector;

	/** Height of its top in cm. */
	float Top = 0.0f;

	/** Height of its bottom in cm. */
	float Bottom = 0.0f;

	/** How far it drifts up and down from its place (cm); 0 = it stands still. One far block in twelve drifts. */
	float Drift = 0.0f;

	/** Where in its drift it is at time 0 (radians), and how fast it goes (radians a second). */
	float Phase = 0.0f;
	float Rate = 0.0f;

	/** Its place at a moment of the shared clock (the scale is in units of the 100 cm cube). */
	AFTERFORM_API FTransform GetTransform(float Time) const;
};

/**
 * A cube that hangs in the air of the Abyss (owner, 2026-11-12: everywhere, not only near the middle; they move, and pass
 * through nothing). It goes round a small circle and up and down, slower than a walk, and turns only around the vertical.
 * Its whole path lies above everything that stands under it, and apart from the paths of the other cubes.
 */
struct FAbyssFloater_AF
{
	/** Middle of its path in cm. */
	FVector Home = FVector::ZeroVector;

	/** Half of its size in cm. */
	FVector HalfSize = FVector(100.0f);

	/** Radius of its circle and half of its way up and down (cm). */
	float Orbit = 0.0f;
	float Bob = 0.0f;

	/** Where on its path it is at time 0 (radians), and seconds for one circle. */
	float Phase = 0.0f;
	float Period = 100.0f;

	/** Its turn at time 0 (degrees). */
	float Yaw = 0.0f;

	/** Its place at a moment of the shared clock. */
	AFTERFORM_API FTransform GetTransform(float Time) const;

	/** Farthest any of its points gets from Home on the ground plane (cm). */
	float GetReach() const { return Orbit + FVector2D(HalfSize.X, HalfSize.Y).Size(); }
};

/** One square of the endless far field (owner, 2026-11-12: the Abyss has no end): its blocks and the cubes in its air. */
struct FAbyssChunk_AF
{
	/** The blocks of the far field in this square; none where the walkable field of the portals lies. */
	TArray<FAbyssTower_AF> Blocks;

	/** The cubes that hang over this square. */
	TArray<FAbyssFloater_AF> Floaters;

	/** Which of the looks its cubes wear (0..FloaterLooks - 1). */
	int32 Look = 0;
};

/**
 * The data step of the Abyss (GDD 10.1, 10.2): same seed, same place. No world and no actors here, so every machine in co-op
 * builds the same field from the seed alone, and a test can check hundreds of seeds. Since 2026-11-09 the Abyss is a field of
 * stone blocks of different heights packed edge to edge, walked on from top to top, with many portals on blocks of their own.
 */
struct FAbyssLayout_AF
{
	/** The walkable blocks, the landing first, then the portal bases. */
	TArray<FAbyssBlock_AF> Blocks;

	/** Cell -> index of the block that covers it. */
	TMap<FIntPoint, int32> CellBlocks;

	/** The portals of the field. */
	TArray<FAbyssPortalSite_AF> Portals;

	/** Middle of the landing block in cm. */
	FVector2D LandingCenter = FVector2D::ZeroVector;

	/** The seed it was built from: the endless far field around it comes from the same seed, square by square. */
	int32 Seed = 0;

	/** The block under a point (cm), or INDEX_NONE over a hole or outside the field. */
	AFTERFORM_API int32 FindBlockAt(const FVector2D& Where) const;
};

namespace AbyssGenerator_AF
{
	/** Size of a grid cell in cm: 50 voxels at the scale of GDD 5.6. */
	static constexpr float CellSize = 500.0f;


	/**
	 * Number of dimensions an attempt can draw: 0-2 of Eydora, 3 = the Archive of the Nameless and 5 = the River of Captured
	 * Faces (Mnemora), 4 = the Entropy Engine (Nar-Kael). The Heart of the Rift (HeartDimension) stands apart: no draw reaches it.
	 */
	static constexpr int32 DimensionCount = 6;

	/** Number of Eydora's dimensions (the first ones of the list). */
	static constexpr int32 EydoraDimensions = 3;

	/** The dimension of Mnemora that exists as a map (the Archive of the Nameless). */
	static constexpr int32 ArchiveDimension = 3;

	/** The dimension of Nar-Kael that exists as a map (the Entropy Engine). */
	static constexpr int32 EntropyDimension = 4;

	/** The second dimension of Mnemora (the River of Captured Faces, 2026-11-08). */
	static constexpr int32 RiverDimension = 5;

	/** The Heart of the Rift (GDD 26.4): the finale, entered only from the Interworld. */
	static constexpr int32 HeartDimension = 9;

	/** Instability from which a damaged portal becomes likely (GDD 11.2, 9.8: above "Cracks"). */
	static constexpr float RiskyInstability = 50.0f;

	/** The map of the Abyss: the team falls into it from the Edge and comes back to it after every dimension. */
	static constexpr const TCHAR* AbyssMap = TEXT("/Game/Afterform/Maps/L_Abyss");

	/** Builds the place. Instability shifts the odds of dangerous portals. */
	AFTERFORM_API FAbyssLayout_AF Build(int32 Seed, float Instability);

	/** Side of one square of the endless far field: 24 cells, 120 m. */
	static constexpr int32 ChunkCells = 24;
	static constexpr float ChunkSize = ChunkCells * CellSize;

	/** Number of looks (materials) the hanging cubes have. */
	static constexpr int32 FloaterLooks = 5;

	/** The square a point (cm) lies in. */
	AFTERFORM_API FIntPoint GetChunkAt(const FVector2D& Where);

	/**
	 * One square of the far field, the same on every machine for one seed and built only when someone comes near (the field
	 * has no end, so it is never built whole). Field is the walkable middle: the far blocks leave its ground alone, and the
	 * hanging cubes stay above its blocks and portals.
	 */
	AFTERFORM_API FAbyssChunk_AF BuildChunk(const FAbyssLayout_AF& Field, const FIntPoint& Chunk);

	/** Height of the land of the Abyss at a point (cm): its hills and tables, 0 at the landing. Blocks stand around it. */
	AFTERFORM_API float GetLandHeight(int32 Seed, const FVector2D& Where);

	/** Map of a dimension. */
	AFTERFORM_API FString GetDimensionMap(int32 Dimension);

	/** The world a dimension belongs to (the portal of a "Deeper" exit shows it). */
	AFTERFORM_API EPortalWorld_AF GetDimensionWorld(int32 Dimension);

	/** Name of a dimension for the card. */
	AFTERFORM_API FText GetDimensionName(int32 Dimension);

	/** World of a cell's middle in cm. */
	AFTERFORM_API FVector2D CellToWorld(const FIntPoint& Cell);

	/** Name of a world for the card. */
	AFTERFORM_API FText GetWorldName(EPortalWorld_AF World);

	/** Name of a portal type for the card. */
	AFTERFORM_API FText GetTypeName(EPortalType_AF Type);

	/** What a portal type changes in its dimension, one short line for the card and the goal panel; empty for a plain fight. */
	AFTERFORM_API FText GetTypeEffect(EPortalType_AF Type);

	/** Corners of a portal's outline on a unit circle; X across, Y up. Seed gives broken and torn shapes their damage. */
	AFTERFORM_API TArray<FVector2D> MakePortalOutline(EPortalType_AF Type, int32 Seed);

	/** False for the outline segment that a broken portal is missing. */
	AFTERFORM_API bool HasOutlineSegment(EPortalType_AF Type, int32 Seed, int32 Segment);
}
