#include "World/ELDimensionGoal.h"

#include "Characters/ELCharacterData.h"
#include "Characters/ELEnemyCharacter.h"
#include "Core/ELGameMode.h"
#include "Core/ELPlayerState.h"
#include "Core/ELRunSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "Math/RandomStream.h"
#include "Net/UnrealNetwork.h"
#include "World/ELAbyssPortal.h"
#include "World/ELRewardShard.h"

namespace ELGoalRules
{
	/** Seconds between looks at the target. */
	static constexpr float CheckInterval = 0.25f;

	/** Prices of the shop's services (ECONOMY 19.11). */
	static constexpr int32 SmallHealPrice = 45;
	static constexpr int32 CleansePrice = 70;
	static constexpr int32 ResourcePrice = 75;
	static const int32 RerollPrices[] = { 35, 60, 90 };

	/** Where the rewards stand, cm in front of the exits. */
	static constexpr float ChoiceForward = 2000.0f;
	static constexpr float ChoiceSpacing = 900.0f;
	static constexpr float ShopForward = 3400.0f;
	static constexpr float ShopSpacing = 900.0f;

	/** Promise of the way home on its card (GDD 11.5: safe, the attempt ends). */
	static FELPortalSpec MakeReturnSpec(int32 Seed)
	{
		FELPortalSpec Spec;
		Spec.Action = EELPortalAction::Return;
		Spec.Type = EELPortalType::Normal;
		Spec.bActive = true;
		Spec.RiskTier = 1;
		Spec.RewardTier = 1;
		Spec.Seed = Seed;
		return Spec;
	}

	/** Promise of the way deeper (GDD 11.5: better rewards, more risk); the next dimension comes from the run's seed. */
	static FELPortalSpec MakeDeeperSpec(int32 Dimension, int32 Depth, int32 Seed)
	{
		FELPortalSpec Spec;
		Spec.Action = EELPortalAction::Deeper;
		Spec.Type = EELPortalType::Elite;
		Spec.bActive = true;
		Spec.Dimension = Dimension;
		Spec.RiskTier = FMath::Min(Depth + 2, 5);
		Spec.RewardTier = FMath::Min(Depth + 2, 5);
		Spec.InstabilityDelta = 5;
		Spec.Seed = Seed;
		return Spec;
	}
}

AELDimensionGoal::AELDimensionGoal()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AELDimensionGoal::BeginPlay()
{
	Super::BeginPlay();
	Marker = GetActorLocation();

	const UELRunSubsystem* Run = HasAuthority() ? UELRunSubsystem::Get(this) : nullptr;
	if (!Run || !Run->IsAttemptRunning())
	{
		return;
	}

	Depth = Run->GetRun().RouteDepth;
	bCulmination = Depth >= UELRunSubsystem::DimensionsPerAttempt;
	Target = bCulmination ? BossEnemy.Get() : EliteEnemy.Get();
	if (Target)
	{
		TargetName = Target->DisplayName;
		Phase = EELGoalPhase::Hunting;
	}
	if (Run->IsDimensionCleared())
	{
		RestoreAfterGoal(Run->GetRun().Dimension);
	}
}

void AELDimensionGoal::RestoreAfterGoal(const FELDimensionProgress& Progress)
{
	Phase = EELGoalPhase::Gathering;
	Offered = Progress.Offered;
	Rerolls = Progress.Rerolls;
	SavedShop = Progress.Shop;
	ChoiceOffers = Progress.Choice;

	// The exit that stood before the crash stands at once; one that was still gathering gathers again.
	ExitOpenTime = SavedShop.IsEmpty() ? GetWorld()->GetTimeSeconds() + ExitGatherTime : 0.0f;
	if (!Progress.bChoiceTaken)
	{
		PlaceChoice();
	}
}

bool AELDimensionGoal::UpdateTarget()
{
	for (TActorIterator<AELEnemyCharacter> It(GetWorld()); It; ++It)
	{
		if (It->GetEnemyData() == Target && It->IsAlive() && !It->IsDecoy())
		{
			bTargetSeen = true;
			Marker = It->GetActorLocation();
			return true;
		}
	}
	return false;
}

void AELDimensionGoal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Now = GetWorld()->GetTimeSeconds();
	if (!HasAuthority() || Now < NextCheckTime)
	{
		return;
	}
	NextCheckTime = Now + ELGoalRules::CheckInterval;

	if (Phase == EELGoalPhase::Hunting && !UpdateTarget() && bTargetSeen)
	{
		FinishGoal();
	}
	else if (Phase == EELGoalPhase::Gathering && Now >= ExitOpenTime)
	{
		OpenExits();
	}
}

