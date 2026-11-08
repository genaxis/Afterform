#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ImpactBurst_AF.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * Voxel hit sparks (GDD 22.8.1: a hit spark; GDD 4.3: destruction effects are voxels): a burst of small glowing cubes
 * that fly out of the hit point, fall, spin and shrink away in a fraction of a second. Purely cosmetic and local - every
 * machine spawns its own from the replicated hit event, nothing replicates.
 */
UCLASS(NotPlaceable, Transient)
class AFTERFORM_API AImpactBurst_AF : public AActor
{
	GENERATED_BODY()

public:
	AImpactBurst_AF();

	/**
	 * Spawns a burst at Location: Count cubes of Size cm in Color, thrown mostly along Direction (the way the blow went)
	 * at about Speed cm/s. Returns null on a dedicated server (nobody would see it).
	 */
	static AImpactBurst_AF* Spawn(UWorld* World, const FVector& Location, const FVector& Direction, const FLinearColor& Color, int32 Count, float Size, float Speed);

	virtual void Tick(float DeltaSeconds) override;

protected:
	/** The cubes, one instance each. */
	UPROPERTY(VisibleAnywhere, Category = "Afterform|Impact")
	TObjectPtr<UInstancedStaticMeshComponent> Cubes;

	/** Color of the cubes. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;

private:
	/** Starts the cubes (called by Spawn). */
	void Start(const FVector& Direction, const FLinearColor& Color, int32 Count, float Size, float Speed);

	/** One flying cube: where it is, how it moves and spins. */
	struct FBit
	{
		FVector Position = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		FRotator Rotation = FRotator::ZeroRotator;
		FRotator Spin = FRotator::ZeroRotator;
	};
	TArray<FBit> Bits;

	/** Size of a cube at the start (cm), seconds since the burst began, and how long it lasts. */
	float BitSize = 30.0f;
	float Age = 0.0f;
	float Lifetime = 0.4f;
};
