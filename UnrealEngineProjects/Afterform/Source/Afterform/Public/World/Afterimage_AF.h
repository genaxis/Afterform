#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Afterimage_AF.generated.h"

class ACharacterBase_AF;
class UPoseableMeshComponent;

/**
 * A false copy of a hero left where he stood (Nemo's Servo Step, GDD 13.5: the false target): the body frozen in the pose
 * it had, tinted Nemo's red, flickering like a broken hologram and gone after Lifetime. Cosmetic, every machine: the
 * server spawns it at the hero's place, each machine copies the hero's pose.
 */
UCLASS()
class AFTERFORM_API AAfterimage_AF : public AActor
{
	GENERATED_BODY()

public:
	AAfterimage_AF();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** The hero whose body is copied (set before FinishSpawning). */
	UPROPERTY(Replicated)
	TObjectPtr<ACharacterBase_AF> Source;

	/** Seconds the afterimage stays. */
	UPROPERTY(Replicated)
	float Lifetime = 1.5f;

protected:
	virtual void BeginPlay() override;

	/** The copied body. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Afterimage")
	TObjectPtr<UPoseableMeshComponent> Body;

private:
	/** Seconds since it appeared. */
	float Elapsed = 0.0f;
};
