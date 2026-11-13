#pragma once

#include "CoreMinimal.h"
#include "Characters/HeroCharacter_AF.h"
#include "LancerCharacter_AF.generated.h"

/**
 * Lancer, the spearman (GDD 12.4, 13.7, 18.8). Same hero rules as every hero; differs by his kit (Raito thrusts, Ash
 * Lunge, Hold the Line, Thrown Raito, Sky Pierce) and his resource Impulse. A HeroData asset (DA_HeroLancer) gives him
 * his model, the spear pose style and numbers.
 */
UCLASS(Blueprintable)
class AFTERFORM_API ALancerCharacter_AF : public AHeroCharacter_AF
{
	GENERATED_BODY()

public:
	ALancerCharacter_AF();

	virtual TArray<FString> GetControlsHint() const override;

	/** Impulse is shown as spearheads. */
	virtual EResourcePip_AF GetResourcePip() const override { return EResourcePip_AF::Spearhead; }
};
