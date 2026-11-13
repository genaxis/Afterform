#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HubAmbience_AF.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;

/**
 * The life of the Interworld (2026-11-02, the owner: "everything in the hub is static"): stylized voxel clouds drifting
 * around and below the platform, souls flowing along the trace from the Circle to the Edge, sparks rising from the memory
 * fires, debris turning slowly in the air. Purely cosmetic: every machine spawns its own (AImmersionEdge_AF), nothing
 * replicates, nothing collides. Distances in cm, the world is three times human size.
 */
UCLASS()
class AFTERFORM_API AHubAmbience_AF : public AActor
{
	GENERATED_BODY()

public:
	AHubAmbience_AF();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Clouds around the platform. */
	static constexpr int32 CloudCount = 18;

	/** Souls drifting along the trace. */
	static constexpr int32 SoulCount = 36;

	/** Sparks over each memory fire. */
	static constexpr int32 SparksPerFire = 4;

	/** Pieces of debris turning in the air. */
	static constexpr int32 DebrisCount = 14;

private:
	/** One cloud: a flat stack of voxel blocks that circles the platform slowly. */
	struct FCloud
	{
		/** Its blocks. */
		TObjectPtr<UInstancedStaticMeshComponent> Blocks;

		/** Distance from the middle of the platform, cm. */
		float Radius = 0.0f;

		/** Angle around the platform now, radians. */
		float Angle = 0.0f;

		/** Height, cm. */
		float Height = 0.0f;

		/** Angular speed, radians a second. */
		float Speed = 0.0f;
	};

	/** Builds one cloud of blocks. */
	UInstancedStaticMeshComponent* MakeCloud(int32 Index, UMaterialInterface* Material);

	/** A new instanced component of cubes with a material. */
	UInstancedStaticMeshComponent* MakeCubes(const TCHAR* Name, UMaterialInterface* Material);

	/** The clouds. */
	TArray<FCloud> Clouds;

	/** Souls along the trace. */
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Souls;

	/** Sparks of the fires. */
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Sparks;

	/** Debris in the air. */
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Debris;

	/** Components that keep the clouds alive for the garbage collector. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> CloudComponents;

	/** Seconds since the start, for the motions. */
	float Clock = 0.0f;
};
