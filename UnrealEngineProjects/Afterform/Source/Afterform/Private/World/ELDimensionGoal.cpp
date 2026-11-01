#include "World/ELDimensionGoal.h"

#include "Characters/ELCharacterData.h"
#include "Characters/ELEnemyCharacter.h"
#include "Core/ELGameMode.h"
#include "Core/ELRunSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "World/ELAbyssPortal.h"

namespace ELGoalRules
{
	/** Seconds between looks at the target. */
	static constexpr float CheckInterval = 0.25f;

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
	}
	if (const AELGameMode* GameMode = GetWorld()->GetAuthGameMode<AELGameMode>())
	{
		GameMode->BroadcastMessage(bCulmination ? NSLOCTEXT("Afterform", "CulminationDone", "The culmination is over. The way home gathers.")
			: NSLOCTEXT("Afterform", "GoalDone", "The goal is done. The exit gathers."), 4.0f);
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
}
