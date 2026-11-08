#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/Artifacts_AF.h"
#include "RewardShard_AF.generated.h"

class ADimensionGoal_AF;
class APlayerState_AF;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/**
 * A reward or a shop's offer as a thing in the world (ECONOMY 19.10: a shop is a place, not a menu): a floating crystal
 * in the color of its rarity. Stand next to it to read its card, hold F to take it. Rewards are personal (GDD 19.9): a player
 * who has taken one no longer sees it, and the shard leaves when nobody can use it. The server checks every price.
 */
UCLASS()
class AFTERFORM_API ARewardShard_AF : public AActor
{
	GENERATED_BODY()

public:
	ARewardShard_AF();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server, before FinishSpawning: the offer, the goal it belongs to and, for a personal reward, the id of the one player it is for. */
	void Setup(const FOffer_AF& InOffer, ADimensionGoal_AF* InGoal, int32 InOnlyFor = INDEX_NONE);

	/** Server: replaces the offer (a reroll). */
	void ChangeOffer(const FOffer_AF& InOffer);

	/** The offer. */
	const FOffer_AF& GetOffer() const { return Offer; }

	/** True when this player can no longer use it: it was used, or it is another player's personal reward. */
	bool IsTakenBy(const APlayerState_AF* Player) const;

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
	void TryTake(class AHeroCharacter_AF* Hero, APlayerState_AF* Player);

	/** Colors the crystal for its offer and for the local player. */
	void UpdateLook();

	/** The offer changed on a client. */
	UFUNCTION()
	void OnRepOffer();

	/** The offer. */
	UPROPERTY(ReplicatedUsing = OnRepOffer)
	FOffer_AF Offer;

	/** Ids of the players who used it. */
	UPROPERTY(Replicated)
	TArray<int32> TakenBy;

	/** Id of the only player who sees it and can take it; none = everyone (GDD 19.9: a personal choice, a shared shop). */
	UPROPERTY(Replicated)
	int32 OnlyFor = INDEX_NONE;

	/** Server: the goal that placed it. */
	UPROPERTY(Transient)
	TObjectPtr<ADimensionGoal_AF> Goal;

	/** Dynamic material of the crystal. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CrystalMaterial;

	/** Server: earliest time of the next take: holding F never buys twice. */
	float NextTakeTime = 0.0f;
};
