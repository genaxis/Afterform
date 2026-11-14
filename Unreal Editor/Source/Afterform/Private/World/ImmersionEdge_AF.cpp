#include "World/ImmersionEdge_AF.h"

#include "Characters/HeroCharacter_AF.h"
#include "Core/GameMode_AF.h"
#include "Core/PlayerController_AF.h"
#include "TimerManager.h"
#include "Core/RunSubsystem_AF.h"
#include "Core/SaveSubsystem_AF.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "World/AbyssGenerator_AF.h"
#include "World/AbyssPortal_AF.h"
#include "World/HubAmbience_AF.h"
#include "World/Obelisk_AF.h"

AImmersionEdge_AF::AImmersionEdge_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AImmersionEdge_AF::BeginPlay()
{
	Super::BeginPlay();

	// Every machine puts up the tree of its own player (GDD 8.1: the Obelisk is the Return Tree).
	GetWorld()->SpawnActor<AObelisk_AF>(AObelisk_AF::StaticClass(), FTransform(ObeliskSpot));
	// Clouds, souls, sparks and debris: the hub is alive on every machine (cosmetic, 2026-11-02).
	GetWorld()->SpawnActor<AHubAmbience_AF>(AHubAmbience_AF::StaticClass(), FTransform::Identity);
	if (HasAuthority())
	{
		FTimerHandle Timer;
		GetWorldTimerManager().SetTimer(Timer, this, &AImmersionEdge_AF::ShowResult, FMath::Max(ResultDelay, 0.01f), false);
		OfferResume();
		OfferFinale();
	}
}

void AImmersionEdge_AF::OfferResume()
{
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	if (!Run || !Run->HasSavedAttempt())
	{
		return;
	}
	const FRunState_AF& Attempt = Run->GetSavedAttempt();
	FPortalSpec_AF Spec;
	Spec.Action = EPortalAction_AF::Resume;
	Spec.bActive = true;
	Spec.Dimension = Attempt.EnteredPortal.Dimension;
	Spec.Depth = Attempt.RouteDepth;
	Spec.Seed = Attempt.Seed;

	// It faces the Circle of Embodiment: the first thing a returning player sees.
	const FTransform Spot(FRotator(0.0f, -90.0f, 0.0f), ResumeSpot);
	if (AAbyssPortal_AF* Portal = GetWorld()->SpawnActorDeferred<AAbyssPortal_AF>(AAbyssPortal_AF::StaticClass(), Spot, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		Portal->Setup(Spec);
		Portal->FinishSpawning(Spot);
	}
}

void AImmersionEdge_AF::OfferFinale()
{
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	if (!Run || !Run->IsFinaleOpen() || Run->HasSavedAttempt())
	{
		return;
	}
	FPortalSpec_AF Spec;
	Spec.Action = EPortalAction_AF::FinalRift;
	Spec.bActive = true;
	Spec.Dimension = AbyssGenerator_AF::HeartDimension;
	Spec.RiskTier = 5;
	Spec.RewardTier = 5;
	Spec.Seed = 26;
	const FTransform Spot(FRotator(0.0f, -90.0f, 0.0f), FinaleSpot);
	if (AAbyssPortal_AF* Portal = GetWorld()->SpawnActorDeferred<AAbyssPortal_AF>(AAbyssPortal_AF::StaticClass(), Spot, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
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
			if (const AGameMode_AF* GameMode = GetWorld()->GetAuthGameMode<AGameMode_AF>())
			{
				GameMode->BroadcastMessage(NSLOCTEXT("Afterform", "FinaleWaits", "The Heart of the Rift is open: its portal stands on the Link of Connection."), 6.0f);
			}
		}), FMath::Max(ResultDelay, 0.01f) + 8.0f, false);
	}
}

