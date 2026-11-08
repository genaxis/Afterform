#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FlyingModel_AF.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 * A model that flies once from Start to End and disappears (cosmetic, every machine): Lancer's thrown Raito, the dragon
 * of Sky Pierce. The server spawns it; every machine moves it by itself from the same start, end and time, along an arc
 * that rises ArcHeight in the middle. The model's front is its -Y side (like the voxel arrows), so it turns to face
 * where it flies.
 */
UCLASS()
class AFTERFORM_API AFlyingModel_AF : public AActor
{
	GENERATED_BODY()

public:
	AFlyingModel_AF();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Sets the flight before FinishSpawning. */
	void Configure(UStaticMesh* InModel, const FVector& InStart, const FVector& InEnd, float InDuration, float InArcHeight, float InScale);

protected:
	virtual void BeginPlay() override;

	/** The flying model. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Flight")
	TObjectPtr<UStaticMeshComponent> ModelMesh;

	/** What flies, from where to where, how long, how high the arc goes and how big the model is. */
	UPROPERTY(Replicated)
	TObjectPtr<UStaticMesh> Model;

	UPROPERTY(Replicated)
	FVector Start = FVector::ZeroVector;

	UPROPERTY(Replicated)
	FVector End = FVector::ZeroVector;

	UPROPERTY(Replicated)
	float Duration = 0.5f;

	UPROPERTY(Replicated)
	float ArcHeight = 0.0f;

	UPROPERTY(Replicated)
	float ModelScale = 1.0f;

private:
	/** Seconds flown so far on this machine. */
	float Elapsed = 0.0f;

	/** Places the model at progress Alpha (0..1) of the flight, facing along it. */
	void PlaceAt(float Alpha);
};
