#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/AbilityBlock_AF.h"
#include "AbilitySystem/Abilities/AbilityMelee_AF.h"
#include "AbilitySystem/Abilities/AbilityRanged_AF.h"
#include "ZartAbilities_AF.generated.h"

/** Zart's staff attacks, anomaly shot and enhancement input (GDD 12.10). */

/** LMB - Musta: three staff strikes. */
UCLASS()
class AFTERFORM_API UAbilityZartMusta_AF : public UAbilityMeleeCombo_AF
{
	GENERATED_BODY()

public:
	UAbilityZartMusta_AF();
};

/** Hold LMB - fires one charged anomaly. */
UCLASS()
class AFTERFORM_API UAbilityZartAnomaly_AF : public UAbilityRangedBase_AF
{
	GENERATED_BODY()

public:
	UAbilityZartAnomaly_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual FText GetFailureHint() const override;

protected:
	/** Ordinary anomaly flight and impact. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Zart")
	FShotParameters_AF Shot;

	/** Larger anomaly after enhanced Charge Replenishment. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Zart")
	FShotParameters_AF EnhancedShot;

	/** Short recovery after releasing an anomaly. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Zart", meta = (ClampMin = "0"))
	float RecoveryTime = 0.45f;

	/** Ends after the release motion. */
	UFUNCTION()
	void OnRecovered();
};

/** RMB - staff guard. */
UCLASS()
class AFTERFORM_API UAbilityZartGuard_AF : public UAbilityBlock_AF
{
	GENERATED_BODY()

public:
	UAbilityZartGuard_AF();
};

/** Side mouse button / LB: holds the modifier of Zart's enhanced skills. */
UCLASS()
class AFTERFORM_API UAbilityZartEnhance_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityZartEnhance_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** Clears the modifier on input release. */
	UFUNCTION()
	void OnReleased(float TimeHeld);
};
