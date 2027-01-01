#include "World/ImmersionEdge_AF.h"

#include "Characters/HeroCharacter_AF.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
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
	// The counter of the seal reaches every machine.
	bReplicates = true;
	bAlwaysRelevant = true;
}

void AImmersionEdge_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AImmersionEdge_AF, SealReady);
	DOREPLIFETIME(AImmersionEdge_AF, SealTotal);
	DOREPLIFETIME(AImmersionEdge_AF, bSealOpen);
	DOREPLIFETIME(AImmersionEdge_AF, SealCharge);
}

void AImmersionEdge_AF::BeginPlay()
{
	Super::BeginPlay();

	// Every machine puts up the tree of its own player (GDD 8.1: the Obelisk is the Return Tree).
	GetWorld()->SpawnActor<AObelisk_AF>(AObelisk_AF::StaticClass(), FTransform(ObeliskSpot));
	// Clouds, souls, sparks and debris: the hub is alive on every machine (cosmetic, 2026-11-02).
	GetWorld()->SpawnActor<AHubAmbience_AF>(AHubAmbience_AF::StaticClass(), FTransform::Identity);
	BuildSeal();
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
	const FText Waiting = NSLOCTEXT("Afterform", "AttemptWaits", "An unfinished attempt waits at the portal. Opening the Well gives it up.");
	const FText& Note = Save->GetLoadNote();
	if (Run->HasSavedAttempt() || !Note.IsEmpty())
	{
		const FText Line = !Run->HasSavedAttempt() ? Note : Note.IsEmpty() ? Waiting : FText::Format(NSLOCTEXT("Afterform", "TwoNotes", "{0} {1}"), Note, Waiting);
		GameMode->BroadcastMessage(Line, 7.0f);
	}
}

namespace WellSeal_AF
{
	/** The engine's cube, 100 cm a side. */
	static const TCHAR* CubePath = TEXT("/Engine/BasicShapes/Cube.Cube");

	/** The stone of the seal: the turquoise of the souls, its glow set per sector. */
	static const TCHAR* MaterialPath = TEXT("/Game/Afterform/Materials/MI_SoulTrace.MI_SoulTrace");

	/** The most sectors the seal is cut into: the most players of a game. */
	static constexpr int32 MaxSectors = 4;

	/** A hero counts as standing on the seal from this far under its top to this far over it (cm). */
	static constexpr float Below = 150.0f;
	static constexpr float Above = 1400.0f;

	/** The fall of the slabs: the ring opens from the middle outward in RippleTime, a slab falls with this pull (cm/s2) for FallTime. */
	static constexpr float RippleTime = 0.7f;
	static constexpr float FallPull = 2600.0f;
	static constexpr float FallTime = 2.4f;

	/** How fast a sector's glow follows its goal (per second). */
	static constexpr float GlowSpeed = 5.0f;
}

bool AImmersionEdge_AF::IsOnSeal(const FVector& Where) const
{
	const FVector Middle = GetActorLocation();
	return FVector::Dist2D(Where, Middle) <= SealRadius && Where.Z >= SealTop - WellSeal_AF::Below && Where.Z <= SealTop + WellSeal_AF::Above;
}

