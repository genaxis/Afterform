#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/AbilityAwakening_AF.h"
#include "AbilitySystem/Abilities/AbilityRanged_AF.h"
#include "RiceSkills_AF.generated.h"

/** Rice's active abilities and Awakening (prototype kit, written into GDD 18.9). */

/**
 * Q - Sessil: Reactive Shift (GDD 18.9, RT_RICE_M01): the jetpack throws Rice 9 m where he moves, on the ground or in the air.
 * Ended in the air, it leaves him hovering for 1.2 s (State.Hovering: shots bring half the Heat). During Amber Rain it
 * extends the hover instead.
 */
UCLASS()
class AFTERFORM_API UAbilityRiceJetShift_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityRiceJetShift_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The dash is over. */
	UFUNCTION()
	void OnShiftFinished();

	/** Length of the dash (cm) and its time (s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice", meta = (ClampMin = "0"))
	float ShiftDistance = 900.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice", meta = (ClampMin = "0.05"))
	float ShiftTime = 0.22f;

	/** Seconds of hover after a dash in the air, and seconds a dash adds to Amber Rain's hover. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice", meta = (ClampMin = "0"))
	float HoverSeconds = 1.2f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice", meta = (ClampMin = "0"))
	float RainExtension = 2.0f;

private:
	/** The dash already ended (the root motion and the safety net both report). */
	bool bFinished = false;
};

/** X - Cross Volley (GDD 18.9, RT_RICE_A02): both pistols spray a fan of 10 bullets over 90 degrees in front; +30 Heat. */
UCLASS()
class AFTERFORM_API UAbilityRiceCrossfire_AF : public UAbilityRangedBase_AF
{
	GENERATED_BODY()

public:
	UAbilityRiceCrossfire_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The pose is over. */
	UFUNCTION()
	void OnFanFinished();

	/** One bullet of the fan. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice")
	FShotParameters_AF Bullet;

	/** Bullets in the fan, its width (degrees) and the Heat it brings. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice", meta = (ClampMin = "1"))
	int32 BulletCount = 10;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice", meta = (ClampMin = "0", ClampMax = "360"))
	float FanDegrees = 90.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice", meta = (ClampMin = "0"))
	float FanHeat = 30.0f;
};

/**
 * C - Amber Burst (GDD 18.9, RT_RICE_E01; Rice's special action): 8 strong shots at the enemy under the crosshair (they
 * follow it), stronger the hotter the pistols are; then the Heat drops to 0. Needs at least 20 Heat.
 */
UCLASS()
class AFTERFORM_API UAbilityRiceAmberBurst_AF : public UAbilityRangedBase_AF
{
	GENERATED_BODY()

public:
	UAbilityRiceAmberBurst_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual FText GetFailureHint() const override;

protected:
	/** The next shot of the burst. */
	UFUNCTION()
	void OnBurstShot();

	/** Shots in the burst and seconds between them. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice", meta = (ClampMin = "1"))
	int32 ShotCount = 8;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice", meta = (ClampMin = "0.02"))
	float ShotInterval = 0.08f;

	/** Damage of one shot when cold and at 100 Heat (the Heat at the press decides between them). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice", meta = (ClampMin = "0"))
	float ColdDamage = 6.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice", meta = (ClampMin = "0"))
	float HotDamage = 16.0f;

	/** How far the burst looks for the enemy under the crosshair (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice", meta = (ClampMin = "100"))
	float BurstRange = 6000.0f;

private:
	/** The shot of this burst (its damage set at the press), the enemy it follows, the shots left. */
	FShotParameters_AF BurstShot;
	TWeakObjectPtr<AActor> BurstTarget;
	int32 ShotsLeft = 0;
};

/**
 * Z - Awakening "Amber Rain" (GDD 18.9, RT_RICE_P01): Sessil lifts Rice into the air and holds him there for 8 s. The pistols
 * fire 50% faster and bring half the Heat; Reactive Shift extends the hover.
 */
UCLASS()
class AFTERFORM_API UAbilityRiceAmberRain_AF : public UAbilityAwakening_AF
{
	GENERATED_BODY()

public:
	UAbilityRiceAmberRain_AF();

protected:
	virtual void OnAwaken() override;

	/** Upward speed of the lift (cm/s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice", meta = (ClampMin = "0"))
	float LiftSpeed = 2200.0f;
};
