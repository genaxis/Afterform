#include "World/DimensionGoal_AF.h"

#include "Data/DimensionData_AF.h"
#include "Data/GameData_AF.h"
#include "Data/RouteData_AF.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Core/DebugSubsystem_AF.h"
#include "AbilitySystemComponent.h"
#include "Core/GameMode_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/PlayerController_AF.h"
#include "Core/PlayerState_AF.h"
#include "TimerManager.h"
#include "Core/RunSubsystem_AF.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "Math/RandomStream.h"
#include "Net/UnrealNetwork.h"
#include "World/AbyssGenerator_AF.h"
#include "World/AbyssPortal_AF.h"
#include "World/EnemySpawner_AF.h"
#include "World/RewardShard_AF.h"

namespace GoalRules_AF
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
	static FPortalSpec_AF MakeReturnSpec(int32 Seed)
	{
		FPortalSpec_AF Spec;
		Spec.Action = EPortalAction_AF::Return;
		Spec.Type = EPortalType_AF::Normal;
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

	/** The way back to the Abyss (owner, 2026-11-09): every finished dimension leads there, the next choice is made in the Abyss. */
	static FPortalSpec_AF MakeToAbyssSpec(int32 Seed)
	{
		FPortalSpec_AF Spec;
		Spec.Action = EPortalAction_AF::ToAbyss;
		Spec.Type = EPortalType_AF::Normal;
		Spec.bActive = true;
		Spec.RiskTier = 1;
		Spec.RewardTier = 1;
		Spec.Seed = Seed;
		return Spec;
	}
}

ADimensionGoal_AF::ADimensionGoal_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ADimensionGoal_AF::BeginPlay()
{
	Super::BeginPlay();
	Marker = GetActorLocation();

	const URunSubsystem_AF* Run = HasAuthority() ? URunSubsystem_AF::Get(this) : nullptr;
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
	bCulmination = Depth >= URunSubsystem_AF::DimensionsPerAttempt;
	Target = bCulmination ? BossEnemy.Get() : EliteEnemy.Get();
	if (Target)
	{
		TargetName = Target->DisplayName;
		Phase = EGoalPhase_AF::Hunting;
	}

	// Portals with meaning (owner, 2026-11-08): the portal the team came through changes this dimension.
	PortalType = Run->GetDimensionPortalType();
	bFinale = Run->GetRun().EnteredPortal.Action == EPortalAction_AF::FinalRift;
	if (PortalType == EPortalType_AF::Unstable)
	{
		const EAreaRule_AF Pool[] = { EAreaRule_AF::Gravity, EAreaRule_AF::Haste, EAreaRule_AF::FastTime, EAreaRule_AF::SlowTime };
		FRandomStream Random(Run->GetRun().Seed + Depth * 43);
		DimensionRules = Rules_AF::Bit(Pool[Random.RandHelper(UE_ARRAY_COUNT(Pool))]);
	}
	if (PortalType != EPortalType_AF::Normal)
	{
		FTimerHandle Timer;
		GetWorldTimerManager().SetTimer(Timer, this, &ADimensionGoal_AF::AnnouncePortal, 4.0f, false);
	}
	if (Run->IsDimensionCleared())
	{
		RestoreAfterGoal(Run->GetRun().Dimension);
	}
}

void ADimensionGoal_AF::RestoreAfterGoal(const FDimensionProgress_AF& Progress)
{
	Phase = EGoalPhase_AF::Gathering;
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

bool ADimensionGoal_AF::UpdateTarget()
{
	for (TActorIterator<AEnemyCharacter_AF> It(GetWorld()); It; ++It)
	{
		// An elite of an invasion may be of the same kind; it is not the goal.
		if (It->GetEnemyData() == Target && It->IsAlive() && !It->IsDecoy() && !It->ActorHasTag(Route_AF::InvaderTag))
		{
			bTargetSeen = true;
			Marker = It->GetActorLocation();
			return true;
		}
	}
	return false;
}

void ADimensionGoal_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Now = GetWorld()->GetTimeSeconds();
	if (!HasAuthority() || Now < NextCheckTime)
	{
		return;
	}
	NextCheckTime = Now + GoalRules_AF::CheckInterval;
	if (Phase != EGoalPhase_AF::Inactive)
	{
		UpdateRoute(Now);
		UpdatePortalEffects();
	}

	if (Phase == EGoalPhase_AF::Hunting && !UpdateTarget() && bTargetSeen)
	{
		FinishGoal();
	}
	else if (Phase == EGoalPhase_AF::Gathering && Now >= ExitOpenTime)
	{
		OpenExits();
	}
}

