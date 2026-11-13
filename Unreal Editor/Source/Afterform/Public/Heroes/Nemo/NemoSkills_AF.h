#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/AbilityAwakening_AF.h"
#include "NemoSkills_AF.generated.h"

/** Nemo's active abilities and Awakening (prototype kit, written into GDD 18.6). */

/**
 * Q - Servo Step (GDD 18.6, RT_NEMO_M01; GDD 13.5: the false target): Nemo blinks 8 m ahead straight through enemies. A
 * flickering red copy stays where he stood, and for 1.5 s enemies lose him (State.Unseen: they pick another target).
 */
UCLASS()
class AFTERFORM_API UAbilityNemoServoStep_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityNemoServoStep_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	/** The blink is over. */
	UFUNCTION()
	void OnStepFinished();

	/** Length of the blink (cm) and its time (s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Nemo", meta = (ClampMin = "0"))
	float StepDistance = 800.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Nemo", meta = (ClampMin = "0.05"))
	float StepTime = 0.16f;

	/** Seconds enemies lose Nemo, and seconds the false copy stays. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Nemo", meta = (ClampMin = "0"))
	float UnseenSeconds = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Nemo", meta = (ClampMin = "0.1"))
	float AfterimageSeconds = 1.5f;

private:
	/** The blink already ended (the root motion and the safety net both report). */
	bool bFinished = false;
};

/**
 * X - True Line (GDD 18.6, RT_NEMO_E01; GDD 13.5: he computed the real body behind the projections): for one cell Nemo
 * scans 25 m around him. Decoys and projections break at once; up to 3 real enemies, nearest first, are computed for 8 s
 * (State.Computed: they take 30% more damage from everyone).
 */
UCLASS()
class AFTERFORM_API UAbilityNemoTrueLine_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityNemoTrueLine_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The scan pose is over. */
	UFUNCTION()
	void OnScanned();

	/** Scan radius (cm), how many real enemies are computed and for how long (s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Nemo", meta = (ClampMin = "0"))
	float ScanRadius = 2500.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Nemo", meta = (ClampMin = "1"))
	int32 MaxComputed = 3;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Nemo", meta = (ClampMin = "0.5"))
	float ComputedSeconds = 8.0f;

	/** Seconds of the scan pose. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Nemo", meta = (ClampMin = "0.1"))
	float ScanTime = 0.5f;
};

/**
 * Z - Awakening "Shell Overload" (GDD 18.6, RT_NEMO_P01): Nemo's core runs past its limit for 10 s. The cells refill and
 * one more comes every second; Vex makes a cell every 2 hits and its bolts pierce; every Spek cut sends an energy arc and
 * the heavy cut's arc costs nothing.
 */
UCLASS()
class AFTERFORM_API UAbilityNemoShellOverload_AF : public UAbilityAwakening_AF
{
	GENERATED_BODY()

public:
	UAbilityNemoShellOverload_AF();

protected:
	virtual void OnAwaken() override;
};