void AImmersionEdge_AF::BuildSeal()
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, WellSeal_AF::CubePath);
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, WellSeal_AF::MaterialPath);
	if (!Cube)
	{
		return;
	}
	// The components are made once; a new number of players only lays the slabs again.
	while (Sectors.Num() < WellSeal_AF::MaxSectors)
	{
		UInstancedStaticMeshComponent* Sector = NewObject<UInstancedStaticMeshComponent>(this);
		Sector->SetStaticMesh(Cube);
		Sector->SetMobility(EComponentMobility::Movable);
		Sector->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Sector->SetCollisionResponseToAllChannels(ECR_Block);
		Sector->SetCanEverAffectNavigation(false);
		Sector->SetCastShadow(false);
		Sector->SetUsingAbsoluteLocation(true);
		Sector->SetUsingAbsoluteRotation(true);
		Sector->SetupAttachment(RootComponent);
		Sector->RegisterComponent();
		UMaterialInstanceDynamic* Glow = Material ? UMaterialInstanceDynamic::Create(Material, this) : nullptr;
		if (Glow)
		{
			Glow->SetScalarParameterValue(TEXT("FlatGlow"), DimGlow);
			Sector->SetMaterial(0, Glow);
		}
		Sectors.Add(Sector);
		SectorGlows.Add(Glow);
		ShownGlow.Add(DimGlow);
	}

	BuiltSectors = FMath::Clamp(int32(SealTotal), 1, WellSeal_AF::MaxSectors);
	SlabPlaces.Reset();
	SlabPlaces.SetNum(WellSeal_AF::MaxSectors);
	for (UInstancedStaticMeshComponent* Sector : Sectors)
	{
		Sector->ClearInstances();
	}
	if (bSealOpen && OpenSeconds > WellSeal_AF::FallTime)
	{
		return;
	}

	// A round floor of square slabs; a thin gap between the sectors shows where one ends.
	const FVector Middle(GetActorLocation().X, GetActorLocation().Y, SealTop - SlabThickness * 0.5f);
	const int32 Reach = FMath::CeilToInt(SealRadius / SlabSize);
	const FVector Scale(SlabSize * 0.96f / 100.0f, SlabSize * 0.96f / 100.0f, SlabThickness / 100.0f);
	for (int32 X = -Reach; X <= Reach; ++X)
	{
		for (int32 Y = -Reach; Y <= Reach; ++Y)
		{
			const FVector2D Offset((X + 0.5f) * SlabSize, (Y + 0.5f) * SlabSize);
			if (Offset.Size() > SealRadius)
			{
				continue;
			}
			// Sectors are counted from the south (the side the player comes from), clockwise.
			const float Angle = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(Offset.Y, Offset.X)) + 450.0f, 360.0f);
			const int32 Index = FMath::Clamp(int32(Angle / (360.0f / BuiltSectors)), 0, BuiltSectors - 1);
			SlabPlaces[Index].Add(FTransform(FRotator::ZeroRotator, Middle + FVector(Offset.X, Offset.Y, 0.0f), Scale));
		}
	}
	for (int32 Index = 0; Index < BuiltSectors; ++Index)
	{
		Sectors[Index]->AddInstances(SlabPlaces[Index], false, true);
	}
}

void AImmersionEdge_AF::OnRepSeal()
{
	if (BuiltSectors != FMath::Clamp(int32(SealTotal), 1, WellSeal_AF::MaxSectors))
	{
		BuildSeal();
	}
}

