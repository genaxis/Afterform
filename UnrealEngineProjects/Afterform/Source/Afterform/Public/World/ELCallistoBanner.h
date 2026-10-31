#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ELCallistoBanner.generated.h"

class AELCharacterBase;
class UStaticMeshComponent;

/**
 * Morf, Callisto's banner (GDD 18.4, RT_CALISTO_A02 "Banner of Pressure"): planted in the ground for 12 s. Enemies within
 * BannerRadius are marked (their weak points show), heroes within it gain resources half again as fast. While it stands,
 * the banner on his back is hidden.
 */
UCLASS(NotPlaceable)
class AFTERFORM_API AELCallistoBanner : public AActor
{
	GENERATED_BODY()

public:
	AELCallistoBanner();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Reach of the banner (cm) and how long it stands (s). */
	static constexpr float BannerRadius = 900.0f;
	static constexpr float Lifetime = 12.0f;

	/** Whose banner it is (set before FinishSpawning). */
	UPROPERTY(Replicated)
	TObjectPtr<AELCharacterBase> Callisto;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Shows or hides the banner on Callisto's back. */
	void SetBackBannerVisible(bool bVisible) const;

	/** The banner in the ground. */
	UPROPERTY(VisibleAnywhere, Category = "Afterform|Callisto")
	TObjectPtr<UStaticMeshComponent> BannerMesh;

private:
	/** Seconds until the next look around. */
	float ScanClock = 0.0f;
};
