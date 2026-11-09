#include "World/AbyssDirector_AF.h"

#include "Afterform.h"

#include "Characters/HeroCharacter_AF.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Core/PlayerController_AF.h"
#include "Core/RunSubsystem_AF.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "Math/RandomStream.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "World/AbyssPortal_AF.h"

namespace AbyssLook_AF
{

	/** How far from home a block starts (cm). */
	static constexpr float ScatterRadius = 16000.0f;

	/** Seconds one block flies. */
	static constexpr float FlightTime = 1.6f;


	/** Air control while falling: 1 = full steering. */
	static constexpr float FallAirControl = 1.0f;

	/** Speed (cm/s) of the drift toward the floor, and how quickly a falling hero takes it on (per second). */
	static constexpr float GuideSpeed = 2400.0f;
	static constexpr float GuideRate = 2.5f;

	/** The current that carries a hero who missed the floor back up toward it (cm/s). */
	static constexpr float UpdraftSide = 2600.0f;
	static constexpr float UpdraftUp = 9500.0f;

	/** How far from its portal a hero back from a dimension steps out (cm), and the gap between heroes. */
	static constexpr float ReturnStep = 450.0f;
	static constexpr float ReturnSpacing = 300.0f;
}

AAbyssDirector_AF::AAbyssDirector_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	const auto MakeBlocks = [this](const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* Blocks = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Blocks->SetupAttachment(RootComponent);
		Blocks->SetMobility(EComponentMobility::Movable);
		Blocks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Blocks->SetCanEverAffectNavigation(false);
		if (CubeMesh.Succeeded())
		{
			Blocks->SetStaticMesh(CubeMesh.Object);
		}
		return Blocks;
	};
	StoneBlocks = MakeBlocks(TEXT("StoneBlocks"));
	SeamBlocks = MakeBlocks(TEXT("SeamBlocks"));
	RubbleBlocks = MakeBlocks(TEXT("RubbleBlocks"));
	TowerBlocks = MakeBlocks(TEXT("TowerBlocks"));
	DeepBlocks = MakeBlocks(TEXT("DeepBlocks"));
	DriftBlocks = MakeBlocks(TEXT("DriftBlocks"));
}

void AAbyssDirector_AF::BeginPlay()
{
	Super::BeginPlay();

	const auto Paint = [](UInstancedStaticMeshComponent* Blocks, const TCHAR* Path)
	{
		if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, Path))
		{
			Blocks->SetMaterial(0, Material);
		}
	};
	Paint(StoneBlocks, TEXT("/Game/Afterform/Materials/MI_AbyssStone.MI_AbyssStone"));
	Paint(SeamBlocks, TEXT("/Game/Afterform/Materials/MI_AbyssSeam.MI_AbyssSeam"));
	Paint(RubbleBlocks, TEXT("/Game/Afterform/Materials/MI_BetweenStone.MI_BetweenStone"));
	Paint(TowerBlocks, TEXT("/Game/Afterform/Materials/MI_AbyssTower.MI_AbyssTower"));
	Paint(DeepBlocks, TEXT("/Game/Afterform/Materials/MI_AbyssTower.MI_AbyssTower"));
	Paint(DriftBlocks, TEXT("/Game/Afterform/Materials/MI_AbyssTower.MI_AbyssTower"));

	if (HasAuthority())
	{
		// The run's seed was fixed at the jump; a map opened on its own starts a run here.
		URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
		if (Run && Run->GetRun().Seed == 0)
		{
			Run->BeginAttempt();
		}
		bReturning = Run && Run->IsBackInAbyss();
		Seed = Run ? RunSeeds_AF::ForAbyss(Run->GetRun().Seed) : 1;
		OnRepSeed();
	}
}

void AAbyssDirector_AF::OnRepSeed()
{
	if (Seed != 0 && AssembleStart < 0.0f)
	{
		Layout = AbyssGenerator_AF::Build(Seed, 0.0f);

		BuildBlocks();
		AssembleStart = GetWorld()->GetTimeSeconds();
		UE_LOG(LogAfterform, Display, TEXT("Abyss: seed %d, %d blocks, %d portals, %d far blocks%s"), Seed, Layout.Blocks.Num(), Layout.Portals.Num(), Layout.Towers.Num(), bReturning ? TEXT(", the team is back from a dimension") : TEXT(""));
	}
}

