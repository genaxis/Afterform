#include "World/ELImmersionEdge.h"

#include "Characters/ELHeroCharacter.h"
#include "Core/ELGameMode.h"
#include "Core/ELPlayerController.h"
#include "TimerManager.h"
#include "Core/ELRunSubsystem.h"
#include "Core/ELSaveSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "World/ELAbyssGenerator.h"
#include "World/ELAbyssPortal.h"
#include "World/ELHubAmbience.h"
#include "World/ELObelisk.h"

AELImmersionEdge::AELImmersionEdge()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AELImmersionEdge::BeginPlay()
{
	Super::BeginPlay();

	// Every machine puts up the tree of its own player (GDD 8.1: the Obelisk is the Return Tree).
	GetWorld()->SpawnActor<AELObelisk>(AELObelisk::StaticClass(), FTransform(ObeliskSpot));
	// Clouds, souls, sparks and debris: the hub is alive on every machine (cosmetic, 2026-11-02).
	GetWorld()->SpawnActor<AELHubAmbience>(AELHubAmbience::StaticClass(), FTransform::Identity);
	if (HasAuthority())
	{
		FTimerHandle Timer;
		GetWorldTimerManager().SetTimer(Timer, this, &AELImmersionEdge::ShowResult, FMath::Max(ResultDelay, 0.01f), false);
		OfferResume();
		OfferFinale();
	}
}

void AELImmersionEdge::OfferResume()
{
	const UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	if (!Run || !Run->HasSavedAttempt())
	{
		return;
	}
	const FELRunState& Attempt = Run->GetSavedAttempt();
	FELPortalSpec Spec;
	Spec.Action = EELPortalAction::Resume;
	Spec.bActive = true;
	Spec.Dimension = Attempt.EnteredPortal.Dimension;
	Spec.Depth = Attempt.RouteDepth;
	Spec.Seed = Attempt.Seed;

	// It faces the Circle of Embodiment: the first thing a returning player sees.
	const FTransform Spot(FRotator(0.0f, -90.0f, 0.0f), ResumeSpot);
	if (AELAbyssPortal* Portal = GetWorld()->SpawnActorDeferred<AELAbyssPortal>(AELAbyssPortal::StaticClass(), Spot, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		Portal->Setup(Spec);
		Portal->FinishSpawning(Spot);
	}
}

void AELImmersionEdge::OfferFinale()
{
	const UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	if (!Run || !Run->IsFinaleOpen() || Run->HasSavedAttempt())
	{
		return;
	}
	FELPortalSpec Spec;
	Spec.Action = EELPortalAction::FinalRift;
	Spec.bActive = true;
	Spec.Dimension = ELAbyssGenerator::HeartDimension;
	Spec.RiskTier = 5;
	Spec.RewardTier = 5;
	Spec.Seed = 26;
	const FTransform Spot(FRotator(0.0f, -90.0f, 0.0f), FinaleSpot);
	if (AELAbyssPortal* Portal = GetWorld()->SpawnActorDeferred<AELAbyssPortal>(AELAbyssPortal::StaticClass(), Spot, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		Portal->Setup(Spec);
		Portal->FinishSpawning(Spot);
	}
	if (!Run->IsFinaleDone())
	{
		// Said once the result of the last attempt has been read.
		FTimerHandle Timer;
		GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (const AELGameMode* GameMode = GetWorld()->GetAuthGameMode<AELGameMode>())
			{
				GameMode->BroadcastMessage(NSLOCTEXT("Afterform", "FinaleWaits", "The Heart of the Rift is open: its portal stands on the Link of Connection."), 6.0f);
			}
		}), FMath::Max(ResultDelay, 0.01f) + 8.0f, false);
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
	if (Run->GetLastOutcome() == EELAttemptOutcome::None)
	{
		ShowNotes();
		return;
	}

	// Every player reads their own bank: rewards are personal (GDD 19.9).
	const FNumberFormattingOptions NoGrouping = FNumberFormattingOptions::DefaultNoGrouping();
	const FText Depth = FText::AsNumber(Run->GetLastDepth(), &NoGrouping);
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		AELPlayerController* Player = Cast<AELPlayerController>(It->Get());
		if (!Player)
		{
			continue;
		}
		const FELWallet Banked = Run->GetBanked(Player->PlayerState);
		const FText Stored = FText::Format(NSLOCTEXT("Afterform", "BankedLine", "Stored: {0} Echoes, {1} Memories, {2} Sparks, {3} Seals"),
			FText::AsNumber(Banked.Echoes, &NoGrouping), FText::AsNumber(Banked.Memories, &NoGrouping), FText::AsNumber(Banked.Sparks, &NoGrouping), FText::AsNumber(Banked.Seals, &NoGrouping));
		switch (Run->GetLastOutcome())
		{
		case EELAttemptOutcome::Victory:
			Player->ClientShowMessage(Run->WasLastFinale()
				? FText::Format(NSLOCTEXT("Afterform", "AttemptFinale", "The Rift is closed: the three worlds hold together again, and they remember who held them. {0}"), Stored)
				: FText::Format(NSLOCTEXT("Afterform", "AttemptVictory", "The culmination is won. {0}"), Stored), Run->WasLastFinale() ? 9.0f : 7.0f);
			break;
		case EELAttemptOutcome::Returned:
			Player->ClientShowMessage(FText::Format(NSLOCTEXT("Afterform", "AttemptReturned", "You came back from {0} dimensions. {1}"), Depth, Stored), 7.0f);
			break;
		default:
			Player->ClientShowMessage(FText::Format(NSLOCTEXT("Afterform", "AttemptDefeat", "The attempt failed at dimension {0}. {1}"), Depth, Stored), 7.0f);
			break;
		}
	}
}

