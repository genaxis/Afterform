#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SoulShell_AF.generated.h"

class AHeroCharacter_AF;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * The empty shell a hero leaves when entering Soul Form in co-op (GDD 17).
 * A living ally standing close and holding Interact fills the restoration progress;
 * at 100% the fallen hero returns to life here. Progress slowly fades when nobody helps.
 * Basic version: Sparks of Return and other conditions from the GDD come later.
 */
UCLASS()
class AFTERFORM_API ASoulShell_AF : public AActor
{
	GENERATED_BODY()

public:
	ASoulShell_AF();

	/** Sets the hero this shell belongs to (server only). */
	void SetOwnerHero(AHeroCharacter_AF* Hero);

	/** Hero this shell belongs to. */
	AHeroCharacter_AF* GetOwnerHero() const { return OwnerHero; }

	/** Restoration progress from 0 to 1. */
	float GetRestoreProgress() const { return RestoreProgress; }

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

#if WITH_DEV_AUTOMATION_TESTS
	/** A test holds Interact for the allies standing here. */
	bool bHeldByTest = false;
#endif

protected:
	virtual void BeginPlay() override;

	/** Flat disc on the ground marking the shell. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Shell")
	TObjectPtr<UStaticMeshComponent> BaseMesh;

	/** Thin light pillar visible from far away, so allies can find the shell without a map. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Shell")
	TObjectPtr<UStaticMeshComponent> PillarMesh;

	/** Allies must stand closer than this (cm) to restore. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Shell", meta = (ClampMin = "50"))
	float RestoreRadius = 750.0f;

	/** Seconds of holding Interact needed to restore the hero. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Shell", meta = (ClampMin = "0.1"))
	float RestoreTime = 3.0f;

	/** Share of maximum health the hero returns with. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Shell", meta = (ClampMin = "0.05", ClampMax = "1"))
	float RestoreHealthFraction = 0.4f;

	/** Owning hero. */
	UPROPERTY(Replicated)
	TObjectPtr<AHeroCharacter_AF> OwnerHero;

	/** Replicated restoration progress for the HUD. */
	UPROPERTY(Replicated)
	float RestoreProgress = 0.0f;

	/** Material used to tint the shell. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ShellMaterial;
};
