#pragma once

#include "CoreMinimal.h"
#include "Characters/ELHeroCharacter.h"
#include "ELSpiteCharacter.generated.h"

/**
 * Spite, the jester (GDD 12.4, 13.9, 18.10). Same hero rules as every hero; differs by his kit (tricks out of the bag
 * Moka, the grenade Kumo, decoys and traps) and his resource Trick (0-5 charges, earned when enemies fall for a trick).
 * A HeroData asset (DA_ELHeroSpite) gives him his model, the thrower pose style and numbers.
 */
UCLASS(Blueprintable)
class AFTERFORM_API AELSpiteCharacter : public AELHeroCharacter
{
	GENERATED_BODY()

public:
	AELSpiteCharacter();

	virtual TArray<FString> GetControlsHint() const override;

	/** Trick is shown as jester masks. */
	virtual EELResourcePip GetResourcePip() const override { return EELResourcePip::Mask; }
};
