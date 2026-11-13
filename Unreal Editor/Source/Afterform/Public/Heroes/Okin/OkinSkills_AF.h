#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/AbilityAwakening_AF.h"
#include "AbilitySystem/Abilities/AbilityMelee_AF.h"
#include "AbilitySystem/Abilities/AbilityRanged_AF.h"
#include "OkinSkills_AF.generated.h"

/** Okin's active abilities and Awakening (prototype kit, written into GDD 18.27). */

/**
 * Hold LMB - Leader's Grip (RT_OKIN_A02, RT_OKIN_A03 "Command Target"): Toria flies 14 m along the crosshair. A common enemy is
 * pulled in and stunned for 1 s, an elite loses the attack it was preparing, a boss only takes posture damage. It carries the mark.
 */
UCLASS()
class AFTERFORM_API UAbilityOkinGrip_AF : public UAbilityRangedBase_AF
{
	GENERATED_BODY()

public:
	UAbilityOkinGrip_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual FText GetFailureHint() const override;

protected:
	/** The arm reaches the enemy. */
	UFUNCTION()
	void OnReached();

	/** The arm is back. */
	UFUNCTION()
	void OnFinished();

	/** How far it reaches (cm), seconds a common enemy stays stunned, seconds of the mark. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Okin", meta = (ClampMin = "100"))
	float GripRange = 1400.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Okin", meta = (ClampMin = "0"))
	float StunSeconds = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Okin", meta = (ClampMin = "0.5"))
	float MarkSeconds = 8.0f;

	/** What a boss takes instead. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Okin")
	FHitParameters_AF BossHit;

private:
	/** The enemy the arm flies at. */
	TWeakObjectPtr<AActor> Victim;
};

/** Q - Command Dash (RT_OKIN_M01): a rush of up to 12 m at the enemy under the crosshair (or straight ahead); the blow marks it if there is no mark. */
UCLASS()
class AFTERFORM_API UAbilityOkinDash_AF : public UAbilityRangedBase_AF
{
	GENERATED_BODY()

public:
	UAbilityOkinDash_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The rush ends in a blow. */
	UFUNCTION()
	void OnArrived();

	/** The recovery is over. */
	UFUNCTION()
	void OnFinished();

	/** The blow. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Okin")
	FHitParameters_AF Hit;

	/** How far the rush goes (cm), how far the blow reaches (cm), seconds of the mark it leaves. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Okin", meta = (ClampMin = "100"))
	float DashDistance = 1200.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Okin", meta = (ClampMin = "100"))
	float Reach = 750.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Okin", meta = (ClampMin = "0.5"))
	float MarkSeconds = 5.0f;

private:
	/** The enemy he rushes at, if any. */
	TWeakObjectPtr<AActor> Victim;
};

/**
 * X - Pointing Arm (the hero's item of GDD 12.4, a prototype reading of GDD 13.26): for 5 s Okin holds Toria raised and cannot
 * attack. Heroes within 15 m take 20% less damage, and Distortion leaves them and does not build up.
 */
UCLASS()
class AFTERFORM_API UAbilityOkinPoint_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityOkinPoint_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** He lowers the arm. */
	UFUNCTION()
	void OnFinished();

	/** Seconds the arm stays up and how far it reaches (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Okin", meta = (ClampMin = "0.5"))
	float HoldSeconds = 5.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Okin", meta = (ClampMin = "100"))
	float CoverRadius = 1500.0f;
};

/**
 * C - Rift Palm (RT_OKIN_A04, Okin's special action): spends all Authority from 40 to 100 on the mark and takes the mark off:
 * 20 + 0.5 x Authority damage, 30 + Authority posture, half of it within 6 m around the target. At 100 it also stuns (not a
 * boss) for 1.5 s. With no mark in reach it strikes ahead at half strength.
 */
UCLASS()
class AFTERFORM_API UAbilityOkinPalm_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityOkinPalm_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The palm lands. */
	UFUNCTION()
	void OnImpact();

	/** The recovery is over. */
	UFUNCTION()
	void OnRecovered();

	/** How far the palm reaches the mark (cm), the radius around it (cm), the reach of a blow with no mark (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Okin", meta = (ClampMin = "100"))
	float MarkReach = 1200.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Okin", meta = (ClampMin = "100"))
	float SplashRadius = 600.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Okin", meta = (ClampMin = "100"))
	float FreeReach = 800.0f;

	/** Seconds from the press to the impact, and the recovery. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Okin", meta = (ClampMin = "0"))
	float WindupTime = 0.45f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Okin", meta = (ClampMin = "0"))
	float RecoveryTime = 0.45f;

private:
	/** Authority put into this blow (server). */
	float Spent = 0.0f;
};

/**
 * Z - Awakening "Rift Command" (RT_OKIN_P01): a zone of 14 m around Okin for 10 s: 30% of any hero's damage to the mark gathers
 * into one strike of Toria (at most 150). It lands, with as much posture damage, when time runs out or on a second press.
 */
UCLASS()
class AFTERFORM_API UAbilityOkinRiftCommand_AF : public UAbilityAwakening_AF
{
	GENERATED_BODY()

public:
	UAbilityOkinRiftCommand_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;

protected:
	virtual void OnAwaken() override;

	/** True while the zone stands: the key then releases the strike, free of charge. */
	static bool IsRunning(const FGameplayAbilityActorInfo* ActorInfo);
};
