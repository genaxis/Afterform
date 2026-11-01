#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ELGameplayAbility.h"
#include "ELAbilityEnemyAttack.generated.h"

class AELCharacterBase;
class AELTelegraphActor;
class AELEnemyCharacter;
enum class EELStatusEffect : uint8;
struct FELEnemyAttack;

/**
 * Generic enemy attack driven by FELEnemyAttack (from the enemy's data asset). Server only.
 * Sequence (GDD 14.9): preparation (the enemy stops and commits to a direction, a ground telegraph appears)
 * -> release (everyone inside the telegraph is hit, or a projectile flies) -> recovery (punish window).
 */
UCLASS()
class AFTERFORM_API UELAbilityEnemyAttack : public UELGameplayAbility
{
	GENERATED_BODY()

public:
	UELAbilityEnemyAttack();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	/** The telegraph is over: deliver the hit. */
	UFUNCTION()
	void OnRelease();

	/** Recovery is over. */
	UFUNCTION()
	void OnRecovered();

	/** Returns the enemy performing the attack. */
	AELEnemyCharacter* GetEnemy() const;

public:
	/**
	 * Builds up the attack's negative effect on a character it hits (server). Dodges, perfect blocks and return
	 * protection avoid it, a normal block halves it. Also used by enemy projectiles.
	 */
	static void ApplyStatusBuildup(AActor* Source, AELCharacterBase* Target, EELStatusEffect Effect, float Amount);

	/** How much of an attack's negative effects gets through: 1 or more by Instability, or under Zart's stabilization 0 (a boss: 0.5). */
	static float GetStatusScale(const AELEnemyCharacter* Enemy);

protected:

	/** Adds or removes State.Telegraphing (visible to clients, used by the HUD and future AI reactions). */
	void SetTelegraphing(bool bTelegraphing);

	/** True while this ability added State.Telegraphing. */
	bool bTelegraphTagApplied = false;

	/** Destroys every telegraph of the current attack. */
	void DestroyTelegraphs();

	/** Chain grab: yanks a hit hero toward the enemy (stops a few meters in front of it). */
	static void PullTowardEnemy(AELEnemyCharacter* Enemy, AELCharacterBase* Target, float Strength);

	/** Hook drag: throws a hit hero toward the nearest edge, up to MaxDistance cm. False if no edge is near. */
	static bool DragTowardEdge(AELCharacterBase* Target, float Strength, float MaxDistance);

public:
	/**
	 * Finds the nearest edge of the ground around a character (16 directions, a downward trace every 1.5 m):
	 * the direction toward it and its distance. False if there is ground everywhere within SearchDistance.
	 */
	static bool FindNearestEdge(const AELCharacterBase* Target, float SearchDistance, FVector& OutDirection, float& OutDistance);

protected:

	/** Leaves the attack's hazardous zones where it struck (fire after a slam, burning chain lines). */
	void LeaveZones(AELEnemyCharacter* Enemy, const FELEnemyAttack& Attack);

	/** Shows the attack's telegraphs (front shape, ground markers or spokes), filling up over WarningSeconds. */
	void SpawnTelegraphs(AELEnemyCharacter* Enemy, const FELEnemyAttack& Attack, float WarningSeconds);

	/** Follow-up strikes of a rhythm (FELEnemyAttack::RepeatCount) still to come in this activation. */
	int32 RepeatsLeft = 0;

	/** Windup of the current activation: the data's, shorter against a signaled hero (ranged attacks). */
	float CurrentWindup = 0.0f;

	/**
	 * Where a target will be in Seconds if it keeps moving (Signal Moth: attacks at a signaled hero lead it).
	 * The lead is limited so a sprinting hero is not "predicted" across the map.
	 */
	static FVector PredictTargetLocation(const AActor* Target, float Seconds);

	/** True if the target carries State.Signaled. */
	static bool IsSignaled(const AActor* Target);

	/** Aim tracking (Glass-Line Sniper): turns the enemy and its line toward the target until TrackTime has passed. */
	void TrackTarget();

	/** Repeating timer of the aim tracking, how long it has tracked and how long it may track in this activation. */
	FTimerHandle TrackTimer;
	float TrackElapsed = 0.0f;
	float TrackLimit = 0.0f;

	/** Stops the aim tracking (release, interruption). */
	void StopTracking();

	/** Summon (Terminal Warden): raises the attack's summons on the telegraph spots, linked in pairs. */
	void SpawnSummons(AELEnemyCharacter* Enemy, const FELEnemyAttack& Attack);

	/** Mirror Seed: raises a weak glassy copy of the nearest ally beside it. */
	void SpawnMirrorCopy(AELEnemyCharacter* Enemy, const FELEnemyAttack& Attack);

	/** Fires one projectile of the current attack along the enemy's facing (level, from the chest). */
	void FireProjectile();

	/** Terrace Needlecaster: the next needle of the volley (timer). */
	void FireVolleyShot();

	/** Stops a volley (last needle out, interruption). */
	void StopVolley();

	/** Needles still to come in the current volley, and the timer that fires them. */
	int32 VolleyLeft = 0;
	FTimerHandle VolleyTimer;

	/** Silicon Leaper: launches the enemy in an arc that lands on its marker when the strike falls. */
	void LeapToMarker();

	/** Starts the leap LeapTime seconds before the strike. */
	FTimerHandle LeapTimer;

	/** Telegraphs currently shown (one for most attacks, several for ground markers). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AELTelegraphActor>> ActiveTelegraphs;

	/** Safe islands of a mirage field (true and false), shown over the field but not part of its hit area. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AELTelegraphActor>> IslandTelegraphs;

	/** The true safe island of the current mirage field (heroes inside it are not hit), or null. */
	UPROPERTY(Transient)
	TObjectPtr<AELTelegraphActor> SafeIsland;
};
