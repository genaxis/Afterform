#include "World/ELDimensionGoal.h"

#include "Characters/ELCharacterData.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Core/ELDebugSubsystem.h"
#include "AbilitySystemComponent.h"
#include "Core/ELGameMode.h"
#include "Core/ELGameplayTags.h"
#include "Core/ELPlayerController.h"
#include "Core/ELPlayerState.h"
#include "TimerManager.h"
#include "Core/ELRunSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "Math/RandomStream.h"
#include "Net/UnrealNetwork.h"
#include "World/ELAbyssGenerator.h"
#include "World/ELAbyssPortal.h"
#include "World/ELEnemySpawner.h"
#include "World/ELRewardShard.h"

namespace ELGoalRules
{
	/** Seconds between looks at the target. */
	static constexpr float CheckInterval = 0.25f;

	/** Prices of the shop's services (ECONOMY 19.11). */
	static constexpr int32 SmallHealPrice = 45;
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

	/** Gives a tag to the heroes of Wanted and takes it from the others of Current; one count per source, so an enemy's aura and the dimension add up. */
	static void SyncTag(TArray<TWeakObjectPtr<UAbilitySystemComponent>>& Current, const TArray<TWeakObjectPtr<UAbilitySystemComponent>>& Wanted, const FGameplayTag& Tag)
	{
		for (const TWeakObjectPtr<UAbilitySystemComponent>& Old : Current)
		{
			if (UAbilitySystemComponent* Valid = Old.Get(); Valid && !Wanted.Contains(Old))
			{
				Valid->RemoveLooseGameplayTag(Tag, 1, EGameplayTagReplicationState::TagOnly);
			}
		}
		for (const TWeakObjectPtr<UAbilitySystemComponent>& New : Wanted)
		{
			if (UAbilitySystemComponent* Valid = New.Get(); Valid && !Current.Contains(New))
			{
				Valid->AddLooseGameplayTag(Tag, 1, EGameplayTagReplicationState::TagOnly);
			}
		}
		Current = Wanted;
	}

