#pragma once

#include "CoreMinimal.h"
#include "Core/ReturnTree_AF.h"
#include "GameFramework/Actor.h"
#include "Obelisk_AF.generated.h"

class AHeroCharacter_AF;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * The Return Tree at the Obelisk of Return (GDD 8.1, 18.1): the nodes of the local player's hero float around the Obelisk as crystals,
 * one ray per branch, the deeper levels farther out. Walk up to a crystal to read its card, hold F to return the node with the bank.
 * The bank and the tree live in the profile of the machine the player sits at, so every machine builds this for its own player
 * (the actor is not replicated) and tells the server what its hero carries (APlayerController_AF::ShareReturnTree).
 */
UCLASS()
class AFTERFORM_API AObelisk_AF : public AActor
{
	GENERATED_BODY()

public:
	AObelisk_AF();

	virtual void Tick(float DeltaSeconds) override;

	/** The node the local hero stands at, or null. */
	const FTreeNode_AF* GetFocus() const { return Focus; }

	/** How far the local player has held F at the focused node, 0..1. */
	float GetCharge() const { return Charge; }

	/** Number of nodes standing now. */
	int32 GetNodeCount() const { return Nodes.Num(); }

	/** Where a node of the current hero stands; zero when it is not one of them. */
	FVector GetNodeSpot(const FString& Id) const;

	/** Distance (cm) within which the hero reads and returns a node. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|ReturnTree", meta = (ClampMin = "50"))
	float UseRadius = 260.0f;

	/** Seconds of holding F to return a node. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|ReturnTree", meta = (ClampMin = "0.1"))
	float HoldTime = 1.0f;

	/** Distance (cm) of the first node of each branch from the Obelisk, and between the nodes of a branch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|ReturnTree", meta = (ClampMin = "0"))
	float RingStart = 900.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|ReturnTree", meta = (ClampMin = "0"))
	float RingStep = 450.0f;

#if WITH_DEV_AUTOMATION_TESTS
	/** A test holds F for the local hero. */
	bool bHeldByTest = false;
#endif

private:
	/** Puts up the crystals of this hero's tree. */
	void Rebuild(const FString& Hero);

	/** Colors every crystal by the state of its node. */
	void UpdateLook(float Now);

	/** Returns the focused node and tells the server. */
	void Buy(AHeroCharacter_AF* Hero);

	/** The nodes standing now, in the order of their crystals. */
	TArray<const FTreeNode_AF*> Nodes;

	/** The crystals. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Crystals;

	/** Their materials. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> CrystalMaterials;

	/** Hero whose tree stands. */
	FString ShownHero;

	/** The node the local hero stands at. */
	const FTreeNode_AF* Focus = nullptr;

	/** Progress of holding F, 0..1. */
	float Charge = 0.0f;

	/** True after a purchase until F is let go: holding on never buys the next node by accident. */
	bool bWaitRelease = false;
};
