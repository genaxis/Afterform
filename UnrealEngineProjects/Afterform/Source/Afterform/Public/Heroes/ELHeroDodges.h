#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ELAbilityMovement.h"
#include "ELHeroDodges.generated.h"

// The dodges of Hans, Gark and Lancer (the owner's decision of 2026-11-02: every hero escapes in its own way). Since
// 2026-11-07 only eight heroes have a dodge at all (Nemo, Okin, Rice and Umas escape with their own skills and the shared
// dash) and a dodge recovers in 3.5-5 s. Prototype numbers; the dodges of Gwil, Callisto, Frida, Spite and Zart live with their kits.

/** Hans: Iron Roll, a heavy forward combat roll. */
UCLASS()
class AFTERFORM_API UELAbilityHansDodge : public UELAbilityDodge
{
	GENERATED_BODY()

public:
	UELAbilityHansDodge();
};

/** Gark: Grim Stride, a heavy stride forward that shoves common enemies aside. */
UCLASS()
class AFTERFORM_API UELAbilityGarkDodge : public UELAbilityDodge
{
	GENERATED_BODY()

public:
	UELAbilityGarkDodge();
};

/** Lancer: Pole Vault, a long leap forward and up on the spear. */
UCLASS()
class AFTERFORM_API UELAbilityLancerDodge : public UELAbilityDodge
{
	GENERATED_BODY()

public:
	UELAbilityLancerDodge();
};
