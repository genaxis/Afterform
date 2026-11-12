#pragma once

#include "CoreMinimal.h"
#include "Core/ReturnTree_AF.h"
#include "GameFramework/Actor.h"
#include "Obelisk_AF.generated.h"

class AHeroCharacter_AF;
class UCameraComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * The Return Tree at the Obelisk of Return (GDD 8.1, 18.1): the nodes of the local player's hero float around the Obelisk as crystals,
 * one ray per branch, the deeper levels farther out. Walk up to a crystal to read its card, hold F to return the node with the bank.
 * Since 2026-11-12 (owner) the place is a tree in three dimensions: a trunk and five boughs of stone blocks, one bough to a branch
 * of the tree, the crystals hanging along the boughs; every hero has a tree of its own shape and stone (ObeliskLook_AF::Styles).
 * It stands as the tree of the hero the player wears. Press Interact near the trunk to look at it through its own camera: the
 * view turns around the tree with the look, the crystal in the middle of the view is read and returned by holding Interact,
 * A / D show the trees of the other heroes (their nodes can be returned too), S steps back to see the whole tree, W comes near
 * again, Interact away from every crystal leaves the view. Standing under a crystal still reads it, as before.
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

	/** True while the local player looks at the tree through its own camera; and from far back, at the whole of it. */
	bool IsViewing() const { return bViewing; }
	bool IsOverview() const { return bOverview; }

	/** True when the local hero stands near enough to the trunk to start looking. */
	bool IsNear() const { return bNear; }

	/** The hero whose tree stands now (the English name of the hero's data). */
	const FString& GetShownHero() const { return ShownHero; }

	/** Number of blocks the tree is built of (tests). */
	int32 GetBlockCount() const;

	/** Starts or ends the look through the tree's camera for the local player (the Interact key does it; tests call it). */
	void SetViewing(bool bView);

	/** Shows the tree of the next (1) or the previous (-1) hero while looking. */
	void TurnHero(int32 Step);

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

	/** Distance (cm) from the trunk within which Interact starts the look through the tree's camera. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|ReturnTree", meta = (ClampMin = "100"))
	float ViewRadius = 800.0f;

	/** How far the camera stands from the tree when it reads the crystals, and when it shows the whole tree (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|ReturnTree", meta = (ClampMin = "500"))
	float NearView = 3000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|ReturnTree", meta = (ClampMin = "500"))
	float WholeView = 6200.0f;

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
	/** Puts up the tree and the crystals of this hero. */
	void Rebuild(const FString& Hero);

	/** Where a node hangs in the air (cm, world). */
	FVector GetNodePlace(const FTreeNode_AF& Node, int32 Row) const;

	/** The look through the tree's camera: turns it, finds the crystal in the middle of the view, reads the keys. */
	void UpdateView(AHeroCharacter_AF* Hero, float DeltaSeconds);

	/** The blocks of the trunk and the boughs, and of the tree's own marks (its crown, its roots). */
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> TrunkBlocks;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> CrownBlocks;

	/** The eye of the tree. */
	UPROPERTY(VisibleAnywhere, Category = "Afterform|ReturnTree")
	TObjectPtr<UCameraComponent> ViewCamera;

	/** The hero whose tree the player asked to see while looking (empty = the hero worn). */
	FString BrowsedHero;

	bool bViewing = false;
	bool bOverview = false;
	bool bNear = false;
	bool bInteractWasHeld = false;

	/** Which of the view's keys were down last frame (bits: left, right, back, near). */
	uint8 ViewKeysHeld = 0;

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
