#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/Types_AF.h"
#include "TerraceField_AF.generated.h"

struct FBossPhase_AF;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/** What the top of one platform of the terrace field shows. */
UENUM()
enum class ETerraceMark_AF : uint8
{
	/** Plain sandstone. */
	None,

	/** A true step: a steady cold-cyan top - safe to stand on. */
	TrueStep,

	/** A false step: a flickering violet top - it strikes when the warning ends. */
	FalseStep,

	/** Striking now: red for a moment. */
	Struck,

	/** About to rise or sink a level: a pulsing amber top. */
	Shifting,

	/** Part of the true path to the boss: steady cyan. */
	TruePath,

	/** Part of a false path: the same cyan, but flickering and breaking up - it strikes. */
	FalsePath
};

/**
 * The terraces of the Architect of False Steps (GDD 15.9: a builder of terraces that raises and lowers platforms, creates
 * dangerous angles and changes engagement range). A grid of square sandstone platforms at three heights, laid on the
 * ground near the boss: columns along X, rows along Y (the last row borders the boss). Every cycle the field marks some
 * platforms (false steps, platforms about to move, true and false paths), then the marks strike or the platforms move.
 * The server decides; levels and marks replicate and every machine moves and paints its own platforms (with collision).
 */
UCLASS()
class AFTERFORM_API ATerraceField_AF : public AActor
{
	GENERATED_BODY()

public:
	ATerraceField_AF();

	/** Grid size, the width of a platform and the height of one level, in cm. */
	static constexpr int32 Columns = 5;
	static constexpr int32 Rows = 4;
	static constexpr float CellSize = 1500.0f;
	static constexpr float StepHeight = 300.0f;
	static constexpr int32 MaxLevel = 2;

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: takes the rules of a boss phase (mode, timing, counts, damage) and starts a new cycle. */
	void Configure(const FBossPhase_AF& Phase);

	/** Server: starts the next cycle at once (tests, phase change). */
	void StartCycle();

	/** Platform index of a column and a row. */
	static int32 CellIndex(int32 Column, int32 Row) { return Row * Columns + Column; }

	/** Platform under a world location (feet, on or near its top), or INDEX_NONE. */
	int32 GetCellAt(const FVector& Location) const;

	/** World position of the middle of a platform's top (at its target level). */
	FVector GetCellTop(int32 Cell) const;

	/** Height level (0..2) of a platform, and what its top shows. */
	int32 GetLevel(int32 Cell) const;
	ETerraceMark_AF GetMark(int32 Cell) const;

	/** Mode of the current phase. */
	ETerraceMode_AF GetMode() const { return Mode; }

	/** True Path: the platform at the end of the true path (the row next to the boss), or INDEX_NONE. */
	int32 GetTruePathEnd() const;

	/** Seconds left of the current warning (0 once it struck). */
	float GetWarningLeft() const { return FMath::Max(WarningTime - CycleTime, 0.0f); }

protected:
	virtual void BeginPlay() override;

	/** Every machine: creates the platform blocks (with collision) and their glowing tops. */
	void BuildMeshes();

	/** Every machine: moves the platforms toward their levels (one level per second) and paints the tops. */
	void UpdateMeshes(float DeltaSeconds);

	/** Levels of the platforms 0..2 (replicated). */
	UPROPERTY(Replicated)
	TArray<uint8> Levels;

	/** What every platform's top shows (replicated). */
	UPROPERTY(Replicated)
	TArray<ETerraceMark_AF> Marks;

	/** Mode of the current phase (replicated for the HUD). */
	UPROPERTY(Replicated)
	ETerraceMode_AF Mode = ETerraceMode_AF::None;

	/** Platform blocks (collision, sandstone) and their tops (no collision, colored by the mark). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> BlockMeshes;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> TopMeshes;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> TopMaterials;

	/** Height each platform's top shows now on this machine (it follows the level smoothly). */
	TArray<float> ShownHeights;

private:
	/** Server: the warning is over - false marks strike the heroes on them, moving platforms take their new level. */
	void Resolve();

	/** Server: hurts a hero standing on a struck platform (unblockable; a dodge at that moment avoids it). */
	void StrikeHero(class AHeroCharacter_AF* Hero) const;

	/** Rules taken from the phase. */
	float Interval = 7.0f;
	float WarningTime = 2.0f;
	int32 FalseMarks = 3;
	int32 Shifts = 0;
	float Damage = 14.0f;
	float Distortion = 40.0f;

	/** Seconds since the current cycle started, and whether its warning has already resolved. */
	float CycleTime = 0.0f;
	bool bResolved = false;

	/** Fracture: the platforms that move this cycle and their next levels. */
	TArray<int32> PendingShifts;
	TArray<uint8> PendingLevels;

	/** True Path: the column of the true path this cycle. */
	int32 TruePathColumn = INDEX_NONE;

	/** True once Configure ran (the server only runs cycles after it). */
	bool bConfigured = false;
};
