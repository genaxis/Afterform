#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HubLabel_AF.generated.h"

/** A short name in the world for a zone of the Interworld (GDD 8.1); the HUD draws it when a hero is near. */
UCLASS()
class AFTERFORM_API AHubLabel_AF : public AActor
{
	GENERATED_BODY()

public:
	AHubLabel_AF();

	/** Text shown over this spot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld")
	FText LabelText;

	/** The hero sees the label from this close (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld", meta = (ClampMin = "100"))
	float ShowDistance = 5000.0f;
};
