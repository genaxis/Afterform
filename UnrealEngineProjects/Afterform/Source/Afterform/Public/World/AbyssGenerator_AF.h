#pragma once

#include "CoreMinimal.h"
#include "World/AbyssTypes_AF.h"

/** Portal placed on an island of the Abyss. */
struct FAbyssPortalSite_AF
{
	/** What the portal promises. */
	FPortalSpec_AF Spec;

	/** Foot of the portal in cm, on the floor (Z = 0). */
	FVector2D Location = FVector2D::ZeroVector;

	/** Yaw of the portal: it faces the landing platform. */
	float Yaw = 0.0f;
};

/**
 * The data step of the Abyss (GDD 10.1, 10.2): same seed, same place. No world and no actors here, so every machine in co-op
 * builds the same floor from the seed alone, and a test can check hundreds of seeds. Floors stand on one grid of cells.
 */
struct FAbyssLayout_AF
{
	/** Walkable cells of the grid, the landing platform first. */
	TArray<FIntPoint> Cells;

	/** Walkable cells on the rim of a platform: they carry the seam material. */
	TSet<FIntPoint> RimCells;

	/** Portals around the landing platform. */
	TArray<FAbyssPortalSite_AF> Portals;

	/** Middle of the landing platform in cm. */
	FVector2D LandingCenter = FVector2D::ZeroVector;
};

namespace AbyssGenerator_AF
{
	/** Size of a grid cell in cm: 50 voxels at the scale of GDD 5.6. */
	static constexpr float CellSize = 500.0f;

	/** Half width of the landing platform in cells. */
	static constexpr int32 LandingHalfCells = 5;

	/** Half width of a portal's island in cells. */
	static constexpr int32 IslandHalfCells = 2;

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

	/** Builds the place. Instability shifts the odds of dangerous portals. */
	AFTERFORM_API FAbyssLayout_AF Build(int32 Seed, float Instability);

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
