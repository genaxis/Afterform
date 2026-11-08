#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FridaGear_AF.generated.h"

class ACharacterBase_AF;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * A circle of Frida on the ground. Lamp Step (GDD 18.7): the trail of light: heroes on it build negative effects up half as fast.
 * Sanctuary of the Last Bell (RT_FRIDA_P01): heroes inside build them up 70% slower, enemies inside take 40% more posture damage,
 * and the great bell hangs over the middle.
 */
UCLASS(NotPlaceable)
class AFTERFORM_API AFridaCircle_AF : public AActor
{
	GENERATED_BODY()

public:
	AFridaCircle_AF();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: lays a circle at Location (on the ground) of InRadius cm for InSeconds. */
	static void Lay(ACharacterBase_AF* Frida, const FVector& Location, float InRadius, float InSeconds, bool bInSanctuary);

	/** Radius of the circle (cm) and how long it holds (s), set before FinishSpawning. */
	UPROPERTY(Replicated)
	float Radius = 800.0f;

	UPROPERTY(Replicated)
	float Seconds = 3.0f;

	/** It is the Sanctuary of the Last Bell (set before FinishSpawning). */
	UPROPERTY(Replicated)
	bool bSanctuary = false;

protected:
	virtual void BeginPlay() override;

	/** Server: one check of everything inside. */
	void Scan();

	/** The disc on the ground. */
	UPROPERTY(VisibleAnywhere, Category = "Afterform|Frida")
	TObjectPtr<UStaticMeshComponent> DiscMesh;

	/** The great bell over the sanctuary (the model of Ashel, large). */
	UPROPERTY(VisibleAnywhere, Category = "Afterform|Frida")
	TObjectPtr<UStaticMeshComponent> BellMesh;

	/** Its color. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DiscMaterial;

private:
	/** Seconds until the next check. */
	float ScanClock = 0.0f;
};

/** A ring of pale light that opens over half a second: the sign of Frida's cleansing (cosmetic). */
UCLASS(NotPlaceable)
class AFTERFORM_API AFridaPulse_AF : public AActor
{
	GENERATED_BODY()

public:
	AFridaPulse_AF();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: shows a pulse of InRadius cm around Location. */
	static void Play(ACharacterBase_AF* Frida, const FVector& Location, float InRadius);

	/** How wide it opens (cm), set before FinishSpawning. */
	UPROPERTY(Replicated)
	float Radius = 800.0f;

protected:
	virtual void BeginPlay() override;

	/** The thin disc. */
	UPROPERTY(VisibleAnywhere, Category = "Afterform|Frida")
	TObjectPtr<UStaticMeshComponent> DiscMesh;

private:
	/** Seconds since it appeared. */
	float Age = 0.0f;
};