void ADimensionGoal_AF::UpdatePortalEffects()
{
	const TArray<TWeakObjectPtr<UAbilitySystemComponent>> Nobody;
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> Living;
	for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It; ++It)
	{
		if (UAbilitySystemComponent* HeroAbilitySystem = It->IsAlive() ? It->GetAbilitySystemComponent() : nullptr)
		{
			Living.Add(HeroAbilitySystem);
		}
	}
	// Cursed: Blood Debt for the whole dimension (blows +20%, healing halved: UDamageExecution_AF, UHealthSet_AF).
	GoalRules_AF::SyncTag(DebtHeroes, PortalType == EPortalType_AF::Cursed ? Living : Nobody, GameplayTags_AF::StateBloodDebt);
	// Unstable: the rule holds everywhere; the time rules reach the enemies through AEnemyCharacter_AF::GetRulesAt.
	GoalRules_AF::SyncTag(GravityHeroes, (DimensionRules & Rules_AF::Bit(EAreaRule_AF::Gravity)) ? Living : Nobody, GameplayTags_AF::StateHeavyGravity);
	GoalRules_AF::SyncTag(HasteHeroes, (DimensionRules & Rules_AF::Bit(EAreaRule_AF::Haste)) ? Living : Nobody, GameplayTags_AF::StateHaste);
}

