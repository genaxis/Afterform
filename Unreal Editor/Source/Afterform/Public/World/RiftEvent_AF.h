#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RiftEvent_AF.generated.h"

class AEnemyCharacter_AF;
class UEnemyData_AF;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * Fallen Obelisk (GDD 16.22, Combat / Objective): an event of an open dimension. A fallen stone lies in a circle; the
 * heroes restore it by standing in the circle while the dimension's enemies come to stop them; restored, it gives a free
 * artifact choice and calms Instability. Every dimension map has one; it wakes only when the dimension was entered
 * through an Event portal (portals with meaning, 2026-11-08), otherwise it stays hidden.
 */
UCLASS()
class AFTERFORM_API ARiftEvent_AF : public AActor
{
	GENERATED_BODY()

public:
	ARiftEvent_AF();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** True while the event can be done (woken by an Event portal). */
	bool IsActive() const { return bActive; }

	/** True once the obelisk stands again. */
	bool IsDone() const { return bDone; }

	/** Restoration 0..1. */
	float GetCharge() const { return Charge; }

	/** Radius of the circle the heroes stand in (cm). */
	float GetRadius() const { return Radius; }

	/** Server, tests: wakes the event, as an Event portal does. */
	void Activate();

	/** Radius of the circle (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Event", meta = (ClampMin = "100"))
	float Radius = 1500.0f;

	/** Seconds of standing in the circle that restore the obelisk. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Event", meta = (ClampMin = "1"))
	float ChargeTime = 20.0f;

	/** Seconds between two waves of enemies while the obelisk rises. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Event", meta = (ClampMin = "1"))
	float WaveInterval = 6.0f;

	/** Most enemies of the event alive at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Event", meta = (ClampMin = "0"))
	int32 MaxAlive = 6;

	/** The dimension's own enemies that come to stop the restoration (two per wave, in turn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Event")
	TArray<TObjectPtr<UEnemyData_AF>> WaveEnemies;

	/** Class the wave enemies spawn as (the enemy blueprint of the map). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Event")
	TSubclassOf<AEnemyCharacter_AF> EnemyClass;

protected:
	virtual void BeginPlay() override;

private:
	/** The fallen stone (an engine cube for now; the artist's obelisk later). */
	UPROPERTY(VisibleAnywhere, Category = "Afterform|Event")
	TObjectPtr<UStaticMeshComponent> Stone;

	/** The pillar of light that shows the event from afar. */
	UPROPERTY(VisibleAnywhere, Category = "Afterform|Event")
	TObjectPtr<UStaticMeshComponent> Pillar;

	/** The circle on the ground. */
	UPROPERTY(VisibleAnywhere, Category = "Afterform|Event")
	TObjectPtr<UStaticMeshComponent> Circle;

	/** Glow of the stone and the pillar (brighter as it rises). */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Glow;

	/** Awake (replicated: guests see it too). */
	UPROPERTY(ReplicatedUsing = OnRepState)
	bool bActive = false;

	/** Restored. */
	UPROPERTY(ReplicatedUsing = OnRepState)
	bool bDone = false;

	/** Restoration 0..1. */
	UPROPERTY(Replicated)
	float Charge = 0.0f;

	/** Seconds to the next wave. */
	float WaveTimer = 0.0f;

	/** Index of the next wave enemy. */
	int32 NextEnemy = 0;

	/** Enemies of the event still alive. */
	TArray<TWeakObjectPtr<AEnemyCharacter_AF>> Spawned;

	/** True once the start has been announced. */
	bool bStarted = false;

	/** Clients: shows or hides the event. */
	UFUNCTION()
	void OnRepState();

	/** Shows the parts of the event as its state says. */
	void ApplyLook();

	/** Server: two enemies come out of the edge of the circle. */
	void SpawnWave();

	/** Server: the obelisk stands - the gift and the calm. */
	void Complete();
};