void AELDimensionGoal::FinishGoal()
{
	Phase = EELGoalPhase::Gathering;
	Marker = GetActorLocation();
	ExitOpenTime = GetWorld()->GetTimeSeconds() + ExitGatherTime;

	if (UELRunSubsystem* Run = UELRunSubsystem::Get(this))
	{
		if (bCulmination)
		{
			Run->NoteCulminationDone();
		}
		Run->EarnForEveryone(GetWorld(), ELArtifacts::RollGoalReward());
	}
	OfferChoice();
	SaveProgress();
	if (const AELGameMode* GameMode = GetWorld()->GetAuthGameMode<AELGameMode>())
	{
		GameMode->BroadcastMessage(bCulmination ? NSLOCTEXT("Afterform", "CulminationDone", "The culmination is over. The way home gathers.")
			: NSLOCTEXT("Afterform", "GoalDone", "The goal is done. The exit gathers."), 4.0f);
	}
}

TArray<EELArtifact> AELDimensionGoal::DrawArtifacts(FRandomStream& Random) const
{
	// In co-op the first player's artifacts decide for now; GDD 19.9 wants a personal set for each player (task PRG-08).
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const AELPlayerState* Player = GameState && GameState->PlayerArray.Num() > 0 ? Cast<AELPlayerState>(GameState->PlayerArray[0]) : nullptr;
	TArray<EELArtifact> Pool;
	for (const EELArtifact Artifact : ELArtifacts::GetAll())
	{
		if (!Offered.Contains(Artifact) && !(Player && Player->HasArtifact(Artifact)))
		{
			Pool.Add(Artifact);
		}
	}
	for (int32 Index = Pool.Num() - 1; Index > 0; --Index)
	{
		Pool.Swap(Index, Random.RandHelper(Index + 1));
	}
	return Pool;
}

AELRewardShard* AELDimensionGoal::PlaceShard(const FELOffer& Offer, float Forward, float Side)
{
	const FTransform Spot(FRotator::ZeroRotator, GetActorLocation() + GetActorForwardVector() * Forward + GetActorRightVector() * Side);
	AELRewardShard* Shard = GetWorld()->SpawnActorDeferred<AELRewardShard>(AELRewardShard::StaticClass(), Spot, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Shard)
	{
		Shard->Setup(Offer, this);
		Shard->FinishSpawning(Spot);
	}
	return Shard;
}

FELOffer AELDimensionGoal::MakeArtifactOffer(EELArtifact Artifact) const
{
	const FELArtifactInfo& Info = ELArtifacts::GetInfo(Artifact);
	FELOffer Offer;
	Offer.Kind = EELOfferKind::Artifact;
	Offer.Artifact = Artifact;
	Offer.Echoes = Info.Echoes;
	Offer.Memories = Info.Memories;
	return Offer;
}

void AELDimensionGoal::OfferChoice()
{
	const UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	FRandomStream Random(Run ? Run->GetRun().Seed + Depth * 31 : 1);
	const TArray<EELArtifact> Pool = DrawArtifacts(Random);
	const int32 Count = FMath::Min(Pool.Num(), 3);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FELOffer Offer;
		Offer.Artifact = Pool[Index];
		Offer.bFreeChoice = true;
		Offered.Add(Pool[Index]);
		ChoiceOffers.Add(Offer);
	}
	PlaceChoice();
}

void AELDimensionGoal::PlaceChoice()
{
	const int32 Count = ChoiceOffers.Num();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		PlaceShard(ChoiceOffers[Index], ELGoalRules::ChoiceForward, (Index - (Count - 1) * 0.5f) * ELGoalRules::ChoiceSpacing);
	}
}

void AELDimensionGoal::OpenShop()
{
	const UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	FRandomStream Random(Run ? Run->GetRun().Seed + Depth * 37 : 2);
	const TArray<EELArtifact> Pool = DrawArtifacts(Random);

	const auto MakeService = [](EELOfferKind Kind, int32 Price)
	{
		FELOffer Offer;
		Offer.Kind = Kind;
		Offer.Echoes = Price;
		return Offer;
	};
	TArray<FELOffer> Offers;
	Offers.Add(MakeService(EELOfferKind::SmallHeal, ELGoalRules::SmallHealPrice));
	Offers.Add(MakeService(EELOfferKind::Cleanse, ELGoalRules::CleansePrice));
	const int32 ArtifactSlots = 2;
	for (int32 Index = 0; Index < ArtifactSlots; ++Index)
	{
		// With the artifacts all out, the shelf holds a resource refill instead.
		if (Pool.IsValidIndex(Index))
		{
			Offered.Add(Pool[Index]);
			Offers.Add(MakeArtifactOffer(Pool[Index]));
		}
		else
		{
			Offers.Add(MakeService(EELOfferKind::Resource, ELGoalRules::ResourcePrice));
		}
	}
	Offers.Add(MakeService(EELOfferKind::Reroll, ELGoalRules::RerollPrices[0]));
	Offers.Add(MakeService(EELOfferKind::Resource, ELGoalRules::ResourcePrice));
	PlaceShop(Offers);
}

