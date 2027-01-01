#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/GameplayAbility_AF.h"
#include "AbilityRanged_AF.generated.h"

class AProjectile_AF;

/** One projectile shot: its hit and how it flies. */
USTRUCT(BlueprintType)
struct AFTERFORM_API FShotParameters_AF
{
	GENERATED_BODY()

	/** Damage of the shot. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Shot")
	FHitParameters_AF Hit;

	/** Flight speed in cm/s. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Shot", meta = (ClampMin = "100"))
	float Speed = 15600.0f;

	/** Collision radius of the projectile in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Shot", meta = (ClampMin = "1"))
	float Radius = 24.0f;

	/** Maximum flight distance in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Shot", meta = (ClampMin = "100"))
	float Range = 18000.0f;

	/** Enemies one projectile can hit (more than 1 = piercing). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Shot", meta = (ClampMin = "1"))
	int32 MaxTargets = 1;

	/** Pulse or other hero resource gained when the shot lands (0 = none). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Shot", meta = (ClampMin = "0"))
	float ResourceOnHit = 0.0f;

	/** Damage returned as health when the projectile comes back to its shooter (0 = it does not return). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Shot", meta = (ClampMin = "0"))
	float ReturnHealingPerDamage = 0.0f;

	/** Seconds spent pursuing before the projectile turns back (0 = it does not return). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Shot", meta = (ClampMin = "0"))
	float ReturnAfterSeconds = 0.0f;

	/** Length of the arrow visual in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Shot", meta = (ClampMin = "0"))
	float VisualLength = 240.0f;

	/** Color of the arrow visual. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Shot")
	FLinearColor Color = FLinearColor(0.85f, 0.95f, 0.9f);

	/** Seconds a hit enemy is Slowed (0 = none). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Shot", meta = (ClampMin = "0"))
	float SlowSeconds = 0.0f;

	/** Seconds a hit enemy is Marked (0 = none). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Shot", meta = (ClampMin = "0"))
	float MarkSeconds = 0.0f;
};

/**
 * Base of ranged hero abilities. Knows where the player aims (the crosshair in the screen center)
 * and fires projectiles from the hero toward that point. The server spawns the projectile and owns the hit.
 */
UCLASS(Abstract)
class AFTERFORM_API UAbilityRangedBase_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

protected:
	/** Computes where a shot starts (the bow) and where it flies so it lands where the crosshair points. */
	void ComputeShot(float Range, FVector& OutMuzzle, FVector& OutDirection) const;

	/** Returns the living hostile character under the crosshair (within Range), or null if a wall or nothing is there. */
	ACharacterBase_AF* FindAimedTarget(float Range, float Radius) const;

	/** Turns the hero toward the crosshair (yaw only). */
	void FaceAimDirection() const;

	/** Server: spawns the projectile of Shot toward the crosshair. Returns it, or null on clients. */
	AProjectile_AF* FireShot(const FShotParameters_AF& Shot, float WeakPointResourceBonus = 0.0f) const;

	/** Server: spawns the projectile of Shot from Muzzle along Direction (Dexo's arrows leave the quiver, not the bow). */
	AProjectile_AF* FireShotAlong(const FShotParameters_AF& Shot, const FVector& Muzzle, const FVector& Direction, float WeakPointResourceBonus = 0.0f, USceneComponent* HomingTarget = nullptr) const;

	/** Plays the bow release on this machine and on every other machine. */
	void PlayReleaseCosmetic(float Duration) const;

	/** Where the projectile appears relative to the hero (X forward, Y right, Z up), in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Shot")
	FVector MuzzleOffset = FVector(135.0f, -45.0f, 120.0f);
};

/**
 * Quick shot (GDD 14.2 basic attack of a ranged hero). Tap the attack button: the arrow flies on release.
 * Holding the button longer turns into the charged shot, which cancels this one before anything is fired.
 */
UCLASS()
class AFTERFORM_API UAbilityQuickShot_AF : public UAbilityRangedBase_AF
{
	GENERATED_BODY()

public:
	UAbilityQuickShot_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** Fires when the button is released. */
	UFUNCTION()
	void OnReleased(float TimeHeld);

	/** Ends the ability after recovery. */
	UFUNCTION()
	void OnRecovered();

