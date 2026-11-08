#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/AbilityMovement_AF.h"
#include "AbilitySystem/Abilities/AbilityRanged_AF.h"
#include "SpiteAbilities_AF.generated.h"

/**
 * Spite (GDD 12.4, 13.9, 18.10): the jester who fights with tricks instead of a weapon - things thrown out of the bag
 * Moka, the bouncing grenade Kumo, decoys and traps. Resource: Trick (0-5 charges), earned when enemies fall for a trick;
 * the grenade spends all of it.
 */
namespace SpiteThrow_AF
{
	/** Server: where a throw of Range cm along the crosshair lands (the first wall or ground on the way, or its end). */
	AFTERFORM_API FVector FindLandingPoint(const UWorld* World, const AActor* Thrower, const FVector& Muzzle, const FVector& Direction, float Range);
}

/**
 * LMB - Moka: Bag of Tricks (RT_SPITE_A01): quick throws of whatever is in the bag at the enemy under the crosshair; every
 * third throw is a random trick (a pop, smoke, a shard, a spark, a sour joke, or a small doll). During Final Joke every
 * throw is one.
 */
UCLASS()
class AFTERFORM_API UAbilitySpiteMoka_AF : public UAbilityRangedBase_AF
{
	GENERATED_BODY()

public:
	UAbilitySpiteMoka_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The thing leaves the hand. */
	UFUNCTION()
	void OnRelease();

	/** The thing lands. */
	UFUNCTION()
	void OnImpact();

	/** The throw is over. */
	UFUNCTION()
	void OnFinished();

	/** The hit of one throw. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Spite")
	FHitParameters_AF Hit;

	/** How far a throw reaches (cm), how fast the thing flies (cm/s), the radius of a trick (cm), seconds of one throw. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Spite", meta = (ClampMin = "100"))
	float Range = 1800.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Spite", meta = (ClampMin = "100"))
	float FlightSpeed = 4500.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Spite", meta = (ClampMin = "0"))
	float TrickRadius = 320.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Spite", meta = (ClampMin = "0.1"))
	float ThrowTime = 0.42f;

private:
	/** Throws so far in the chain (every third is a trick). */
	int32 ThrowCount = 0;

	/** This throw is a trick; the enemy it flies at; where it lands. */
	bool bTrick = false;
	TWeakObjectPtr<AActor> ThrowTarget;
	FVector ImpactPoint = FVector::ZeroVector;
};

/**
 * Hold LMB - Kumo: Grenade's Laugh (RT_SPITE_A02): the grenade flies to the crosshair in an arc, bounces once and bursts.
 * It spends all Trick: every charge makes it 20% stronger and wider; at 5 charges (or in Final Joke) a random trick
 * joins the blast (Bottomless Trick, no chance of failure).
 */
UCLASS()
class AFTERFORM_API UAbilitySpiteKumo_AF : public UAbilityRangedBase_AF
{
	GENERATED_BODY()

public:
	UAbilitySpiteKumo_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The grenade leaves the hand. */
	UFUNCTION()
	void OnThrow();

	/** The lob is over. */
	UFUNCTION()
	void OnFinished();

	/** Blast damage and radius (cm) without Trick, how far it can be thrown (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Spite", meta = (ClampMin = "0"))
	float BaseDamage = 20.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Spite", meta = (ClampMin = "50"))
	float BaseRadius = 450.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Spite", meta = (ClampMin = "100"))
	float ThrowRange = 2500.0f;
};

/** RMB: aiming a throw (a closer camera; Spite does not mark). */
UCLASS()
class AFTERFORM_API UAbilitySpiteAim_AF : public UAbilityAim_AF
{
	GENERATED_BODY()

public:
	UAbilitySpiteAim_AF();
};

/**
 * E - Crooked Bow (RT_SPITE_M01): the dodge leaves a false silhouette of Spite for 1.5 s; common enemies near it go for
 * it instead of him.
 */
UCLASS()
class AFTERFORM_API UAbilitySpiteDodge_AF : public UAbilityDodge_AF
{
	GENERATED_BODY()

public:
	UAbilitySpiteDodge_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
};

/**
 * Trick (GDD 18.10, RT_SPITE_E01 "Stored Trick"): every enemy that falls for a trick (a decoy it attacks, a spring it
 * steps on) gives a charge; one fooled by his silhouette also makes Spite run faster for a moment (Wrong Exit).
 */
UCLASS()
class AFTERFORM_API UAbilitySpiteTrick_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilitySpiteTrick_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** An enemy fell for a trick. */
	UFUNCTION()
	void OnFooled(FGameplayEventData Payload);

	/** Seconds of the speed of Wrong Exit. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Spite", meta = (ClampMin = "0"))
	float QuickenedSeconds = 2.5f;
};
