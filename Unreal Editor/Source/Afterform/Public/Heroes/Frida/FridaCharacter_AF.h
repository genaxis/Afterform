#pragma once

#include "CoreMinimal.h"
#include "Characters/HeroCharacter_AF.h"
#include "FridaCharacter_AF.generated.h"

/**
 * Frida, the cleansing priestess (GDD 12.4, 13.6, 18.7). Same hero rules as every hero; differs by her kit (the censer Oriss, the
 * bell Ashel, the veil Vela) and her resource Grace (0-5 charges), earned by taking negative effects off anyone. Where Zart guards
 * places, she guards people. A HeroData asset (DA_HeroFrida) gives her the model; it is a placeholder until the hero model exists.
 */
UCLASS(Blueprintable)
class AFTERFORM_API AFridaCharacter_AF : public AHeroCharacter_AF
{
	GENERATED_BODY()

public:
	AFridaCharacter_AF();

	virtual TArray<FString> GetControlsHint() const override;

	/** Grace is shown as bells. */
	virtual EResourcePip_AF GetResourcePip() const override { return EResourcePip_AF::Bell; }
};
