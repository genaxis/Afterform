#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/AbyssGenerator_AF.h"
#include "AbyssDirector_AF.generated.h"

class AHeroCharacter_AF;
class UInstancedStaticMeshComponent;

/**
 * Runs the Abyss of Broken Forms on L_Abyss (GDD 8.2, 10.2): the visual step and the activation of the generator.
 * Heroes arrive high above the place and fall: while they fall the floor assembles out of flying blocks and the field of the void's
 * blocks rises around it, they steer where to land, collision switches on when the last block is home, and the portals open.
 * After a dimension the team comes back here (2026-11-09): the floor already stands, the heroes step out of the portal they took,
 * that portal is dark, and a portal home stands in the middle. Only the seed crosses the network: every machine builds the same
 * floor from it (GDD 10.1).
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

	/** True once the floor stands and can be walked on. */
	bool IsAssembled() const { return bAssembled; }

	/** The place this seed gives. */
	const FAbyssLayout_AF& GetLayout() const { return Layout; }

	/** The far blocks: the still ones (false) or the drifting ones (true); for tests. */
	const UInstancedStaticMeshComponent* GetFarBlocks(bool bDrifting) const { return bDrifting ? DriftBlocks.Get() : DeepBlocks.Get(); }

	/** Seconds the floor takes to assemble: less than the fall, so a hero always lands on a finished floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss", meta = (ClampMin = "0.5"))
	float AssembleTime = 5.5f;

	/** Fastest fall in cm/s: the fall lasts long enough to look around and steer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss", meta = (ClampMin = "100"))
	float FallSpeed = 3800.0f;

	/** A hero who has not landed and sinks this far under the floor (cm) is carried back up by a current of the void (no jump cut). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss", meta = (ClampMin = "100"))
	float CatchDepth = 16000.0f;

	/** Below this height over the floor (cm) a falling hero who is not over it drifts toward its nearest edge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss", meta = (ClampMin = "0"))
	float GuideHeight = 6000.0f;

	/** True when the team came back from a dimension (replicated with the seed). */
	bool IsReturning() const { return bReturning; }

protected:
	virtual void BeginPlay() override;

	/** Stone blocks of the floor; collision switches on when they are home. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss")
	TObjectPtr<UInstancedStaticMeshComponent> StoneBlocks;

	/** Blocks along the rims, with runic seams. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss")
	TObjectPtr<UInstancedStaticMeshComponent> SeamBlocks;

	/** Rock hanging under the floor (no collision). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss")
	TObjectPtr<UInstancedStaticMeshComponent> RubbleBlocks;

	/** The field of the void's blocks around the floor (solid once home, so nothing passes through them). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss")
	TObjectPtr<UInstancedStaticMeshComponent> TowerBlocks;

	/** The far field to the horizon: solid once home, like the floor (owner, 2026-11-09: every block that stands still can be stood on). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss")
	TObjectPtr<UInstancedStaticMeshComponent> DeepBlocks;

	/**
	 * The far blocks that drift slowly up and down. Solid too (owner, 2026-11-09, second pass: "I can still pass through the far
	 * blocks": they drift so slowly that they look still): a hero stands on one and rides it.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss")
	TObjectPtr<UInstancedStaticMeshComponent> DriftBlocks;

private:
	/** One block on its way home. */
	struct FBlockFlight
	{
		/** Where it starts. */
		FTransform From;

		/** Where it stays. */
		FTransform To;

		/** Seconds after the start of the assembly when it leaves. */
		float Delay = 0.0f;
	};

	/** The seed arrived: builds the blocks of this machine. */
	UFUNCTION()
	void OnRepSeed();

	/** Creates all blocks at their starting places. */
	void BuildBlocks();

	/** Moves the blocks of one component along their flights. */
	void MoveBlocks(UInstancedStaticMeshComponent* Blocks, const TArray<FBlockFlight>& Flights, float Time);

	/** Server: places the portals. */
	void OpenPortals();

	/** Server: keeps falling heroes steerable and slow, sees them land. */
	void UpdateFallingHeroes(float DeltaSeconds);

	/** Server: a hero back from a dimension steps out of the portal the team took. */
	void PlaceReturningHero(AHeroCharacter_AF* Hero);

	/** Server: the portal home in the middle of the landing platform, for a team back from a dimension. */
	void OpenWayHome();

	/** True when a point (cm) is over a walkable cell. */
	bool IsOverFloor(const FVector& Location) const;

	/** Nearest walkable cell's middle (cm) to a point. */
	FVector2D FindNearestFloor(const FVector& Location) const;

	/** The seed of this Abyss. */
	UPROPERTY(ReplicatedUsing = OnRepSeed)
	int32 Seed = 0;

	/** True when the team came back from a dimension: the floor stands at once. Arrives with the seed. */
	UPROPERTY(Replicated)
	bool bReturning = false;

	/** Flights of the void's blocks. */
	TArray<FBlockFlight> TowerFlights;

	/** Flights of the far field's blocks. */
	TArray<FBlockFlight> DeepFlights;

	/** Flights of the far blocks that drift up and down once the field stands (DriftBlocks). */
	TArray<FBlockFlight> DriftFlights;

	/** Server: heroes whose fall has been given its first speed, so the fall from the Edge goes on without a stop. */
	TSet<TWeakObjectPtr<AHeroCharacter_AF>> StartedHeroes;

	/** The place this seed gives. */
	FAbyssLayout_AF Layout;

	/** Flights of the stone blocks. */
	TArray<FBlockFlight> StoneFlights;

	/** Flights of the seam blocks. */
	TArray<FBlockFlight> SeamFlights;

	/** Flights of the rock below. */
	TArray<FBlockFlight> RubbleFlights;

	/** Game time when the assembly started. */
	float AssembleStart = -1.0f;

	/** True once the floor stands. */
	bool bAssembled = false;

	/** Server: heroes that have landed. */
	TSet<TWeakObjectPtr<AHeroCharacter_AF>> LandedHeroes;
};
