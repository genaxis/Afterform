#pragma once

#include "CoreMinimal.h"
#include "Characters/ELHeroCharacter.h"
#include "ELGarkCharacter.generated.h"

/**
 * Gark, the executioner (GDD 12.4, 13.4, 18.5). Same hero rules as every hero; differs by his kit (Trion sweeps,
 * Executioner's Step, Mask of the Condemned, Verdict, Last Sentence) and his resource Sentence. Enemies he can execute
 * are marked on his HUD (GetExecutionThreshold). A HeroData asset (DA_ELHeroGark) gives him his model and numbers.
 */
UCLASS(Blueprintable)
class AFTERFORM_API AELGarkCharacter : public AELHeroCharacter
{
	GENERATED_BODY()

public:
	AELGarkCharacter();

	virtual TArray<FString> GetControlsHint() const override;

	/** Sentence is shown as falling blades. */
	virtual EELResourcePip GetResourcePip() const override { return EELResourcePip::Blade; }

	/** Gark's execution threshold for Target (ELGarkRules). */
	virtual float GetExecutionThreshold(const AELCharacterBase* Target) const override;
};