void AAbyssDirector_AF::BuildBlocks()
{
	FRandomStream Random(Seed);
	const float LastDeparture = FMath::Max(AssembleTime - AbyssLook_AF::FlightTime, 0.1f);
	const float FarReach = AbyssGenerator_AF::CellSize * 120.0f;

	// Every block rises straight up out of the depth, the near ones first: the field gathers under the falling heroes.
	const auto MakeFlight = [&Random, LastDeparture, FarReach](const FVector2D& Center, const FVector2D& Half, float Top, float Bottom)
	{
		FBlockFlight Flight;
		const FVector Middle(Center.X, Center.Y, (Top + Bottom) * 0.5f);
		Flight.To = FTransform(FRotator::ZeroRotator, Middle, FVector(Half.X / 50.0f, Half.Y / 50.0f, (Top - Bottom) / 100.0f));
		Flight.From = FTransform(FRotator::ZeroRotator, Middle - FVector(0.0f, 0.0f, Random.FRandRange(18000.0f, 40000.0f)), Flight.To.GetScale3D());
		Flight.Delay = FMath::Clamp(Center.Size() / FarReach, 0.0f, 1.0f) * LastDeparture;
		return Flight;
	};

	TArray<FTransform> StoneStart;
	TArray<FTransform> SeamStart;
	TArray<FTransform> DeepStart;
	TArray<FTransform> DriftStart;
	for (const FAbyssBlock_AF& Block : Layout.Blocks)
	{
		// The landing and the portal bases are the lighter stone: the eye finds the places that matter.
		const FBlockFlight Flight = MakeFlight(Block.GetCenter(), Block.GetHalfSize(), Block.Top, Block.Bottom);
		(Block.Kind == FAbyssBlock_AF::Field ? StoneFlights : SeamFlights).Add(Flight);
		(Block.Kind == FAbyssBlock_AF::Field ? StoneStart : SeamStart).Add(Flight.From);
	}
	for (const FAbyssTower_AF& Tower : Layout.Towers)
	{
		const FBlockFlight Flight = MakeFlight(Tower.Center, Tower.HalfSize, Tower.Top, Tower.Bottom);
		// One far block in twelve drifts once the field stands; it has no collision (it moves), every other block is solid.
		const bool bDrifts = Random.FRand() < 1.0f / 12.0f;
		(bDrifts ? DriftFlights : DeepFlights).Add(Flight);
		(bDrifts ? DriftStart : DeepStart).Add(Flight.From);
	}
	StoneBlocks->AddInstances(StoneStart, false);
	SeamBlocks->AddInstances(SeamStart, false);
	DeepBlocks->AddInstances(DeepStart, false);
	DriftBlocks->AddInstances(DriftStart, false);
}

void AAbyssDirector_AF::MoveBlocks(UInstancedStaticMeshComponent* Blocks, const TArray<FBlockFlight>& Flights, float Time)
{
	TArray<FTransform> Now;
	Now.Reserve(Flights.Num());
	for (const FBlockFlight& Flight : Flights)
	{
		const float Alpha = FMath::Clamp((Time - Flight.Delay) / AbyssLook_AF::FlightTime, 0.0f, 1.0f);
		// Fast at first, settling softly at home.
		const float Eased = 1.0f - FMath::Pow(1.0f - Alpha, 3.0f);
		FTransform Current;
		Current.SetLocation(FMath::Lerp(Flight.From.GetLocation(), Flight.To.GetLocation(), Eased));
		Current.SetRotation(FQuat::Slerp(Flight.From.GetRotation(), Flight.To.GetRotation(), Eased));
		Current.SetScale3D(Flight.To.GetScale3D());
		Now.Add(Current);
	}
	Blocks->BatchUpdateInstancesTransforms(0, Now, false, true, true);
}

