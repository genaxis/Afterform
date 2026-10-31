#pragma once

#include "CoreMinimal.h"
#include "Characters/ELHeroCharacter.h"
#include "ELRiceCharacter.generated.h"

/**
 * Rice, the acrobat gunslinger (GDD 12.4, 13.8, 18.9). Same hero rules as every hero; differs by his kit (the pistols Lexon
 * and Dikon, the jetpack Sessil) and his resource Heat (0-100), which rises as he fires and cools when he stops. A HeroData
 * asset (DA_ELHeroRice) gives him his model, the two-pistol pose style and numbers.
 */
UCLASS(Blueprintable)
class AFTERFORM_API AELRiceCharacter : public AELHeroCharacter
{
	GENERATED_BODY()

public:
	AELRiceCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual TArray<FString> GetControlsHint() const override;

	/** Heat is shown as flames. */
	virtual EELResourcePip GetResourcePip() const override { return EELResourcePip::Flame; }

	/** Server: a shot left a pistol with the heat it brought to (cooling waits for a pause in the fire). */
	void NoteShot(float HeatAfter);

	/** Server: seconds since the last shot. */
	float GetSecondsSinceShot() const;

	/** Server: the heat right after the last shot. */
	float GetHeatAtLastShot() const { return HeatAtLastShot; }

	/** Server: the cold release of the current pause has been given (once per pause). */
	bool bColdReleaseGiven = true;

private:
	/** The movement's gravity is turned down for a hover right now (each machine). */
	bool bHoverApplied = false;

	/** World time of the last shot (server). */
	float LastShotTime = -100.0f;

	/** Heat right after the last shot (server). */
	float HeatAtLastShot = 0.0f;

	/** Gravity scale of the movement when Rice is not hovering. */
	float NormalGravityScale = 1.0f;
};
