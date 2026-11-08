#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/AbilityAwakening_AF.h"
#include "AbilitySystem/Abilities/AbilityMelee_AF.h"
#include "AbilitySystem/Abilities/AbilityRanged_AF.h"
#include "GarkSkills_AF.generated.h"

class ACharacterBase_AF;

/**
 * Gark's execution rules (GDD 18.5: an executioner who finishes wounded targets). An execution takes all the health an
 * enemy has left, in one unblockable blow. It is never a free kill of a boss (GDD 13.4).
 */
namespace GarkRules_AF
{
	/**
	 * Share of health (0..1) under which Gark can execute Target: an ordinary enemy 25%, an elite 15%, bosses and
	 * Guardians never. Under the Mask of the Condemned +10%. During Last Sentence an ordinary enemy 40%, an elite 25%.
	 */
	AFTERFORM_API float ExecutionThreshold(const ACharacterBase_AF* Gark, const ACharacterBase_AF* Target);

	/** True when Target can be executed by Gark right now. */
	AFTERFORM_API bool CanExecute(const ACharacterBase_AF* Gark, const ACharacterBase_AF* Target);

	/** Sentence for an execution. */
	constexpr float SentencePerExecution = 20.0f;
}

/** Base of Gark's skills: the execution itself. */
UCLASS(Abstract)
class AFTERFORM_API UAbilityGarkSkill_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

protected:
	/**
	 * Server: executes Target if it is under Gark's threshold: one unblockable blow that takes all its health, Sentence
	 * for Gark, and during Last Sentence Executioner's Step is ready again. Returns true if the execution happened.
	 */
	bool TryExecute(AActor* Target) const;
};

/**
 * Q - Executioner's Step: Gark crosses up to 12 m to the most wounded enemy in front of him and brings Trion down on it.
 * Below the threshold the blow is an execution; otherwise a heavy hit.
 */
UCLASS()
class AFTERFORM_API UAbilityGarkStep_AF : public UAbilityGarkSkill_AF
{
	GENERATED_BODY()

public:
	UAbilityGarkStep_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The blow falls. */
	UFUNCTION()
	void OnImpact();

	/** Recovery is over. */
	UFUNCTION()
	void OnRecovered();

	/** The step is over (the movement ends). */
	UFUNCTION()
	void OnStepFinished();

	/** Picks the victim: an executable enemy first, then the most wounded, then the nearest (in front, within StepRange). */
	AActor* ChooseVictim() const;

	/** The blow when it is not an execution, and its timing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gark")
	FMeleeStep_AF Strike;

	/** How far Gark looks for a victim (cm) and how wide in front (degrees). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gark", meta = (ClampMin = "0"))
	float StepRange = 1200.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gark", meta = (ClampMin = "10", ClampMax = "360"))
	float StepArc = 140.0f;

	/** Seconds the step takes, and how far Gark stops in front of the victim (cm, besides its body). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gark", meta = (ClampMin = "0.05"))
	float StepTime = 0.22f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gark", meta = (ClampMin = "0"))
	float StopShort = 260.0f;

private:
	/** The victim chosen at the start. */
	TWeakObjectPtr<AActor> Victim;
};

/**
 * X - Mask of the Condemned (GDD 18.4: Gark's item marks a wounded enemy with a sentence): the enemy under the crosshair
 * carries the Sentence for 8 s: its execution threshold is 10% higher, Gark's hits on it give more Sentence, and when
 * it dies Gark heals.
 */
UCLASS()
class AFTERFORM_API UAbilityGarkMask_AF : public UAbilityRangedBase_AF
{
	GENERATED_BODY()

public:
	UAbilityGarkMask_AF();

	/** There was no enemy to sentence. */
	virtual FText GetFailureHint() const override { return NSLOCTEXT("Afterform", "GarkMaskNoTarget", "No enemy to sentence"); }

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** How long the Sentence lasts (seconds) and how far Gark can sentence (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gark", meta = (ClampMin = "0.5"))
	float SentenceSeconds = 8.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gark", meta = (ClampMin = "100"))
	float MaskRange = 3000.0f;
};

/**
 * C - Verdict: Trion sweeps all around Gark. Spends all Sentence (at least 30, at most 100): the more, the harder the
 * blow. Every enemy around below the threshold is executed.
 */
UCLASS()
class AFTERFORM_API UAbilityGarkVerdict_AF : public UAbilityGarkSkill_AF
{
	GENERATED_BODY()

public:
	UAbilityGarkVerdict_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	/** Sentence spent by the last use (server). */
	float GetLastSentenceSpent() const { return SentenceSpent; }

protected:
	/** The sweep lands. */
	UFUNCTION()
	void OnImpact();

	/** Recovery is over. */
	UFUNCTION()
	void OnRecovered();

	/** Sentence spent above the base cost when Gark has it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gark", meta = (ClampMin = "0"))
	float ExtraSentence = 70.0f;

	/** Radius of the sweep (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gark", meta = (ClampMin = "0"))
	float Radius = 850.0f;

	/** Damage = BaseDamage + DamagePerSentence x spent; posture = BasePosture + PosturePerSentence x spent. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gark", meta = (ClampMin = "0"))
	float BaseDamage = 14.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gark", meta = (ClampMin = "0"))
	float DamagePerSentence = 0.32f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gark", meta = (ClampMin = "0"))
	float BasePosture = 10.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gark", meta = (ClampMin = "0"))
	float PosturePerSentence = 0.45f;

	/** Time from the press to the sweep, and after it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gark", meta = (ClampMin = "0"))
	float WindupTime = 0.4f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gark", meta = (ClampMin = "0"))
	float RecoveryTime = 0.5f;

private:
	/** Sentence spent by the current use (server). */
	float SentenceSpent = 0.0f;
};

/**
 * Z - Awakening "Last Sentence" (GDD 18.5, RT_GARK_P01): for a while every ordinary enemy below 40% of its health (an
 * elite below 25%) can be executed, and every execution makes Executioner's Step ready again.
 */
UCLASS()
class AFTERFORM_API UAbilityGarkLastSentence_AF : public UAbilityAwakening_AF
{
	GENERATED_BODY()

public:
	UAbilityGarkLastSentence_AF();

	/** Trion lifted level over the head, then lowered at the condemned (his own motion, 2026-11-09). */
	virtual FName GetAwakenMotion() const override;
};