void AELImmersionEdge::ShowNotes()
{
	const UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	const UELSaveSubsystem* Save = UELSaveSubsystem::Get(this);
	const AELGameMode* GameMode = GetWorld()->GetAuthGameMode<AELGameMode>();
	if (!Run || !Save || !GameMode)
	{
		return;
	}
	const FText Waiting = NSLOCTEXT("Afterform", "AttemptWaits", "An unfinished attempt waits at the portal. A jump from the Edge gives it up.");
	const FText& Note = Save->GetLoadNote();
	if (Run->HasSavedAttempt() || !Note.IsEmpty())
	{
		const FText Line = !Run->HasSavedAttempt() ? Note : Note.IsEmpty() ? Waiting : FText::Format(NSLOCTEXT("Afterform", "TwoNotes", "{0} {1}"), Note, Waiting);
		GameMode->BroadcastMessage(Line, 7.0f);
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

	// Count the players' heroes: who fell into the rift, who stands ready at the end of the bridge.
	const FBox Area = FBox::BuildAABB(GetActorLocation(), Extent);
	const FBox ReadyArea = FBox::BuildAABB(ReadySpot, ReadyExtent);
	TArray<AELHeroCharacter*> Jumpers;
	int32 Total = 0;
	int32 Ready = 0;
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->IsPlayerControlled())
		{
			continue;
		}
		++Total;
		const FVector Where = It->GetActorLocation();
		if (Area.IsInside(Where))
		{
			Jumpers.Add(*It);
			++Ready;
		}
		else if (ReadyArea.IsInside(Where))
		{
			++Ready;
		}
	}
	NoteReady(Ready, Total);
	if (Jumpers.Num() == 0)
	{
		return;
	}

	if (Ready >= Total)
	{
		bJumped = true;
		if (UELRunSubsystem* Run = UELRunSubsystem::Get(this))
		{
			Run->BeginAttempt();
		}
		GameMode->BeginDive(TargetMap);
		return;
	}

	// Too early: the others are not at the edge yet. The jumper goes back onto the bridge and everyone is told.
	for (AELHeroCharacter* Hero : Jumpers)
	{
		Hero->GetCharacterMovement()->StopMovementImmediately();
		Hero->TeleportTo(WaitSpot, Hero->GetActorRotation(), false, true);
	}
	GameMode->BroadcastMessage(FText::Format(NSLOCTEXT("Afterform", "EdgeNotReady", "The team is not at the Edge yet: {0} of {1}. Everyone stands at the end of the bridge, then jump."),
		FText::AsNumber(Ready - Jumpers.Num()), FText::AsNumber(Total)), 4.0f);
	LastReady = Ready - Jumpers.Num();
}

void AELImmersionEdge::NoteReady(int32 Ready, int32 Total)
{
	if (Ready == LastReady)
	{
		return;
	}
	const bool bTell = Total > 1 && Ready > 0 && LastReady >= 0;
	LastReady = Ready;
	AELGameMode* GameMode = GetWorld()->GetAuthGameMode<AELGameMode>();
	if (!bTell || !GameMode)
	{
		return;
	}
	const FText Line = Ready >= Total ? NSLOCTEXT("Afterform", "EdgeAllReady", "Everyone is at the Edge: jump to begin the attempt.")
		: FText::Format(NSLOCTEXT("Afterform", "EdgeWaiting", "At the Edge: {0} of {1}. The jump opens when everyone stands here."), FText::AsNumber(Ready), FText::AsNumber(Total));
	GameMode->BroadcastMessage(Line, 4.0f);
}