void ADimensionGoal_AF::AnnouncePortal()
{
	const AGameMode_AF* GameMode = GetWorld()->GetAuthGameMode<AGameMode_AF>();
	if (!GameMode)
	{
		return;
	}
	FText Line;
	switch (PortalType)
	{
	case EPortalType_AF::Elite:
		Line = NSLOCTEXT("Afterform", "PortalStartElite", "Elite portal: the enemies here are stronger, the reward is richer");
		break;
	case EPortalType_AF::Merchant:
		Line = NSLOCTEXT("Afterform", "PortalStartMerchant", "Merchant portal: the shop after the goal sells for less and has a fourth artifact");
		break;
	case EPortalType_AF::Treasure:
		Line = NSLOCTEXT("Afterform", "PortalStartTreasure", "Treasure portal: Echoes are worth half again here, the goal gives one more artifact to choose");
		break;
	case EPortalType_AF::Event:
		Line = NSLOCTEXT("Afterform", "PortalStartEvent", "Event portal: a fallen obelisk lies somewhere here. Raise it and it gives a gift");
		break;
	case EPortalType_AF::Cursed:
		Line = NSLOCTEXT("Afterform", "PortalStartCursed", "Cursed portal: Blood Debt. Your blows are stronger, healing is weaker, the reward is richer");
		break;
	case EPortalType_AF::Unstable:
	{
		FText RuleName;
		for (const EAreaRule_AF Rule : Rules_AF::All())
		{
			if (DimensionRules & Rules_AF::Bit(Rule))
			{
				RuleName = Rules_AF::GetName(Rule);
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

int32 ADimensionGoal_AF::GetShopPrice(int32 Price) const
{
	// A Merchant portal lowers the prices of its dimension (the number is data, DA_Dimensions).
	const float Scale = GameData_AF::GetDimensions()->FindType(PortalType).PriceScale;
	return Price > 0 && !FMath::IsNearlyEqual(Scale, 1.0f) ? FMath::Max(FMath::RoundToInt(Price * Scale), 1) : Price;
}

void ADimensionGoal_AF::OfferEventReward(const FVector& Where)
{
	if (!HasAuthority())
	{
		return;
	}
	// One gift for each player, side by side before the obelisk; in co-op nobody sees the others' gifts (GDD 19.9).
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const int32 Players = GameState ? GameState->PlayerArray.Num() : 0;
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	FRandomStream Random((Run ? Run->GetRun().Seed : 5) + Depth * 47);
	for (int32 Order = 0; Order < FMath::Max(Players, 1); ++Order)
	{
		const APlayerState_AF* Player = Players > 0 ? Cast<APlayerState_AF>(GameState->PlayerArray[Order]) : nullptr;
		const TArray<EArtifact_AF> Pool = DrawArtifacts(Random, Player);
		if (Pool.IsEmpty())
		{
			continue;
		}
		FOffer_AF Gift;
		Gift.Kind = EOfferKind_AF::Artifact;
		Gift.Artifact = Pool[0];
		Offered.Add(Gift.Artifact);
		const FTransform Place(FRotator::ZeroRotator, Where + FVector(1100.0f, (Order - (FMath::Max(Players, 1) - 1) * 0.5f) * 800.0f, 0.0f));
		if (ARewardShard_AF* Shard = GetWorld()->SpawnActorDeferred<ARewardShard_AF>(ARewardShard_AF::StaticClass(), Place, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Shard->Setup(Gift, nullptr, Players > 1 && Player ? Player->GetPlayerId() : INDEX_NONE);
			Shard->FinishSpawning(Place);
		}
	}
}

void ADimensionGoal_AF::UpdateRoute(float Now)
{
	URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	const float Elapsed = Now - LastRouteTime;
	LastRouteTime = Now;
	if (!Run || !Run->IsAttemptRunning() || UDebugSubsystem_AF::AreEnemiesFrozen(this))
	{
		return;
	}

	const URouteData_AF* RouteData = GameData_AF::GetRoute();
	Run->AddInstability(Route_AF::GetGrowthPerMinute(Run->GetTempoLevel(), Phase != EGoalPhase_AF::Hunting) * Elapsed / 60.0f);
	if (Phase == EGoalPhase_AF::Hunting && !bGoalAvoided && Now - ArrivalTime >= RouteData->AvoidedGoalSeconds)
	{
		bGoalAvoided = true;
		Run->AddTempo(RouteData->TempoAvoidedGoal);
	}
	Tempo = Run->GetRun().Tempo;
	Instability = Run->GetRun().Instability;

	// A new level is high priority for the eye (GDD 21.27); the numbers stay in the tooltip (9.9).
	const EInstabilityLevel_AF Level = Run->GetInstabilityLevel();
	const AGameMode_AF* GameMode = GetWorld()->GetAuthGameMode<AGameMode_AF>();
	if (Level > ShownLevel && GameMode)
	{
		GameMode->BroadcastMessage(FText::Format(NSLOCTEXT("Afterform", "InstabilityRises", "Instability rises: {0}"), Route_AF::GetInstabilityName(Level)), 4.0f);
	}
	ShownLevel = Level;

	const FInvasion_AF Plan = Route_AF::GetInvasion(Level);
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
		const TArray<AHeroCharacter_AF*> Heroes = GameMode ? GameMode->GetAllHeroes() : TArray<AHeroCharacter_AF*>();
		if (Heroes.Num() > 0)
		{
			SpawnInvasion(Heroes[FMath::RandHelper(Heroes.Num())]->GetActorLocation(), Plan);
		}
	}
}

bool ADimensionGoal_AF::FindInvasionSpot(const FVector& Center, FVector& OutSpot) const
{
	const URouteData_AF* RouteData = GameData_AF::GetRoute();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(InvasionSpot_AF), false);
	for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It; ++It)
	{
		Query.AddIgnoredActor(*It);
	}
	const int32 Tries = 10;
	for (int32 Try = 0; Try < Tries; ++Try)
	{
		const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
		const float Radius = FMath::FRandRange(RouteData->InvasionMinRadius, RouteData->InvasionMaxRadius);
		const FVector Above = Center + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 1500.0f);
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Above, Above - FVector(0.0f, 0.0f, 3000.0f), ECC_WorldStatic, Query) && Hit.ImpactNormal.Z > 0.7f && FMath::Abs(Hit.ImpactPoint.Z - Center.Z) < RouteData->InvasionLevelGap)
		{
			OutSpot = Hit.ImpactPoint;
			return true;
		}
	}
	return false;
}

