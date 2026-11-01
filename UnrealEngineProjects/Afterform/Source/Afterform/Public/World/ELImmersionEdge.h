#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ELImmersionEdge.generated.h"

/**
 * The Immersion Edge of the Interworld (GDD 8.1): an invisible box in the rift under the end of the broken bridge.
 * A hero who jumps off and falls into it starts the run: entering danger is the player's own physical act.
 * Until the Abyss exists (task PRG-03) the dive leads straight to TargetMap.
 */
UCLASS()
class AFTERFORM_API AELImmersionEdge : public AActor
{
	GENERATED_BODY()

public:
	AELImmersionEdge();

	virtual void Tick(float DeltaSeconds) override;

	/** Half sizes of the box (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld")
	FVector Extent = FVector(7000.0f, 6400.0f, 1300.0f);

	/** Map the dive leads to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld")
	FString TargetMap = TEXT("/Game/Afterform/Maps/L_ELTestArena");
};
