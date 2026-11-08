#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/AbilityAwakening_AF.h"
#include "AbilitySystem/Abilities/AbilityMelee_AF.h"
#include "HansSkills_AF.generated.h"

class UAbilitySystemComponent;

/**
 * Hans's active abilities and Awakening (prototype kit, written into GDD 18.2). They build on Fracture
 * (ACharacterBase_AF::AddFracture): three stacks split an enemy's armor - Carapace Crack, +25% damage and posture damage.
 */

/** Q - Anvil Strike: a short lunge (~5 m) and an overhead blow along a line; opens a target and closes the distance. */
UCLASS()
class AFTERFORM_API UAbilityHansAnvilStrike_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityHansAnvilStrike_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The blow lands. */
	UFUNCTION()
	void OnImpact();

	/** Recovery is over. */
	UFUNCTION()
	void OnRecovered();

	/** The blow: damage, reach and timing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hans")
	FMeleeStep_AF Strike;

	/** Forward and upward speed of the lunge (cm/s). With x3 gravity the lunge covers about 5 m. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hans", meta = (ClampMin = "0"))
	float LungeSpeed = 1800.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hans", meta = (ClampMin = "0"))
	float LungeUpSpeed = 450.0f;

	/** Fracture stacks the blow adds to every enemy it hits. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hans", meta = (ClampMin = "0"))
	int32 FractureStacks = 1;
};

/**
 * X - Stand on the Bridge (GDD 13.1: Hans held the chain bridge with his body): for a few seconds Hans blocks from every
 * side, the first blow is a perfect block, and the heroes behind him take 30% less damage.
 */
UCLASS()
class AFTERFORM_API UAbilityHansBridgeStance_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityHansBridgeStance_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/** Seconds the stance lasts. */
	float GetStanceDuration() const { return Duration; }

protected:
	/** The first blow was stopped perfectly: the window closes, the attacker reels. */
	UFUNCTION()
	void OnPerfectBlock(FGameplayEventData Payload);

	/** Server: refreshes which heroes are sheltered behind Hans, then schedules the next check. */
	UFUNCTION()
	void OnShelterCheck();

	/** The stance is over. */
	UFUNCTION()
	void OnStanceOver();

	/** Server: puts State.Sheltered on Wanted and takes it off the others. */
	void SyncSheltered(const TArray<TWeakObjectPtr<UAbilitySystemComponent>>& Wanted);

	/** Seconds the stance lasts. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hans", meta = (ClampMin = "0.5"))
	float Duration = 4.0f;

	/** How far behind Hans an ally is sheltered (cm), and how much "behind" counts (dot product with Hans's back). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hans", meta = (ClampMin = "0"))
	float ShelterRadius = 1500.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hans")
	float ShelterDot = 0.2f;

	/** Posture damage dealt to the attacker whose blow was stopped perfectly. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hans", meta = (ClampMin = "0"))
	float CounterPosture = 40.0f;

private:
	/** Hero ability systems sheltered behind Hans now. */
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> Sheltered;
};

/**
 * C - Sundering: Nesk is driven into the ground. Spends all Resolve (at least 30, at most 60); the more it spends,
 * the harder the blow to every enemy around Hans. Adds Fracture to all of them.
 */
UCLASS()
class AFTERFORM_API UAbilityHansSunder_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityHansSunder_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	/** Resolve spent by the last use (server). */
	float GetLastResolveSpent() const { return ResolveSpent; }

protected:
	/** The ground is struck. */
	UFUNCTION()
	void OnImpact();

	/** Recovery is over. */
	UFUNCTION()
	void OnRecovered();

	/** Resolve spent above the base cost when the hero has it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hans", meta = (ClampMin = "0"))
	float ExtraResolve = 30.0f;

	/** Radius of the blow around Hans (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hans", meta = (ClampMin = "0"))
	float Radius = 750.0f;

	/** Damage = BaseDamage + DamagePerResolve x spent; posture damage = PosturePerResolve x spent. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hans", meta = (ClampMin = "0"))
	float BaseDamage = 12.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hans", meta = (ClampMin = "0"))
	float DamagePerResolve = 0.6f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hans", meta = (ClampMin = "0"))
	float PosturePerResolve = 1.0f;

	/** Time from the press to the blow, and after it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hans", meta = (ClampMin = "0"))
	float WindupTime = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hans", meta = (ClampMin = "0"))
	float RecoveryTime = 0.6f;

private:
	/** Resolve spent by the current use (server). */
	float ResolveSpent = 0.0f;
};

/**
 * Z - Awakening "Grace of the Fall" (GDD 18.2, RT_HANS_P01): Hans creates a chain zone (AChainZone_AF). Enemies in it are
 * slowed, and while the Awakening lasts every hit of Hans on them adds Fracture.
 */
UCLASS()
class AFTERFORM_API UAbilityHansGraceOfTheFall_AF : public UAbilityAwakening_AF
{
	GENERATED_BODY()

public:
	UAbilityHansGraceOfTheFall_AF();

protected:
	virtual void OnAwaken() override;

	/** Radius of the chain zone (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hans", meta = (ClampMin = "100"))
	float ZoneRadius = 1200.0f;
};
