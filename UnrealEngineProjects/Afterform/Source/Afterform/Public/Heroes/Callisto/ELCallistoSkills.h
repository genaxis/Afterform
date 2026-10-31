#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ELAbilityAwakening.h"
#include "AbilitySystem/Abilities/ELAbilityRanged.h"
#include "Heroes/Callisto/ELCallistoCharacter.h"
#include "ELCallistoSkills.generated.h"

class AELCallistoCharacter;

/** Callisto's active abilities and Awakening (prototype kit, written into GDD 18.4). */

namespace ELCallistoRules
{
	/** Server: carries out an order. Target names Victim (or keeps the current Target, or the nearest enemy); Assault and Shield reach every hero within 15 m. Scale stretches the order, bEmpowered makes it stronger (Archive of War). */
	AFTERFORM_API void CarryOut(AELCallistoCharacter* Callisto, EELCallistoOrder Form, AActor* Victim, float Scale, bool bEmpowered);
}

/**
 * Base of Callisto's orders (RT_CALISTO_E02 "Three Forms of Command"): each costs a charge, but the sphere Firo keeps the
 * last order: the next order of the same form is free (RT_CALISTO_A04 "Repeated Decision").
 */
UCLASS(Abstract)
class AFTERFORM_API UELAbilityCallistoOrderBase : public UELAbilityRangedBase
{
	GENERATED_BODY()

public:
	UELAbilityCallistoOrderBase();

	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;

protected:
	/** The form this press gives. */
	virtual EELCallistoOrder GetForm(const FGameplayAbilityActorInfo* ActorInfo) const { return EELCallistoOrder::None; }

	/** True when Firo holds this form. */
	bool IsFree(const FGameplayAbilityActorInfo* ActorInfo) const;

	/** The pose is over. */
	UFUNCTION()
	void OnFinished();

	/** Commits, gives the order on the server, plays Clip; ends after the pose. */
	void GiveOrder(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, FName Clip, AActor* Victim);
};

/** Q - Order Target: the enemy under the crosshair (up to 30 m) becomes the Command Target for 8 s. A boss can be named too. */
UCLASS()
class AFTERFORM_API UELAbilityCallistoOrderTarget : public UELAbilityCallistoOrderBase
{
	GENERATED_BODY()

public:
	UELAbilityCallistoOrderTarget();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual FText GetFailureHint() const override;

protected:
	virtual EELCallistoOrder GetForm(const FGameplayAbilityActorInfo* ActorInfo) const override { return EELCallistoOrder::Target; }
};

/** C - Order (Callisto's special action): Assault, or Shield with the shield raised: for every hero within 15 m for 6 s. */
UCLASS()
class AFTERFORM_API UELAbilityCallistoOrder : public UELAbilityCallistoOrderBase
{
	GENERATED_BODY()

public:
	UELAbilityCallistoOrder();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	virtual EELCallistoOrder GetForm(const FGameplayAbilityActorInfo* ActorInfo) const override;
};

/**
 * X - Morf: Banner of Pressure (RT_CALISTO_A02): the banner stands 12 s, 9 m around it enemies are marked and allies gain
 * resources faster. Callisto runs faster for 2 s after planting it (RT_CALISTO_M02 "Command Repositioning").
 */
UCLASS()
class AFTERFORM_API UELAbilityCallistoBanner : public UELGameplayAbility
{
	GENERATED_BODY()

public:
	UELAbilityCallistoBanner();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The banner stands. */
	UFUNCTION()
	void OnPlanted();
};

/**
 * Z - Awakening "Archive of War" (RT_CALISTO_P01): the last three orders repeat half again as strong and long, and for
 * 10 s the Command Target does not fade.
 */
UCLASS()
class AFTERFORM_API UELAbilityCallistoArchive : public UELAbilityAwakening
{
	GENERATED_BODY()

public:
	UELAbilityCallistoArchive();

protected:
	virtual void OnAwaken() override;
};
