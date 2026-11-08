#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/GameplayAbility_AF.h"
#include "AbilityAwakening_AF.generated.h"

/**
 * Base of a hero's ultimate (Z): the Awakening of the Return Tree (GDD 14.2: an ultimate changes the state of the hero
 * or the encounter rules, not just a big number; GDD 18.1: Awakening temporarily changes the hero's primary rule).
 * It needs a full ultimate charge and spends all of it; while it lasts the hero carries AwakenedTag and gains no charge.
 * Subclasses do their part in OnAwaken (the chain zone, the constellation).
 */
UCLASS(Abstract)
class AFTERFORM_API UAbilityAwakening_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityAwakening_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;

	/** Seconds the Awakening lasts. */
	float GetAwakeningDuration() const { return Duration; }

protected:
	/** Server: the Awakening begins (spawn its zone, its effects...). */
	virtual void OnAwaken() {}

	/** The motion of this Awakening: the weapon style's Awaken clip unless a hero has one of its own (Gark, 2026-11-09). */
	virtual FName GetAwakenMotion() const;

	/** Seconds the Awakening lasts. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Awakening", meta = (ClampMin = "0.5"))
	float Duration = 10.0f;

	/** Tag the hero carries while the Awakening lasts (State.Awakening.*). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Awakening")
	FGameplayTag AwakenedTag;
};
