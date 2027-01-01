#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VoidMist_AF.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * The mist under every place (owner, 2026-11-12: "below there is just nothing"): a sea of haze a little under the lowest ground,
 * so islands, bridges and the blocks of the Abyss stand over something instead of hanging in an empty dark. A few wide flat
 * layers one under another (material M_VoidMist: square cells of haze fixed in the world, each breathing at its own pace - a
 * voxel mist, not a soft cloud), thin on top and closed at the bottom; they follow the camera, so the sea has no edge.
 * Only looks: no collision, not replicated. Every machine makes its own when its player arrives (EnsureFor).
 * The level comes from the map: just above its fall zone (a falling hero sinks into the mist and is set back), or what the
 * place itself says (SetLevel: the Abyss). The color comes from the map's fog, so every world has its own mist.
 */
UCLASS()
class AFTERFORM_API AVoidMist_AF : public AActor
{
	GENERATED_BODY()

public:
	AVoidMist_AF();

	virtual void Tick(float DeltaSeconds) override;

	/** The mist of this world: the one that is there, or a new one. Null on a machine that draws nothing. */
	static AVoidMist_AF* EnsureFor(UWorld* World);

	/** Puts the top of the mist at this height (cm) and keeps it there. */
	void SetLevel(float TopHeight);

	/** Height of the top of the mist (cm), and true when the map gave a place for it. */
	float GetLevel() const { return Level; }
	bool HasLevel() const { return bHasLevel; }

	/** Number of layers standing. */
	int32 GetLayerCount() const { return MistLayers.Num(); }

	/** How many layers, the gap between them (cm) and the side of one cell of haze (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Mist", meta = (ClampMin = "1", ClampMax = "8"))
	int32 LayerCount = 5;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Mist", meta = (ClampMin = "20"))
	float LayerGap = 230.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Mist", meta = (ClampMin = "50"))
	float CellSize = 600.0f;

	/** How bright the mist is against the color of the map's fog. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Mist", meta = (ClampMin = "0"))
	float Brightness = 0.13f;

protected:
	virtual void BeginPlay() override;

private:
	/** Finds the level and the color in the map and puts up the layers. */
	void Build();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> MistLayers;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> LayerMaterials;

	float Level = 0.0f;
	bool bHasLevel = false;
	bool bBuilt = false;

	/** True while the layers are shown (the level is known and the setting of the menu allows them). */
	bool bLayersShown = false;
};
