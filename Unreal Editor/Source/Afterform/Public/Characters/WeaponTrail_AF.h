#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "WeaponTrail_AF.generated.h"

class UMaterialInstanceDynamic;

/**
 * The trail of a swing (owner, 2026-11-09: the trail follows the weapon whatever the animation does, for heroes and enemies;
 * second pass the same day, "I do not like how the trail looks": the strips of boxes became one smooth ribbon).
 * UVoxelAnimator_AF feeds it the real blade every frame of a swing (from the inner part to the tip of the weapon mesh, or the
 * forearm and fist of an unarmed body). The samples of the last Lifetime seconds make one ribbon of light: between two frames
 * the blade's path is bent along a curve through the frames around them, so a fast blow draws an arc, not a fan of planks.
 * The ribbon is brightest at the tip and where it is newest, and fades toward the inner edge and with age (material M_Trail,
 * Utilities/CameraLook.py: texture coordinates U = age 0..1, V = inner edge 0 .. tip 1). Lives in world space, never collides,
 * casts no shadow.
 */
UCLASS(ClassGroup = (Afterform))
class AFTERFORM_API UWeaponTrail_AF : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	UWeaponTrail_AF(const FObjectInitializer& ObjectInitializer);

	/** A new swing: the next sample starts a new ribbon (no ribbon joins the last swing's blade to this one). */
	void Begin(const FLinearColor& Color);

	/** The blade now, in world space: Base is the inner edge of the trail, Tip its outer edge. */
	void AddSample(const FVector& Base, const FVector& Tip);

	/** The swing is over: no more samples until the next Begin; the ribbon fades out. */
	void End() { bOpen = false; }

	/** Number of living samples (for tests). */
	int32 GetSampleCount() const { return Samples.Num(); }

	/** Seconds a piece of the ribbon takes to fade. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Trail", meta = (ClampMin = "0.01"))
	float Lifetime = 0.2f;

	/** Between two frames the ribbon is bent into pieces no longer than this at the tip (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Trail", meta = (ClampMin = "1"))
	float PieceLength = 12.0f;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** The blade at one frame. */
	struct FSample
	{
		/** Inner edge, world space. */
		FVector Base = FVector::ZeroVector;
		/** Tip, world space. */
		FVector Tip = FVector::ZeroVector;
		/** Seconds since the frame. */
		float Age = 0.0f;
		/** True when this sample starts a new ribbon (the first of a swing). */
		bool bStarts = false;
	};

	/** Living samples, oldest first. */
	TArray<FSample> Samples;

	/** True while a swing feeds samples (the next one joins the last). */
	bool bOpen = false;

	/** The colored material of this trail. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TrailMaterial;

	/** Builds the ribbon of the living samples. */
	void Rebuild();
};
