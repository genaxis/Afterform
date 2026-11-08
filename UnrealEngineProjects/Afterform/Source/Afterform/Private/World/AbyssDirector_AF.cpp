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
	/** The engine cube is 100 cm wide: a block fills one cell; its depth comes from the layout (a column of the void). */
	static constexpr float BlockWidth = AbyssGenerator_AF::CellSize / 100.0f;

	/** How far from home a block starts (cm). */
	static constexpr float ScatterRadius = 16000.0f;

	/** Seconds one block flies. */
	static constexpr float FlightTime = 1.6f;

	/** How many hanging rocks stand under each block on average. */
	static constexpr float RubblePerBlock = 0.5f;

	/** Air control while falling: 1 = full steering. */
	static constexpr float FallAirControl = 1.0f;

	/** Speed (cm/s) of the drift toward the floor, and how quickly a falling hero takes it on (per second). */
	static constexpr float GuideSpeed = 2400.0f;
	static constexpr float GuideRate = 2.5f;

	/** The current that carries a hero who missed the floor back up toward it (cm/s). */
	static constexpr float UpdraftSide = 2600.0f;
	static constexpr float UpdraftUp = 9500.0f;

	/** How far from its portal a hero back from a dimension steps out (cm), and the gap between heroes. */
	static constexpr float ReturnStep = 1500.0f;
	static constexpr float ReturnSpacing = 450.0f;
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
		FloorCells = TSet<FIntPoint>(Layout.Cells);
		BuildBlocks();
		AssembleStart = GetWorld()->GetTimeSeconds();
		UE_LOG(LogAfterform, Display, TEXT("Abyss: seed %d, %d floor cells, %d blocks of the void%s"), Seed, Layout.Cells.Num(), Layout.Towers.Num(), bReturning ? TEXT(", the team is back from a dimension") : TEXT(""));
	}
}

