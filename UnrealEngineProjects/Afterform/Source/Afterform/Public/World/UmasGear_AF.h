#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UmasGear_AF.generated.h"

class ACharacterBase_AF;
class UStaticMeshComponent;

/**
 * Gibson, Umas's positioning kit (RT_UMAS_A02): set on the ground for 20 s. While Umas stands within KitRadius of it he is
 * settled (State.Positioned: his Breath passive checks FindKitOf).
 */
UCLASS(NotPlaceable)
class AFTERFORM_API AUmasKit_AF : public AActor
{
	GENERATED_BODY()

public:
	AUmasKit_AF();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** The kit of Umas in the world, or null. */
	static AUmasKit_AF* FindKitOf(const AActor* Umas);

	/** How close Umas must stand to be settled (cm). */
	static constexpr float KitRadius = 320.0f;

	/** Whose kit it is (set before FinishSpawning). */
	UPROPERTY(Replicated)
	TObjectPtr<ACharacterBase_AF> Umas;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Afterform|Umas")
	TObjectPtr<UStaticMeshComponent> KitMesh;

	/** A faint ring on the ground showing where Umas is settled. */
	UPROPERTY(VisibleAnywhere, Category = "Afterform|Umas")
	TObjectPtr<UStaticMeshComponent> RingMesh;
};

/**
 * Exima, Umas's drone (RT_UMAS_A03 "Lens of Death"): it flies from his back to a spot and hovers there 8 s, scanning
 * ScanRadius around it every half second: enemies there are marked (their weak points show to the whole team) and decoys
 * or projections break. While it is out, the drone on Umas's back is hidden.
 */
UCLASS(NotPlaceable)
class AFTERFORM_API AUmasDrone_AF : public AActor
{
	GENERATED_BODY()

public:
	AUmasDrone_AF();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Whose drone it is, and where it hovers (set before FinishSpawning). */
	UPROPERTY(Replicated)
	TObjectPtr<ACharacterBase_AF> Umas;

	UPROPERTY(Replicated)
	FVector HoverPoint = FVector::ZeroVector;

	/** Scan radius around the hover point (cm) and how long it stays (s). */
	static constexpr float ScanRadius = 1500.0f;
	static constexpr float Lifetime = 8.0f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Server: marks the enemies under the drone and breaks the false ones. */
	void Scan();

	/** Shows or hides the drone model on Umas's back. */
	void SetBackDroneVisible(bool bVisible) const;

	UPROPERTY(VisibleAnywhere, Category = "Afterform|Umas")
	TObjectPtr<UStaticMeshComponent> DroneMesh;

private:
	/** Where it took off, seconds since then, seconds until the next scan. */
	FVector StartPoint = FVector::ZeroVector;
	float Age = 0.0f;
	float ScanClock = 0.0f;
};