void ADimensionGoal_AF::SpawnInvasion(const FVector& Center, const FInvasion_AF& Plan)
{
	// The invaders are the enemies of this place: an invasion changes the composition of a fight, never the health of its enemies (GDD 15.7).
	TArray<UEnemyData_AF*> Commons;
	TArray<UEnemyData_AF*> Elites;
	TSubclassOf<AEnemyCharacter_AF> EnemyClass = AEnemyCharacter_AF::StaticClass();
	for (TActorIterator<AEnemySpawner_AF> It(GetWorld()); It; ++It)
	{
		EnemyClass = It->GetEnemyClass() ? It->GetEnemyClass() : EnemyClass;
		for (const FSpawnEntry_AF& Entry : It->GetWave())
		{
			if (const UEnemyData_AF* Data = Entry.EnemyData)
			{
				const bool bHeavy = Data->Role == EEnemyRole_AF::MiniBoss || Data->Role == EEnemyRole_AF::Boss || Data->Role == EEnemyRole_AF::Guardian;
				const bool bElite = Data->Role == EEnemyRole_AF::Elite || Data->EnemyCode.ToString().StartsWith(TEXT("ELITE"));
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
	const float NearRadius = GameData_AF::GetRoute()->InvasionNearRadius;
	int32 Near = 0;
	for (TActorIterator<AEnemyCharacter_AF> It(GetWorld()); It; ++It)
	{
		Near += It->IsAlive() && It->GetCombatTarget() && FVector::Dist(It->GetActorLocation(), Center) <= NearRadius ? 1 : 0;
	}
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const int32 Room = Route_AF::GetEnemyLimit(GameState ? GameState->PlayerArray.Num() : 1) - Near;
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
		AEnemyCharacter_AF* Enemy = GetWorld()->SpawnActorDeferred<AEnemyCharacter_AF>(EnemyClass, Place, this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (Enemy)
		{
			const bool bThisElite = bElite && Index == 0;
			Enemy->SetEnemyData(bThisElite ? Elites[FMath::RandHelper(Elites.Num())] : Commons[FMath::RandHelper(Commons.Num())]);
			Enemy->Tags.Add(Route_AF::InvaderTag);
			Enemy->FinishSpawning(Place);
			++Spawned;
		}
	}
	const AGameMode_AF* GameMode = GetWorld()->GetAuthGameMode<AGameMode_AF>();
	if (Spawned > 0 && GameMode)
	{
		GameMode->BroadcastMessage(NSLOCTEXT("Afterform", "InvasionComes", "The route tears: enemies come through"), 3.0f);
	}
}

void ADimensionGoal_AF::FinishGoal()
{
	Phase = EGoalPhase_AF::Gathering;
	Marker = GetActorLocation();
	ExitOpenTime = GetWorld()->GetTimeSeconds() + ExitGatherTime;

	if (URunSubsystem_AF* Run = URunSubsystem_AF::Get(this))
	{
		if (bCulmination)
		{
			Run->NoteCulminationDone();
		}
		Run->NoteGoalDone(GetWorld()->GetTimeSeconds() - ArrivalTime);
		Tempo = Run->GetRun().Tempo;
		Run->EarnForEveryone(GetWorld(), Run->ScaleReward(Artifacts_AF::RollGoalReward()));
	}
	OfferChoice();
	SaveProgress();
	if (bFinale)
	{
		// The Heart of the Rift is closed: every machine writes it into its own profile.
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			if (APlayerController_AF* PlayerController = Cast<APlayerController_AF>(It->Get()))
			{
				PlayerController->ClientNoteFinale();
			}
		}
	}
	if (const AGameMode_AF* GameMode = GetWorld()->GetAuthGameMode<AGameMode_AF>())
	{
		GameMode->BroadcastMessage(bFinale ? NSLOCTEXT("Afterform", "FinaleDone", "The Heart of the Rift is closed: Eydora, Mnemora and Nar-Kael hold again. The way home gathers.")
			: bCulmination ? NSLOCTEXT("Afterform", "CulminationDoneAbyss", "The culmination is over. The way back to the Abyss gathers: from there, home.")
			: NSLOCTEXT("Afterform", "GoalDoneAbyss", "The goal is done. The way back to the Abyss gathers."), bFinale ? 7.0f : 4.0f);
	}
}

TArray<EArtifact_AF> ADimensionGoal_AF::DrawArtifacts(FRandomStream& Random, const APlayerState_AF* ForPlayer) const
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();

	// The shop is shared: goods stay on the shelf while anyone can still use them.
	const auto IsOwned = [ForPlayer, GameState](EArtifact_AF Artifact)
	{
		if (ForPlayer)
		{
			return ForPlayer->HasArtifact(Artifact);
		}
		bool bEveryone = GameState && GameState->PlayerArray.Num() > 0;
		for (const APlayerState* Other : GameState ? GameState->PlayerArray : TArray<TObjectPtr<APlayerState>>())
		{
			const APlayerState_AF* Owner = Cast<APlayerState_AF>(Other);
			bEveryone = bEveryone && Owner && Owner->HasArtifact(Artifact);
		}
		return bEveryone;
	};

	TArray<EArtifact_AF> Pool;
	for (const EArtifact_AF Artifact : Artifacts_AF::GetAll())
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

ARewardShard_AF* ADimensionGoal_AF::PlaceShard(const FOffer_AF& Offer, float Forward, float Side, int32 OnlyFor)
{
	const FTransform Spot(FRotator::ZeroRotator, GetActorLocation() + GetActorForwardVector() * Forward + GetActorRightVector() * Side);
	ARewardShard_AF* Shard = GetWorld()->SpawnActorDeferred<ARewardShard_AF>(ARewardShard_AF::StaticClass(), Spot, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Shard)
	{
		Shard->Setup(Offer, this, OnlyFor);
		Shard->FinishSpawning(Spot);
	}
	return Shard;
}

FOffer_AF ADimensionGoal_AF::MakeArtifactOffer(EArtifact_AF Artifact) const
{
	const FArtifactInfo_AF& Info = Artifacts_AF::GetInfo(Artifact);
	FOffer_AF Offer;
	Offer.Kind = EOfferKind_AF::Artifact;
	Offer.Artifact = Artifact;
	Offer.Echoes = GetShopPrice(Info.Echoes);
	Offer.Memories = GetShopPrice(Info.Memories);
	return Offer;
}

void ADimensionGoal_AF::OfferChoice()
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const int32 Players = GameState ? GameState->PlayerArray.Num() : 0;
	if (Players <= 1)
	{
		ChoiceOffers = DrawChoice(Players == 1 ? Cast<APlayerState_AF>(GameState->PlayerArray[0]) : nullptr, 0);
		for (const FOffer_AF& Offer : ChoiceOffers)
		{
			Offered.Add(Offer.Artifact);
		}
		PlaceChoice(ChoiceOffers, INDEX_NONE);
		return;
	}

	// GDD 19.9: each player gets a choice of their own, on the same spots; nobody sees the others'.
	for (int32 Order = 0; Order < Players; ++Order)
	{
		const APlayerState_AF* Player = Cast<APlayerState_AF>(GameState->PlayerArray[Order]);
		if (Player)
		{
			PlaceChoice(DrawChoice(Player, Order), Player->GetPlayerId());
		}
	}
}

TArray<FOffer_AF> ADimensionGoal_AF::DrawChoice(const APlayerState_AF* Player, int32 Order) const
{
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	FRandomStream Random((Run ? Run->GetRun().Seed + Depth * 31 : 1) + Order * 1009);
	TArray<EArtifact_AF> Pool = DrawArtifacts(Random, Player);
	TArray<FOffer_AF> Offers;

	// GDD 9.7: Clean improves one option, Strong adds one, Perfect takes the best table; ECONOMY 19.8: Instability moves the odds.
	const ETempoLevel_AF TempoLevel = Route_AF::GetTempoLevel(Tempo);
	const EInstabilityLevel_AF Level = Run ? Run->GetInstabilityLevel() : EInstabilityLevel_AF::Stable;
	const FRarityOdds_AF Odds = Artifacts_AF::GetGoalOdds(PortalType, bCulmination, TempoLevel == ETempoLevel_AF::Perfect);
	// A Treasure portal adds one more artifact to choose from (2026-11-08).
	const int32 Wanted = (TempoLevel >= ETempoLevel_AF::Strong ? 4 : 3) + GameData_AF::GetDimensions()->FindType(PortalType).ExtraChoices;
	for (int32 Index = 0; Index < Wanted && !Pool.IsEmpty(); ++Index)
	{
		ERarity_AF Rarity = Artifacts_AF::RollRarity(Odds, Route_AF::GetRareBonus(Level), Route_AF::GetCursedBonus(Level), Random);
		if (Index == 0 && TempoLevel >= ETempoLevel_AF::Clean)
		{
			Rarity = Artifacts_AF::RaiseRarity(Rarity);
		}
		FOffer_AF Offer;
		Offer.Artifact = Artifacts_AF::TakeByRarity(Pool, Rarity, Random);
		Offer.bFreeChoice = true;
		Offers.Add(Offer);
	}
	return Offers;
}

void ADimensionGoal_AF::PlaceChoice(const TArray<FOffer_AF>& Offers, int32 OnlyFor)
{
	const int32 Count = Offers.Num();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		PlaceShard(Offers[Index], GoalRules_AF::ChoiceForward, (Index - (Count - 1) * 0.5f) * GoalRules_AF::ChoiceSpacing, OnlyFor);
	}
}

