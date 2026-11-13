#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "EnemyAIController_AF.generated.h"

class AEnemyCharacter_AF;
class AHeroCharacter_AF;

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
class AFTERFORM_API AEnemyAIController_AF : public AAIController
{
	GENERATED_BODY()

public:
	AEnemyAIController_AF();

	virtual void Tick(float DeltaSeconds) override;

protected:
	/** Returns the best hero to fight, or null. */
	AHeroCharacter_AF* SelectTarget(const AEnemyCharacter_AF* Enemy) const;

	/** Returns the nearest ally under Spite's false target sign (State.TargetError) within TargetErrorRange, or null. */
	AEnemyCharacter_AF* FindTargetError(const AEnemyCharacter_AF* Enemy) const;

	/** How far a false target sign draws other enemies (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|AI")
	float TargetErrorRange = 1200.0f;

	/** Returns the direction the enemy wants to walk this frame (may be zero). */
	FVector ComputeMoveDirection(const AEnemyCharacter_AF* Enemy, const AActor* Target, float DistanceToTarget) const;

	/** Returns a push away from nearby enemies. */
	FVector ComputeSeparation(const AEnemyCharacter_AF* Enemy) const;

	/**
	 * The walking direction made safe at edges (owner, 2026-11-07: enemies walked straight into the abyss after the hero):
	 * ground is looked for a little ahead; with none, the nearest direction to the side that still has ground, or none
	 * at all, so the enemy waits at the edge facing its target. Knockbacks, pulls and leaps still throw enemies over.
	 */
	FVector KeepOnGround(const AEnemyCharacter_AF* Enemy, const FVector& Direction) const;

	/** True when there is ground under a point (cm), no deeper than a step down. */
	bool HasGroundAt(const AEnemyCharacter_AF* Enemy, const FVector& Point) const;

	/** How far ahead of its body an enemy looks for ground (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|AI")
	float LedgeLookAhead = 260.0f;

	/** Deepest drop an enemy walks down by itself (cm): about two human meters at the world's scale. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|AI")
	float LedgeMaxDrop = 650.0f;

	/** Picks the attack to use at this distance (INDEX_NONE if none reaches): never the same one twice when there is a choice. */
	int32 ChooseAttack(const AEnemyCharacter_AF* Enemy, float DistanceToTarget) const;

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
