#pragma once

#include "CoreMinimal.h"
#include "Characters/ELHeroCharacter.h"
#include "ELNemoCharacter.generated.h"

/**
 * Nemo, the hybrid robot (GDD 12.4, 13.5, 18.6). Same hero rules as every hero; differs by his two protocols (the blaster
 * Vex in the left hand, the saber Spek in the right, switched with C) and his resource, energy cells (0-5). A HeroData
 * asset (DA_ELHeroNemo) gives him his model, the hybrid pose style and numbers.
 */
UCLASS(Blueprintable)
class AFTERFORM_API AELNemoCharacter : public AELHeroCharacter
{
	GENERATED_BODY()

public:
	AELNemoCharacter();

	virtual TArray<FString> GetControlsHint() const override;

	/** Energy cells are shown as cells. */
	virtual EELResourcePip GetResourcePip() const override { return EELResourcePip::Cell; }

	/** Server: one of Nemo's hits has just landed. */
	void NoteHit();

	/** Server: true when Nemo landed a hit within the last Seconds (a switch then gives the protocol bonus). */
	bool HitWithin(float Seconds) const;

private:
	/** World time of Nemo's last landed hit (server). */
	float LastHitTime = -100.0f;
};
