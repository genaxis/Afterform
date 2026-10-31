#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ELAbilityAwakening.h"
#include "AbilitySystem/Abilities/ELAbilityRanged.h"
#include "ELSpiteSkills.generated.h"

/** Spite's active abilities and Awakening (prototype kit, written into GDD 18.10). */

/**
 * Q - Jack-in-the-Box: Spite drops a spring box at his feet and it throws him 9 m back and up. The box stays 10 s: the
 * first enemy that steps on it is thrown up and stunned (Spite gets Trick).
 */
UCLASS()
class AFTERFORM_API UELAbilitySpiteSpring : public UELGameplayAbility
{
	GENERATED_BODY()

public:
	UELAbilitySpiteSpring();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The jump is under way: the ability is over. */
	UFUNCTION()
	void OnSprung();

	/** Backward and upward speed of the jump (cm/s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Spite", meta = (ClampMin = "0"))
	float BackSpeed = 1000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Spite", meta = (ClampMin = "0"))
	float UpSpeed = 1500.0f;
};

/**
 * X - Wrong Gift (RT_SPITE_A03): Spite tosses a jester doll to the crosshair (up to 15 m). For 6 s it draws every common
 * and elite enemy within 12 m; three blows break it, and it bursts into a random trick when it breaks or its time is up.
 */
UCLASS()
class AFTERFORM_API UELAbilitySpiteGift : public UELAbilityRangedBase
{
	GENERATED_BODY()

public:
	UELAbilitySpiteGift();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The doll lands. */
	UFUNCTION()
	void OnLanded();

	/** How far the doll is tossed (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Spite", meta = (ClampMin = "100"))
	float TossRange = 1500.0f;

private:
	/** Where the doll lands (the ground). */
	FVector Landing = FVector::ZeroVector;
};

/**
 * C - Target Error (Spite's special action; GDD 12.x "False System Signal"): a false target sign on the enemy under the
 * crosshair for 6 s. Other enemies within 12 m attack it instead of the heroes, and their blows hurt it. Bosses see
 * through it (they are neither marked nor fooled).
 */
UCLASS()
class AFTERFORM_API UELAbilitySpiteTargetError : public UELAbilityRangedBase
{
	GENERATED_BODY()

public:
	UELAbilitySpiteTargetError();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual FText GetFailureHint() const override;

protected:
	/** The pose is over. */
	UFUNCTION()
	void OnFinished();

	/** How far the sign can be hung (cm) and how long it stays (s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Spite", meta = (ClampMin = "100"))
	float SignRange = 3000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Spite", meta = (ClampMin = "0.5"))
	float SignSeconds = 6.0f;
};

/**
 * Z - Awakening "Final Joke" (RT_SPITE_P01): every decoy and spring of Spite bursts at once; for 10 s every Moka throw is
 * a trick, Kumo always has a full charge for free, and his silhouettes burst when they are hit.
 */
UCLASS()
class AFTERFORM_API UELAbilitySpiteFinalJoke : public UELAbilityAwakening
{
	GENERATED_BODY()

public:
	UELAbilitySpiteFinalJoke();

protected:
	virtual void OnAwaken() override;
};
