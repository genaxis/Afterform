#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SpringArmComponent.h"
#include "CameraArm_AF.generated.h"

/**
 * The hero's camera arm (owner, 2026-11-09, fourth round: a better camera). It replaces the engine's spring arm logic:
 * - the arm follows the hero softly, the height more softly than the sides (jumps and steps do not shake the view);
 * - it keeps its own clock: the hit stop of a blow (the hero's CustomTimeDilation) never freezes or jerks the camera;
 * - it never turns with the body (absolute rotation): a blow that turns the hero to its target once swung the camera for a frame;
 * - only the still world pulls the camera in (static geometry): bodies, effects and props that move never do;
 * - a wall behind the camera pulls it in at once (it never looks out of a wall), and it slides back out slowly;
 * - a thin thing between the camera and the hero (a pillar, a block's edge, under MaxSeeThrough thick) does not pull the camera
 *   in at all: it is dithered away around the hero (materials read MPC_Camera, see Utilities/CameraLook.py), so the view never jumps.
 * The arm length, socket offset and lag of USpringArmComponent are still used and set by AHeroCharacter_AF.
 */
UCLASS(ClassGroup = Camera, meta = (BlueprintSpawnableComponent))
class AFTERFORM_API UCameraArm_AF : public USpringArmComponent
{
	GENERATED_BODY()

public:
	UCameraArm_AF();

	/** True while something of the still world stands between the camera and the hero (the materials dither it). */
	bool IsViewBlocked() const { return bViewBlocked; }

	/** The point the camera looks at and the dithering hides things in front of (the hero's chest). */
	FVector GetFocusPoint() const { return FocusPoint; }

	/** How fast the sides follow the hero (1/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Camera", meta = (ClampMin = "0"))
	float SideLagSpeed = 11.0f;

	/** How fast the height follows the hero (1/s): lower, so jumps and steps move the view softly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Camera", meta = (ClampMin = "0"))
	float HeightLagSpeed = 6.5f;

	/** The hero never gets farther than this from the lagged point (cm): a dash keeps the hero in the frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Camera", meta = (ClampMin = "0"))
	float MaxLagDistance = 320.0f;

	/** How fast the arm slides back out once a wall is gone (1/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Camera", meta = (ClampMin = "0"))
	float ReleaseSpeed = 4.0f;

	/** Obstacles between the camera and the hero thinner than this (cm) are dithered, not avoided. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Camera", meta = (ClampMin = "0"))
	float MaxSeeThrough = 450.0f;

	/** Height of the focus point over the arm's origin (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Camera")
	float FocusHeight = 60.0f;

protected:
	virtual void OnRegister() override;
	virtual void UpdateDesiredArmLocation(bool bDoTrace, bool bDoLocationLag, bool bDoRotationLag, float DeltaTime) override;

private:
	/** Distance from the arm's origin along the free arm, after the walls (cm); grows back slowly. */
	float SmoothedLength = -1.0f;

	/** The lagged origin of the arm. */
	FVector LaggedOrigin = FVector::ZeroVector;

	/** True once LaggedOrigin holds a place. */
	bool bHasLaggedOrigin = false;

	/** See IsViewBlocked. */
	bool bViewBlocked = false;

	/** See GetFocusPoint. */
	FVector FocusPoint = FVector::ZeroVector;

	/** First hit of a sweep against the still world only (no bodies, no effects); false when the way is free. */
	bool SweepStill(const FVector& From, const FVector& To, float Radius, FHitResult& OutHit) const;
};