	/** Promise of the way deeper (GDD 11.5: better rewards, more risk); the next dimension comes from the run's seed. */
	static FELPortalSpec MakeDeeperSpec(int32 Dimension, int32 Depth, int32 Seed)
	{
		FELPortalSpec Spec;
		Spec.Action = EELPortalAction::Deeper;
		// Portals with meaning (2026-11-08): the way deeper has a scenario of its own, read on its card before the choice.
		const EELPortalType Types[] = { EELPortalType::Normal, EELPortalType::Normal, EELPortalType::Elite, EELPortalType::Treasure, EELPortalType::Merchant, EELPortalType::Event };
		FRandomStream Random(Seed * 13 + Depth);
		Spec.Type = Types[Random.RandHelper(UE_ARRAY_COUNT(Types))];
		Spec.bActive = true;
		Spec.Dimension = Dimension;
		Spec.World = ELAbyssGenerator::GetDimensionWorld(Dimension);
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
	Tempo = Run->GetRun().Tempo;
	Instability = Run->GetRun().Instability;
	ShownLevel = Run->GetInstabilityLevel();
	ArrivalTime = GetWorld()->GetTimeSeconds();
	LastRouteTime = ArrivalTime;
	bCulmination = Depth >= UELRunSubsystem::DimensionsPerAttempt;
	Target = bCulmination ? BossEnemy.Get() : EliteEnemy.Get();
	if (Target)
	{
		TargetName = Target->DisplayName;
		Phase = EELGoalPhase::Hunting;
	}

	// Portals with meaning (owner, 2026-11-08): the portal the team came through changes this dimension.
	PortalType = Run->GetDimensionPortalType();
	bFinale = Run->GetRun().EnteredPortal.Action == EELPortalAction::FinalRift;
	if (PortalType == EELPortalType::Unstable)
	{
		const EELAreaRule Pool[] = { EELAreaRule::Gravity, EELAreaRule::Haste, EELAreaRule::FastTime, EELAreaRule::SlowTime };
		FRandomStream Random(Run->GetRun().Seed + Depth * 43);
		DimensionRules = ELRules::Bit(Pool[Random.RandHelper(UE_ARRAY_COUNT(Pool))]);
	}
	if (PortalType != EELPortalType::Normal)
	{
		FTimerHandle Timer;
		GetWorldTimerManager().SetTimer(Timer, this, &AELDimensionGoal::AnnouncePortal, 4.0f, false);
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
		PlaceChoice(ChoiceOffers, INDEX_NONE);
	}
}

bool AELDimensionGoal::UpdateTarget()
{
	for (TActorIterator<AELEnemyCharacter> It(GetWorld()); It; ++It)
	{
		// An elite of an invasion may be of the same kind; it is not the goal.
		if (It->GetEnemyData() == Target && It->IsAlive() && !It->IsDecoy() && !It->ActorHasTag(ELRoute::InvaderTag))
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
	if (Phase != EELGoalPhase::Inactive)
	{
		UpdateRoute(Now);
		UpdatePortalEffects();
	}

	if (Phase == EELGoalPhase::Hunting && !UpdateTarget() && bTargetSeen)
	{
		FinishGoal();
	}
	else if (Phase == EELGoalPhase::Gathering && Now >= ExitOpenTime)
	{
		OpenExits();
	}
}

void AELDimensionGoal::UpdatePortalEffects()
{
	const TArray<TWeakObjectPtr<UAbilitySystemComponent>> Nobody;
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> Living;
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		if (UAbilitySystemComponent* HeroAbilitySystem = It->IsAlive() ? It->GetAbilitySystemComponent() : nullptr)
		{
			Living.Add(HeroAbilitySystem);
		}
	}
	// Cursed: Blood Debt for the whole dimension (blows +20%, healing halved: UELDamageExecution, UELHealthSet).
	ELGoalRules::SyncTag(DebtHeroes, PortalType == EELPortalType::Cursed ? Living : Nobody, ELGameplayTags::StateBloodDebt);
	// Unstable: the rule holds everywhere; the time rules reach the enemies through AELEnemyCharacter::GetRulesAt.
	ELGoalRules::SyncTag(GravityHeroes, (DimensionRules & ELRules::Bit(EELAreaRule::Gravity)) ? Living : Nobody, ELGameplayTags::StateHeavyGravity);
	ELGoalRules::SyncTag(HasteHeroes, (DimensionRules & ELRules::Bit(EELAreaRule::Haste)) ? Living : Nobody, ELGameplayTags::StateHaste);
}

void AELDimensionGoal::AnnouncePortal()
{
	const AELGameMode* GameMode = GetWorld()->GetAuthGameMode<AELGameMode>();
	if (!GameMode)
	{
		return;
	}
	FText Line;
	switch (PortalType)
	{
	case EELPortalType::Elite:
		Line = NSLOCTEXT("Afterform", "PortalStartElite", "Elite portal: the enemies here are stronger, the reward is richer");
		break;
	case EELPortalType::Merchant:
		Line = NSLOCTEXT("Afterform", "PortalStartMerchant", "Merchant portal: the shop after the goal sells for less and has a fourth artifact");
		break;
	case EELPortalType::Treasure:
		Line = NSLOCTEXT("Afterform", "PortalStartTreasure", "Treasure portal: Echoes are worth half again here, the goal gives one more artifact to choose");
		break;
	case EELPortalType::Event:
		Line = NSLOCTEXT("Afterform", "PortalStartEvent", "Event portal: a fallen obelisk lies somewhere here. Raise it and it gives a gift");
		break;
	case EELPortalType::Cursed:
		Line = NSLOCTEXT("Afterform", "PortalStartCursed", "Cursed portal: Blood Debt. Your blows are stronger, healing is weaker, the reward is richer");
		break;
	case EELPortalType::Unstable:
	{
		FText RuleName;
		for (const EELAreaRule Rule : ELRules::All())
		{
			if (DimensionRules & ELRules::Bit(Rule))
			{
				RuleName = ELRules::GetName(Rule);
			}
		}
		Line = FText::Format(NSLOCTEXT("Afterform", "PortalStartUnstable", "Unstable portal: one rule holds this whole dimension: {0}"), RuleName);
		break;
	}
	default:
		return;
	}
	GameMode->BroadcastMessage(Line, 6.0f);
}

int32 AELDimensionGoal::GetShopPrice(int32 Price) const
{
	return PortalType == EELPortalType::Merchant && Price > 0 ? FMath::Max(FMath::RoundToInt(Price * 0.7f), 1) : Price;
}

void AELDimensionGoal::OfferEventReward(const FVector& Where)
{
	if (!HasAuthority())
	{
		return;
	}
	// One gift for each player, side by side before the obelisk; in co-op nobody sees the others' gifts (GDD 19.9).
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const int32 Players = GameState ? GameState->PlayerArray.Num() : 0;
	const UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	FRandomStream Random((Run ? Run->GetRun().Seed : 5) + Depth * 47);
	for (int32 Order = 0; Order < FMath::Max(Players, 1); ++Order)
	{
		const AELPlayerState* Player = Players > 0 ? Cast<AELPlayerState>(GameState->PlayerArray[Order]) : nullptr;
		const TArray<EELArtifact> Pool = DrawArtifacts(Random, Player);
		if (Pool.IsEmpty())
		{
			continue;
		}
		FELOffer Gift;
		Gift.Kind = EELOfferKind::Artifact;
		Gift.Artifact = Pool[0];
		Offered.Add(Gift.Artifact);
		const FTransform Place(FRotator::ZeroRotator, Where + FVector(1100.0f, (Order - (FMath::Max(Players, 1) - 1) * 0.5f) * 800.0f, 0.0f));
		if (AELRewardShard* Shard = GetWorld()->SpawnActorDeferred<AELRewardShard>(AELRewardShard::StaticClass(), Place, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Shard->Setup(Gift, nullptr, Players > 1 && Player ? Player->GetPlayerId() : INDEX_NONE);
			Shard->FinishSpawning(Place);
		}
	}
}

void AELDimensionGoal::UpdateRoute(float Now)
{
	UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	const float Elapsed = Now - LastRouteTime;
	LastRouteTime = Now;
	if (!Run || !Run->IsAttemptRunning() || UELDebugSubsystem::AreEnemiesFrozen(this))
	{
		return;
	}

	Run->AddInstability(ELRoute::GetGrowthPerMinute(Run->GetTempoLevel(), Phase != EELGoalPhase::Hunting) * Elapsed / 60.0f);
	if (Phase == EELGoalPhase::Hunting && !bGoalAvoided && Now - ArrivalTime >= ELRoute::AvoidedGoalSeconds)
	{
		bGoalAvoided = true;
		Run->AddTempo(ELRoute::TempoAvoidedGoal);
	}
	Tempo = Run->GetRun().Tempo;
	Instability = Run->GetRun().Instability;

	// A new level is high priority for the eye (GDD 21.27); the numbers stay in the tooltip (9.9).
	const EELInstabilityLevel Level = Run->GetInstabilityLevel();
	const AELGameMode* GameMode = GetWorld()->GetAuthGameMode<AELGameMode>();
	if (Level > ShownLevel && GameMode)
	{
		GameMode->BroadcastMessage(FText::Format(NSLOCTEXT("Afterform", "InstabilityRises", "Instability rises: {0}"), ELRoute::GetInstabilityName(Level)), 4.0f);
	}
	ShownLevel = Level;

	const FELInvasion Plan = ELRoute::GetInvasion(Level);
	if (Plan.Interval <= 0.0f)
	{
		NextInvasionTime = 0.0f;
	}
	else if (NextInvasionTime <= 0.0f)
	{
		NextInvasionTime = Now + Plan.Interval * InvasionPace;
	}
	else if (Now >= NextInvasionTime)
	{
		NextInvasionTime = Now + Plan.Interval * InvasionPace;
		const TArray<AELHeroCharacter*> Heroes = GameMode ? GameMode->GetAllHeroes() : TArray<AELHeroCharacter*>();
		if (Heroes.Num() > 0)
		{
			SpawnInvasion(Heroes[FMath::RandHelper(Heroes.Num())]->GetActorLocation(), Plan);
		}
	}
}

bool AELDimensionGoal::FindInvasionSpot(const FVector& Center, FVector& OutSpot) const
{
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ELInvasionSpot), false);
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		Query.AddIgnoredActor(*It);
	}
	const int32 Tries = 10;
	for (int32 Try = 0; Try < Tries; ++Try)
	{
		const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
		const float Radius = FMath::FRandRange(ELRoute::InvasionMinRadius, ELRoute::InvasionMaxRadius);
		const FVector Above = Center + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 1500.0f);
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Above, Above - FVector(0.0f, 0.0f, 3000.0f), ECC_WorldStatic, Query) && Hit.ImpactNormal.Z > 0.7f && FMath::Abs(Hit.ImpactPoint.Z - Center.Z) < ELRoute::InvasionLevelGap)
		{
			OutSpot = Hit.ImpactPoint;
			return true;
		}
	}
	return false;
}