void ADimensionGoal_AF::OpenShop()
{
	const URouteData_AF* RouteData = GameData_AF::GetRoute();
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	FRandomStream Random(Run ? Run->GetRun().Seed + Depth * 37 : 2);
	const TArray<EArtifact_AF> Pool = DrawArtifacts(Random, nullptr);

	const auto MakeService = [](EOfferKind_AF Kind, int32 Price)
	{
		FOffer_AF Offer;
		Offer.Kind = Kind;
		Offer.Echoes = Price;
		return Offer;
	};
	TArray<FOffer_AF> Offers;
	Offers.Add(MakeService(EOfferKind_AF::SmallHeal, GetShopPrice(GoalRules_AF::SmallHealPrice)));
	// No cleansing shelf since 2026-11-07 (owner): by the time the shop opens, the effects have worn off by themselves.
	// A Merchant portal has a fourth artifact shelf (2026-11-08).
	const int32 ArtifactSlots = 3 + GameData_AF::GetDimensions()->FindType(PortalType).ExtraShelves;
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
			Offers.Add(MakeService(EOfferKind_AF::Resource, GetShopPrice(GoalRules_AF::ResourcePrice)));
		}
	}
	Offers.Add(MakeService(EOfferKind_AF::Reroll, GetShopPrice(GoalRules_AF::RerollPrices[0])));

	// Lowering Instability always costs something (GDD 9.8); a calm route has nothing to pay for.
	const bool bUnsteady = Run && Run->GetRun().Instability >= RouteData->StabilizeAmount;
	Offers.Add(bUnsteady ? MakeService(EOfferKind_AF::Stabilize, GetShopPrice(RouteData->StabilizePrice)) : MakeService(EOfferKind_AF::Resource, GetShopPrice(GoalRules_AF::ResourcePrice)));
	PlaceShop(Offers);
}

