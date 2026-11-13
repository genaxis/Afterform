#pragma once

#include "CoreMinimal.h"
#include "Characters/HeroCharacter_AF.h"
#include "ZartCharacter_AF.generated.h"

/**
 * Zart, the anomaly caretaker (GDD 12.4, 13.16, 18.17). Same hero rules as every hero; differs by his kit (the pole Nori,
 * the backpack Musta with its seals and carpet) and his resource Stability (0-5 charges), earned by cleansing and by
 * holding hazards down. A HeroData asset (DA_HeroZart) gives him his model, the staff pose style and numbers.
 */
UCLASS(Blueprintable)
class AFTERFORM_API AZartCharacter_AF : public AHeroCharacter_AF
{
	GENERATED_BODY()

public:
	AZartCharacter_AF();

	virtual TArray<FString> GetControlsHint() const override;

	/** Stability is shown as rings. */
	virtual EResourcePip_AF GetResourcePip() const override { return EResourcePip_AF::Ring; }
};
