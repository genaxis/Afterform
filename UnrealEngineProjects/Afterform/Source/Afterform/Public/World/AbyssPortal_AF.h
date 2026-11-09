#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/AbyssTypes_AF.h"
#include "AbyssPortal_AF.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/**
 * A portal of the Abyss (GDD 11): a physical object that reads by its outline before any text. Hold F near it to charge it;
 * in co-op more than half of the living players must hold F inside the radius (GDD 11.7, early version), so one stray press
 * never moves the team. The server decides, clients only draw.
 */
UCLASS()
class AFTERFORM_API AAbyssPortal_AF : public AActor
{
	GENERATED_BODY()

public:
	AAbyssPortal_AF();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server, before FinishSpawning: what this portal promises. */
	void Setup(const FPortalSpec_AF& InSpec);

	/** What this portal promises. */
	const FPortalSpec_AF& GetSpec() const { return Spec; }

	/** The color of its light: its world's, or the exit's own (the compass marks it in this color). */
	FLinearColor GetLightColor() const;

	/** Current state. */
	EPortalState_AF GetState() const { return State; }

	/** Charge, 0..1. */
	float GetCharge() const { return Charge; }

	/** Distance (cm) within which a hero can use the portal and reads its card. */
	float GetUseRadius() const { return UseRadius; }

	/** Middle of the outline in world space (marks and the ping aim at it). */
	FVector GetMiddle() const { return GetActorLocation() + FVector(0.0f, 0.0f, OutlineRadius + 150.0f); }

	/** Player ids of the players who marked this portal for the team (owner, 2026-11-09: players mark portals themselves). */
	const TArray<int32>& GetTeamMarks() const { return TeamMarks; }

	/** Server: puts or takes away the team mark of one player. */
	void SetTeamMark(int32 PlayerId, bool bMarked);

	/** Seconds of holding F that open it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Portal", meta = (ClampMin = "0.1"))
	float ChargeTime = 2.5f;

	/** Distance (cm) within which a hero can use the portal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Portal", meta = (ClampMin = "100"))
	float UseRadius = 650.0f;

	/** Radius of the outline in cm: 14 m across (owner, 2026-11-09: smaller again after the first cut from 28 m to 19 m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Portal", meta = (ClampMin = "100"))
	float OutlineRadius = 700.0f;

#if WITH_DEV_AUTOMATION_TESTS
	/** A test holds F for the hero standing here. */
	bool bHeldByTest = false;
#endif

protected:
	virtual void BeginPlay() override;

	/** The outline, one block per piece of the shape. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Portal")
	TObjectPtr<UInstancedStaticMeshComponent> Outline;

	/** The surface inside the outline, filled voxel by voxel so it takes the outline's own shape (a star stays a star); a closed or passed portal has none. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Portal")
	TObjectPtr<UInstancedStaticMeshComponent> Surface;

	/** Light of the portal: seen from afar, the color of its world. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Portal")
	TObjectPtr<UPointLightComponent> Glow;

	/** Pillar of light over an exit: it is seen from anywhere in the dimension (GDD 11.4). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Portal")
	TObjectPtr<UStaticMeshComponent> Beacon;

private:
	/** Builds the outline and paints the portal, on every machine. */
	void BuildLook();

	/** Server: charges while enough players hold F, and starts the transition. */
	void UpdateCharge(float DeltaSeconds);

	/** The spec arrived on a client. */
	UFUNCTION()
	void OnRepSpec();

	/** What this portal promises. */
	UPROPERTY(ReplicatedUsing = OnRepSpec)
	FPortalSpec_AF Spec;

	/** Current state. */
	UPROPERTY(Replicated)
	EPortalState_AF State = EPortalState_AF::Silhouette;

	/** Charge, 0..1. */
	UPROPERTY(Replicated)
	float Charge = 0.0f;

	/** Player ids of the players who marked this portal for the team. */
	UPROPERTY(Replicated)
	TArray<int32> TeamMarks;

	/** True once the outline exists. */
	bool bBuilt = false;
};
