#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/AbilityAwakening_AF.h"
#include "AbilitySystem/Abilities/AbilityRanged_AF.h"
#include "GwilSkills_AF.generated.h"

class ACharacterBase_AF;

/** Gwil's active abilities and Awakening (prototype kit, written into GDD 18.3). They live on marks and Focus. */

/** Q - Ebb: Gwil leaps back (~9 m) and shoots forward in the air; the arrow slows its target. Escapes flankers. */
UCLASS()
class AFTERFORM_API UAbilityGwilEbbLeap_AF : public UAbilityRangedBase_AF
{
	GENERATED_BODY()

public:
	UAbilityGwilEbbLeap_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The arrow leaves the bow in the air. */
	UFUNCTION()
	void OnShoot();

	/** The leap is over. */
	UFUNCTION()
	void OnLanded();

	/** The slowing arrow. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gwil")
	FShotParameters_AF Shot;

	/** Backward and upward speed of the leap (cm/s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gwil", meta = (ClampMin = "0"))
	float LeapSpeed = 1900.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gwil", meta = (ClampMin = "0"))
	float LeapUpSpeed = 700.0f;
};

/**
 * X - Dexo Volley (GDD 13.2: after Gwil's death the quiver Dexo kept firing faint arrows at the marked point): the quiver
 * wakes and fires ArrowCount faint arrows over a few seconds at the marked enemies, each curving toward the weak point.
 * Without a marked enemy it takes the one under the crosshair (or the nearest in front) and marks it.
 */
UCLASS()
class AFTERFORM_API UAbilityGwilDexoVolley_AF : public UAbilityRangedBase_AF
{
	GENERATED_BODY()

public:
	UAbilityGwilDexoVolley_AF();

	/** Dexo needs a marked enemy or one in front. */
	virtual FText GetFailureHint() const override { return NSLOCTEXT("Afterform", "DexoNoTarget", "No enemy for Dexo"); }

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** One arrow leaves the quiver. */
	UFUNCTION()
	void OnArrow();

	/** Chooses the enemies of the volley (marked ones first). */
	void ChooseTargets();

	/** A faint living arrow. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gwil")
	FShotParameters_AF Arrow;

	/** Arrows in the volley and seconds between them. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gwil", meta = (ClampMin = "1"))
	int32 ArrowCount = 6;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gwil", meta = (ClampMin = "0.05"))
	float ArrowInterval = 0.5f;

	/** How far marked enemies can be for the volley (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gwil", meta = (ClampMin = "100"))
	float VolleyRange = 6000.0f;

	/** Seconds the volley marks an enemy it chose without a mark. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gwil", meta = (ClampMin = "0"))
	float MarkSeconds = 8.0f;

private:
	/** Enemies of the current volley. */
	TArray<TWeakObjectPtr<ACharacterBase_AF>> Targets;

	/** Arrows fired so far in the current volley. */
	int32 ArrowsFired = 0;
};

/** C - Coral Snare: a coral ring set on the ground in front of Gwil (ASnareTrap_AF): roots and marks the first enemy. */
UCLASS()
class AFTERFORM_API UAbilityGwilCoralSnare_AF : public UAbilityRangedBase_AF
{
	GENERATED_BODY()

public:
	UAbilityGwilCoralSnare_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** How far in front of Gwil the snare is set (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Gwil", meta = (ClampMin = "0"))
	float PlaceDistance = 350.0f;
};

/**
 * Z - Awakening "Constellation Kasken" (GDD 18.3, RT_GWIL_P01: marked targets are connected by lines of Focus; damage to
 * one target partially carries across to linked targets): for a while 40% of the damage dealt to a marked enemy
 * reaches every other marked enemy nearby, every drawn shot marks what it hits, the bow draws 30% faster and a focused
 * shot costs no Focus. The lines are drawn by AGwilCharacter_AF.
 */
UCLASS()
class AFTERFORM_API UAbilityGwilConstellation_AF : public UAbilityAwakening_AF
{
	GENERATED_BODY()

public:
	UAbilityGwilConstellation_AF();
};
