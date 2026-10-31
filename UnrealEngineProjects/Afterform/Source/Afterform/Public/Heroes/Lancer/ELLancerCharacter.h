#pragma once

#include "CoreMinimal.h"
#include "Characters/ELHeroCharacter.h"
#include "ELLancerCharacter.generated.h"

/**
 * Lancer, the spearman (GDD 12.4, 13.7, 18.8). Same hero rules as every hero; differs by his kit (Raito thrusts, Ash
 * Lunge, Hold the Line, Thrown Raito, Sky Pierce) and his resource Impulse. A HeroData asset (DA_ELHeroLancer) gives him
 * his model, the spear pose style and numbers.
 */
UCLASS(Blueprintable)
class AFTERFORM_API AELLancerCharacter : public AELHeroCharacter
{
	GENERATED_BODY()

public:
	AELLancerCharacter();

	virtual TArray<FString> GetControlsHint() const override;

	/** Impulse is shown as spearheads. */
	virtual EELResourcePip GetResourcePip() const override { return EELResourcePip::Spearhead; }
};