void AImmersionEdge_AF::UpdateSealLook(float DeltaSeconds)
{
	if (Sectors.Num() == 0 || BuiltSectors <= 0)
	{
		return;
	}

	// The counter: one sector per player on the seal. With more players than sectors the last sector waits for everyone.
	const int32 Lit = SealReady >= SealTotal ? BuiltSectors : FMath::Min(int32(SealReady), BuiltSectors - 1);
	for (int32 Index = 0; Index < BuiltSectors; ++Index)
	{
		// The full seal grows brighter while it holds: the players see the moment of the fall coming.
		const float Goal = Index < Lit ? FMath::Lerp(LitGlow, FullGlow, FMath::Square(SealCharge)) : DimGlow;
		ShownGlow[Index] = FMath::FInterpTo(ShownGlow[Index], Goal, DeltaSeconds, WellSeal_AF::GlowSpeed);
		if (SectorGlows[Index])
		{
			SectorGlows[Index]->SetScalarParameterValue(TEXT("FlatGlow"), ShownGlow[Index]);
		}
	}

	if (!bSealOpen || OpenSeconds > WellSeal_AF::FallTime + WellSeal_AF::RippleTime)
	{
		return;
	}
	if (OpenSeconds <= 0.0f)
	{
		// Nothing holds the heroes any more.
		for (UInstancedStaticMeshComponent* Sector : Sectors)
		{
			Sector->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
	OpenSeconds += DeltaSeconds;

	// The slabs let go from the middle outward and fall into the Well, turning a little as they go.
	const FVector Middle = GetActorLocation();
	for (int32 Index = 0; Index < BuiltSectors; ++Index)
	{
		const TArray<FTransform>& Places = SlabPlaces[Index];
		for (int32 Slab = 0; Slab < Places.Num(); ++Slab)
		{
			const float Start = FVector::Dist2D(Places[Slab].GetLocation(), Middle) / SealRadius * WellSeal_AF::RippleTime;
			const float Time = FMath::Max(OpenSeconds - Start, 0.0f);
			FTransform Place = Places[Slab];
			Place.AddToTranslation(FVector(0.0f, 0.0f, -0.5f * WellSeal_AF::FallPull * Time * Time));
			Place.SetRotation(FRotator(Time * 40.0f * ((Slab % 3) - 1), 0.0f, Time * 55.0f * ((Slab % 2) * 2 - 1)).Quaternion());
			Sectors[Index]->UpdateInstanceTransform(Slab, Place, true, Slab == Places.Num() - 1, true);
		}
	}
	if (OpenSeconds > WellSeal_AF::FallTime + WellSeal_AF::RippleTime)
	{
		for (UInstancedStaticMeshComponent* Sector : Sectors)
		{
			Sector->SetVisibility(false);
		}
	}
}

void AImmersionEdge_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateSealLook(DeltaSeconds);

	AGameMode_AF* GameMode = HasAuthority() && !bJumped ? GetWorld()->GetAuthGameMode<AGameMode_AF>() : nullptr;
	if (!GameMode)
	{
		return;
	}

	// Count the players' heroes: who stands on the seal, who is already inside the Well.
	const FBox Area = FBox::BuildAABB(GetActorLocation(), Extent);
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
		else if (IsOnSeal(Where) || (Where.Z > Area.Min.Z && Where.Z < SealTop && Area.IsInsideXY(Where)))
		{
			// On the seal, or on the way down through the Well (the air between the seal and the box counts too).
			++Ready;
		}
	}
	SealTotal = uint8(FMath::Clamp(Total, 1, 255));
	SealReady = uint8(FMath::Clamp(Ready, 0, 255));
	OnRepSeal();
	NoteReady(Ready, Total);

	// The full seal holds for a moment, then opens; a player who steps off in that moment stops it.
	if (!bSealOpen)
	{
		SealCharge = Total > 0 && Ready >= Total ? FMath::Min(SealCharge + DeltaSeconds / FMath::Max(OpenDelay, 0.01f), 1.0f) : 0.0f;
		if (SealCharge >= 1.0f)
		{
			bSealOpen = true;
			GameMode->BroadcastMessage(NSLOCTEXT("Afterform", "EdgeOpens", "The seal of the Well gives way."), 3.0f);
		}
	}
	if (Jumpers.Num() == 0)
	{
		return;
	}

	if (bSealOpen || Ready >= Total)
	{
		// The seal is gone under the whole team: the first hero deep in the Well takes everyone along.
		bJumped = true;
		bSealOpen = true;
		if (URunSubsystem_AF* Run = URunSubsystem_AF::Get(this))
		{
			Run->BeginAttempt();
		}
		GameMode->BeginDive(TargetMap);
		return;
	}

	// Inside the Well under a closed seal (it cannot happen on foot): back to the island, and everyone is told.
	for (AHeroCharacter_AF* Hero : Jumpers)
	{
		Hero->GetCharacterMovement()->StopMovementImmediately();
		Hero->TeleportTo(WaitSpot, Hero->GetActorRotation(), false, true);
	}
	GameMode->BroadcastMessage(FText::Format(NSLOCTEXT("Afterform", "EdgeNotReady", "The seal of the Well is whole: {0} of {1} stand on it. It opens when the whole team does."),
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
	const FText Line = Ready >= Total ? NSLOCTEXT("Afterform", "EdgeAllReady", "The whole team stands on the seal of the Well: it is about to open.")
		: FText::Format(NSLOCTEXT("Afterform", "EdgeWaiting", "On the seal of the Well: {0} of {1}. It opens when the whole team stands on it."), FText::AsNumber(Ready), FText::AsNumber(Total));
	GameMode->BroadcastMessage(Line, 4.0f);
}
