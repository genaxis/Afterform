#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZartGear_AF.generated.h"

class ACharacterBase_AF;
class AStatusZone_AF;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * Zart's seal (GDD 18.17, RT_ZART_A02 "Pack-Borne Seal", RT_ZART_P01 "Closed Protocol"): a circle on the ground. Hazard
 * zones inside it go dark and do nothing, heroes inside build negative effects up half as fast and Distortion fades; every
 * zone it stops gives Zart a charge of Stability. The great seal of Closed Protocol also breaks decoys and projections
 * and shields the heroes inside.
 */
UCLASS(NotPlaceable)
class AFTERFORM_API AZartSeal_AF : public AActor
{
	GENERATED_BODY()

public:
	AZartSeal_AF();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** True when a seal holds this zone down (its center lies inside a seal). Works on every machine. */
	static bool SuppressesZone(const AStatusZone_AF* Zone);

	/** True when Location lies inside a seal. */
	static bool IsInsideSeal(const UWorld* World, const FVector& Location);

	/** Whose seal it is (set before FinishSpawning). */
	UPROPERTY(Replicated)
	TObjectPtr<ACharacterBase_AF> Zart;

	/** Radius of the circle (cm) and how long it holds (s), set before FinishSpawning. */
	UPROPERTY(Replicated)
	float Radius = 800.0f;

	UPROPERTY(Replicated)
	float Seconds = 10.0f;

	/** It is the great seal of Closed Protocol (set before FinishSpawning). */
	UPROPERTY(Replicated)
	bool bProtocol = false;

protected:
	virtual void BeginPlay() override;

	/** Server: one check of everything inside. */
	void Scan();

	/** The disc on the ground. */
	UPROPERTY(VisibleAnywhere, Category = "Afterform|Zart")
	TObjectPtr<UStaticMeshComponent> DiscMesh;

	/** Its color. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DiscMaterial;

private:
	/** Seconds until the next check. */
	float ScanClock = 0.0f;

	/** Zones already counted for Stability. */
	TArray<TWeakObjectPtr<AActor>> CountedZones;
};

/**
 * The carpet of Musta (GDD 18.17, RT_ZART_A04 "Zero Error": a safe passage): it rolls out ahead of Zart for 8 s. Heroes on
 * it run faster and hazard zones do nothing to them; enemies on it are slowed.
 */
UCLASS(NotPlaceable)
class AFTERFORM_API AZartCarpet_AF : public AActor
{
	GENERATED_BODY()

public:
	AZartCarpet_AF();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Length (cm), width (cm) and life (s) of the carpet. */
	static constexpr float Length = 1400.0f;
	static constexpr float Width = 320.0f;
	static constexpr float Lifetime = 8.0f;

	/** Whose carpet it is (set before FinishSpawning). */
	UPROPERTY(Replicated)
	TObjectPtr<ACharacterBase_AF> Zart;

protected:
	virtual void BeginPlay() override;

	/** The carpet (the flat model stretched along the way). */
	UPROPERTY(VisibleAnywhere, Category = "Afterform|Zart")
	TObjectPtr<UStaticMeshComponent> CarpetMesh;

private:
	/** Seconds since it was thrown out, seconds until the next check. */
	float Age = 0.0f;
	float ScanClock = 0.0f;
};
