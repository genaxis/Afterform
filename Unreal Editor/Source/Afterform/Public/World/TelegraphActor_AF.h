#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/Types_AF.h"
#include "TelegraphActor_AF.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/** How a telegraph looks. Real danger is always the cleanest, brightest signal (GDD 24.12: Silicon Terraces). */
UENUM()
enum class ETelegraphStyle_AF : uint8
{
	/** Real danger: dark red outline, bright orange fill. */
	Danger,

	/** A false silhouette's warning (Prismatic Walker's decoy): pale violet, the outline flickers, it deals nothing. */
	FalseDanger,

	/** The true safe island inside a mirage field: a steady cold-cyan ring. */
	SafeIsland,

	/** A mirage of a safe island: the same cyan, but its ring flickers and breaks up. */
	FalseIsland
};

/**
 * Ground marker of an incoming enemy attack (GDD 14.9).
 * The dark outline is exactly the area that will be hit; the bright fill grows from the enemy
 * and reaches the edge at the moment of impact, so the player can read both "where" and "when".
 * Spawned by the server, replicated to every client.
 */
UCLASS()
class AFTERFORM_API ATelegraphActor_AF : public AActor
{
	GENERATED_BODY()

public:
	ATelegraphActor_AF();

	/** Sets the shape, timing and look. Call on the server before FinishSpawning. */
	void Configure(ETelegraphShape_AF InShape, float InSize, float InReach, float InDuration, ETelegraphStyle_AF InStyle = ETelegraphStyle_AF::Danger);

	/** Look of this telegraph. */
	ETelegraphStyle_AF GetStyle() const { return Style; }

	/** World position of the middle of the telegraphed area (a circle's center, a line's midpoint). */
	FVector GetAreaCenter() const;

	/** Share of the warning already filled (0 = just shown, 1 = striking now). */
	float GetFillAlpha() const { return FMath::Clamp(Elapsed / FMath::Max(Duration, 0.05f), 0.0f, 1.0f); }

	/** True if WorldLocation lies inside the telegraphed area (2D test). This is the hit test of the attack. */
	bool IsInsideArea(const FVector& WorldLocation, float ExtraRadius = 0.0f) const;

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Places and scales both meshes for the given fill amount (0..1). */
	void UpdateMeshes(float FillAlpha);

	/** Full area. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Telegraph")
	TObjectPtr<UStaticMeshComponent> OutlineMesh;

	/** Growing fill. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Telegraph")
	TObjectPtr<UStaticMeshComponent> FillMesh;

	/** Shape of the area. */
	UPROPERTY(Replicated)
	ETelegraphShape_AF Shape = ETelegraphShape_AF::Circle;

	/** Circle radius or line half width (cm). */
	UPROPERTY(Replicated)
	float Size = 100.0f;

	/** Circle center distance or line length (cm). */
	UPROPERTY(Replicated)
	float Reach = 100.0f;

	/** Seconds from appearance to impact. */
	UPROPERTY(Replicated)
	float Duration = 1.0f;

	/** True while this telegraph holds the boss telegraph sound mix on. */
	bool bHoldsBossMix = false;

	/** Look: real danger, a false warning, a true or a false safe island. */
	UPROPERTY(Replicated)
	ETelegraphStyle_AF Style = ETelegraphStyle_AF::Danger;

	/** Materials for coloring. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> OutlineMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FillMaterial;

private:
	/** Local time since the telegraph appeared. */
	float Elapsed = 0.0f;
};
