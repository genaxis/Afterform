#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ELAbilityBlock.h"
#include "AbilitySystem/Abilities/ELAbilityMelee.h"
#include "ELLancerAbilities.generated.h"

/**
 * Lancer (GDD 12.4, 13.7, 18.8): the spearman who holds the line and keeps his distance. Weapon: the spear Raito.
 * Resource: Impulse, earned by striking with the tip, at the far end of the spear's reach.
 * While Sky Pierce lasts, every thrust leaves a trail of light on the ground (ELLancerRules::LeaveTrail).
 */
namespace ELLancerRules
{
	/** Server: during Sky Pierce, the thrust of Step leaves a trail of light along it in front of Lancer. */
	AFTERFORM_API void LeaveTrail(const UELGameplayAbility& Ability, AActor* Lancer, const FELMeleeStep& Step);
}

/** Three quick thrusts of Raito: long and narrow, piercing up to two enemies in a line. */
UCLASS()
class AFTERFORM_API UELAbilityLancerThrusts : public UELAbilityMeleeCombo
{
	GENERATED_BODY()

public:
	UELAbilityLancerThrusts();

protected:
	virtual void OnStrikeImpact(const FELMeleeStep& Step) override;
};

/** Piercing Thrust: the whole body behind the spear, through up to three enemies in a line. */
UCLASS()
class AFTERFORM_API UELAbilityLancerPierce : public UELAbilityHeavyAttack
{
	GENERATED_BODY()

public:
	UELAbilityLancerPierce();

protected:
	virtual void OnStrikeImpact(const FELMeleeStep& Step) override;
};

/** Brace: the shaft across the body. Blocks half of a blow, a generous perfect window. */
UCLASS()
class AFTERFORM_API UELAbilityLancerBrace : public UELAbilityBlock
{
	GENERATED_BODY()

public:
	UELAbilityLancerBrace();
};

/**
 * Impulse rules (GDD 18.8, RT_LANCER_E01: hits at the spear's full reach give Impulse): a landed hit on an enemy at the
 * far part of the reach (the tip) gives much more Impulse than one up close; a perfect block gives some.
 */
UCLASS()
class AFTERFORM_API UELAbilityLancerImpulse : public UELGameplayAbility
{
	GENERATED_BODY()

public:
	UELAbilityLancerImpulse();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** A hit of Lancer landed. */
	UFUNCTION()
	void OnHitConfirmed(FGameplayEventData Payload);

	/** Lancer stopped a blow perfectly. */
	UFUNCTION()
	void OnPerfectBlock(FGameplayEventData Payload);

	/** From this distance to the enemy's body (cm) a hit counts as a tip hit. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer", meta = (ClampMin = "0"))
	float TipDistance = 560.0f;

	/** Impulse per tip hit, per close hit, per perfect block. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer", meta = (ClampMin = "0"))
	float PerTipHit = 8.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer", meta = (ClampMin = "0"))
	float PerCloseHit = 2.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Lancer", meta = (ClampMin = "0"))
	float PerPerfectBlock = 10.0f;
};
