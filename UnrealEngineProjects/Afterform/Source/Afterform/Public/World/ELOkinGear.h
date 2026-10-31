#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ELOkinGear.generated.h"

class AELCharacterBase;
class AELOkinCharacter;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * The circle that follows Okin. Pointing Arm (GDD 18.27): heroes inside take less damage, Distortion leaves them and cannot
 * build up. Rift Command (RT_OKIN_P01): the mark stays on while it is inside; when the time is out Toria strikes.
 */
UCLASS(NotPlaceable)
class AFTERFORM_API AELOkinField : public AActor
{
	GENERATED_BODY()

public:
	AELOkinField();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Whose circle it is (set before FinishSpawning). */
	UPROPERTY(Replicated)
	TObjectPtr<AELOkinCharacter> Okin;

	/** Radius of the circle (cm) and how long it stands (s), set before FinishSpawning. */
	UPROPERTY(Replicated)
	float Radius = 1500.0f;

	UPROPERTY(Replicated)
	float Seconds = 5.0f;

	/** It is the zone of Rift Command (set before FinishSpawning). */
	UPROPERTY(Replicated)
	bool bRift = false;

protected:
	virtual void BeginPlay() override;

	/** Server: one check of everything inside. */
	void Scan();

	/** The disc on the ground. */
	UPROPERTY(VisibleAnywhere, Category = "Afterform|Okin")
	TObjectPtr<UStaticMeshComponent> DiscMesh;

	/** Its color. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DiscMaterial;

private:
	/** Seconds until the next check, and since it appeared. */
	float ScanClock = 0.0f;
	float Age = 0.0f;
};

/** The arm of Toria flung out: a stretched block from Okin to the enemy for a moment (a cosmetic stand-in for a flying fist). */
UCLASS(NotPlaceable)
class AFTERFORM_API AELOkinTether : public AActor
{
	GENERATED_BODY()

public:
	AELOkinTether();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: shows the arm reaching from Okin to Target. */
	static void Show(AELCharacterBase* Okin, AActor* Target);

	/** Where it starts and ends (set before FinishSpawning). */
	UPROPERTY(Replicated)
	TObjectPtr<AActor> From;

	UPROPERTY(Replicated)
	TObjectPtr<AActor> To;

protected:
	virtual void BeginPlay() override;

	/** The stretched block. */
	UPROPERTY(VisibleAnywhere, Category = "Afterform|Okin")
	TObjectPtr<UStaticMeshComponent> LineMesh;
};
