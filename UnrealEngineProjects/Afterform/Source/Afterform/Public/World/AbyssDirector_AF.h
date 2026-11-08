#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/AbyssGenerator_AF.h"
#include "AbyssDirector_AF.generated.h"

class AHeroCharacter_AF;
class UInstancedStaticMeshComponent;

/**
 * Runs the Abyss of Broken Forms on L_Abyss (GDD 8.2, 10.2): the visual step and the activation of the generator.
 * Heroes arrive high above the place and fall: while they fall the floor assembles out of flying blocks, they steer where to land,
 * collision switches on when the last block is home, and the portals open. Only the seed crosses the network: every machine
 * builds the same floor from it (GDD 10.1).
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

	/** Seconds the floor takes to assemble: less than the fall, so a hero always lands on a finished floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss", meta = (ClampMin = "0.5"))
	float AssembleTime = 5.5f;

	/** Fastest fall in cm/s: the fall lasts long enough to look around and steer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss", meta = (ClampMin = "100"))
	float FallSpeed = 3800.0f;

	/** A hero who has not landed and sinks this far under the floor (cm) is set down on the landing platform. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Abyss", meta = (ClampMin = "100"))
	float CatchDepth = 1500.0f;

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
	void UpdateFallingHeroes();

	/** The seed of this Abyss. */
	UPROPERTY(ReplicatedUsing = OnRepSeed)
	int32 Seed = 0;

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
