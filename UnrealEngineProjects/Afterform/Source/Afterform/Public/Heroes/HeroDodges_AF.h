#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/AbilityMovement_AF.h"
#include "HeroDodges_AF.generated.h"

// The dodges of Hans, Gark and Lancer (the owner's decision of 2026-11-02: every hero escapes in its own way). Since
// 2026-11-07 only eight heroes have a dodge at all (Nemo, Okin, Rice and Umas escape with their own skills and the shared
// dash) and a dodge recovers in 3.5-5 s. Prototype numbers; the dodges of Gwil, Callisto, Frida, Spite and Zart live with their kits.

/** Hans: Iron Roll, a heavy forward combat roll. */
UCLASS()
class AFTERFORM_API UAbilityHansDodge_AF : public UAbilityDodge_AF
{
	GENERATED_BODY()

public:
	UAbilityHansDodge_AF();
};

/** Gark: Grim Stride, a heavy stride forward that shoves common enemies aside. */
UCLASS()
class AFTERFORM_API UAbilityGarkDodge_AF : public UAbilityDodge_AF
{
	GENERATED_BODY()

public:
	UAbilityGarkDodge_AF();
};

/** Lancer: Pole Vault, a long leap forward and up on the spear. */
UCLASS()
class AFTERFORM_API UAbilityLancerDodge_AF : public UAbilityDodge_AF
{
	GENERATED_BODY()

public:
	UAbilityLancerDodge_AF();
};
