#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/AbilityBlock_AF.h"
#include "AbilitySystem/Abilities/AbilityMelee_AF.h"
#include "AbilitySystem/Abilities/AbilityMovement_AF.h"
#include "AbilitySystem/Abilities/AbilityRanged_AF.h"
#include "GwilAbilities_AF.generated.h"

/**
 * Gwil (GDD 12.4, 13.2, 18.3): scout archer, weak points, ranged pressure.
 * Weapon: bow Kasken. Resource: Focus, earned through scouting marks and weak point hits (GDD 12.5, 14.4).
 * He defends himself with distance and by leaving the attack line, not with a block (GDD 14.5).
 * These classes only hold Gwil's numbers; the behaviour lives in the shared ability classes.
 */

/** Quick Kasken arrow on a tap of the attack button. */
UCLASS()
class AFTERFORM_API UAbilityGwilQuickShot_AF : public UAbilityQuickShot_AF
{
	GENERATED_BODY()

public:
	UAbilityGwilQuickShot_AF();
};

/**
 * Drawn Kasken arrow on a held attack button. A full draw with 25 Focus becomes a focused arrow that pierces 3 enemies.
 * Return Tree node RT_GWIL_A01 "Kasken Returned": a fully drawn arrow that hits a weak point restores Focus.
 */
UCLASS()
class AFTERFORM_API UAbilityGwilChargedShot_AF : public UAbilityChargedShot_AF
{
	GENERATED_BODY()

public:
	UAbilityGwilChargedShot_AF();

protected:
	virtual float GetWeakPointResourceBonus(float ChargeFraction) const override;

	/** RT_GWIL_M01 "Tidal Step": right after a dodge the bow draws faster. */
	virtual float GetEffectiveDrawTime() const override;

	/** Share of the draw time left after a dodge when RT_GWIL_M01 is returned. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gwil", meta = (ClampMin = "0.1", ClampMax = "1"))
	float TidalDrawShare = 0.6f;

	/** Focus restored by a fully drawn weak point hit when RT_GWIL_A01 is unlocked. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gwil", meta = (ClampMin = "0"))
	float KaskenReturnedFocus = 15.0f;
};

/** Scout's aim on RMB: closer camera, weak points visible, a steady look marks the enemy for the team. */
UCLASS()
class AFTERFORM_API UAbilityGwilAim_AF : public UAbilityAim_AF
{
	GENERATED_BODY()

public:
	UAbilityGwilAim_AF();
};

/** Short kick on V (GDD 21.15: melee attack for ranged heroes) that pushes posture and buys distance. */
UCLASS()
class AFTERFORM_API UAbilityGwilKick_AF : public UAbilityMeleeCombo_AF
{
	GENERATED_BODY()

public:
	UAbilityGwilKick_AF();
};

/** Gwil's dash: longer and quicker than Hans's (he survives by leaving the attack line). */
UCLASS()
class AFTERFORM_API UAbilityGwilDodge_AF : public UAbilityDodge_AF
{
	GENERATED_BODY()

public:
	UAbilityGwilDodge_AF();

protected:
	virtual void OnDodgeDone() override;

	/** Seconds of the faster draw after a dodge (RT_GWIL_M01). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gwil", meta = (ClampMin = "0"))
	float TidalStepSeconds = 2.0f;
};

/**
 * Focus rules (GDD 12.5): weak point hit +12, marking an enemy +5, any landed hit +1. Spent by focused arrows.
 * Return Tree node RT_GWIL_E01 "Silent Focus": a weak point hit brings a whole charge of a focused arrow; four charges fill the bar.
 */
UCLASS()
class AFTERFORM_API UAbilityGwilFocus_AF : public UAbilityResourcePassive_AF
{
	GENERATED_BODY()

public:
	UAbilityGwilFocus_AF();

protected:
	virtual float GetEventGain(const FGameplayTag& Event, float Base) const override;

	/** Focus of a weak point hit when RT_GWIL_E01 is returned: the price of one focused arrow. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gwil", meta = (ClampMin = "0"))
	float SilentFocusCharge = 25.0f;
};
