#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ELAbilityMovement.h"
#include "ELHeroDodges.generated.h"

// The dodges of the heroes that had the shared one until 2026-11-02 (the owner's decision: every hero escapes in its own way,
// the Risk of Rain 2 way). Prototype numbers; the dodges of Gwil, Callisto, Frida, Spite and Zart live with their kits.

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

/** Nemo: Blink, gone and standing farther on at once. */
UCLASS()
class AFTERFORM_API UELAbilityNemoDodge : public UELAbilityDodge
{
	GENERATED_BODY()

public:
	UELAbilityNemoDodge();
};

/** Okin: Toria Pull, the arm grips the ground ahead and pulls him far. */
UCLASS()
class AFTERFORM_API UELAbilityOkinDodge : public UELAbilityDodge
{
	GENERATED_BODY()

public:
	UELAbilityOkinDodge();
};

/** Rice: Jet Burst, the jetpack throws him fast and far, in the air too. */
UCLASS()
class AFTERFORM_API UELAbilityRiceDodge : public UELAbilityDodge
{
	GENERATED_BODY()

public:
	UELAbilityRiceDodge();
};

/** Umas: Tactical Roll, a low roll to the side. */
UCLASS()
class AFTERFORM_API UELAbilityUmasDodge : public UELAbilityDodge
{
	GENERATED_BODY()

public:
	UELAbilityUmasDodge();
};
