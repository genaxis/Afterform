#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SignalLanes_AF.generated.h"

struct FBossPhase_AF;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/** State of one signal lane. */
UENUM()
enum class ELaneState_AF : uint8
{
	/** Dark: safe. */
	Dark,

	/** Real warning: amber, its end posts lit - it goes live when the warning ends. */
	Warning,

	/** Live: electric turquoise - standing in it hurts and builds Shock. */
	Live,

	/** False warning (Line Fault): dim flickering amber, the end posts stay dark - it never goes live. */
	FalseSignal
};

/**
 * The electrical routes of the Conductor of the Thirteenth Line (GDD 15.9: controls the electrical routes of the combat
 * area and changes which sections are safe). A field of parallel lanes on the ground, along X, stacked along Y.
 * Every interval a new schedule: some lanes warn (amber, end posts lit), then go live; the rest stay safe. With
 * "Schedule Change" the live and safe lanes swap; with "Line Fault" some lanes show a false warning that is readable
 * by its dim flicker and dark posts. Server decides, the lane states replicate, every machine paints them.
 */
UCLASS()
class AFTERFORM_API ASignalLanes_AF : public AActor
{
	GENERATED_BODY()

public:
	ASignalLanes_AF();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: takes the lane rules of a boss phase (field size, counts, timing, damage) and starts a new schedule. */
	void Configure(const FBossPhase_AF& Phase);

	/** Number of lanes. */
	int32 GetLaneCount() const { return LaneStates.Num(); }

	/** State of a lane. */
	ELaneState_AF GetLaneState(int32 Lane) const;

	/** Lane under a world location (feet), or INDEX_NONE outside the field. */
	int32 GetLaneAt(const FVector& Location) const;

	/** World position of the middle of a lane (on the ground). */
	FVector GetLaneCenter(int32 Lane) const;

	/** Server: starts the next schedule at once (tests, phase change). */
	void StartSchedule();

protected:
	virtual void BeginPlay() override;

	/** Every machine with a screen: creates the lane and post meshes for the current lane count. */
	void BuildMeshes();

	/** Every machine with a screen: colors the lanes and posts from their states (with a pulse). */
	void PaintLanes();

	/** Called on clients when the lane states arrive. */
	UFUNCTION()
	void OnRepLanes();

	/** Lane states (replicated). */
	UPROPERTY(ReplicatedUsing = OnRepLanes)
	TArray<ELaneState_AF> LaneStates;

	/** Size of the field along X and Y, in cm (replicated once per configuration). */
	UPROPERTY(Replicated)
	FVector2D FieldSize = FVector2D(10000.0f, 7200.0f);

	/** Lane floor meshes and the two end posts of every lane. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> LaneMeshes;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> PostMeshes;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> LaneMaterials;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> PostMaterials;

private:
	/** Server: hurts the heroes standing in live lanes (every half second). */
	void HurtHeroes();

	/** Rules taken from the phase. */
	int32 LiveLanes = 2;
	int32 FalseLanes = 0;
	bool bSwapLanes = false;
	float Interval = 6.0f;
	float WarningTime = 2.0f;
	float DamagePerSecond = 10.0f;
	float ShockPerSecond = 70.0f;

	/** Seconds since the current schedule started, and since the last damage tick. */
	float ScheduleTime = 0.0f;
	float HurtTimer = 0.0f;

	/** Lanes of the current schedule that warn (and then go live). */
	TArray<int32> ScheduledLive;

	/** True once Configure ran (the server only runs schedules after it). */
	bool bConfigured = false;
};
