#pragma once

#include "CoreMinimal.h"
#include "Characters/ELHeroCharacter.h"
#include "ELFridaCharacter.generated.h"

/**
 * Frida, the cleansing priestess (GDD 12.4, 13.6, 18.7). Same hero rules as every hero; differs by her kit (the censer Oriss, the
 * bell Ashel, the veil Vela) and her resource Grace (0-5 charges), earned by taking negative effects off anyone. Where Zart guards
 * places, she guards people. A HeroData asset (DA_ELHeroFrida) gives her the model; it is a placeholder until the hero model exists.
 */
UCLASS(Blueprintable)
class AFTERFORM_API AELFridaCharacter : public AELHeroCharacter
{
	GENERATED_BODY()

public:
	AELFridaCharacter();

	virtual TArray<FString> GetControlsHint() const override;

	/** Grace is shown as bells. */
	virtual EELResourcePip GetResourcePip() const override { return EELResourcePip::Bell; }
};