	/** The arrow. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Shot")
	FShotParameters_AF Shot;

	/** Time after the shot before the next one can start. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Shot", meta = (ClampMin = "0"))
	float RecoveryTime = 0.28f;
};

/**
 * Charged shot (GDD 14.2 heavy attack of a ranged hero). Hold the attack button to draw, release to shoot.
 * Damage grows with the draw. A full draw with enough personal resource becomes a focused shot:
 * the resource is spent and the arrow pierces several enemies.
 */
UCLASS()
class AFTERFORM_API UAbilityChargedShot_AF : public UAbilityRangedBase_AF
{
	GENERATED_BODY()

public:
	UAbilityChargedShot_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	/** How far the draw is, 0..1 (0 when not drawing). Used by the HUD. */
	float GetChargeFraction() const;

	/** Resource needed for a focused shot. Used by the HUD. */
	float GetFocusedResourceCost() const { return FocusedResourceCost; }

	/** Seconds needed for a full draw now (shorter under Constellation Kasken). */
	virtual float GetEffectiveDrawTime() const;

protected:
	/** Fires when the button is released. */
	UFUNCTION()
	void OnReleased(float TimeHeld);

	/** Ends the ability after recovery. */
	UFUNCTION()
	void OnRecovered();

	/** Weak point resource bonus of a shot with the given draw (Return Tree nodes override this). */
	virtual float GetWeakPointResourceBonus(float ChargeFraction) const { return 0.0f; }

	/** The arrow at the start of the draw. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Charge")
	FShotParameters_AF MinShot;

	/** Damage of a fully drawn arrow (flight settings come from MinShot). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Charge")
	FHitParameters_AF FullHit;

	/** Seconds of drawing needed for a full draw. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Charge", meta = (ClampMin = "0.05"))
	float FullDrawTime = 0.8f;

	/** Resource spent by a fully drawn shot to become focused. 0 = never focused. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Charge", meta = (ClampMin = "0"))
	float FocusedResourceCost = 25.0f;

	/** Enemies a focused arrow pierces. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Charge", meta = (ClampMin = "1"))
	int32 FocusedMaxTargets = 3;

	/** Health damage multiplier of a focused arrow. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Charge", meta = (ClampMin = "1"))
	float FocusedDamageMultiplier = 1.25f;

	/** Time after the shot before the hero acts again. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Charge", meta = (ClampMin = "0"))
	float RecoveryTime = 0.35f;

	/** Seconds a drawn shot marks its targets while Constellation Kasken is active. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Charge", meta = (ClampMin = "0"))
	float ConstellationMarkSeconds = 8.0f;

private:
	/** World time when the draw started (on each machine). Negative when not drawing. */
	float DrawStartTime = -1.0f;
};

/**
 * Aiming stance (GDD 21.15: RMB = aim). While held: closer camera, slower walk facing the crosshair,
 * and the hero sees enemies' weak points. Keeping the crosshair on an enemy for MarkAimTime marks it (scouting):
 * the mark shows its weak point to the whole team and makes it easier to hit (Event.TargetMarked is sent).
 */
UCLASS()
class AFTERFORM_API UAbilityAim_AF : public UAbilityRangedBase_AF
{
	GENERATED_BODY()

public:
	UAbilityAim_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	/** Ends the stance when the button is released. */
	UFUNCTION()
	void OnReleased(float TimeHeld);

	/** Server: checks what the crosshair rests on and marks it when held long enough. */
	UFUNCTION()
	void OnScan();

	/** Schedules the next scan. */
	void ScheduleScan();

	/** Seconds the crosshair must rest on an enemy to mark it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Aim", meta = (ClampMin = "0"))
	float MarkAimTime = 0.4f;

	/** How long a mark lasts, in seconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Aim", meta = (ClampMin = "0.1"))
	float MarkDuration = 8.0f;

	/** Farthest distance at which enemies can be marked, in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Aim", meta = (ClampMin = "100"))
	float MarkRange = 13500.0f;

	/** How forgiving the crosshair is when looking for an enemy to mark (radius of the check), in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Aim", meta = (ClampMin = "0"))
	float MarkAimRadius = 135.0f;

	/** Seconds between two crosshair checks. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Aim", meta = (ClampMin = "0.02"))
	float ScanInterval = 0.1f;

private:
	/** Enemy the crosshair rested on during the last scan. */
	TWeakObjectPtr<AActor> ScanTarget;

	/** For how long the crosshair has rested on ScanTarget. */
	float ScanTime = 0.0f;
};