void AAbyssDirector_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (AssembleStart >= 0.0f && !bAssembled)
	{
		// Back from a dimension the floor already stands: the first tick puts every block home.
		const float Time = GetWorld()->GetTimeSeconds() - AssembleStart + (bReturning ? AssembleTime + AbyssLook_AF::FlightTime * 2.0f : 0.0f);
		const bool bDone = Time >= AssembleTime + AbyssLook_AF::FlightTime * 0.1f;
		const float Shown = bDone ? AssembleTime + AbyssLook_AF::FlightTime : Time;
		MoveBlocks(StoneBlocks, StoneFlights, Shown);
		MoveBlocks(SeamBlocks, SeamFlights, Shown);
		MoveBlocks(RubbleBlocks, RubbleFlights, Shown);
		MoveBlocks(TowerBlocks, TowerFlights, Shown);
		MoveBlocks(DeepBlocks, DeepFlights, Shown);
		MoveBlocks(DriftBlocks, DriftFlights, Shown);
		if (bDone)
		{
			// Activation: the floor becomes solid only now, moving blocks never carry bodies.
			bAssembled = true;
			for (UInstancedStaticMeshComponent* Blocks : { StoneBlocks.Get(), SeamBlocks.Get(), TowerBlocks.Get(), DeepBlocks.Get(), DriftBlocks.Get() })
			{
				Blocks->SetCollisionProfileName(TEXT("BlockAll"));
				Blocks->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
				Blocks->RecreatePhysicsState();
			}
			if (HasAuthority())
			{
				OpenPortals();
			}
		}
	}

	// The void lives (2026-11-09): some far blocks drift slowly up and down. They are solid like the rest (a hero rides one:
	// at most 1.5 m a second, the walk keeps to the floor); every machine moves its own from the same clock.
	if (bAssembled && DriftFlights.Num() > 0)
	{
		const float Time = GetWorld()->GetTimeSeconds();
		TArray<FTransform> Moved;
		Moved.Reserve(DriftFlights.Num());
		for (int32 Index = 0; Index < DriftFlights.Num(); ++Index)
		{
			FTransform Place = DriftFlights[Index].To;
			const float Phase = Index * 1.618f;
			Place.AddToTranslation(FVector(0.0f, 0.0f, FMath::Sin(Time * (0.12f + 0.05f * FMath::Frac(Phase)) + Phase) * 900.0f));
			Moved.Add(Place);
		}
		DriftBlocks->BatchUpdateInstancesTransforms(0, Moved, false, true, true);
	}

	if (HasAuthority())
	{
		UpdateFallingHeroes(DeltaSeconds);
	}
}

