#pragma once

#include "CoreMinimal.h"
#include "Characters/ELHeroCharacter.h"
#include "ELGwilCharacter.generated.h"

/**
 * Gwil, the scout archer (GDD 13.2, 18.3). Same hero rules as every hero; differs by its kit
 * (Kasken shots, scout's aim, kick, Focus) and by the placeholder bow held in the left hand.
 * Works without any asset; a HeroData asset (DA_ELHeroGwil) can override name, numbers and ability sets.
 */
UCLASS(Blueprintable)
class AFTERFORM_API AELGwilCharacter : public AELHeroCharacter
{
	GENERATED_BODY()

public:
	AELGwilCharacter();

	virtual bool UsesAimReticle() const override { return true; }

	/** Focus is shown as arrowheads. */
	virtual EELResourcePip GetResourcePip() const override { return EELResourcePip::Arrowhead; }
	virtual TArray<FString> GetControlsHint() const override;
	virtual void PlayWeaponSwing(float Duration, float ArcDegrees, bool bHeavy) override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	/** Placeholder bow position while idle (relative to the hero). Only used without a voxel model. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Visual")
	FVector BowRestLocation = FVector(84.0f, -78.0f, 45.0f);

	/** Placeholder bow position while drawing: raised and pushed forward. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Visual")
	FVector BowDrawLocation = FVector(135.0f, -36.0f, 120.0f);

private:
	/** Cosmetic recoil after a shot. */
	float RecoilElapsed = 0.0f;
	float RecoilDuration = 0.0f;

	/** Smoothed draw amount 0..1 for the bow position. */
	float DrawBlend = 0.0f;

	/**
	 * Every machine with a screen: while Constellation Kasken lasts, glowing lines of Focus join the marked enemies near
	 * Gwil (a path from the closest to the farthest), so the team sees which enemies share the damage.
	 */
	void UpdateConstellationLines();

	/** Line meshes of the constellation (created on demand). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> ConstellationLines;
};
