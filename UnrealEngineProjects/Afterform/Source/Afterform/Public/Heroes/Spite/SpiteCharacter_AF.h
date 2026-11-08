#pragma once

#include "CoreMinimal.h"
#include "Characters/HeroCharacter_AF.h"
#include "SpiteCharacter_AF.generated.h"

/**
 * Spite, the jester (GDD 12.4, 13.9, 18.10). Same hero rules as every hero; differs by his kit (tricks out of the bag
 * Moka, the grenade Kumo, decoys and traps) and his resource Trick (0-5 charges, earned when enemies fall for a trick).
 * A HeroData asset (DA_HeroSpite) gives him his model, the thrower pose style and numbers.
 */
UCLASS(Blueprintable)
class AFTERFORM_API ASpiteCharacter_AF : public AHeroCharacter_AF
{
	GENERATED_BODY()

public:
	ASpiteCharacter_AF();

	virtual TArray<FString> GetControlsHint() const override;

	/** Trick is shown as jester masks. */
	virtual EResourcePip_AF GetResourcePip() const override { return EResourcePip_AF::Mask; }
};
