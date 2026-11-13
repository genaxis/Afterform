#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/AbilityBlock_AF.h"
#include "AbilitySystem/Abilities/AbilityMelee_AF.h"
#include "AbilitySystem/Abilities/AbilityMovement_AF.h"
#include "ZartAbilities_AF.generated.h"

/**
 * Zart (GDD 12.4, 13.16, 18.17): the anomaly caretaker who switches dangers off instead of outfighting them. Weapons: the
 * pole Nori, the backpack Musta. Resource: Stability (0-5 charges).
 */

/** LMB - Nori: Stabilization Staff (RT_ZART_A01): three strikes of the pole; the third stabilizes the enemies it hits for 4 s. */
UCLASS()
class AFTERFORM_API UAbilityZartNori_AF : public UAbilityMeleeCombo_AF
{
	GENERATED_BODY()

public:
	UAbilityZartNori_AF();

protected:
	virtual void OnStrikeImpact(const FMeleeStep_AF& Step) override;

	/** Seconds an enemy stays stabilized. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Zart", meta = (ClampMin = "0.5"))
	float StabilizeSeconds = 4.0f;
};

/**
 * Hold LMB - the slam: Nori on the ground all around (6 m, strong against posture). It takes every negative effect off
 * Zart and his allies within 9 m; each one taken gives a charge (RT_ZART_E01 "Stored Stability").
 */
UCLASS()
class AFTERFORM_API UAbilityZartSlam_AF : public UAbilityHeavyAttack_AF
{
	GENERATED_BODY()

public:
	UAbilityZartSlam_AF();

protected:
	virtual void OnStrikeImpact(const FMeleeStep_AF& Step) override;

	/** How far the cleansing reaches (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Zart", meta = (ClampMin = "0"))
	float CleanseRadius = 900.0f;
};

/** RMB: guard with the pole. */
UCLASS()
class AFTERFORM_API UAbilityZartGuard_AF : public UAbilityBlock_AF
{
	GENERATED_BODY()

public:
	UAbilityZartGuard_AF();
};

/** E - Step Between Errors (RT_ZART_M01): a dodge across the edge of a hazard zone or a seal gives a brief shield. */
UCLASS()
class AFTERFORM_API UAbilityZartDodge_AF : public UAbilityDodge_AF
{
	GENERATED_BODY()

public:
	UAbilityZartDodge_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** Seconds of the shield. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Zart", meta = (ClampMin = "0"))
	float ShieldSeconds = 2.0f;
};

/** Stability (passive, prototype rule): every 4th hit of Nori gives a charge, so he has it where no anomaly is around. */
UCLASS()
class AFTERFORM_API UAbilityZartStability_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityZartStability_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** A hit of Zart landed. */
	UFUNCTION()
	void OnHitConfirmed(FGameplayEventData Payload);

	/** Hits needed for a charge. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Zart", meta = (ClampMin = "1"))
	int32 HitsPerCharge = 4;

private:
	/** Hits counted toward the next charge. */
	int32 Hits = 0;
};
