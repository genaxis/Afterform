#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "ELGameplayEffects.generated.h"

/**
 * Generic gameplay effects defined in C++ so the core combat loop works without editor assets.
 * Every effect reads its numbers from "SetByCaller" values (tags under Data.*),
 * which the code sets right before applying the effect.
 * Designers can still create Blueprint children of these classes to tweak them.
 */

/** Instant damage. Runs UELDamageExecution, which reads Data.Damage and Data.Posture. */
UCLASS()
class AFTERFORM_API UELDamageEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UELDamageEffect();
};

/** Instant change of the hero resource (Data.Resource) and ultimate charge (Data.Ultimate). Negative values spend. */
UCLASS()
class AFTERFORM_API UELResourceChangeEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UELResourceChangeEffect();
};

/** Instant healing (Data.Healing). */
UCLASS()
class AFTERFORM_API UELHealEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UELHealEffect();
};

/**
 * Lasts Data.Duration seconds and grants the tags added to the spec's DynamicGrantedTags.
 * Used for cooldowns (Cooldown.*) and short states (State.Open, State.Stunned, State.ReturnProtection...).
 * Because it is a real effect, the tags replicate to every client automatically.
 */
UCLASS()
class AFTERFORM_API UELTimedTagEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UELTimedTagEffect();
};

/** Return Protocol debuff (GDD 14.16): lasts Data.Duration seconds and lowers AttackPower by 30%. */
UCLASS()
class AFTERFORM_API UELReturnWeaknessEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UELReturnWeaknessEffect();
};

/** Return Protocol "minor scar" (GDD 14.16): lowers MaxHealth by 10% until it is removed when the dimension ends. */
UCLASS()
class AFTERFORM_API UELReturnScarEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UELReturnScarEffect();
};
