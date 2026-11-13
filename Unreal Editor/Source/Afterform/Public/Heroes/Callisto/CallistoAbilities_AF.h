#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/AbilityBlock_AF.h"
#include "AbilitySystem/Abilities/AbilityMelee_AF.h"
#include "AbilitySystem/Abilities/AbilityMovement_AF.h"
#include "CallistoAbilities_AF.generated.h"

/**
 * Callisto (GDD 12.4, 13.3, 18.4): the commander. One enemy at a time is his Command Target; hits on it by anyone earn
 * Command, and his orders spend it. Weapons: the halberd Lasta, the rapier Jata, the shield Dirp, the banner Morf, the
 * sphere Firo.
 */

/** LMB - Lasta: Line of Command (RT_CALISTO_A01): two thrusts and a wide sweep; the first thrust names the Command Target. */
UCLASS()
class AFTERFORM_API UAbilityCallistoLasta_AF : public UAbilityMeleeCombo_AF
{
	GENERATED_BODY()

public:
	UAbilityCallistoLasta_AF();

protected:
	virtual void OnStrikeImpact(const FMeleeStep_AF& Step) override;

	/** Seconds a thrust keeps the Command Target. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Callisto", meta = (ClampMin = "0.5"))
	float TargetSeconds = 5.0f;
};

/**
 * Hold LMB - Jata: False Command (RT_CALISTO_A03): a lunge of the rapier up to 5 m at the Command Target. A hit on it opens
 * a window of 3 s: everyone hits it 30% harder. Without a Target it is only a thrust ahead.
 */
UCLASS()
class AFTERFORM_API UAbilityCallistoJata_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityCallistoJata_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The point reaches the enemy. */
	UFUNCTION()
	void OnStrike();

	/** The lunge is over. */
	UFUNCTION()
	void OnFinished();

	/** The hit of the rapier. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Callisto")
	FHitParameters_AF Hit;

	/** How far the lunge carries him (cm), the reach of the point (cm), seconds of the window. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Callisto", meta = (ClampMin = "0"))
	float LungeDistance = 500.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Callisto", meta = (ClampMin = "0"))
	float Reach = 700.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Callisto", meta = (ClampMin = "0.1"))
	float WindowSeconds = 3.0f;

private:
	/** The enemy the lunge goes at. */
	TWeakObjectPtr<AActor> LungeTarget;
};

/** RMB - Dirp: the shield. */
UCLASS()
class AFTERFORM_API UAbilityCallistoShield_AF : public UAbilityBlock_AF
{
	GENERATED_BODY()

public:
	UAbilityCallistoShield_AF();
};

/** E - Dirp: Shield Pivot (RT_CALISTO_M01): right after a block the dodge is free and he keeps facing the enemy. */
UCLASS()
class AFTERFORM_API UAbilityCallistoDodge_AF : public UAbilityDodge_AF
{
	GENERATED_BODY()

public:
	UAbilityCallistoDodge_AF();

	virtual bool CheckCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;
};

/** Command (passive): a block keeps the Shield Pivot ready for a moment. Charges come from ACallistoCharacter_AF::NoteHitOnTarget. */
UCLASS()
class AFTERFORM_API UAbilityCallistoCommand_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityCallistoCommand_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** A blow was stopped by the shield. */
	UFUNCTION()
	void OnBlocked(FGameplayEventData Payload);

	/** Seconds the pivot stays ready. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Callisto", meta = (ClampMin = "0.1"))
	float PivotSeconds = 1.0f;
};
