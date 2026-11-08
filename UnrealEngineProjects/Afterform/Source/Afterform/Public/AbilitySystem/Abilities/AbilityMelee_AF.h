#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/GameplayAbility_AF.h"
#include "AbilityMelee_AF.generated.h"

/** One strike of a melee combo. */
USTRUCT(BlueprintType)
struct AFTERFORM_API FMeleeStep_AF
{
	GENERATED_BODY()

	/** Damage of the strike. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Melee")
	FHitParameters_AF Hit;

	/** How far from the hero the blade reaches: the radius of the hit sector (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Melee", meta = (ClampMin = "0"))
	float Range = 620.0f;

	/** Radius of the old round hit area (cm); still used by skills that hit a sphere in front (FindTargetsInFront). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Melee", meta = (ClampMin = "10"))
	float Radius = 330.0f;

	/** Width of the hit sector in degrees: the arc the weapon sweeps, centered on where the hero faces. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Melee", meta = (ClampMin = "10", ClampMax = "360"))
	float HitArc = 140.0f;

	/**
	 * Seconds the blade takes to sweep its sector (0 = the whole sector at once). The sector is checked in three slices
	 * along the swing, so an enemy on the side the swing starts from is hit first.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Melee", meta = (ClampMin = "0"))
	float ActiveTime = 0.08f;

	/** How far above or below the hero's middle a target may stand and still be hit (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Melee", meta = (ClampMin = "0"))
	float HeightReach = 400.0f;

	/** Maximum number of enemies one strike can hit. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Melee", meta = (ClampMin = "1"))
	int32 MaxTargets = 2;

	/** Time from the button press to the moment of impact. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Melee", meta = (ClampMin = "0"))
	float WindupTime = 0.18f;

	/** Time after impact before the next strike can start. Pressing attack during it continues the combo. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Melee", meta = (ClampMin = "0"))
	float RecoveryTime = 0.3f;

	/** Width of the cosmetic weapon swing in degrees. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Melee")
	float SwingArc = 110.0f;
};

/**
 * Basic melee attack as a chain of strikes (GDD 14.2 "basic attack").
 * Press once for one strike; press again before the current strike recovers to continue the chain.
 * Hit detection and damage happen on the server only; the client plays the swing immediately.
 */
UCLASS()
class AFTERFORM_API UAbilityMeleeCombo_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityMeleeCombo_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	/** Index of the strike being performed (0-based). Used by tests and UI. */
	int32 GetCurrentStep() const { return CurrentStep; }

protected:
	/** Begins strike number CurrentStep. */
	void StartStep();

	/** The blade reaches its sector: the first slice of the sweep (or the whole sector). */
	UFUNCTION()
	void OnStepImpact();

	/** Waits for the next slice of the sweep, or starts the recovery after the last one. */
	void OnSweepSlice();

	/** The next slice of the sweep is due (timer). */
	UFUNCTION()
	void OnSweepSliceTimer();

	/** Server: hits the enemies in slice SweepSlice of the current strike's sector (each enemy once per strike). */
	void HitSweepSlice();

	/** Slice of the sweep being checked (0..2) and the enemies this strike already hit. */
	int32 SweepSlice = 0;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> StrikeHitActors;

	/** Continues the chain or ends the ability. */
	UFUNCTION()
	void OnStepRecovered();

	/** Remembers that the player wants the next strike. */
	UFUNCTION()
	void OnComboInputPressed(float TimeWaited);

	/** Returns the parameters of the current strike, including Return Tree changes. */
	virtual FMeleeStep_AF GetEffectiveStep(int32 StepIndex) const;

	/** Called on every machine running the ability when a strike reaches its sector (hero kits add effects here). */
	virtual void OnStrikeImpact(const FMeleeStep_AF& Step) {}

	/** The strikes of the chain, in order. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Melee")
	TArray<FMeleeStep_AF> Steps;

	/** Strike currently performed. */
	int32 CurrentStep = 0;

	/** True when the player pressed attack again during the current strike. */
	bool bNextStepQueued = false;
};

/**
 * Heavy attack (GDD 14.2): slower, breaks posture, and spends the personal resource to become stronger
 * when enough of it is available. Triggered by holding the primary attack input.
 */
UCLASS()
class AFTERFORM_API UAbilityHeavyAttack_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityHeavyAttack_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** Applies the heavy hit. */
	UFUNCTION()
	void OnImpact();

	/** Called on every machine running the ability when the strike lands (hero kits add effects here). */
	virtual void OnStrikeImpact(const FMeleeStep_AF& Step) {}

	/** Server: the heavy strike landed on this target. */
	virtual void OnTargetStruck(AActor* Target) {}

	/** Ends the ability after recovery. */
	UFUNCTION()
	void OnRecovered();

	/** Parameters of the heavy strike. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Heavy")
	FMeleeStep_AF Strike;

	/** Resource spent to empower the strike. If the hero has less, the strike is not empowered. 0 = never empowered. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Heavy", meta = (ClampMin = "0"))
	float EmpowerResourceCost = 30.0f;

	/** Health damage multiplier of an empowered strike. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Heavy", meta = (ClampMin = "1"))
	float EmpowerDamageMultiplier = 1.5f;

	/** Posture damage multiplier of an empowered strike. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Heavy", meta = (ClampMin = "1"))
	float EmpowerPostureMultiplier = 1.75f;
};
