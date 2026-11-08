#pragma once

#include "CoreMinimal.h"
#include "Core/Artifacts_AF.h"
#include "Core/RouteRules_AF.h"
#include "GameFramework/Actor.h"
#include "World/AbyssTypes_AF.h"
#include "DimensionGoal_AF.generated.h"

class APlayerState_AF;
class ARewardShard_AF;
class UAbilitySystemComponent;
class UEnemyData_AF;

/** Where a dimension stands in its cycle (GDD 9.2). */
UENUM(BlueprintType)
enum class EGoalPhase_AF : uint8
{
	/** The map was opened on its own, without a run: nothing happens. */
	Inactive,

	/** The goal is open: find and defeat the target. */
	Hunting,

	/** The goal is done, the exit gathers (GDD 22: activation takes time). */
	Gathering,

	/** The exits stand: the team chooses (GDD 11.5). */
	Open
};

/**
 * The main goal of a dimension during a run (GDD 9.1, 10.3) and the exits it opens (10.6, 11.5). One per dimension map.
 * The goal of the prototype is "defeat the elite"; the third dimension of an attempt is its culmination, and the goal there is the
 * boss (GDD 9.1). Then the way out gathers at this actor's place: one portal back to the Abyss (2026-11-09), where the team picks the next portal or the way home.
 * On a map opened without a run this actor stays silent, so tests and level work are not disturbed.
 */
UCLASS()
class AFTERFORM_API ADimensionGoal_AF : public AActor
{
	GENERATED_BODY()

public:
	ADimensionGoal_AF();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Current phase. */
	EGoalPhase_AF GetPhase() const { return Phase; }

	/** Name of the enemy to defeat. */
	const FText& GetTargetName() const { return TargetName; }

	/** Where the goal is now: the target while hunting, then this place. */
	const FVector& GetMarker() const { return Marker; }

	/** Number of this dimension in the attempt, from 1. */
	int32 GetDepth() const { return Depth; }

	/** True when this dimension is the culmination of the attempt. */
	bool IsCulmination() const { return bCulmination; }

	/** Transition Tempo of the attempt, for the HUD on every machine. */
	int32 GetTempo() const { return Tempo; }

	/** Route Instability of the attempt, for the HUD on every machine. */
	float GetInstability() const { return Instability; }

	/** True when this player has taken one of the goal's free artifacts. */
	bool HasTakenChoice(const APlayerState_AF* Player) const;

	/** Server: this player took one of the free artifacts. */
	void NoteChoiceTaken(const APlayerState_AF* Player);

	/** Server: replaces the artifacts of the shop; true while another reroll stays for sale (GDD 19.6: it gets dearer). */
	bool RerollShop(ARewardShard_AF* RerollShard);

	/** Server: writes down what stands here and confirms the attempt: a goal, a taken reward and a purchase cannot be lost or repeated. */
	void SaveProgress();

	/** Scenario of the portal the team came through (GDD 11.2): what this dimension does differently. Replicated for the HUD. */
	EPortalType_AF GetPortalType() const { return PortalType; }

	/** Rules of Nar-Kael that hold the whole dimension (an Unstable portal), a mask of Rules_AF::Bit. Replicated for the HUD. */
	uint8 GetDimensionRules() const { return DimensionRules; }

	/** True in the Heart of the Rift (GDD 26.4). */
	bool IsFinale() const { return bFinale; }

	/** Server: the fallen obelisk of an Event portal stands again: every player gets a free artifact beside it. */
	void OfferEventReward(const FVector& Where);

	/** Elite of this dimension: the usual goal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Goal")
	TObjectPtr<UEnemyData_AF> EliteEnemy;

	/** Boss of this dimension: the goal of the culmination. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Goal")
	TObjectPtr<UEnemyData_AF> BossEnemy;

	/** Seconds between the goal and the open exit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Goal", meta = (ClampMin = "0"))
	float ExitGatherTime = 10.0f;

	/** Half of the distance between the two exits (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Goal", meta = (ClampMin = "0"))
	float ExitSpacing = 1800.0f;

	/** Multiplier of the seconds between invasions. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Goal", meta = (ClampMin = "0"))
	float InvasionPace = 1.0f;

protected:
	virtual void BeginPlay() override;

private:
	/** Server: follows the target; true while it lives. */
	bool UpdateTarget();

	/** Server: the route goes on in this dimension: Instability grows, the Tempo answers an avoided goal, invasions come. */
	void UpdateRoute(float Now);

	/** Server: brings enemies of this place through around Center; the Combat Director of GDD 14.11 will take this over. */
	void SpawnInvasion(const FVector& Center, const FInvasion_AF& Plan);

	/** Server: finds solid ground near Center. */
	bool FindInvasionSpot(const FVector& Center, FVector& OutSpot) const;

	/** Server: the target fell. */
	void FinishGoal();

	/** Server: an attempt came back to this dimension after its goal: everything stands as it stood. */
	void RestoreAfterGoal(const struct FDimensionProgress_AF& Progress);

