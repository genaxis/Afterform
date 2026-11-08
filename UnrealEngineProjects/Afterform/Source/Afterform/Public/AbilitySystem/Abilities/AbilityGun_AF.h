#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/AbilityRanged_AF.h"
#include "AbilityGun_AF.generated.h"

/**
 * One gun shot toward the crosshair (Nemo's blaster Vex, Rice's pistols): the projectile leaves the hand, the hand kicks,
 * and the ability waits Interval before it can fire again. With the WhileInputActive policy it keeps firing while the key
 * is held. Hero kits change the shot (ModifyShot) and react to it (OnShotFired: Rice's Heat).
 */
UCLASS()
class AFTERFORM_API UAbilityGunShot_AF : public UAbilityRangedBase_AF
{
	GENERATED_BODY()

public:
	UAbilityGunShot_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The pause after the shot is over. */
	UFUNCTION()
	void OnIntervalOver();

	/** Server: last changes to the shot before it flies (bonuses of states). */
	virtual void ModifyShot(FShotParameters_AF& InOutShot) {}

	/** Server: the shot left the gun (Rice's Heat rises). */
	virtual void OnShotFired() {}

	/** Seconds between two shots now (faster under some Awakenings). */
	virtual float GetInterval() const { return Interval; }

	/** The shot kicks like a heavy one (both of Rice's hands; Umas's precision shot). Decided on every machine. */
	virtual bool IsHeavyShot() const { return bBothHands; }

	/** The shot. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gun")
	FShotParameters_AF Shot;

	/** Seconds between two shots. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gun", meta = (ClampMin = "0.03"))
	float Interval = 0.2f;

	/** Two guns: the shots come from the right and the left hand in turn (the muzzle's side flips). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gun")
	bool bAlternateHands = false;

	/** One gun in the left hand (Nemo's Vex): the muzzle on the left side of the body. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gun")
	bool bFromLeftHand = false;

	/** Both hands fire together (one heavier shot, both hands kick). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gun")
	bool bBothHands = false;

	/** Cosmetic arc of the kick: 0 = Nemo's blaster recoil, otherwise the side of the hand (+ right, - left). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gun")
	float KickArc = 20.0f;

private:
	/** The next shot comes from the left hand (with bAlternateHands). */
	bool bLeftNext = false;
};