void ADimensionGoal_AF::PlaceShop(const TArray<FOffer_AF>& Offers)
{
	for (int32 Index = 0; Index < Offers.Num(); ++Index)
	{
		if (Offers[Index].bSold)
		{
			ShopShards.Add(nullptr);
			continue;
		}
		ARewardShard_AF* Shard = PlaceShard(Offers[Index], GoalRules_AF::ShopForward, (Index - (Offers.Num() - 1) * 0.5f) * GoalRules_AF::ShopSpacing);
		ShopShards.Add(Shard);
		if (Shard && Offers[Index].Kind == EOfferKind_AF::Artifact)
		{
			ShopArtifacts.Add(Shard);
		}
	}
}

void ADimensionGoal_AF::SaveProgress()
{
	URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	const AGameMode_AF* GameMode = GetWorld()->GetAuthGameMode<AGameMode_AF>();
	if (!Run || !GameMode || !Run->IsAttemptRunning())
	{
		return;
	}

	FDimensionProgress_AF& Progress = Run->EditDimension();
	Progress.bGoalDone = true;
	Progress.Choice = ChoiceOffers;
	Progress.bChoiceTaken = Progress.bChoiceTaken || ChoiceTakenBy.Num() > 0;
	Progress.Offered = Offered;
	Progress.Rerolls = Rerolls;
	Progress.Shop.Reset();
	for (const ARewardShard_AF* Shard : ShopShards)
	{
		FOffer_AF& Shelf = Progress.Shop.AddDefaulted_GetRef();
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

bool ADimensionGoal_AF::RerollShop(ARewardShard_AF* RerollShard)
{
	++Rerolls;
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	FRandomStream Random((Run ? Run->GetRun().Seed : 3) + Depth * 41 + Rerolls);
	const TArray<EArtifact_AF> Pool = DrawArtifacts(Random, nullptr);
	int32 Next = 0;
	for (ARewardShard_AF* Shard : ShopArtifacts)
	{
		if (Shard && Pool.IsValidIndex(Next))
		{
			Offered.Remove(Shard->GetOffer().Artifact);
			Offered.Add(Pool[Next]);
			Shard->ChangeOffer(MakeArtifactOffer(Pool[Next]));
			++Next;
		}
	}
	if (Rerolls >= (int32)UE_ARRAY_COUNT(GoalRules_AF::RerollPrices))
	{
		return false;
	}
	FOffer_AF Dearer = RerollShard->GetOffer();
	Dearer.Echoes = GetShopPrice(GoalRules_AF::RerollPrices[Rerolls]);
	RerollShard->ChangeOffer(Dearer);
	return true;
}

bool ADimensionGoal_AF::HasTakenChoice(const APlayerState_AF* Player) const
{
	return Player && ChoiceTakenBy.Contains(Player->GetPlayerId());
}

void ADimensionGoal_AF::NoteChoiceTaken(const APlayerState_AF* Player)
{
	if (Player)
	{
		ChoiceTakenBy.AddUnique(Player->GetPlayerId());
	}
}

void ADimensionGoal_AF::OpenExits()
{
	Phase = EGoalPhase_AF::Open;
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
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
	if (SavedShop.IsEmpty() && Run->GetInstabilityLevel() == EInstabilityLevel_AF::FormCollapse)
	{
		SpawnInvasion(GetActorLocation(), Route_AF::GetInvasion(EInstabilityLevel_AF::FormCollapse));
	}

	const auto Place = [this](const FPortalSpec_AF& Spec, float Side)
	{
		const FTransform Spot(GetActorRotation(), GetActorLocation() + GetActorRightVector() * Side);
		if (AAbyssPortal_AF* Portal = GetWorld()->SpawnActorDeferred<AAbyssPortal_AF>(AAbyssPortal_AF::StaticClass(), Spot, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Portal->Setup(Spec);
			Portal->FinishSpawning(Spot);
		}
	};

	// One way out (owner, 2026-11-09): back to the Abyss, where the team picks the next portal or the way home. The Heart of
	// the Rift is entered from the Interworld, so its way out leads home.
	const int32 Seed = Run->GetRun().Seed + Depth;
	Place(bFinale ? GoalRules_AF::MakeReturnSpec(Seed) : GoalRules_AF::MakeToAbyssSpec(Seed), 0.0f);
}

void ADimensionGoal_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADimensionGoal_AF, Phase);
	DOREPLIFETIME(ADimensionGoal_AF, TargetName);
	DOREPLIFETIME(ADimensionGoal_AF, Marker);
	DOREPLIFETIME(ADimensionGoal_AF, Depth);
	DOREPLIFETIME(ADimensionGoal_AF, Tempo);
	DOREPLIFETIME(ADimensionGoal_AF, Instability);
	DOREPLIFETIME(ADimensionGoal_AF, bCulmination);
	DOREPLIFETIME(ADimensionGoal_AF, ChoiceTakenBy);
	DOREPLIFETIME(ADimensionGoal_AF, PortalType);
	DOREPLIFETIME(ADimensionGoal_AF, DimensionRules);
	DOREPLIFETIME(ADimensionGoal_AF, bFinale);
}