	/** Server: places the exits. */
	void OpenExits();

	/** Server: what the portal keeps up in this dimension: the Blood Debt of a Cursed portal, the rule of an Unstable one. */
	void UpdatePortalEffects();

	/** Server: tells everyone what the portal of this dimension changes. */
	void AnnouncePortal();

	/** A shop price as the portal changes it: a Merchant portal sells for 30% less. */
	int32 GetShopPrice(int32 Price) const;

	/** Server: places the free choice of one artifact of three. */
	void OfferChoice();

	/** Server: draws one player's free offers; Order keeps two players from drawing the same. */
	TArray<FOffer_AF> DrawChoice(const APlayerState_AF* Player, int32 Order) const;

	/** Server: places free offers; OnlyFor names the one player they are for, or none. */
	void PlaceChoice(const TArray<FOffer_AF>& Offers, int32 OnlyFor);

	/** Server: places the six offers of the shop (ECONOMY 19.10.1). */
	void OpenShop();

	/** Server: places the shop's shelves; a sold place stays empty. */
	void PlaceShop(const TArray<struct FOffer_AF>& Offers);

	/** Places one shard, Forward and Side cm from this actor; OnlyFor names the one player it is for, or none. */
	ARewardShard_AF* PlaceShard(const struct FOffer_AF& Offer, float Forward, float Side, int32 OnlyFor = INDEX_NONE);

	/** Server: artifacts this player does not carry (with no player: artifacts somebody can still use) and nothing here offers yet, in the order of a stream. */
	TArray<EArtifact_AF> DrawArtifacts(struct FRandomStream& Random, const APlayerState_AF* ForPlayer) const;

	/** Server: what a shop asks for this artifact. */
	struct FOffer_AF MakeArtifactOffer(EArtifact_AF Artifact) const;

	/** Current phase. */
	UPROPERTY(Replicated)
	EGoalPhase_AF Phase = EGoalPhase_AF::Inactive;

	/** Name of the enemy to defeat. */
	UPROPERTY(Replicated)
	FText TargetName;

	/** Where the goal is now. */
	UPROPERTY(Replicated)
	FVector Marker = FVector::ZeroVector;

	/** Number of this dimension in the attempt. */
	UPROPERTY(Replicated)
	int32 Depth = 0;

	/** Transition Tempo of the attempt. */
	UPROPERTY(Replicated)
	int32 Tempo = 0;

	/** Route Instability of the attempt. */
	UPROPERTY(Replicated)
	float Instability = 0.0f;

	/** True when this dimension is the culmination. */
	UPROPERTY(Replicated)
	bool bCulmination = false;

	/** Scenario of the portal the team came through. */
	UPROPERTY(Replicated)
	EPortalType_AF PortalType = EPortalType_AF::Normal;

	/** Rules of Nar-Kael that hold the whole dimension. */
	UPROPERTY(Replicated)
	uint8 DimensionRules = 0;

	/** True in the Heart of the Rift. */
	UPROPERTY(Replicated)
	bool bFinale = false;

	/** Server: heroes that carry this dimension's Blood Debt, heavy gravity and acceleration (one count of each tag). */
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> DebtHeroes;
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> GravityHeroes;
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> HasteHeroes;

	/** Server: the enemy that must fall. */
	UPROPERTY(Transient)
	TObjectPtr<UEnemyData_AF> Target;

	/** Server: true once the target has been seen alive (spawners start after this actor). */
	bool bTargetSeen = false;

	/** Server: game time of the next look at the target. */
	float NextCheckTime = 0.0f;

	/** Server: game time of the arrival in this dimension. */
	float ArrivalTime = 0.0f;

	/** Server: game time of the last step of the route. */
	float LastRouteTime = 0.0f;

	/** Server: game time of the next invasion; 0 = none planned. */
	float NextInvasionTime = 0.0f;

	/** Server: true once the avoided goal has cost its Tempo. */
	bool bGoalAvoided = false;

	/** Server: the level of Instability the players were last told of. */
	EInstabilityLevel_AF ShownLevel = EInstabilityLevel_AF::Stable;

	/** Server: game time when the exits open. */
	float ExitOpenTime = 0.0f;

	/** Ids of the players who took a free artifact. */
	UPROPERTY(Replicated)
	TArray<int32> ChoiceTakenBy;

	/** Server: the two artifact shards of the shop. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<ARewardShard_AF>> ShopArtifacts;

	/** Server: the shards of the shop by place; a sold place holds a dead shard or null. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<ARewardShard_AF>> ShopShards;

	/** Server: the free offers as they were placed, in solo: co-op has no run file. */
	TArray<FOffer_AF> ChoiceOffers;

	/** Server: the shelves of the shop that came back from a save. */
	TArray<FOffer_AF> SavedShop;

	/** Server: artifacts already standing here. */
	TArray<EArtifact_AF> Offered;

	/** Server: rerolls done in this shop. */
	int32 Rerolls = 0;
};
