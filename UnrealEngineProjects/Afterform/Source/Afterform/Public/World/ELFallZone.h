#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ELFallZone.generated.h"

class UBoxComponent;
class UPrimitiveComponent;

/**
 * The abyss under platforms (GDD 15, Forge: "falling risk"; Warden: "without suffering arbitrary falls").
 * An invisible box below the edges: a character that falls into it has fallen off the platform.
 * Heroes lose part of their health and come back to the last ground they stood on (AELCharacterBase::HandleFallIntoAbyss),
 * enemies die. Place it a few meters below the walkable floor so a jump near the edge never touches it.
 */
UCLASS()
class AFTERFORM_API AELFallZone : public AActor
{
	GENERATED_BODY()

public:
	AELFallZone();

	/** Size of the abyss box (half extents, cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Fall")
	FVector Extent = FVector(50000.0f, 50000.0f, 2000.0f);

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

	/** The abyss volume (overlaps pawns only, blocks nothing). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Fall")
	TObjectPtr<UBoxComponent> Box;

private:
	/** A character entered the abyss: the server handles the fall. */
	UFUNCTION()
	void OnBoxOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};
