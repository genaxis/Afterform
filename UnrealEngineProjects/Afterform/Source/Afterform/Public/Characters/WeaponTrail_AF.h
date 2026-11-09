#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "WeaponTrail_AF.generated.h"

class UMaterialInstanceDynamic;

/**
 * The trail of a swing (owner, 2026-11-09, fourth round: the trail follows the weapon whatever the animation does, for heroes and
 * enemies). UVoxelAnimator_AF feeds it the real blade (from the grip side to the tip of the weapon mesh, or the forearm and fist
 * of an unarmed body) every frame of a swing; each pair of frames becomes a strip of light between the two blade lines, which
 * fades in Lifetime seconds. Lives in world space, never collides, casts no shadow; the material is M_Trail (Tools/CameraLook.py).
 */
UCLASS(ClassGroup = (Afterform))
class AFTERFORM_API UWeaponTrail_AF : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()

public:
	UWeaponTrail_AF();

	/** A new swing: the next sample starts a new strip (no strip joins the last swing's blade to this one). */
	void Begin(const FLinearColor& Color);

	/** The blade now, in world space: Base is the inner end of the trail, Tip its outer end. */
	void AddSample(const FVector& Base, const FVector& Tip);

	/** The swing is over: no more strips until the next Begin; the old ones fade out. */
	void End() { bHasLast = false; }

	/** Seconds a strip takes to fade. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Trail", meta = (ClampMin = "0.01"))
	float Lifetime = 0.18f;

	/** Thickness of a strip (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Trail", meta = (ClampMin = "0.1"))
	float Thickness = 4.0f;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** One strip between two blade lines. */
	struct FStrip
	{
		FVector BaseA;
		FVector TipA;
		FVector BaseB;
		FVector TipB;
		float Age = 0.0f;
	};

	/** Living strips, oldest first. */
	TArray<FStrip> Strips;

	/** The last blade line of this swing. */
	FVector LastBase = FVector::ZeroVector;
	FVector LastTip = FVector::ZeroVector;
	bool bHasLast = false;

	/** The colored material of this trail. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TrailMaterial;

	/** Puts every strip's boxes where they belong now. */
	void Rebuild();
};
