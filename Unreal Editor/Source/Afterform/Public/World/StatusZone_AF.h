#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/Types_AF.h"
#include "StatusZone_AF.generated.h"

class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/**
 * Simple hazardous zone (GDD 14.20: "one simple hazardous zone"), for example a toxic slag vent.
 * Every character standing inside builds up the zone's negative effect each second, heroes and enemies alike.
 * Counterplay is to leave it: the buildup stops growing and fades. The zone is drawn as a glowing disc
 * with a pulsing light, so its edge is readable from far away (GDD 14.21: no hidden hitboxes).
 */
UCLASS()
class AFTERFORM_API AStatusZone_AF : public AActor
{
	GENERATED_BODY()

public:
	AStatusZone_AF();

	virtual void Tick(float DeltaSeconds) override;

	/** True if a point (feet height) is inside the zone. */
	bool IsInside(const FVector& Location) const;

	/** Server: for Seconds the zone builds its effect up half as fast (Frida's Ashen Toll). */
	void WeakenFor(float Seconds) { WeakenedUntil = GetWorld()->GetTimeSeconds() + Seconds; }

	/** Effect the zone builds up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Zone")
	EStatusEffect_AF Effect = EStatusEffect_AF::Poison;

	/** Buildup per second for everyone inside (0..300 scale). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Zone", meta = (ClampMin = "0"))
	float BuildupPerSecond = 45.0f;

	/** Radius of the zone in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Zone", meta = (ClampMin = "50"))
	float Radius = 900.0f;

	/** Pulsing light above the zone. Off for the many small zones a boss leaves behind (cheaper, less glare). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Zone")
	bool bShowLight = true;

	/** False for zones raised by bosses: only heroes are affected (the boss and its anchors stand in their own fire). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Zone")
	bool bAffectsEnemies = true;

	/**
	 * Grounding / cleansing zone (GDD 14.13: "Shock is countered through grounding"): instead of building the effect up,
	 * the zone drains BuildupPerSecond of it from everyone inside. Drawn in calm earth colors, not as a danger.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Zone")
	bool bDrains = false;

	/** How high above the disc the zone still reaches, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Zone", meta = (ClampMin = "50"))
	float Height = 600.0f;

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Glowing disc on the ground showing the zone's edge. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Zone")
	TObjectPtr<UStaticMeshComponent> DiscMesh;

	/** Pulsing light above the zone. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Zone")
	TObjectPtr<UPointLightComponent> Light;

private:
	/** World time until which the zone stays weakened (server). */
	float WeakenedUntil = -1.0f;

	/** Sizes the disc to Radius and colors the light by the effect. */
	void ApplyLook();

	/** Color of the zone (green poison, orange fire, violet curse). */
	FLinearColor GetZoneColor() const;

	/** Tinted material of the disc. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DiscMaterial;
};
