#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/ELArtifacts.h"
#include "ELRewardShard.generated.h"

class AELDimensionGoal;
class AELPlayerState;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/** What a shard gives (ECONOMY 19.10). */
UENUM(BlueprintType)
enum class EELOfferKind : uint8
{
	/** An artifact. */
	Artifact,

	/** Restores a quarter of the hero's health. */
	SmallHeal,

	/** Restores nearly half of the hero's health. */
	MediumHeal,

	/** Takes the buildup of negative effects away. */
	Cleanse,

	/** Restores part of the hero's resource. */
	Resource,

	/** Replaces the artifacts of the shop. */
	Reroll
};

/** One offer: a free reward or a shop's goods. */
USTRUCT(BlueprintType)
struct FELOffer
{
	GENERATED_BODY()

	/** What it gives. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Economy")
	EELOfferKind Kind = EELOfferKind::Artifact;

	/** The artifact of an artifact offer. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Economy")
	EELArtifact Artifact = EELArtifact::None;

	/** Price in Echoes; a free reward costs nothing. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Economy")
	int32 Echoes = 0;

	/** Price in Memories. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Economy")
	int32 Memories = 0;

	/** True for the free choice of a goal: one shard of the group per player (GDD 16.1: one of three). */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Economy")
	bool bFreeChoice = false;
};

/**
 * A reward or a shop's offer as a thing in the world (ECONOMY 19.10: a shop is a place, not a menu): a floating crystal
 * in the color of its rarity. Stand next to it to read its card, hold F to take it. Rewards are personal (GDD 19.9): a player
 * who has taken one no longer sees it, and the shard leaves when nobody can use it. The server checks every price.
 */
UCLASS()
class AFTERFORM_API AELRewardShard : public AActor
{
	GENERATED_BODY()

public:
	AELRewardShard();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server, before FinishSpawning: the offer and the goal it belongs to. */
	void Setup(const FELOffer& InOffer, AELDimensionGoal* InGoal);

	/** Server: replaces the offer (a reroll). */
	void ChangeOffer(const FELOffer& InOffer);

	/** The offer. */
	const FELOffer& GetOffer() const { return Offer; }

	/** True when this player has used this shard or its group. */
	bool IsTakenBy(const AELPlayerState* Player) const;

	/** Name on the card. */
	FText GetOfferName() const;

	/** One line on the card. */
	FText GetOfferText() const;

	/** Distance (cm) within which a hero reads and takes it. */
	float GetUseRadius() const { return UseRadius; }

	/** Distance (cm) within which a hero reads and takes it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Economy", meta = (ClampMin = "100"))
	float UseRadius = 450.0f;

#if WITH_DEV_AUTOMATION_TESTS
	/** A test holds F for the hero standing here. */
	bool bHeldByTest = false;
#endif

protected:
	virtual void BeginPlay() override;

	/** The crystal. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Economy")
	TObjectPtr<UStaticMeshComponent> Crystal;

	/** Its light. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Economy")
	TObjectPtr<UPointLightComponent> Glow;

private:
	/** Server: hands the offer to a player, if the price is met. */
	void TryTake(class AELHeroCharacter* Hero, AELPlayerState* Player);

	/** Colors the crystal for its offer and for the local player. */
	void UpdateLook();

	/** The offer changed on a client. */
	UFUNCTION()
	void OnRepOffer();

	/** The offer. */
	UPROPERTY(ReplicatedUsing = OnRepOffer)
	FELOffer Offer;

	/** Ids of the players who used it. */
	UPROPERTY(Replicated)
	TArray<int32> TakenBy;

	/** Server: the goal that placed it. */
	UPROPERTY(Transient)
	TObjectPtr<AELDimensionGoal> Goal;

	/** Dynamic material of the crystal. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CrystalMaterial;

	/** Server: earliest time of the next take: holding F never buys twice. */
	float NextTakeTime = 0.0f;
};
