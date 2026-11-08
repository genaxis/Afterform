#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ImmersionEdge_AF.generated.h"

/**
 * The Immersion Edge of the Interworld (GDD 8.1): an invisible box in the rift under the end of the broken bridge.
 * A hero who jumps off and falls into it starts the run: entering danger is the player's own physical act.
 * This fixes the attempt and its seed (GDD 10.2) and moves everyone to the Abyss.
 * In co-op the jump waits for the team (owner's test of 2026-11-07): it opens only when every player stands at the end of
 * the bridge (ReadySpot) or is already falling; a hero who jumps early is put back on the bridge.
 */
UCLASS()
class AFTERFORM_API AImmersionEdge_AF : public AActor
{
	GENERATED_BODY()

public:
	AImmersionEdge_AF();

	virtual void Tick(float DeltaSeconds) override;

	/** Seconds after arriving in the hub before the result of the attempt is shown. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld", meta = (ClampMin = "0"))
	float ResultDelay = 1.5f;

	/** Half sizes of the box (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld")
	FVector Extent = FVector(7000.0f, 6400.0f, 1300.0f);

	/** Middle of the end of the bridge (cm): a player standing here is ready to jump. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld")
	FVector ReadySpot = FVector(0.0f, 10400.0f, 600.0f);

	/** Half sizes of the ready place (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld")
	FVector ReadyExtent = FVector(2600.0f, 1400.0f, 1600.0f);

	/** Where a hero who jumped before the team was ready is put back (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld")
	FVector WaitSpot = FVector(0.0f, 10000.0f, 400.0f);

	/** Map the dive leads to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld")
	FString TargetMap = TEXT("/Game/Afterform/Maps/L_Abyss");

	/** Middle of the Obelisk of Return (cm): the Return Tree stands around it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld")
	FVector ObeliskSpot = FVector(9500.0f, 0.0f, 0.0f);

	/** Where the portal of an unfinished attempt stands (cm): on the Link of Connection, beside the way to the bridge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld")
	FVector ResumeSpot = FVector(-1900.0f, 1500.0f, 0.0f);

	/** Where the portal of the Heart of the Rift stands once three Guardians have fallen (cm): the other side of the Link. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld")
	FVector FinaleSpot = FVector(1900.0f, 1500.0f, 0.0f);

protected:
	virtual void BeginPlay() override;

private:
	/** Tells the players how the last attempt ended. */
	void ShowResult();

	/** Places the portal of an unfinished attempt, if there is one. */
	void OfferResume();

	/** Places the portal of the Heart of the Rift when it is open (GDD 26.4) and no attempt waits. */
	void OfferFinale();

	/** Tells the player about an unfinished attempt and about a profile that needed repair. */
	void ShowNotes();

	/** Tells everyone how many stand ready, when that number changes. */
	void NoteReady(int32 Ready, int32 Total);

	/** True once the attempt has begun. */
	bool bJumped = false;

	/** Players ready at the last look (-1 = not counted yet). */
	int32 LastReady = -1;
};