void AImmersionEdge_AF::ShowResult()
{
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	const AGameMode_AF* GameMode = GetWorld()->GetAuthGameMode<AGameMode_AF>();
	if (!Run || !GameMode)
	{
		return;
	}
	if (Run->GetLastOutcome() == EAttemptOutcome_AF::None)
	{
		ShowNotes();
		return;
	}

	// Every player reads their own bank: rewards are personal (GDD 19.9).
	const FNumberFormattingOptions NoGrouping = FNumberFormattingOptions::DefaultNoGrouping();
	const FText Depth = FText::AsNumber(Run->GetLastDepth(), &NoGrouping);
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController_AF* Player = Cast<APlayerController_AF>(It->Get());
		if (!Player)
		{
			continue;
		}
		const FWallet_AF Banked = Run->GetBanked(Player->PlayerState);
		const FText Stored = FText::Format(NSLOCTEXT("Afterform", "BankedLine", "Stored: {0} Echoes, {1} Memories, {2} Sparks, {3} Seals"),
			FText::AsNumber(Banked.Echoes, &NoGrouping), FText::AsNumber(Banked.Memories, &NoGrouping), FText::AsNumber(Banked.Sparks, &NoGrouping), FText::AsNumber(Banked.Seals, &NoGrouping));
		switch (Run->GetLastOutcome())
		{
		case EAttemptOutcome_AF::Victory:
			Player->ClientShowMessage(Run->WasLastFinale()
				? FText::Format(NSLOCTEXT("Afterform", "AttemptFinale", "The Rift is closed: the three worlds hold together again, and they remember who held them. {0}"), Stored)
				: FText::Format(NSLOCTEXT("Afterform", "AttemptVictory", "The culmination is won. {0}"), Stored), Run->WasLastFinale() ? 9.0f : 7.0f);
			break;
		case EAttemptOutcome_AF::Returned:
			Player->ClientShowMessage(FText::Format(NSLOCTEXT("Afterform", "AttemptReturned", "You came back from {0} dimensions. {1}"), Depth, Stored), 7.0f);
			break;
		default:
			Player->ClientShowMessage(FText::Format(NSLOCTEXT("Afterform", "AttemptDefeat", "The attempt failed at dimension {0}. {1}"), Depth, Stored), 7.0f);
			break;
		}
	}
}

void AImmersionEdge_AF::ShowNotes()
{
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	const USaveSubsystem_AF* Save = USaveSubsystem_AF::Get(this);
	const AGameMode_AF* GameMode = GetWorld()->GetAuthGameMode<AGameMode_AF>();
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

void AImmersionEdge_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AGameMode_AF* GameMode = HasAuthority() && !bJumped ? GetWorld()->GetAuthGameMode<AGameMode_AF>() : nullptr;
	if (!GameMode)
	{
		return;
	}

	// Count the players' heroes: who fell into the rift, who stands ready at the end of the bridge.
	const FBox Area = FBox::BuildAABB(GetActorLocation(), Extent);
	const FBox ReadyArea = FBox::BuildAABB(ReadySpot, ReadyExtent);
	TArray<AHeroCharacter_AF*> Jumpers;
	int32 Total = 0;
	int32 Ready = 0;
	for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It; ++It)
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
		else if (ReadyArea.IsInside(Where) || (Where.Z > Area.Min.Z && Area.IsInsideXY(Where)))
		{
			// Standing by the Well, or already on the way down over it (the air between the two boxes counts too: a second
			// jumper caught there sent the first one back).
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
		if (URunSubsystem_AF* Run = URunSubsystem_AF::Get(this))
		{
			Run->BeginAttempt();
		}
		GameMode->BeginDive(TargetMap);
		return;
	}

	// Too early: the others are not at the edge yet. The jumper goes back onto the bridge and everyone is told.
	for (AHeroCharacter_AF* Hero : Jumpers)
	{
		Hero->GetCharacterMovement()->StopMovementImmediately();
		Hero->TeleportTo(WaitSpot, Hero->GetActorRotation(), false, true);
	}
	GameMode->BroadcastMessage(FText::Format(NSLOCTEXT("Afterform", "EdgeNotReady", "The team is not at the Well yet: {0} of {1}. Everyone stands by the Well, then jump."),
		FText::AsNumber(Ready - Jumpers.Num()), FText::AsNumber(Total)), 4.0f);
	LastReady = Ready - Jumpers.Num();
}

void AImmersionEdge_AF::NoteReady(int32 Ready, int32 Total)
{
	if (Ready == LastReady)
	{
		return;
	}
	const bool bTell = Total > 1 && Ready > 0 && LastReady >= 0;
	LastReady = Ready;
	AGameMode_AF* GameMode = GetWorld()->GetAuthGameMode<AGameMode_AF>();
	if (!bTell || !GameMode)
	{
		return;
	}
	const FText Line = Ready >= Total ? NSLOCTEXT("Afterform", "EdgeAllReady", "Everyone is at the Well: jump in to begin the attempt.")
		: FText::Format(NSLOCTEXT("Afterform", "EdgeWaiting", "At the Well: {0} of {1}. The jump opens when everyone stands here."), FText::AsNumber(Ready), FText::AsNumber(Total));
	GameMode->BroadcastMessage(Line, 4.0f);
}
