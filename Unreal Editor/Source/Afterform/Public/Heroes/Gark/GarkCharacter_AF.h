#pragma once

#include "CoreMinimal.h"
#include "Characters/HeroCharacter_AF.h"
#include "GarkCharacter_AF.generated.h"

/**
 * Gark, the executioner (GDD 12.4, 13.4, 18.5). Same hero rules as every hero; differs by his kit (Trion sweeps,
 * Executioner's Step, Mask of the Condemned, Verdict, Last Sentence) and his resource Sentence. Enemies he can execute
 * are marked on his HUD (GetExecutionThreshold). A HeroData asset (DA_HeroGark) gives him his model and numbers.
 */
UCLASS(Blueprintable)
class AFTERFORM_API AGarkCharacter_AF : public AHeroCharacter_AF
{
	GENERATED_BODY()

public:
	AGarkCharacter_AF();

	virtual TArray<FString> GetControlsHint() const override;

	/** Sentence is shown as falling blades. */
	virtual EResourcePip_AF GetResourcePip() const override { return EResourcePip_AF::Blade; }

	/** Gark's execution threshold for Target (GarkRules_AF). */
	virtual float GetExecutionThreshold(const ACharacterBase_AF* Target) const override;
};
