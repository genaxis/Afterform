#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SnareTrap_AF.generated.h"

class ACharacterBase_AF;
class UStaticMeshComponent;

/**
 * Gwil's Coral Snare: a ring of living coral on the ground. The first enemy that steps into it springs it: a common
 * enemy is rooted (State.Rooted: it can still attack but not walk), an elite is only slowed, a boss shrugs it off;
 * every caught enemy is marked (its weak point shown to the team). It arms a moment after being placed and withers
 * after Lifetime seconds.
 */
UCLASS()
class AFTERFORM_API ASnareTrap_AF : public AActor
{
	GENERATED_BODY()

public:
	ASnareTrap_AF();

	virtual void Tick(float DeltaSeconds) override;

	/** Server, before FinishSpawning: who placed the trap (decides who is an enemy). */
	void SetPlacer(ACharacterBase_AF* InPlacer) { Placer = InPlacer; }

	/** True once the trap has caught an enemy (it disappears right after). */
	bool HasSprung() const { return bSprung; }

	/** Radius in which an enemy springs the trap, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Snare", meta = (ClampMin = "50"))
	float Radius = 300.0f;

	/** Seconds after placing before it can spring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Snare", meta = (ClampMin = "0"))
	float ArmTime = 0.5f;

	/** Seconds the trap waits before withering. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Snare", meta = (ClampMin = "1"))
	float Lifetime = 20.0f;

	/** Seconds a common enemy stays rooted. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Snare", meta = (ClampMin = "0"))
	float RootSeconds = 2.0f;

	/** Seconds an elite stays slowed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Snare", meta = (ClampMin = "0"))
	float EliteSlowSeconds = 3.0f;

	/** Seconds the caught enemy stays marked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Snare", meta = (ClampMin = "0"))
	float MarkSeconds = 8.0f;

protected:
	virtual void BeginPlay() override;

	/** The coral ring (voxel model SM_CoralSnare, or a coral disc without it). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Snare")
	TObjectPtr<UStaticMeshComponent> TrapMesh;

private:
	/** Server: catches an enemy - root or slow, mark - and withers. */
	void Spring(ACharacterBase_AF* Victim);

	/** Who placed the trap. */
	TWeakObjectPtr<ACharacterBase_AF> Placer;

	/** Seconds since the trap was placed. */
	float Age = 0.0f;

	/** True once it caught somebody. */
	bool bSprung = false;
};
