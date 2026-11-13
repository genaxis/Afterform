#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/AbilityAwakening_AF.h"
#include "AbilitySystem/Abilities/AbilityRanged_AF.h"
#include "ZartSkills_AF.generated.h"

/** Zart's active abilities and Awakening (prototype kit, written into GDD 18.17). */

/**
 * Q - Musta's Carpet (RT_ZART_M02 "Bypass the Rule", RT_ZART_A04 "Zero Error"): the carpet rolls out 14 m ahead for 8 s: a
 * safe passage. Heroes on it run faster and hazard zones do nothing to them; enemies on it are slowed.
 */
UCLASS()
class AFTERFORM_API UAbilityZartCarpet_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityZartCarpet_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The carpet leaves the pack. */
	UFUNCTION()
	void OnRolled();
};

/**
 * X - Musta: Pack-Borne Seal (RT_ZART_A02): a seal of 8 m on the crosshair (up to 20 m) for 10 s. On the edge of a hazard
 * zone it holds 5 s longer (RT_ZART_A03 "Archival Fixation"). At 5 Stability it spends them all and is half again as wide
 * (RT_ZART_E02 "Rule Against Chaos").
 */
UCLASS()
class AFTERFORM_API UAbilityZartSeal_AF : public UAbilityRangedBase_AF
{
	GENERATED_BODY()

public:
	UAbilityZartSeal_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The seal is set. */
	UFUNCTION()
	void OnSet();

	/** How far it reaches (cm), its radius (cm) and how long it holds (s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Zart", meta = (ClampMin = "100"))
	float SealRange = 2000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Zart", meta = (ClampMin = "100"))
	float SealRadius = 800.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Zart", meta = (ClampMin = "0.5"))
	float SealSeconds = 10.0f;

private:
	/** Where the seal lies (the ground). */
	FVector Landing = FVector::ZeroVector;
};

/**
 * C - Cancel (Zart's special action, a prototype reading of GDD 13.16): for 2 Stability the attack an enemy under the
 * crosshair (up to 20 m) is winding up never happens. A boss cannot be stopped: it is stabilized instead.
 */
UCLASS()
class AFTERFORM_API UAbilityZartCancel_AF : public UAbilityRangedBase_AF
{
	GENERATED_BODY()

public:
	UAbilityZartCancel_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual FText GetFailureHint() const override;

protected:
	/** The pose is over. */
	UFUNCTION()
	void OnFinished();

	/** How far it reaches (cm), seconds a boss stays stabilized. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Zart", meta = (ClampMin = "100"))
	float CancelRange = 2000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Zart", meta = (ClampMin = "0.5"))
	float StabilizeSeconds = 4.0f;
};

/**
 * Z - Awakening "Closed Protocol" (RT_ZART_P01): the great seal of 15 m around Zart for 10 s: everything a seal does, and
 * decoys and projections inside break, heroes inside take 20% less damage.
 */
UCLASS()
class AFTERFORM_API UAbilityZartProtocol_AF : public UAbilityAwakening_AF
{
	GENERATED_BODY()

public:
	UAbilityZartProtocol_AF();

protected:
	virtual void OnAwaken() override;

	/** Radius of the great seal (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Zart", meta = (ClampMin = "100"))
	float ProtocolRadius = 1500.0f;
};