void AELDimensionGoal::SpawnInvasion(const FVector& Center, const FELInvasion& Plan)
{
	// The invaders are the enemies of this place: an invasion changes the composition of a fight, never the health of its enemies (GDD 15.7).
	TArray<UELEnemyData*> Commons;
	TArray<UELEnemyData*> Elites;
	TSubclassOf<AELEnemyCharacter> EnemyClass = AELEnemyCharacter::StaticClass();
	for (TActorIterator<AELEnemySpawner> It(GetWorld()); It; ++It)
	{
		EnemyClass = It->GetEnemyClass() ? It->GetEnemyClass() : EnemyClass;
		for (const FELSpawnEntry& Entry : It->GetWave())
		{
			if (const UELEnemyData* Data = Entry.EnemyData)
			{
				const bool bHeavy = Data->Role == EELEnemyRole::MiniBoss || Data->Role == EELEnemyRole::Boss || Data->Role == EELEnemyRole::Guardian;
				const bool bElite = Data->Role == EELEnemyRole::Elite || Data->EnemyCode.ToString().StartsWith(TEXT("ELITE"));
				if (!bHeavy && !Data->bEchoDummy)
				{
					(bElite ? Elites : Commons).AddUnique(Entry.EnemyData);
				}
			}
		}
	}
	if (Commons.IsEmpty())
	{
		return;
	}

	// GDD 15.6: never over the hard limit of an active fight; enemies waiting elsewhere on the map are not in it.
	int32 Near = 0;
	for (TActorIterator<AELEnemyCharacter> It(GetWorld()); It; ++It)
	{
		Near += It->IsAlive() && It->GetCombatTarget() && FVector::Dist(It->GetActorLocation(), Center) <= ELRoute::InvasionNearRadius ? 1 : 0;
	}
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const int32 Room = ELRoute::GetEnemyLimit(GameState ? GameState->PlayerArray.Num() : 1) - Near;
	const bool bElite = !Elites.IsEmpty() && FMath::FRand() < Plan.EliteChance;
	const int32 Count = FMath::Min(Plan.Commons + (bElite ? 1 : 0), Room);

	int32 Spawned = 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FVector Spot;
		if (!FindInvasionSpot(Center, Spot))
		{
			continue;
		}
		const FTransform Place((Center - Spot).GetSafeNormal2D().Rotation(), Spot + FVector(0.0f, 0.0f, 300.0f));
		AELEnemyCharacter* Enemy = GetWorld()->SpawnActorDeferred<AELEnemyCharacter>(EnemyClass, Place, this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (Enemy)
		{
			const bool bThisElite = bElite && Index == 0;
			Enemy->SetEnemyData(bThisElite ? Elites[FMath::RandHelper(Elites.Num())] : Commons[FMath::RandHelper(Commons.Num())]);
			Enemy->Tags.Add(ELRoute::InvaderTag);
			Enemy->FinishSpawning(Place);
			++Spawned;
		}
	}
	const AELGameMode* GameMode = GetWorld()->GetAuthGameMode<AELGameMode>();
	if (Spawned > 0 && GameMode)
	{
		GameMode->BroadcastMessage(NSLOCTEXT("Afterform", "InvasionComes", "The route tears: enemies come through"), 3.0f);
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
		Run->NoteGoalDone(GetWorld()->GetTimeSeconds() - ArrivalTime);
		Tempo = Run->GetRun().Tempo;
		Run->EarnForEveryone(GetWorld(), Run->ScaleReward(ELArtifacts::RollGoalReward()));
	}
	OfferChoice();
	SaveProgress();
	if (bFinale)
	{
		// The Heart of the Rift is closed: every machine writes it into its own profile.
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			if (AELPlayerController* PlayerController = Cast<AELPlayerController>(It->Get()))
			{
				PlayerController->ClientNoteFinale();
			}
		}
	}
	if (const AELGameMode* GameMode = GetWorld()->GetAuthGameMode<AELGameMode>())
	{
		GameMode->BroadcastMessage(bFinale ? NSLOCTEXT("Afterform", "FinaleDone", "The Heart of the Rift is closed: Eydora, Mnemora and Nar-Kael hold again. The way home gathers.")
			: bCulmination ? NSLOCTEXT("Afterform", "CulminationDone", "The culmination is over. The way home gathers.")
			: NSLOCTEXT("Afterform", "GoalDone", "The goal is done. The exit gathers."), bFinale ? 7.0f : 4.0f);
	}
}

