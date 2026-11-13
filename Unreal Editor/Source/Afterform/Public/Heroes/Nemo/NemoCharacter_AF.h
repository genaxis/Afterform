#pragma once

#include "CoreMinimal.h"
#include "Characters/HeroCharacter_AF.h"
#include "NemoCharacter_AF.generated.h"

/**
 * Nemo, the hybrid robot (GDD 12.4, 13.5, 18.6). Same hero rules as every hero; differs by his two protocols (the blaster
 * Vex in the left hand, the saber Spek in the right, switched with C) and his resource, energy cells (0-5). A HeroData
 * asset (DA_HeroNemo) gives him his model, the hybrid pose style and numbers.
 */
UCLASS(Blueprintable)
class AFTERFORM_API ANemoCharacter_AF : public AHeroCharacter_AF
{
	GENERATED_BODY()

public:
	ANemoCharacter_AF();

	virtual TArray<FString> GetControlsHint() const override;

	/** Energy cells are shown as cells. */
	virtual EResourcePip_AF GetResourcePip() const override { return EResourcePip_AF::Cell; }

	/** Server: one of Nemo's hits has just landed. */
	void NoteHit();

	/** Server: true when Nemo landed a hit within the last Seconds (a switch then gives the protocol bonus). */
	bool HitWithin(float Seconds) const;

private:
	/** World time of Nemo's last landed hit (server). */
	float LastHitTime = -100.0f;
};
