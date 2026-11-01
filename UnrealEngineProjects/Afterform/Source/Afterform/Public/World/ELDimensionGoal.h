#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ELDimensionGoal.generated.h"

class UELEnemyData;

/** Where a dimension stands in its cycle (GDD 9.2). */
UENUM(BlueprintType)
enum class EELGoalPhase : uint8
{
	/** The map was opened on its own, without a run: nothing happens. */
	Inactive,

	/** The goal is open: find and defeat the target. */
	Hunting,

	/** The goal is done, the exit gathers (GDD 22: activation takes time). */
	Gathering,

	/** The exits stand: the team chooses (GDD 11.5). */
	Open
};

/**
 * The main goal of a dimension during a run (GDD 9.1, 10.3) and the exits it opens (10.6, 11.5). One per dimension map.
 * The goal of the prototype is "defeat the elite"; the third dimension of an attempt is its culmination, and the goal there is the
 * boss (GDD 9.1). Then the way out gathers at this actor's place: Return ends the attempt, Deeper leads to the next dimension.
 * On a map opened without a run this actor stays silent, so tests and level work are not disturbed.
 */
UCLASS()
class AFTERFORM_API AELDimensionGoal : public AActor
{
	GENERATED_BODY()

public:
	AELDimensionGoal();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Current phase. */
	EELGoalPhase GetPhase() const { return Phase; }

	/** Name of the enemy to defeat. */
	const FText& GetTargetName() const { return TargetName; }

	/** Where the goal is now: the target while hunting, then this place. */
	const FVector& GetMarker() const { return Marker; }

	/** Number of this dimension in the attempt, from 1. */
	int32 GetDepth() const { return Depth; }

	/** True when this dimension is the culmination of the attempt. */
	bool IsCulmination() const { return bCulmination; }

	/** Elite of this dimension: the usual goal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Goal")
	TObjectPtr<UELEnemyData> EliteEnemy;

	/** Boss of this dimension: the goal of the culmination. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Goal")
	TObjectPtr<UELEnemyData> BossEnemy;

	/** Seconds between the goal and the open exit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Goal", meta = (ClampMin = "0"))
	float ExitGatherTime = 10.0f;

	/** Half of the distance between the two exits (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Goal", meta = (ClampMin = "0"))
	float ExitSpacing = 1800.0f;

protected:
	virtual void BeginPlay() override;

private:
	/** Server: follows the target; true while it lives. */
	bool UpdateTarget();

	/** Server: the target fell. */
	void FinishGoal();

	/** Server: places the exits. */
	void OpenExits();

	/** Current phase. */
	UPROPERTY(Replicated)
	EELGoalPhase Phase = EELGoalPhase::Inactive;

	/** Name of the enemy to defeat. */
	UPROPERTY(Replicated)
	FText TargetName;

	/** Where the goal is now. */
	UPROPERTY(Replicated)
	FVector Marker = FVector::ZeroVector;

	/** Number of this dimension in the attempt. */
	UPROPERTY(Replicated)
	int32 Depth = 0;

	/** True when this dimension is the culmination. */
	UPROPERTY(Replicated)
	bool bCulmination = false;

	/** Server: the enemy that must fall. */
	UPROPERTY(Transient)
	TObjectPtr<UELEnemyData> Target;

	/** Server: true once the target has been seen alive (spawners start after this actor). */
	bool bTargetSeen = false;

	/** Server: game time of the next look at the target. */
	float NextCheckTime = 0.0f;

	/** Server: game time when the exits open. */
	float ExitOpenTime = 0.0f;
};
