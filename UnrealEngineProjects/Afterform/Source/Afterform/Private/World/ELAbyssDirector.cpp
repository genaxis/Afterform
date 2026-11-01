#include "World/ELAbyssDirector.h"

#include "Characters/ELHeroCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Core/ELPlayerController.h"
#include "Core/ELRunSubsystem.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "Math/RandomStream.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "World/ELAbyssPortal.h"

namespace ELAbyssLook
{
	/** The engine cube is 100 cm wide: a block fills one cell and is 3 m thick. */
	static const FVector BlockScale(ELAbyssGenerator::CellSize / 100.0f, ELAbyssGenerator::CellSize / 100.0f, 3.0f);

	/** Height of a block's middle: tops at Z = 0. */
	static constexpr float BlockMiddle = -150.0f;

	/** How far from home a block starts (cm). */
	static constexpr float ScatterRadius = 16000.0f;

	/** Seconds one block flies. */
	static constexpr float FlightTime = 1.6f;

	/** How many hanging rocks stand under each block on average. */
	static constexpr float RubblePerBlock = 0.5f;

	/** Air control while falling: 1 = full steering. */
	static constexpr float FallAirControl = 1.0f;
}

AELAbyssDirector::AELAbyssDirector()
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
}

void AELAbyssDirector::BeginPlay()
{
	Super::BeginPlay();

	const auto Paint = [](UInstancedStaticMeshComponent* Blocks, const TCHAR* Path)
	{
		if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, Path))
		{
			Blocks->SetMaterial(0, Material);
		}
	};
	Paint(StoneBlocks, TEXT("/Game/Afterform/Materials/MI_ELAbyssStone.MI_ELAbyssStone"));
	Paint(SeamBlocks, TEXT("/Game/Afterform/Materials/MI_ELAbyssSeam.MI_ELAbyssSeam"));
	Paint(RubbleBlocks, TEXT("/Game/Afterform/Materials/MI_ELBetweenStone.MI_ELBetweenStone"));

	if (HasAuthority())
	{
		// The run's seed was fixed at the jump; a map opened on its own starts a run here.
		UELRunSubsystem* Run = UELRunSubsystem::Get(this);
		if (Run && Run->GetRun().Seed == 0)
		{
			Run->BeginAttempt();
		}
		Seed = Run ? ELRunSeeds::ForAbyss(Run->GetRun().Seed) : 1;
		OnRepSeed();
	}
}

void AELAbyssDirector::OnRepSeed()
{
	if (Seed != 0 && AssembleStart < 0.0f)
	{
		Layout = ELAbyssGenerator::Build(Seed, 0.0f);
		BuildBlocks();
		AssembleStart = GetWorld()->GetTimeSeconds();
	}
}

void AELAbyssDirector::BuildBlocks()
{
	FRandomStream Random(Seed);
	const float Spread = FMath::Max(Layout.Cells.Num() - 1, 1);

	const auto MakeFlight = [this, &Random](const FTransform& Home, float Delay)
	{
		FBlockFlight Flight;
		Flight.To = Home;
		// Blocks come out of the depth, from all around, tumbling.
		const FVector Offset(Random.FRandRange(-1.0f, 1.0f) * ELAbyssLook::ScatterRadius, Random.FRandRange(-1.0f, 1.0f) * ELAbyssLook::ScatterRadius, -Random.FRandRange(9000.0f, 26000.0f));
		const FRotator Tumble(Random.FRandRange(-180.0f, 180.0f), Random.FRandRange(-180.0f, 180.0f), Random.FRandRange(-180.0f, 180.0f));
		Flight.From = FTransform(Tumble, Home.GetLocation() + Offset, Home.GetScale3D());
		Flight.Delay = Delay;
		return Flight;
	};

	TArray<FTransform> StoneStart;
	TArray<FTransform> SeamStart;
	TArray<FTransform> RubbleStart;
	const float LastDeparture = FMath::Max(AssembleTime - ELAbyssLook::FlightTime, 0.1f);
	for (int32 Index = 0; Index < Layout.Cells.Num(); ++Index)
	{
		const FIntPoint& Cell = Layout.Cells[Index];
		const FVector2D Place = ELAbyssGenerator::CellToWorld(Cell);
		const FTransform Home(FRotator::ZeroRotator, FVector(Place.X, Place.Y, ELAbyssLook::BlockMiddle), ELAbyssLook::BlockScale);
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
		if (Random.FRand() < ELAbyssLook::RubblePerBlock)
		{
			const float Depth = Random.FRandRange(500.0f, 2200.0f);
			const FVector Scale(Random.FRandRange(2.0f, 5.0f), Random.FRandRange(2.0f, 5.0f), Random.FRandRange(3.0f, 12.0f));
			const FTransform Rock(FRotator(0.0f, Random.FRandRange(-20.0f, 20.0f), 0.0f), FVector(Place.X, Place.Y, -Depth), Scale);
			const FBlockFlight RockFlight = MakeFlight(Rock, Index / Spread * LastDeparture);
			RubbleFlights.Add(RockFlight);
			RubbleStart.Add(RockFlight.From);
		}
	}
	StoneBlocks->AddInstances(StoneStart, false);
	SeamBlocks->AddInstances(SeamStart, false);
	RubbleBlocks->AddInstances(RubbleStart, false);
}

