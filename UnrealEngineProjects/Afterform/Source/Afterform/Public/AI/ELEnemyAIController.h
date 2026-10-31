#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "ELEnemyAIController.generated.h"

class AELEnemyCharacter;
class AELHeroCharacter;

/**
 * First version of enemy behaviour: a small state machine evaluated every frame on the server.
 * - Picks the closest living hero inside the aggro range.
 * - Moves according to the role: frontliners walk up, ranged enemies keep their distance,
 *   flankers circle to the hero's back.
 * - Starts its attack when in range and the attack is ready; stands still while attacking or stunned.
 * - Keeps a little space from other enemies so silhouettes stay readable.
 * Steers directly (no navigation mesh needed). A StateTree + NavMesh version will replace it for open dimensions.
 */
UCLASS()
class AFTERFORM_API AELEnemyAIController : public AAIController
{
	GENERATED_BODY()

public:
	AELEnemyAIController();

	virtual void Tick(float DeltaSeconds) override;

protected:
	/** Returns the best hero to fight, or null. */
	AELHeroCharacter* SelectTarget(const AELEnemyCharacter* Enemy) const;

	/** Returns the nearest ally under Spite's false target sign (State.TargetError) within TargetErrorRange, or null. */
	AELEnemyCharacter* FindTargetError(const AELEnemyCharacter* Enemy) const;

	/** How far a false target sign draws other enemies (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|AI")
	float TargetErrorRange = 1200.0f;

	/** Returns the direction the enemy wants to walk this frame (may be zero). */
	FVector ComputeMoveDirection(const AELEnemyCharacter* Enemy, const AActor* Target, float DistanceToTarget) const;

	/** Returns a push away from nearby enemies. */
	FVector ComputeSeparation(const AELEnemyCharacter* Enemy) const;

	/** Picks the attack to use at this distance (INDEX_NONE if none reaches): never the same one twice when there is a choice. */
	int32 ChooseAttack(const AELEnemyCharacter* Enemy, float DistanceToTarget) const;

	/** Enemies keep at least this distance from each other (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|AI")
	float SeparationDistance = 510.0f;

	/** A target is forgotten when it gets farther than AggroRange multiplied by this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|AI")
	float LoseTargetMultiplier = 1.5f;

	/** Side preference of the flanker / ranged strafe: +1 right, -1 left. Chosen randomly. */
	float StrafeSign = 1.0f;

	/** Index of the attack used last (elites alternate their attacks). */
	int32 LastAttack = INDEX_NONE;
};
