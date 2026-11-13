#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/AbyssGenerator_AF.h"
#include "AbyssDirector_AF.generated.h"

class AHeroCharacter_AF;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;

/**
 * Runs the Abyss of Broken Forms on L_Abyss (GDD 8.2, 10.2): the visual step of the generator.
 * Since 2026-11-12 (owner) the place stands ready when the heroes arrive: they fall from high above into a finished field, with no
 * blocks flying together under them. The field of the portals is built whole; around it the far field has no end and is made
 * square by square around the players (AbyssGenerator_AF::BuildChunk), near squares solid and with shadows, far ones only seen.
 * Cubes hang in the air everywhere and drift; nothing of them passes through anything.
 * After a dimension the team comes back here (2026-11-09): the heroes step out of the portal they took, that portal is dark, and a
 * portal home stands in the middle. Only the seed crosses the network: every machine builds the same place from it (GDD 10.1).
 */
UCLASS()
class AFTERFORM_API AAbyssDirector_AF : public AActor
{
	GENERATED_BODY()

public:
	AAbyssDirector_AF();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** The seed of this Abyss (0 until it is known). */
	int32 GetSeed() const { return Seed; }

	/** True once the field stands and can be walked on: from the moment the seed is known. */
	bool IsAssembled() const { return bAssembled; }

	/** The place this seed gives. */
	const FAbyssLayout_AF& GetLayout() const { return Layout; }

	/** Squares of the far field that stand now, and those of them that are solid. */
	int32 GetChunkCount() const { return Chunks.Num(); }
	int32 GetSolidChunkCount() const;

	/** The square of the far field that stands at these coordinates, or null (tests). */
	const FAbyssChunk_AF* FindChunk(const FIntPoint& Coordinates) const;

	/** True when that square stands and is solid. */
	bool IsChunkSolid(const FIntPoint& Coordinates) const;

	/** The clock the drifting blocks and cubes move by: the server's, so they stand in the same places on every machine. */
	float GetDriftTime() const;

	/** Height above the landing (cm) from which the heroes fall in (owner, 2026-11-12: from higher). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss", meta = (ClampMin = "1000"))
	float ArrivalHeight = 75000.0f;

	/** Fastest fall in cm/s: the fall lasts long enough to look around and steer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss", meta = (ClampMin = "100"))
	float FallSpeed = 4600.0f;

	/** A hero who sinks this far under the land of the place (cm) is set back on the nearest block. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss", meta = (ClampMin = "100"))
	float CatchDepth = 6500.0f;

	/** Squares of the far field shown around a player (in squares of 120 m), and how many more before a far one is taken away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss", meta = (ClampMin = "1"))
	int32 ViewChunks = 8;

	/** Squares around a hero that are solid, around the camera that cast shadows, and that move their drifting blocks and cubes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss", meta = (ClampMin = "1"))
	int32 SolidChunks = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss", meta = (ClampMin = "0"))
	int32 ShadowChunks = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss", meta = (ClampMin = "1"))
	int32 MovingChunks = 3;

	/** True when the team came back from a dimension (replicated with the seed). */
	bool IsReturning() const { return bReturning; }

protected:
	virtual void BeginPlay() override;

	/** Stone blocks of the field of the portals. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss")
	TObjectPtr<UInstancedStaticMeshComponent> StoneBlocks;

	/** The landing and the bases of the portals: the lighter stone. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss")
	TObjectPtr<UInstancedStaticMeshComponent> SeamBlocks;

private:
	/** One square of the far field as it stands in the world. */
	struct FChunkView
	{
		/** What the generator gave. */
		FAbyssChunk_AF Data;

		/** Its blocks and its cubes. */
		TObjectPtr<UInstancedStaticMeshComponent> Blocks;
		TObjectPtr<UInstancedStaticMeshComponent> Floaters;

		/** Indices of its blocks that drift. */
		TArray<int32> Drifting;

		/** What it is now. */
		bool bSolid = false;
		bool bShadows = false;
	};

	/** The seed arrived: builds the field of this machine. */
	UFUNCTION()
	void OnRepSeed();

	/** Creates the blocks of the field of the portals, in their places and solid. */
	void BuildField();

	/** Shows the squares of the far field around the players, takes away the far ones, and sets what each of them is. */
	void UpdateChunks(bool bAllAtOnce);

	/** Puts up one square. */
	void AddChunk(const FIntPoint& Coordinates);

	/** Takes one square away (its components wait to be used again). */
	void RemoveChunk(const FIntPoint& Coordinates);

	/** A component for blocks: a waiting one, or a new one. */
	UInstancedStaticMeshComponent* TakeComponent();

	/** Moves the drifting blocks and the cubes of the squares near the players. */
	void MoveChunks();

	/** Server: places the portals. */
	void OpenPortals();

	/** Server: keeps falling heroes steerable and slow, sees them land, sets back those who went under the place. */
	void UpdateHeroes(float DeltaSeconds);

	/** Server: a hero back from a dimension steps out of the portal the team took. */
	void PlaceReturningHero(AHeroCharacter_AF* Hero);

	/** Server: the portal home in the middle of the landing platform, for a team back from a dimension. */
	void OpenWayHome();

	/** Where a hero who went under the place at this point is set down: just over the nearest block that stands still. */
	FVector FindStandingPlace(const FVector& Location) const;

	/** The seed of this Abyss. */
	UPROPERTY(ReplicatedUsing = OnRepSeed)
	int32 Seed = 0;

	/** True when the team came back from a dimension: the heroes step out of their portal. Arrives with the seed. */
	UPROPERTY(Replicated)
	bool bReturning = false;

	/** The place this seed gives. */
	FAbyssLayout_AF Layout;

	/** The squares of the far field that stand now. */
	TMap<FIntPoint, FChunkView> Chunks;

	/** Components of squares taken away, waiting to be used again. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> SpareComponents;

	/** Every component made for the far field (kept from the garbage collector). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> ChunkComponents;

	/** The mesh of every block, and the materials of the far blocks and of the cubes. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> BlockMesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> FarMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> FloaterMaterials;

	/** True once the field stands. */
	bool bAssembled = false;

	/** Server: heroes whose fall has begun from its height. */
	TSet<TWeakObjectPtr<AHeroCharacter_AF>> StartedHeroes;

	/** Server: heroes that have landed. */
	TSet<TWeakObjectPtr<AHeroCharacter_AF>> LandedHeroes;
};