void AELAbyssDirector::MoveBlocks(UInstancedStaticMeshComponent* Blocks, const TArray<FBlockFlight>& Flights, float Time)
{
	TArray<FTransform> Now;
	Now.Reserve(Flights.Num());
	for (const FBlockFlight& Flight : Flights)
	{
		const float Alpha = FMath::Clamp((Time - Flight.Delay) / ELAbyssLook::FlightTime, 0.0f, 1.0f);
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

void AELAbyssDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (AssembleStart >= 0.0f && !bAssembled)
	{
		const float Time = GetWorld()->GetTimeSeconds() - AssembleStart;
		const bool bDone = Time >= AssembleTime + ELAbyssLook::FlightTime * 0.1f;
		const float Shown = bDone ? AssembleTime + ELAbyssLook::FlightTime : Time;
		MoveBlocks(StoneBlocks, StoneFlights, Shown);
		MoveBlocks(SeamBlocks, SeamFlights, Shown);
		MoveBlocks(RubbleBlocks, RubbleFlights, Shown);
		if (bDone)
		{
			// Activation: the floor becomes solid only now, moving blocks never carry bodies.
			bAssembled = true;
			StoneBlocks->SetCollisionProfileName(TEXT("BlockAll"));
			SeamBlocks->SetCollisionProfileName(TEXT("BlockAll"));
			StoneBlocks->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			SeamBlocks->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			StoneBlocks->RecreatePhysicsState();
			SeamBlocks->RecreatePhysicsState();
			if (HasAuthority())
			{
				OpenPortals();
			}
		}
	}

	if (HasAuthority())
	{
		UpdateFallingHeroes();
	}
}

void AELAbyssDirector::OpenPortals()
{
	for (const FELAbyssPortalSite& Site : Layout.Portals)
	{
		const FTransform Spot(FRotator(0.0f, Site.Yaw, 0.0f), FVector(Site.Location.X, Site.Location.Y, 0.0f));
		if (AELAbyssPortal* Portal = GetWorld()->SpawnActorDeferred<AELAbyssPortal>(AELAbyssPortal::StaticClass(), Spot, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Portal->Setup(Site.Spec);
			Portal->FinishSpawning(Spot);
		}
	}
}

void AELAbyssDirector::UpdateFallingHeroes()
{
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		AELHeroCharacter* Hero = *It;
		if (LandedHeroes.Contains(Hero))
		{
			continue;
		}

		UCharacterMovementComponent* Movement = Hero->GetCharacterMovement();
		if (Movement->IsMovingOnGround())
		{
			LandedHeroes.Add(Hero);
			Movement->AirControl = GetDefault<UCharacterMovementComponent>(Movement->GetClass())->AirControl;
			if (AELPlayerController* PlayerController = Cast<AELPlayerController>(Hero->GetController()))
			{
				PlayerController->ClientShowMessage(NSLOCTEXT("Afterform", "AbyssLanded", "Choose your portal"), 3.0f);
			}
			continue;
		}

		// The choice of a trajectory (GDD 8): full steering, and a fall slow enough to use it.
		Movement->AirControl = ELAbyssLook::FallAirControl;
		Movement->Velocity.Z = FMath::Max(Movement->Velocity.Z, -FallSpeed);

		// A hero who steered past every platform is set down, not punished: the Abyss has only just begun.
		if (bAssembled && Hero->GetActorLocation().Z < -CatchDepth)
		{
			const FVector Landing(Layout.LandingCenter.X, Layout.LandingCenter.Y, Hero->GetSimpleCollisionHalfHeight() + 200.0f);
			Hero->SetActorLocation(Landing, false, nullptr, ETeleportType::TeleportPhysics);
			Movement->StopMovementImmediately();
		}
	}
}

void AELAbyssDirector::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AELAbyssDirector, Seed);
}
