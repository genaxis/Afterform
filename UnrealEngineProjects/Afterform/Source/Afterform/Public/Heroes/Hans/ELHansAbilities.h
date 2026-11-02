#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ELAbilityBlock.h"
#include "AbilitySystem/Abilities/ELAbilityMelee.h"
#include "ELHansAbilities.generated.h"

/**
 * Hans (GDD 12.4, 18.2): heavy swordsman, blocking, frontline pressure, broken armor.
 * Weapon: greatsword Nesk. Resource: Resolve.
 * These classes only hold Hans's numbers; the behaviour lives in the shared ability classes.
 */

/**
 * Three strikes with Nesk. Return Tree node RT_HANS_A01 "Nesk Returned" turns the third strike
 * into a wide cleave that hits up to 3 enemies.
 */
UCLASS()
class AFTERFORM_API UELAbilityHansNeskCombo : public UELAbilityMeleeCombo
{
	GENERATED_BODY()

public:
	UELAbilityHansNeskCombo();

protected:
	virtual FELMeleeStep GetEffectiveStep(int32 StepIndex) const override;

	/** Hit radius of the third strike when RT_HANS_A01 is unlocked. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hans")
	float WideCleaveRadius = 630.0f;

	/** Maximum targets of the third strike when RT_HANS_A01 is unlocked. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hans")
	int32 WideCleaveMaxTargets = 3;
};

/**
 * Overhead heavy strike with Nesk. Spends 30 Resolve to hit much harder.
 * Return Tree node RT_HANS_A02 "Weight of the Fallen Blade": every enemy it lands on gains Fracture.
 */
UCLASS()
class AFTERFORM_API UELAbilityHansHeavyStrike : public UELAbilityHeavyAttack
{
	GENERATED_BODY()

public:
	UELAbilityHansHeavyStrike();

protected:
	virtual void OnTargetStruck(AActor* Target) override;
};

/** Hans's heavy block: strong damage reduction, generous perfect window. */
UCLASS()
class AFTERFORM_API UELAbilityHansGuard : public UELAbilityBlock
{
	GENERATED_BODY()

public:
	UELAbilityHansGuard();
};

/**
 * Resolve rules (GDD 12.5): Hans gains Resolve by enduring pressure, blocking and landing heavy blows.
 * Return Tree node RT_HANS_E01 "Resolve from Impact": a perfect block brings a whole charge of the heavy strike on top.
 */
UCLASS()
class AFTERFORM_API UELAbilityHansResolve : public UELAbilityResourcePassive
{
	GENERATED_BODY()

public:
	UELAbilityHansResolve();

protected:
	virtual float GetEventGain(const FGameplayTag& Event, float Base) const override;

	/** Resolve a perfect block adds when RT_HANS_E01 is returned: the price of one empowered heavy strike. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hans", meta = (ClampMin = "0"))
	float ImpactCharge = 30.0f;
};
