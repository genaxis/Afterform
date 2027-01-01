#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/AbilityAwakening_AF.h"
#include "AbilitySystem/Abilities/AbilityRanged_AF.h"
#include "ZartSkills_AF.generated.h"

/** Zart's active abilities and Awakening (GDD 12.10). */

/** E - refills all anomaly charges; its enhanced cast prepares one large anomaly. */
UCLASS()
class AFTERFORM_API UAbilityZartRefill_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityZartRefill_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** Ends after drinking the flask. */
	UFUNCTION()
	void OnFinished();
};

/** C - sends small anomalies to the aimed enemy; each one returns and heals for damage it dealt. */
UCLASS()
class AFTERFORM_API UAbilityZartSmallAnomalies_AF : public UAbilityRangedBase_AF
{
	GENERATED_BODY()

public:
	UAbilityZartSmallAnomalies_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual FText GetFailureHint() const override;

protected:
	/** Launches the anomalies after the casting motion. */
	UFUNCTION()
	void OnReleased();

	/** One small anomaly. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Zart")
	FShotParameters_AF Shot;

	/** Number of anomalies in the temporary prototype version. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Zart", meta = (ClampMin = "1"))
	int32 AnomalyCount = 3;

	/** Damage returned as health by each ordinary anomaly. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Zart", meta = (ClampMin = "0"))
	float HealingPerDamage = 0.25f;

	/** Seconds a launched anomaly can pursue its target before disappearing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Zart", meta = (ClampMin = "0.1"))
	float TargetLifetime = 10.0f;

private:
	/** Enemy chosen when the cast starts. */
	TWeakObjectPtr<class ACharacterBase_AF> Target;

	/** True when the enhanced cast was paid for. */
	bool bEnhanced = false;
};

/** R - summons two anomalies around Zart or the ally under the crosshair. */
UCLASS()
class AFTERFORM_API UAbilityZartSummon_AF : public UAbilityAwakening_AF
{
	GENERATED_BODY()

public:
	UAbilityZartSummon_AF();

protected:
	virtual void OnAwaken() override;

	/** Finds a living ally under the crosshair; Zart is the fallback. */
	class AHeroCharacter_AF* FindAimedAlly() const;
};
