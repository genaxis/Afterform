#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ChainZone_AF.generated.h"

class UAbilitySystemComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/**
 * Chain zone of Hans's Awakening "Grace of the Fall" (GDD 18.2, RT_HANS_P01: enemies within it are slowed and
 * accumulate Fracture faster). A dark-gold disc ringed by chain posts. Enemies inside carry State.ChainBound: they move
 * 30% slower and every hit of Hans (while his Awakening lasts) adds a stack of Fracture. It fades after Duration.
 */
UCLASS()
class AFTERFORM_API AChainZone_AF : public AActor
{
	GENERATED_BODY()

public:
	AChainZone_AF();

	virtual void Tick(float DeltaSeconds) override;

	/** True if a point (feet height) is inside the zone. */
	bool IsInside(const FVector& Location) const;

	/** Radius of the zone in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Afterform|Zone", meta = (ClampMin = "100"))
	float Radius = 1200.0f;

	/** Seconds the zone stays. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Zone", meta = (ClampMin = "0.1"))
	float Duration = 10.0f;

	/** Number of chain posts on the edge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Zone", meta = (ClampMin = "0"))
	int32 PostCount = 10;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Disc on the ground showing the edge. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Zone")
	TObjectPtr<UStaticMeshComponent> DiscMesh;

	/** Warm light over the zone. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Zone")
	TObjectPtr<UPointLightComponent> Light;

	/** Chain posts on the edge (voxel model SM_ChainZonePost, or cylinders without it). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Posts;

private:
	/** Enemy ability systems that carry this zone's State.ChainBound now. */
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> Bound;

	/** Server: makes the characters in Wanted carry State.ChainBound from this zone and frees the others. */
	void SyncBound(const TArray<TWeakObjectPtr<UAbilitySystemComponent>>& Wanted);
};
