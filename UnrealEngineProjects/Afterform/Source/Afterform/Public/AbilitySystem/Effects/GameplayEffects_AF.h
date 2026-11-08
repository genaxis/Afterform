#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GameplayEffects_AF.generated.h"

/**
 * Generic gameplay effects defined in C++ so the core combat loop works without editor assets.
 * Every effect reads its numbers from "SetByCaller" values (tags under Data.*),
 * which the code sets right before applying the effect.
 * Designers can still create Blueprint children of these classes to tweak them.
 */

/** Instant damage. Runs UDamageExecution_AF, which reads Data.Damage and Data.Posture. */
UCLASS()
class AFTERFORM_API UDamageEffect_AF : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UDamageEffect_AF();
};

/** Instant change of the hero resource (Data.Resource) and ultimate charge (Data.Ultimate). Negative values spend. */
UCLASS()
class AFTERFORM_API UResourceChangeEffect_AF : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UResourceChangeEffect_AF();
};

/** Instant healing (Data.Healing). */
UCLASS()
class AFTERFORM_API UHealEffect_AF : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UHealEffect_AF();
};

/**
 * Lasts Data.Duration seconds and grants the tags added to the spec's DynamicGrantedTags.
 * Used for cooldowns (Cooldown.*) and short states (State.Open, State.Stunned, State.ReturnProtection...).
 * Because it is a real effect, the tags replicate to every client automatically.
 */
UCLASS()
class AFTERFORM_API UTimedTagEffect_AF : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UTimedTagEffect_AF();
};

/** Return Protocol debuff (GDD 14.16): lasts Data.Duration seconds and lowers AttackPower by 30%. */
UCLASS()
class AFTERFORM_API UReturnWeaknessEffect_AF : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UReturnWeaknessEffect_AF();
};

/** Return Protocol "minor scar" (GDD 14.16): lowers MaxHealth by 10% until it is removed when the dimension ends. */
UCLASS()
class AFTERFORM_API UReturnScarEffect_AF : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UReturnScarEffect_AF();
};
