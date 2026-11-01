#include "World/ELImmersionEdge.h"

#include "Characters/ELHeroCharacter.h"
#include "Core/ELGameMode.h"
#include "TimerManager.h"
#include "Core/ELRunSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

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
	const APlayerController* FirstPlayer = GetWorld()->GetFirstPlayerController();
	const FELWallet Banked = Run->GetBanked(FirstPlayer ? FirstPlayer->PlayerState : nullptr);
	const FText Stored = FText::Format(NSLOCTEXT("Afterform", "BankedLine", "Stored: {0} Echoes, {1} Memories, {2} Sparks, {3} Seals"),
		FText::AsNumber(Banked.Echoes, &NoGrouping), FText::AsNumber(Banked.Memories, &NoGrouping), FText::AsNumber(Banked.Sparks, &NoGrouping), FText::AsNumber(Banked.Seals, &NoGrouping));
	switch (Run->GetLastOutcome())
	{
	case EELAttemptOutcome::Victory:
		GameMode->BroadcastMessage(FText::Format(NSLOCTEXT("Afterform", "AttemptVictory", "The culmination is won. {0}"), Stored), 7.0f);
		break;
	case EELAttemptOutcome::Returned:
		GameMode->BroadcastMessage(FText::Format(NSLOCTEXT("Afterform", "AttemptReturned", "You came back from {0} dimensions. {1}"), Depth, Stored), 7.0f);
		break;
	case EELAttemptOutcome::Defeat:
		GameMode->BroadcastMessage(FText::Format(NSLOCTEXT("Afterform", "AttemptDefeat", "The attempt failed at dimension {0}. {1}"), Depth, Stored), 7.0f);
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
