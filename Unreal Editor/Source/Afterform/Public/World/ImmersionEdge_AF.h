#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ImmersionEdge_AF.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * The Immersion Edge of the Interworld (GDD 8.1): an invisible box inside the Well in the middle of the island.
 * A hero who falls into it starts the run: entering danger is the player's own physical act.
 * This fixes the attempt and its seed (GDD 10.2) and moves everyone to the Abyss.
 * The Well is closed by a seal of stone slabs (owner, 2026-11-15): the players stand on the opening itself. The seal is cut
 * into as many sectors as there are players; each player who steps onto it lights one sector. When every sector burns the
 * seal holds for OpenDelay, then its slabs fall away and the whole team falls into the Abyss together. Nobody can go early.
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

	/** Radius of the seal over the Well (cm): the opening of the Well. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld|Seal", meta = (ClampMin = "200"))
	float SealRadius = 1800.0f;

	/** Height of the top of the seal in the world (cm): a little under the floor of the island. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld|Seal")
	float SealTop = -40.0f;

	/** Side and thickness of one slab of the seal (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld|Seal", meta = (ClampMin = "50"))
	float SlabSize = 200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld|Seal", meta = (ClampMin = "20"))
	float SlabThickness = 120.0f;

	/** Seconds the full seal holds before it opens: time to step off for a player who is not ready after all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld|Seal", meta = (ClampMin = "0"))
	float OpenDelay = 2.0f;

	/** Glow of a sector nobody stands on, of a lit one, and of the full seal at the moment it opens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld|Seal", meta = (ClampMin = "0"))
	float DimGlow = 0.04f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld|Seal", meta = (ClampMin = "0"))
	float LitGlow = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Interworld|Seal", meta = (ClampMin = "0"))
	float FullGlow = 2.6f;

	/** Players standing on the seal, as every machine sees it. */
	int32 GetSealReady() const { return SealReady; }

	/** Sectors of the seal: one per player. */
	int32 GetSealTotal() const { return SealTotal; }

	/** True once the seal has opened. */
	bool IsSealOpen() const { return bSealOpen; }

	/** How full the hold of the full seal is, 0..1 (0 while a sector is dark). */
	float GetSealCharge() const { return SealCharge; }

	/** True when a place is on the seal: over the opening, at the height of a standing hero. */
	bool IsOnSeal(const FVector& Where) const;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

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

	/** Lays the slabs of the seal into as many sectors as there are players. */
	void BuildSeal();

	/** Every machine: lights the sectors, and lets the slabs fall once the seal is open. */
	void UpdateSealLook(float DeltaSeconds);

	/** The counter changed: the sectors are laid again when the number of players did. */
	UFUNCTION()
	void OnRepSeal();

	/** The slabs of each sector (at most MaxSectors). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Sectors;

	/** The glowing material of each sector. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> SectorGlows;

	/** Players standing on the seal. */
	UPROPERTY(ReplicatedUsing = OnRepSeal)
	uint8 SealReady = 0;

	/** Players in the game: the number of sectors. */
	UPROPERTY(ReplicatedUsing = OnRepSeal)
	uint8 SealTotal = 1;

	/** True once the seal has opened. */
	UPROPERTY(ReplicatedUsing = OnRepSeal)
	bool bSealOpen = false;

	/** How full the hold of the full seal is, 0..1. */
	UPROPERTY(Replicated)
	float SealCharge = 0.0f;

	/** Number of sectors the slabs are laid into now (0 = not laid yet). */
	int32 BuiltSectors = 0;

	/** Seconds since the seal opened on this machine: the fall of the slabs. */
	float OpenSeconds = 0.0f;

	/** Glow each sector shows now: it follows its goal smoothly. */
	TArray<float> ShownGlow;

	/** Where each slab lay before the fall, by sector. */
	TArray<TArray<FTransform>> SlabPlaces;

	/** True once the attempt has begun. */
	bool bJumped = false;

	/** Players ready at the last look (-1 = not counted yet). */
	int32 LastReady = -1;
};
