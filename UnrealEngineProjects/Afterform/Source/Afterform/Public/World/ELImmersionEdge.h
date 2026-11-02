#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ELImmersionEdge.generated.h"

/**
 * The Immersion Edge of the Interworld (GDD 8.1): an invisible box in the rift under the end of the broken bridge.
 * A hero who jumps off and falls into it starts the run: entering danger is the player's own physical act.
 * This fixes the attempt and its seed (GDD 10.2) and moves everyone to the Abyss.
 */
UCLASS()
class AFTERFORM_API AELImmersionEdge : public AActor
{
	GENERATED_BODY()

public:
	AELImmersionEdge();

	virtual void Tick(float DeltaSeconds) override;

	/** Seconds after arriving in the hub before the result of the attempt is shown. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld", meta = (ClampMin = "0"))
	float ResultDelay = 1.5f;

	/** Half sizes of the box (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld")
	FVector Extent = FVector(7000.0f, 6400.0f, 1300.0f);

	/** Map the dive leads to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld")
	FString TargetMap = TEXT("/Game/Afterform/Maps/L_ELAbyss");

	/** Middle of the Obelisk of Return (cm): the Return Tree stands around it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld")
	FVector ObeliskSpot = FVector(9500.0f, 0.0f, 0.0f);

	/** Where the portal of an unfinished attempt stands (cm): on the Link of Connection, beside the way to the bridge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld")
	FVector ResumeSpot = FVector(-1900.0f, 1500.0f, 0.0f);

protected:
	virtual void BeginPlay() override;

private:
	/** Tells the players how the last attempt ended. */
	void ShowResult();

	/** Places the portal of an unfinished attempt, if there is one. */
	void OfferResume();

	/** Tells the player about an unfinished attempt and about a profile that needed repair. */
	void ShowNotes();

	/** True once the attempt has begun. */
	bool bJumped = false;
};