void AAbyssDirector_AF::BuildBlocks()
{
	FRandomStream Random(Seed);
	const float Spread = FMath::Max(Layout.Cells.Num() - 1, 1);

	const auto MakeFlight = [this, &Random](const FTransform& Home, float Delay)
	{
		FBlockFlight Flight;
		Flight.To = Home;
		// Blocks come out of the depth, from all around, tumbling.
		const FVector Offset(Random.FRandRange(-1.0f, 1.0f) * AbyssLook_AF::ScatterRadius, Random.FRandRange(-1.0f, 1.0f) * AbyssLook_AF::ScatterRadius, -Random.FRandRange(9000.0f, 26000.0f));
		const FRotator Tumble(Random.FRandRange(-180.0f, 180.0f), Random.FRandRange(-180.0f, 180.0f), Random.FRandRange(-180.0f, 180.0f));
		Flight.From = FTransform(Tumble, Home.GetLocation() + Offset, Home.GetScale3D());
		Flight.Delay = Delay;
		return Flight;
	};

	TArray<FTransform> StoneStart;
	TArray<FTransform> SeamStart;
	TArray<FTransform> RubbleStart;
	const float LastDeparture = FMath::Max(AssembleTime - AbyssLook_AF::FlightTime, 0.1f);
	for (int32 Index = 0; Index < Layout.Cells.Num(); ++Index)
	{
		const FIntPoint& Cell = Layout.Cells[Index];
		const FVector2D Place = AbyssGenerator_AF::CellToWorld(Cell);
		// A column of the void with its top at Z = 0.
		const float Depth = Layout.CellDepths.IsValidIndex(Index) ? Layout.CellDepths[Index] : 300.0f;
		const FTransform Home(FRotator::ZeroRotator, FVector(Place.X, Place.Y, -Depth * 0.5f), FVector(AbyssLook_AF::BlockWidth, AbyssLook_AF::BlockWidth, Depth / 100.0f));
		const FBlockFlight Flight = MakeFlight(Home, Index / Spread * LastDeparture);
		if (Layout.RimCells.Contains(Cell))
		{
			SeamFlights.Add(Flight);
			SeamStart.Add(Flight.From);
		}
		else
		{
			StoneFlights.Add(Flight);
			StoneStart.Add(Flight.From);
		}

		// Unfinished from below: rock hangs under the floor in ragged shapes (GDD 8.2).
		if (Random.FRand() < AbyssLook_AF::RubblePerBlock)
		{
			const float RockDepth = Depth + Random.FRandRange(500.0f, 2200.0f);
			const FVector Scale(Random.FRandRange(2.0f, 5.0f), Random.FRandRange(2.0f, 5.0f), Random.FRandRange(3.0f, 12.0f));
			const FTransform Rock(FRotator(0.0f, Random.FRandRange(-20.0f, 20.0f), 0.0f), FVector(Place.X, Place.Y, -RockDepth), Scale);
			const FBlockFlight RockFlight = MakeFlight(Rock, Index / Spread * LastDeparture);
			RubbleFlights.Add(RockFlight);
			RubbleStart.Add(RockFlight.From);
		}
	}
	// The void's blocks rise straight up out of the depth, the far ones last: the place gathers around the falling heroes.
	TArray<FTransform> TowerStart;
	TArray<FTransform> DeepStart;
	for (const FAbyssTower_AF& Tower : Layout.Towers)
	{
		FBlockFlight Flight;
		const FVector Middle(Tower.Center.X, Tower.Center.Y, (Tower.Top + Tower.Bottom) * 0.5f);
		Flight.To = FTransform(FRotator::ZeroRotator, Middle, FVector(Tower.HalfSize.X / 50.0f, Tower.HalfSize.Y / 50.0f, (Tower.Top - Tower.Bottom) / 100.0f));
		Flight.From = FTransform(FRotator::ZeroRotator, Middle - FVector(0.0f, 0.0f, Random.FRandRange(20000.0f, 42000.0f)), Flight.To.GetScale3D());
		Flight.Delay = FMath::Clamp(Tower.Center.Size() / (AbyssGenerator_AF::CellSize * 115.0f), 0.0f, 1.0f) * LastDeparture;
		// A block whose top is under the floor is only seen: a hero who falls off the way passes it and is never stuck on it.
		(Tower.Top > 0.0f ? TowerFlights : DeepFlights).Add(Flight);
		(Tower.Top > 0.0f ? TowerStart : DeepStart).Add(Flight.From);
	}

	StoneBlocks->AddInstances(StoneStart, false);
	SeamBlocks->AddInstances(SeamStart, false);
	RubbleBlocks->AddInstances(RubbleStart, false);
	TowerBlocks->AddInstances(TowerStart, false);
	DeepBlocks->AddInstances(DeepStart, false);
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
		if (bDone)
		{
			// Activation: the floor becomes solid only now, moving blocks never carry bodies.
			bAssembled = true;
			for (UInstancedStaticMeshComponent* Blocks : { StoneBlocks.Get(), SeamBlocks.Get(), TowerBlocks.Get() })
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
		const FTransform Spot(FRotator(0.0f, Site.Yaw, 0.0f), FVector(Site.Location.X, Site.Location.Y, 0.0f));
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
	const FIntPoint Cell(FMath::RoundToInt(Location.X / AbyssGenerator_AF::CellSize), FMath::RoundToInt(Location.Y / AbyssGenerator_AF::CellSize));
	return FloorCells.Contains(Cell);
}

FVector2D AAbyssDirector_AF::FindNearestFloor(const FVector& Location) const
{
	FVector2D Best = Layout.LandingCenter;
	double BestDistance = TNumericLimits<double>::Max();
	for (const FIntPoint& Cell : Layout.Cells)
	{
		const FVector2D Place = AbyssGenerator_AF::CellToWorld(Cell);
		const double Distance = FVector2D::DistSquared(Place, FVector2D(Location));
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Place;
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
	if (Layout.Portals.IsValidIndex(SiteIndex))
	{
		// In front of the portal the team took, facing the landing platform.
		const FAbyssPortalSite_AF& Site = Layout.Portals[SiteIndex];
		Toward = (Layout.LandingCenter - Site.Location).GetSafeNormal();
		From = Site.Location + Toward * AbyssLook_AF::ReturnStep;
	}
	const int32 Order = LandedHeroes.Num();
	const FVector2D Side(-Toward.Y, Toward.X);
	const FVector2D Spot = From + Side * ((Order % 2 == 0 ? 1.0f : -1.0f) * ((Order + 1) / 2) * AbyssLook_AF::ReturnSpacing);
	const FRotator Facing(0.0f, FMath::RadiansToDegrees(FMath::Atan2(Toward.Y, Toward.X)), 0.0f);
	Hero->GetCharacterMovement()->StopMovementImmediately();
	Hero->SetActorLocationAndRotation(FVector(Spot.X, Spot.Y, Hero->GetSimpleCollisionHalfHeight() + 60.0f), Facing, false, nullptr, ETeleportType::TeleportPhysics);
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
		if (!FloorCells.IsEmpty() && !IsOverFloor(Where) && Where.Z < GuideHeight)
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
