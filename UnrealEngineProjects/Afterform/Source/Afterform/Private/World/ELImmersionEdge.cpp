#include "World/ELImmersionEdge.h"

#include "Characters/ELHeroCharacter.h"
#include "Core/ELGameMode.h"
#include "TimerManager.h"
#include "Core/ELRunSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AELImmersionEdge::AELImmersionEdge()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AELImmersionEdge::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		FTimerHandle Timer;
		GetWorldTimerManager().SetTimer(Timer, this, &AELImmersionEdge::ShowResult, FMath::Max(ResultDelay, 0.01f), false);
	}
}

void AELImmersionEdge::ShowResult()
{
	const UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	const AELGameMode* GameMode = GetWorld()->GetAuthGameMode<AELGameMode>();
	if (!Run || !GameMode)
	{
		return;
	}
	const FNumberFormattingOptions NoGrouping = FNumberFormattingOptions::DefaultNoGrouping();
	const FText Depth = FText::AsNumber(Run->GetLastDepth(), &NoGrouping);
	switch (Run->GetLastOutcome())
	{
	case EELAttemptOutcome::Victory:
		GameMode->BroadcastMessage(NSLOCTEXT("Afterform", "AttemptVictory", "The culmination is won. You are home."), 6.0f);
		break;
	case EELAttemptOutcome::Returned:
		GameMode->BroadcastMessage(FText::Format(NSLOCTEXT("Afterform", "AttemptReturned", "You came back. Dimensions passed: {0}"), Depth), 6.0f);
		break;
	case EELAttemptOutcome::Defeat:
		GameMode->BroadcastMessage(FText::Format(NSLOCTEXT("Afterform", "AttemptDefeat", "The attempt failed. Dimensions reached: {0}"), Depth), 6.0f);
		break;
	default:
		break;
	}
}

void AELImmersionEdge::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AELGameMode* GameMode = HasAuthority() && !bJumped ? GetWorld()->GetAuthGameMode<AELGameMode>() : nullptr;
	if (!GameMode)
	{
		return;
	}

	const FBox Area = FBox::BuildAABB(GetActorLocation(), Extent);
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		if (Area.IsInside(It->GetActorLocation()))
		{
			bJumped = true;
			if (UELRunSubsystem* Run = UELRunSubsystem::Get(this))
			{
				Run->BeginAttempt();
			}
			GameMode->BeginDive(TargetMap);
			return;
		}
	}
}
