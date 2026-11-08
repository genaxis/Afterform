#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/AbilityAwakening_AF.h"
#include "AbilitySystem/Abilities/AbilityRanged_AF.h"
#include "UmasSkills_AF.generated.h"

/** Umas's active abilities and Awakening (prototype kit, written into GDD 18.11). */

/**
 * Q - Relocate Cover (RT_UMAS_M01, RT_UMAS_M02 "Low Profile"): a low slide of 10 m (14 m after a precision shot). For
 * 2.5 s, or until his next shot, enemies lose him (State.Unseen).
 */
UCLASS()
class AFTERFORM_API UAbilityUmasRelocate_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityUmasRelocate_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The slide is over. */
	UFUNCTION()
	void OnSlideFinished();

	/** Length of the slide and after a precision shot (cm), its time (s), seconds enemies lose him. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Umas", meta = (ClampMin = "0"))
	float SlideDistance = 1000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Umas", meta = (ClampMin = "0"))
	float LongSlideDistance = 1400.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Umas", meta = (ClampMin = "0.05"))
	float SlideTime = 0.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Umas", meta = (ClampMin = "0"))
	float UnseenSeconds = 2.5f;

private:
	/** The slide already ended (the root motion and the safety net both report). */
	bool bFinished = false;
};

/**
 * X - Gibson: Positioning Kit (RT_UMAS_A02): Umas sets the kit at his feet for 20 s. Within 3.2 m of it he is settled:
 * Breath fills twice as fast, shots are 30% stronger and 20% more frequent, and he aims on one knee.
 */
UCLASS()
class AFTERFORM_API UAbilityUmasKit_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityUmasKit_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The kit is set. */
	UFUNCTION()
	void OnSet();
};

/**
 * C - Exima: Lens of Death (Umas's special action, RT_UMAS_A03): the drone flies to the crosshair (up to 40 m) and hovers
 * 8 s: enemies within 15 m are marked for the whole team, decoys and projections break.
 */
UCLASS()
class AFTERFORM_API UAbilityUmasDrone_AF : public UAbilityRangedBase_AF
{
	GENERATED_BODY()

public:
	UAbilityUmasDrone_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The pose is over. */
	UFUNCTION()
	void OnFinished();

	/** How far the drone flies (cm) and how high it hovers above the ground (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Umas", meta = (ClampMin = "100"))
	float FlyRange = 4000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Umas", meta = (ClampMin = "0"))
	float HoverHeight = 700.0f;
};

/**
 * Z - Awakening "One Line" (RT_UMAS_P01): for 8 s every shot pierces up to 4 enemies, Breath does not run out, and a
 * precision shot costs half.
 */
UCLASS()
class AFTERFORM_API UAbilityUmasOneLine_AF : public UAbilityAwakening_AF
{
	GENERATED_BODY()

public:
	UAbilityUmasOneLine_AF();
};
