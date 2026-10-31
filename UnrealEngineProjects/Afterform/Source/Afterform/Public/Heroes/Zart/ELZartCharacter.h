#pragma once

#include "CoreMinimal.h"
#include "Characters/ELHeroCharacter.h"
#include "ELZartCharacter.generated.h"

/**
 * Zart, the anomaly caretaker (GDD 12.4, 13.16, 18.17). Same hero rules as every hero; differs by his kit (the pole Nori,
 * the backpack Musta with its seals and carpet) and his resource Stability (0-5 charges), earned by cleansing and by
 * holding hazards down. A HeroData asset (DA_ELHeroZart) gives him his model, the staff pose style and numbers.
 */
UCLASS(Blueprintable)
class AFTERFORM_API AELZartCharacter : public AELHeroCharacter
{
	GENERATED_BODY()

public:
	AELZartCharacter();

	virtual TArray<FString> GetControlsHint() const override;

	/** Stability is shown as rings. */
	virtual EELResourcePip GetResourcePip() const override { return EELResourcePip::Ring; }
};
