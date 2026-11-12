#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/AbilityAwakening_AF.h"
#include "AbilitySystem/Abilities/AbilityRanged_AF.h"
#include "LancerSkills_AF.generated.h"

/** Lancer's active abilities and Awakening (prototype kit, written into GDD 18.8). */

/**
 * Q - Ash Lunge (GDD 18.8, RT_LANCER_M01 "Lunge Through Ash"): Lancer rushes 12 m straight ahead along the spear,
 * striking every enemy on his path.
 */
UCLASS()
class AFTERFORM_API UAbilityLancerLunge_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityLancerLunge_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	/** Halfway through the rush: everyone on the path is struck. */
	UFUNCTION()
	void OnStrikePath();

	/** The rush is over. */
	UFUNCTION()
	void OnLungeFinished();

	/** The hit dealt to every enemy on the path. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer")
	FHitParameters_AF Hit;

	/** Length of the rush (cm), its time (s), how wide the path is (cm to each side) and how many it can strike. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer", meta = (ClampMin = "0"))
	float LungeDistance = 1200.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer", meta = (ClampMin = "0.05"))
	float LungeTime = 0.3f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer", meta = (ClampMin = "0"))
	float PathWidth = 220.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer", meta = (ClampMin = "1"))
	int32 MaxTargets = 6;

private:
	/** Where the rush started and its direction (to find who stands on the path). */
	FVector LungeStart = FVector::ZeroVector;
	FVector LungeDirection = FVector::ForwardVector;
	bool bFinished = false;
};

/**
 * X - Hold the Line (GDD 13.7: nobody crosses the chain span until the evacuation is over): Raito is planted and draws a
 * 14 m line across the ground in front of Lancer for 5 s. An enemy that steps on it is thrown back and slowed.
 */
UCLASS()
class AFTERFORM_API UAbilityLancerHoldLine_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityLancerHoldLine_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The spear is pulled out again. */
	UFUNCTION()
	void OnPlanted();

	/** How far in front the line is drawn, how long it is and how long it stays. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer", meta = (ClampMin = "0"))
	float LineDistance = 450.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer", meta = (ClampMin = "100"))
	float LineLength = 1400.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer", meta = (ClampMin = "0.5"))
	float LineSeconds = 5.0f;

	/** Seconds Lancer keeps the spear planted (the pose). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer", meta = (ClampMin = "0.1"))
	float PlantTime = 0.6f;
};

/**
 * C - Thrown Raito (GDD 13.7: he threw Raito forward, pierced the hook and caught the spear on the chain): the spear
 * flies 22 m along the crosshair through every enemy on its line, and Lancer pulls himself after it to the farthest one.
 */
UCLASS()
class AFTERFORM_API UAbilityLancerThrow_AF : public UAbilityRangedBase_AF
{
	GENERATED_BODY()

public:
	UAbilityLancerThrow_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The spear leaves the hand. */
	UFUNCTION()
	void OnRelease();

	/** Lancer pulls himself after the spear. */
	UFUNCTION()
	void OnPull();

	/** The pull is over. */
	UFUNCTION()
	void OnFinished();

	/** The hit dealt to every enemy on the line. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer")
	FHitParameters_AF Hit;

	/** How far the spear flies (cm), how wide its line is (cm), how many it pierces. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer", meta = (ClampMin = "100"))
	float ThrowRange = 2200.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer", meta = (ClampMin = "0"))
	float LineRadius = 110.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer", meta = (ClampMin = "1"))
	int32 MaxTargets = 6;

	/** Time from the press to the release, and of the pull (s); how far short of the last enemy Lancer stops (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer", meta = (ClampMin = "0"))
	float ReleaseTime = 0.22f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer", meta = (ClampMin = "0.05"))
	float PullTime = 0.3f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer", meta = (ClampMin = "0"))
	float StopShort = 280.0f;

private:
	/** Where the spear flies from and along, and how far Lancer will be pulled (0 = nobody was hit). */
	FVector Muzzle = FVector::ZeroVector;
	FVector Direction = FVector::ForwardVector;
	float PullDistance = 0.0f;
};

/**
 * Z - Awakening "Sky Pierce" (GDD 18.8, RT_LANCER_P01): Lancer's dragon dives along the crosshair and strikes every
 * enemy on 30 m of its path; then for a while every thrust of Raito leaves a trail of light that hurts enemies on it.
 */
UCLASS()
class AFTERFORM_API UAbilityLancerSkyPierce_AF : public UAbilityAwakening_AF
{
	GENERATED_BODY()

public:
	UAbilityLancerSkyPierce_AF();

protected:
	virtual void OnAwaken() override;

	/** The dive: how far ahead it strikes (cm), how wide its path is (cm), its hit. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer", meta = (ClampMin = "0"))
	float DiveLength = 3000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer", meta = (ClampMin = "0"))
	float DiveWidth = 450.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer")
	FHitParameters_AF DiveHit;
};
