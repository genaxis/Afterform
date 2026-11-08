#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/AbilityGun_AF.h"
#include "Heroes/Gwil/GwilAbilities_AF.h"
#include "UmasAbilities_AF.generated.h"

/**
 * Umas (GDD 12.4, 13.10, 18.11): the sniper who wins by preparation. Weapons: the rifle Lefo, the positioning kit Gibson,
 * the drone Exima. Resource: Breath (0-100): it fills while he stands still and runs out while he moves.
 */

/**
 * LMB - Lefo: a slow heavy shot, half as strong without the scope. The first shot after a complete stop is 30% stronger
 * (First Breath). In the scope with 50+ Breath it is a precision shot: it spends all Breath, deals up to x3 and pierces.
 */
UCLASS()
class AFTERFORM_API UAbilityUmasShot_AF : public UAbilityGunShot_AF
{
	GENERATED_BODY()

public:
	UAbilityUmasShot_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** All the bonuses of the shot; the precision shot spends Breath here. */
	virtual void ModifyShot(FShotParameters_AF& InOutShot) override;

	/** Settled by the kit the rifle fires 20% more often. */
	virtual float GetInterval() const override;

	/** A precision shot kicks much harder. */
	virtual bool IsHeavyShot() const override { return bPrecision; }

	/** Breath a precision shot needs. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Umas", meta = (ClampMin = "0"))
	float PrecisionBreath = 50.0f;

private:
	/** This shot is a precision shot (decided before it is fired). */
	bool bPrecision = false;
};

/** RMB - the scope: a closer camera, and Breath fills twice as fast (Umas does not mark; his drone does). */
UCLASS()
class AFTERFORM_API UAbilityUmasAim_AF : public UAbilityAim_AF
{
	GENERATED_BODY()

public:
	UAbilityUmasAim_AF();
};

/** V - the rifle butt: pushes off an enemy that came too close. */
UCLASS()
class AFTERFORM_API UAbilityUmasButt_AF : public UAbilityGwilKick_AF
{
	GENERATED_BODY()

public:
	UAbilityUmasButt_AF();
};

/**
 * Breath (GDD 18.11, RT_UMAS_E01 "Sniper's Breath"): fills 20 a second after half a second of standing still, twice as
 * fast in the scope and again by the kit; runs out 30 a second while he moves (not during One Line). Keeps him settled by
 * his kit, and gives half the Breath back when a precision shot kills (Final Exhale).
 */
UCLASS()
class AFTERFORM_API UAbilityUmasBreath_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityUmasBreath_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** One step of breathing (every StepSeconds). */
	UFUNCTION()
	void OnStep();

	/** A hit of Umas landed. */
	UFUNCTION()
	void OnHitConfirmed(FGameplayEventData Payload);

	/** Seconds between two steps. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Umas", meta = (ClampMin = "0.02"))
	float StepSeconds = 0.1f;

	/** Breath gained standing still and lost moving, per second. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Umas", meta = (ClampMin = "0"))
	float GainPerSecond = 20.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Umas", meta = (ClampMin = "0"))
	float LossPerSecond = 30.0f;
};
