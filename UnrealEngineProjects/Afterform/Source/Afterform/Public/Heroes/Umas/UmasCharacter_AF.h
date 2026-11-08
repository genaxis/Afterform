#pragma once

#include "CoreMinimal.h"
#include "Characters/HeroCharacter_AF.h"
#include "UmasCharacter_AF.generated.h"

/**
 * Umas, the sniper (GDD 12.4, 13.10, 18.11). Same hero rules as every hero; differs by his kit (the rifle Lefo, the
 * positioning kit Gibson, the drone Exima) and his resource Breath (0-100), which fills while he stands still. A HeroData
 * asset (DA_HeroUmas) gives him his model, the rifle pose style and numbers.
 */
UCLASS(Blueprintable)
class AFTERFORM_API AUmasCharacter_AF : public AHeroCharacter_AF
{
	GENERATED_BODY()

public:
	AUmasCharacter_AF();

	virtual TArray<FString> GetControlsHint() const override;

	/** Breath is shown as drops. */
	virtual EResourcePip_AF GetResourcePip() const override { return EResourcePip_AF::Drop; }

	/** Server: Umas stood still for Seconds more, or moved (bMoved): the stillness starts over. */
	void NoteStillness(float Seconds, bool bMoved);

	/** Server: seconds he has been standing still. */
	float GetStillTime() const { return StillTime; }

	/** Server: true once per stop: the first shot after a complete stop (Lefo: First Breath). Spends it. */
	bool ConsumeFirstBreath();

	/** Server: a precision shot left the rifle after spending Spent Breath. */
	void NotePrecisionShot(float Spent);

	/** Server: a target just died: returns the Breath to give back if a precision shot did it (Final Exhale), once. */
	float ConsumeFinalExhale();

	/** Server: true once after a precision shot: the next Relocate Cover goes farther. */
	bool ConsumeLongRelocate();

private:
	/** Seconds standing still (server). */
	float StillTime = 0.0f;

	/** The first shot after this stop is still to come (server). */
	bool bFirstBreathReady = false;

	/** Breath spent by the last precision shot and when it left the rifle (server). */
	float PrecisionSpent = 0.0f;
	float PrecisionTime = -100.0f;

	/** The next Relocate Cover goes farther (server). */
	bool bLongRelocate = false;
};
