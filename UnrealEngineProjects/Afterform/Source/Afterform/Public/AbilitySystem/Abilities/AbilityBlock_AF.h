#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/GameplayAbility_AF.h"
#include "AbilityBlock_AF.generated.h"

/**
 * Block / guard held on the secondary attack input (GDD 14.5).
 * - While held: State.Blocking, slower movement, the hero keeps facing the camera direction.
 * - The first PerfectBlockWindow seconds also grant State.PerfectBlockWindow: a hit then is fully negated
 *   and the attacker loses posture (a counter window).
 * - A normal block removes part of the damage, but the hero's posture still takes the hit: a guard can break.
 */
UCLASS()
class AFTERFORM_API UAbilityBlock_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityBlock_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** Ends the block when the input is released. */
	UFUNCTION()
	void OnBlockReleased(float TimeHeld);

	/** Server: punishes the attacker after a perfect block. */
	UFUNCTION()
	void OnPerfectBlock(FGameplayEventData Payload);

	/** Duration of the perfect block window at the start of the block, in seconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Block", meta = (ClampMin = "0"))
	float PerfectBlockWindow = 0.2f;

	/** Posture damage dealt to the attacker after a perfect block. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Block", meta = (ClampMin = "0"))
	float PerfectBlockCounterPosture = 35.0f;

	/** Ultimate charge (0..100) gained by a perfect block. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Block", meta = (ClampMin = "0"))
	float PerfectBlockUltimateCharge = 5.0f;
};

/**
 * Passive ability that turns gameplay events into personal resource (GDD 12.5: the resource
 * is earned through actions typical for the hero). Runs on the server for the whole run.
 * Example for Hans: perfect block +25 Resolve, blocked hit +8, taking damage +4.
 */
UCLASS()
class AFTERFORM_API UAbilityResourcePassive_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityResourcePassive_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** Grants the resource configured for the received event. */
	UFUNCTION()
	void OnResourceEvent(FGameplayEventData Payload);

	/** Resource gained per event tag. For Event.HitConfirmed the gain only happens when health damage was dealt. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Resource", meta = (ForceInlineRow))
	TMap<FGameplayTag, float> ResourcePerEvent;

	/** The resource an event brings: Base from ResourcePerEvent, a hero's Return Tree may add to it. */
	virtual float GetEventGain(const FGameplayTag& Event, float Base) const { return Base; }
};
