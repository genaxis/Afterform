#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FallZone_AF.generated.h"

class UBoxComponent;
class UPrimitiveComponent;

/**
 * The abyss under platforms (GDD 15, Forge: "falling risk"; Warden: "without suffering arbitrary falls").
 * An invisible box below the edges: a character that falls into it has fallen off the platform.
 * Heroes lose part of their health and come back to the last ground they stood on (ACharacterBase_AF::HandleFallIntoAbyss),
 * enemies die. Place it a few meters below the walkable floor so a jump near the edge never touches it.
 */
UCLASS()
class AFTERFORM_API AFallZone_AF : public AActor
{
	GENERATED_BODY()

public:
	AFallZone_AF();

	/** Size of the abyss box (half extents, cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Fall")
	FVector Extent = FVector(50000.0f, 50000.0f, 2000.0f);

	/** True in safe places: a fall only brings the hero back, it costs no health. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Fall")
	bool bHarmless = false;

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