TArray<EELArtifact> AELDimensionGoal::DrawArtifacts(FRandomStream& Random, const AELPlayerState* ForPlayer) const
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();

	// The shop is shared: goods stay on the shelf while anyone can still use them.
	const auto IsOwned = [ForPlayer, GameState](EELArtifact Artifact)
	{
		if (ForPlayer)
		{
			return ForPlayer->HasArtifact(Artifact);
		}
		bool bEveryone = GameState && GameState->PlayerArray.Num() > 0;
		for (const APlayerState* Other : GameState ? GameState->PlayerArray : TArray<TObjectPtr<APlayerState>>())
		{
			const AELPlayerState* Owner = Cast<AELPlayerState>(Other);
			bEveryone = bEveryone && Owner && Owner->HasArtifact(Artifact);
		}
		return bEveryone;
	};

	TArray<EELArtifact> Pool;
	for (const EELArtifact Artifact : ELArtifacts::GetAll())
	{
		if (!Offered.Contains(Artifact) && !IsOwned(Artifact))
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

AELRewardShard* AELDimensionGoal::PlaceShard(const FELOffer& Offer, float Forward, float Side, int32 OnlyFor)
{
	const FTransform Spot(FRotator::ZeroRotator, GetActorLocation() + GetActorForwardVector() * Forward + GetActorRightVector() * Side);
	AELRewardShard* Shard = GetWorld()->SpawnActorDeferred<AELRewardShard>(AELRewardShard::StaticClass(), Spot, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Shard)
	{
		Shard->Setup(Offer, this, OnlyFor);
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
	Offer.Echoes = GetShopPrice(Info.Echoes);
	Offer.Memories = GetShopPrice(Info.Memories);
	return Offer;
}

void AELDimensionGoal::OfferChoice()
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const int32 Players = GameState ? GameState->PlayerArray.Num() : 0;
	if (Players <= 1)
	{
		ChoiceOffers = DrawChoice(Players == 1 ? Cast<AELPlayerState>(GameState->PlayerArray[0]) : nullptr, 0);
		for (const FELOffer& Offer : ChoiceOffers)
		{
			Offered.Add(Offer.Artifact);
		}
		PlaceChoice(ChoiceOffers, INDEX_NONE);
		return;
	}

	// GDD 19.9: each player gets a choice of their own, on the same spots; nobody sees the others'.
	for (int32 Order = 0; Order < Players; ++Order)
	{
		const AELPlayerState* Player = Cast<AELPlayerState>(GameState->PlayerArray[Order]);
		if (Player)
		{
			PlaceChoice(DrawChoice(Player, Order), Player->GetPlayerId());
		}
	}
}

TArray<FELOffer> AELDimensionGoal::DrawChoice(const AELPlayerState* Player, int32 Order) const
{
	const UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	FRandomStream Random((Run ? Run->GetRun().Seed + Depth * 31 : 1) + Order * 1009);
	TArray<EELArtifact> Pool = DrawArtifacts(Random, Player);
	TArray<FELOffer> Offers;

	// GDD 9.7: Clean improves one option, Strong adds one, Perfect takes the best table; ECONOMY 19.8: Instability moves the odds.
	const EELTempoLevel TempoLevel = ELRoute::GetTempoLevel(Tempo);
	const EELInstabilityLevel Level = Run ? Run->GetInstabilityLevel() : EELInstabilityLevel::Stable;
	const FELRarityOdds Odds = ELArtifacts::GetGoalOdds(PortalType, bCulmination, TempoLevel == EELTempoLevel::Perfect);
	// A Treasure portal adds one more artifact to choose from (2026-11-08).
	const int32 Wanted = (TempoLevel >= EELTempoLevel::Strong ? 4 : 3) + (PortalType == EELPortalType::Treasure ? 1 : 0);
	for (int32 Index = 0; Index < Wanted && !Pool.IsEmpty(); ++Index)
	{
		EELRarity Rarity = ELArtifacts::RollRarity(Odds, ELRoute::GetRareBonus(Level), ELRoute::GetCursedBonus(Level), Random);
		if (Index == 0 && TempoLevel >= EELTempoLevel::Clean)
		{
			Rarity = ELArtifacts::RaiseRarity(Rarity);
		}
		FELOffer Offer;
		Offer.Artifact = ELArtifacts::TakeByRarity(Pool, Rarity, Random);
		Offer.bFreeChoice = true;
		Offers.Add(Offer);
	}
	return Offers;
}

void AELDimensionGoal::PlaceChoice(const TArray<FELOffer>& Offers, int32 OnlyFor)
{
	const int32 Count = Offers.Num();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		PlaceShard(Offers[Index], ELGoalRules::ChoiceForward, (Index - (Count - 1) * 0.5f) * ELGoalRules::ChoiceSpacing, OnlyFor);
	}
}

