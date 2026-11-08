#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/AbilityBlock_AF.h"
#include "AbilitySystem/Abilities/AbilityMelee_AF.h"
#include "GarkAbilities_AF.generated.h"

/**
 * Gark (GDD 12.4, 13.4, 18.5): the executioner. Weapon: the great poleaxe Trion. Resource: Sentence.
 * He finishes wounded enemies: below an execution threshold a blow of his skills takes all their health (GarkRules_AF).
 * These classes only hold Gark's numbers; the behaviour lives in the shared ability classes.
 */

/** Three wide, heavy sweeps of Trion: slower than Nesk, but they reach farther and cut through a crowd. */
UCLASS()
class AFTERFORM_API UAbilityGarkTrionCombo_AF : public UAbilityMeleeCombo_AF
{
	GENERATED_BODY()

public:
	UAbilityGarkTrionCombo_AF();
};

/** Overhead blow of Trion: slow, breaks posture. Sentence is kept for Verdict, so it is never spent here. */
UCLASS()
class AFTERFORM_API UAbilityGarkHeavyBlow_AF : public UAbilityHeavyAttack_AF
{
	GENERATED_BODY()

public:
	UAbilityGarkHeavyBlow_AF();
};

/** Gark's guard with the haft of Trion: blocks less than Hans, a short perfect window. */
UCLASS()
class AFTERFORM_API UAbilityGarkGuard_AF : public UAbilityBlock_AF
{
	GENERATED_BODY()

public:
	UAbilityGarkGuard_AF();
};

/**
 * Sentence rules (GDD 12.5, 18.5): Gark earns Sentence by striking the wounded. Every landed hit on an enemy left below
 * half health gives Sentence (more on a Sentenced one), a perfect block gives some; executions give a lot (GarkRules_AF).
 * An enemy that dies under the Mask of the Condemned heals Gark a little. Runs on the server for the whole run.
 */
UCLASS()
class AFTERFORM_API UAbilityGarkSentence_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityGarkSentence_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** A hit of Gark landed. */
	UFUNCTION()
	void OnHitConfirmed(FGameplayEventData Payload);

	/** Gark stopped a blow perfectly. */
	UFUNCTION()
	void OnPerfectBlock(FGameplayEventData Payload);

	/** Sentence per landed hit on an enemy below WoundedShare of its health (and on a Sentenced one). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gark", meta = (ClampMin = "0"))
	float PerWoundedHit = 6.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gark", meta = (ClampMin = "0"))
	float PerSentencedHit = 10.0f;

	/** Below this share of health an enemy counts as wounded. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gark", meta = (ClampMin = "0", ClampMax = "1"))
	float WoundedShare = 0.5f;

	/** Sentence for a perfect block. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gark", meta = (ClampMin = "0"))
	float PerPerfectBlock = 10.0f;

	/** Health Gark gets back when a Sentenced enemy dies. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gark", meta = (ClampMin = "0"))
	float HealOnSentencedDeath = 10.0f;
};