void AAbyssDirector_AF::OpenPortals()
{
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	for (int32 Index = 0; Index < Layout.Portals.Num(); ++Index)
	{
		const FAbyssPortalSite_AF& Site = Layout.Portals[Index];
		FPortalSpec_AF Spec = Site.Spec;
		Spec.Site = Index;
		// On the way back a spent portal stays dark and a played dimension is not offered twice.
		if (Run)
		{
			Spec = Run->GetAbyssPortal(Spec);
		}
		const FTransform Spot(FRotator(0.0f, Site.Yaw, 0.0f), FVector(Site.Location.X, Site.Location.Y, Site.Height));
		if (AAbyssPortal_AF* Portal = GetWorld()->SpawnActorDeferred<AAbyssPortal_AF>(AAbyssPortal_AF::StaticClass(), Spot, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Portal->Setup(Spec);
			Portal->FinishSpawning(Spot);
		}
	}
	if (bReturning)
	{
		OpenWayHome();
	}
}

void AAbyssDirector_AF::OpenWayHome()
{
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	FPortalSpec_AF Spec;
	Spec.Action = EPortalAction_AF::Return;
	Spec.Type = EPortalType_AF::Normal;
	Spec.bActive = true;
	Spec.RiskTier = 1;
	Spec.RewardTier = 1;
	Spec.Seed = Run ? Run->GetRun().Seed : Seed;
	const FTransform Spot(FRotator::ZeroRotator, FVector(Layout.LandingCenter.X, Layout.LandingCenter.Y, 0.0f));
	if (AAbyssPortal_AF* Portal = GetWorld()->SpawnActorDeferred<AAbyssPortal_AF>(AAbyssPortal_AF::StaticClass(), Spot, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		Portal->Setup(Spec);
		Portal->FinishSpawning(Spot);
	}
}

bool AAbyssDirector_AF::IsOverFloor(const FVector& Location) const
{
	return Layout.FindBlockAt(FVector2D(Location)) != INDEX_NONE;
}

FVector2D AAbyssDirector_AF::FindNearestFloor(const FVector& Location) const
{
	FVector2D Best = Layout.LandingCenter;
	double BestDistance = TNumericLimits<double>::Max();
	for (const FAbyssBlock_AF& Block : Layout.Blocks)
	{
		const double Distance = FVector2D::DistSquared(Block.GetCenter(), FVector2D(Location));
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Block.GetCenter();
		}
	}
	return Best;
}

void AAbyssDirector_AF::PlaceReturningHero(AHeroCharacter_AF* Hero)
{
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	const int32 SiteIndex = Run ? Run->GetRun().EnteredPortal.Site : INDEX_NONE;
	FVector2D From = Layout.LandingCenter;
	FVector2D Toward(1.0f, 0.0f);
	float Ground = 0.0f;
	if (Layout.Portals.IsValidIndex(SiteIndex))
	{
		// In front of the portal the team took, facing the landing platform.
		const FAbyssPortalSite_AF& Site = Layout.Portals[SiteIndex];
		Toward = (Layout.LandingCenter - Site.Location).GetSafeNormal();
		From = Site.Location + Toward * AbyssLook_AF::ReturnStep;
		Ground = Site.Height;
	}
	const int32 Order = LandedHeroes.Num();
	const FVector2D Side(-Toward.Y, Toward.X);
	const FVector2D Spot = From + Side * ((Order % 2 == 0 ? 1.0f : -1.0f) * ((Order + 1) / 2) * AbyssLook_AF::ReturnSpacing);
	const FRotator Facing(0.0f, FMath::RadiansToDegrees(FMath::Atan2(Toward.Y, Toward.X)), 0.0f);
	Hero->GetCharacterMovement()->StopMovementImmediately();
	Hero->SetActorLocationAndRotation(FVector(Spot.X, Spot.Y, Ground + Hero->GetSimpleCollisionHalfHeight() + 60.0f), Facing, false, nullptr, ETeleportType::TeleportPhysics);
	if (AController* Controller = Hero->GetController())
	{
		Controller->SetControlRotation(Facing);
	}
	if (APlayerController_AF* PlayerController = Cast<APlayerController_AF>(Hero->GetController()))
	{
		PlayerController->ClientShowMessage(Run && Run->IsRouteComplete()
			? NSLOCTEXT("Afterform", "AbyssBackDone", "Back in the Abyss. The route is complete: the way home stands in the middle.")
			: NSLOCTEXT("Afterform", "AbyssBack", "Back in the Abyss: choose the next portal, or the way home in the middle."), 5.0f);
	}
}

void AAbyssDirector_AF::UpdateFallingHeroes(float DeltaSeconds)
{
	for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It; ++It)
	{
		AHeroCharacter_AF* Hero = *It;
		if (LandedHeroes.Contains(Hero))
		{
			continue;
		}

		// Back from a dimension: the heroes step out of their portal onto the standing floor.
		if (bReturning)
		{
			if (bAssembled)
			{
				PlaceReturningHero(Hero);
				LandedHeroes.Add(Hero);
			}
			continue;
		}

		UCharacterMovementComponent* Movement = Hero->GetCharacterMovement();
		if (!StartedHeroes.Contains(Hero))
		{
			// The fall from the Edge goes on here: the hero arrives already falling, not hanging still.
			StartedHeroes.Add(Hero);
			Movement->SetMovementMode(MOVE_Falling);
			Movement->Velocity.Z = FMath::Min(Movement->Velocity.Z, -FallSpeed * 0.75f);
		}
		if (Movement->IsMovingOnGround())
		{
			LandedHeroes.Add(Hero);
			Movement->AirControl = GetDefault<UCharacterMovementComponent>(Movement->GetClass())->AirControl;
			if (APlayerController_AF* PlayerController = Cast<APlayerController_AF>(Hero->GetController()))
			{
				PlayerController->ClientShowMessage(NSLOCTEXT("Afterform", "AbyssLanded", "Choose your portal"), 3.0f);
			}
			continue;
		}

		// The choice of a trajectory (GDD 8): full steering, and a fall slow enough to use it.
		Movement->AirControl = AbyssLook_AF::FallAirControl;
		Movement->Velocity.Z = FMath::Max(Movement->Velocity.Z, -FallSpeed);

		// Low over the void and not over the floor: a soft drift toward its nearest edge, so a landing is rarely missed.
		const FVector Where = Hero->GetActorLocation();
		if (!Layout.Blocks.IsEmpty() && !IsOverFloor(Where) && Where.Z < GuideHeight)
		{
			const FVector2D Toward = (FindNearestFloor(Where) - FVector2D(Where)).GetSafeNormal();
			const FVector2D Drift = FMath::Lerp(FVector2D(Movement->Velocity), Toward * AbyssLook_AF::GuideSpeed, 1.0f - FMath::Exp(-AbyssLook_AF::GuideRate * DeltaSeconds));
			Movement->Velocity.X = Drift.X;
			Movement->Velocity.Y = Drift.Y;
		}

		// A hero who still went past every platform is carried back up by a current of the void: no cut, no punishment.
		if (bAssembled && Where.Z < -CatchDepth && Movement->Velocity.Z < 0.0f)
		{
			const FVector2D Toward = (FindNearestFloor(Where) - FVector2D(Where)).GetSafeNormal();
			Hero->LaunchCharacter(FVector(Toward.X * AbyssLook_AF::UpdraftSide, Toward.Y * AbyssLook_AF::UpdraftSide, AbyssLook_AF::UpdraftUp), true, true);
		}
	}
}

void AAbyssDirector_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AAbyssDirector_AF, Seed);
	DOREPLIFETIME(AAbyssDirector_AF, bReturning);
}