void AELDimensionGoal::PlaceShop(const TArray<FELOffer>& Offers)
{
	for (int32 Index = 0; Index < Offers.Num(); ++Index)
	{
		if (Offers[Index].bSold)
		{
			ShopShards.Add(nullptr);
			continue;
		}
		AELRewardShard* Shard = PlaceShard(Offers[Index], ELGoalRules::ShopForward, (Index - (Offers.Num() - 1) * 0.5f) * ELGoalRules::ShopSpacing);
		ShopShards.Add(Shard);
		if (Shard && Offers[Index].Kind == EELOfferKind::Artifact)
		{
			ShopArtifacts.Add(Shard);
		}
	}
}

void AELDimensionGoal::SaveProgress()
{
	UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	const AELGameMode* GameMode = GetWorld()->GetAuthGameMode<AELGameMode>();
	if (!Run || !GameMode || !Run->IsAttemptRunning())
	{
		return;
	}

	FELDimensionProgress& Progress = Run->EditDimension();
	Progress.bGoalDone = true;
	Progress.Choice = ChoiceOffers;
	Progress.bChoiceTaken = Progress.bChoiceTaken || ChoiceTakenBy.Num() > 0;
	Progress.Offered = Offered;
	Progress.Rerolls = Rerolls;
	Progress.Shop.Reset();
	for (const AELRewardShard* Shard : ShopShards)
	{
		FELOffer& Shelf = Progress.Shop.AddDefaulted_GetRef();
		if (IsValid(Shard))
		{
			Shelf = Shard->GetOffer();
		}
		else
		{
			Shelf.bSold = true;
		}
	}
	Run->Checkpoint(GameMode->GetAllHeroes());
}

bool AELDimensionGoal::RerollShop(AELRewardShard* RerollShard)
{
	++Rerolls;
	const UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	FRandomStream Random((Run ? Run->GetRun().Seed : 3) + Depth * 41 + Rerolls);
	const TArray<EELArtifact> Pool = DrawArtifacts(Random);
	int32 Next = 0;
	for (AELRewardShard* Shard : ShopArtifacts)
	{
		if (Shard && Pool.IsValidIndex(Next))
		{
			Offered.Remove(Shard->GetOffer().Artifact);
			Offered.Add(Pool[Next]);
			Shard->ChangeOffer(MakeArtifactOffer(Pool[Next]));
			++Next;
		}
	}
	if (Rerolls >= (int32)UE_ARRAY_COUNT(ELGoalRules::RerollPrices))
	{
		return false;
	}
	FELOffer Dearer = RerollShard->GetOffer();
	Dearer.Echoes = ELGoalRules::RerollPrices[Rerolls];
	RerollShard->ChangeOffer(Dearer);
	return true;
}

bool AELDimensionGoal::HasTakenChoice(const AELPlayerState* Player) const
{
	return Player && ChoiceTakenBy.Contains(Player->GetPlayerId());
}

void AELDimensionGoal::NoteChoiceTaken(const AELPlayerState* Player)
{
	if (Player)
	{
		ChoiceTakenBy.AddUnique(Player->GetPlayerId());
	}
}

void AELDimensionGoal::OpenExits()
{
	Phase = EELGoalPhase::Open;
	const UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	if (!Run)
	{
		return;
	}
	if (SavedShop.IsEmpty())
	{
		OpenShop();
	}
	else
	{
		PlaceShop(SavedShop);
	}
	SaveProgress();

	const auto Place = [this](const FELPortalSpec& Spec, float Side)
	{
		const FTransform Spot(GetActorRotation(), GetActorLocation() + GetActorRightVector() * Side);
		if (AELAbyssPortal* Portal = GetWorld()->SpawnActorDeferred<AELAbyssPortal>(AELAbyssPortal::StaticClass(), Spot, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Portal->Setup(Spec);
			Portal->FinishSpawning(Spot);
		}
	};

	// After the culmination there is only one way left (GDD 9.1).
	const int32 Seed = Run->GetRun().Seed + Depth;
	if (bCulmination)
	{
		Place(ELGoalRules::MakeReturnSpec(Seed), 0.0f);
		return;
	}
	Place(ELGoalRules::MakeReturnSpec(Seed), -ExitSpacing);
	Place(ELGoalRules::MakeDeeperSpec(Run->PickNextDimension(), Depth, Seed), ExitSpacing);
}

void AELDimensionGoal::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AELDimensionGoal, Phase);
	DOREPLIFETIME(AELDimensionGoal, TargetName);
	DOREPLIFETIME(AELDimensionGoal, Marker);
	DOREPLIFETIME(AELDimensionGoal, Depth);
	DOREPLIFETIME(AELDimensionGoal, bCulmination);
	DOREPLIFETIME(AELDimensionGoal, ChoiceTakenBy);
}