void AELDimensionGoal::OpenShop()
{
	const UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	FRandomStream Random(Run ? Run->GetRun().Seed + Depth * 37 : 2);
	const TArray<EELArtifact> Pool = DrawArtifacts(Random, nullptr);

	const auto MakeService = [](EELOfferKind Kind, int32 Price)
	{
		FELOffer Offer;
		Offer.Kind = Kind;
		Offer.Echoes = Price;
		return Offer;
	};
	TArray<FELOffer> Offers;
	Offers.Add(MakeService(EELOfferKind::SmallHeal, GetShopPrice(ELGoalRules::SmallHealPrice)));
	// No cleansing shelf since 2026-11-07 (owner): by the time the shop opens, the effects have worn off by themselves.
	// A Merchant portal has a fourth artifact shelf (2026-11-08).
	const int32 ArtifactSlots = PortalType == EELPortalType::Merchant ? 4 : 3;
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
			Offers.Add(MakeService(EELOfferKind::Resource, GetShopPrice(ELGoalRules::ResourcePrice)));
		}
	}
	Offers.Add(MakeService(EELOfferKind::Reroll, GetShopPrice(ELGoalRules::RerollPrices[0])));

	// Lowering Instability always costs something (GDD 9.8); a calm route has nothing to pay for.
	const bool bUnsteady = Run && Run->GetRun().Instability >= ELRoute::StabilizeAmount;
	Offers.Add(bUnsteady ? MakeService(EELOfferKind::Stabilize, GetShopPrice(ELRoute::StabilizePrice)) : MakeService(EELOfferKind::Resource, GetShopPrice(ELGoalRules::ResourcePrice)));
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
	const TArray<EELArtifact> Pool = DrawArtifacts(Random, nullptr);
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
	Dearer.Echoes = GetShopPrice(ELGoalRules::RerollPrices[Rerolls]);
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

	// GDD 15.7: at the top of the scale the way out does not come for free.
	if (SavedShop.IsEmpty() && Run->GetInstabilityLevel() == EELInstabilityLevel::FormCollapse)
	{
		SpawnInvasion(GetActorLocation(), ELRoute::GetInvasion(EELInstabilityLevel::FormCollapse));
	}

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
	DOREPLIFETIME(AELDimensionGoal, Tempo);
	DOREPLIFETIME(AELDimensionGoal, Instability);
	DOREPLIFETIME(AELDimensionGoal, bCulmination);
	DOREPLIFETIME(AELDimensionGoal, ChoiceTakenBy);
	DOREPLIFETIME(AELDimensionGoal, PortalType);
	DOREPLIFETIME(AELDimensionGoal, DimensionRules);
	DOREPLIFETIME(AELDimensionGoal, bFinale);
}
