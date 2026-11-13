#include "World/AbyssPortal_AF.h"

#include "Characters/HeroCharacter_AF.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameMode_AF.h"
#include "Core/RunSubsystem_AF.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Math/RandomStream.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "World/AbyssDirector_AF.h"
#include "World/AbyssGenerator_AF.h"

namespace PortalLook_AF
{
	/** Thickness of the outline in cm: it reads from the far side of the Abyss. */
	static constexpr float OutlineThickness = 60.0f;

	/** Size of one voxel of the surface in cm. */
	static constexpr float SurfaceVoxel = 50.0f;

	/** The surface stays this much inside the outline (share of the radius). */
	static constexpr float SurfaceInset = 0.9f;

	/** Share of the outline a passed portal has lost. */
	static constexpr float BrokenShare = 0.4f;

	/** True when a point lies inside a closed polygon (even-odd rule). */
	static bool IsInside(const TArray<FVector2D>& Polygon, const FVector2D& Point)
	{
		bool bInside = false;
		for (int32 Index = 0, Previous = Polygon.Num() - 1; Index < Polygon.Num(); Previous = Index++)
		{
			const FVector2D& A = Polygon[Index];
			const FVector2D& B = Polygon[Previous];
			if ((A.Y > Point.Y) != (B.Y > Point.Y) && Point.X < (B.X - A.X) * (Point.Y - A.Y) / (B.Y - A.Y) + A.X)
			{
				bInside = !bInside;
			}
		}
		return bInside;
	}

	/** Glow of a closed or passed outline, of an open one, and of an open portal's surface voxels. */
	static constexpr float ClosedGlow = 0.16f;
	static constexpr float OpenGlow = 1.6f;
	static constexpr float FillGlow = 0.12f;

	/** Light of a portal: the trace of its world (ArtData PALETTES 5.3.3); exits have their own colors. */
	static FLinearColor GetColor(const FPortalSpec_AF& Spec)
	{
		if (Spec.Action == EPortalAction_AF::Return)
		{
			return FLinearColor(FColor(0x45, 0xD6, 0xD0));
		}
		if (Spec.Action == EPortalAction_AF::FinalRift)
		{
			// The Heart of the Rift: the pale gold of the Obelisk.
			return FLinearColor(FColor(0xF2, 0xE6, 0xC8));
		}
		if (Spec.Action == EPortalAction_AF::Deeper || Spec.Action == EPortalAction_AF::Resume || Spec.Action == EPortalAction_AF::ToAbyss)
		{
			return FLinearColor(FColor(0xC8, 0x6A, 0x32));
		}
		switch (Spec.World)
		{
		case EPortalWorld_AF::Mnemora:
			return FLinearColor(FColor(0x91, 0xB7, 0xE8));
		case EPortalWorld_AF::NarKael:
			return FLinearColor(FColor(0xC1, 0x3B, 0xFF));
		default:
			return FLinearColor(FColor(0xA9, 0xD6, 0x53));
		}
	}

	/** Name part of the portal's materials. */
	static const TCHAR* GetMaterialKey(const FPortalSpec_AF& Spec)
	{
		if (Spec.Action == EPortalAction_AF::Return)
		{
			return TEXT("Return");
		}
		if (Spec.Action == EPortalAction_AF::FinalRift)
		{
			return TEXT("Heart");
		}
		if (Spec.Action == EPortalAction_AF::Deeper || Spec.Action == EPortalAction_AF::Resume || Spec.Action == EPortalAction_AF::ToAbyss)
		{
			return TEXT("Deeper");
		}
		switch (Spec.World)
		{
		case EPortalWorld_AF::Mnemora:
			return TEXT("Mnemora");
		case EPortalWorld_AF::NarKael:
			return TEXT("NarKael");
		default:
			return TEXT("Eydora");
		}
	}
}

AAbyssPortal_AF::AAbyssPortal_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	Outline = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Outline"));
	Outline->SetupAttachment(RootComponent);
	Outline->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Outline->SetCanEverAffectNavigation(false);
	if (CubeMesh.Succeeded())
	{
		Outline->SetStaticMesh(CubeMesh.Object);
	}

	// The cylinder stands on its side, facing the same way as the portal.
	Surface = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Surface"));
	Surface->SetupAttachment(RootComponent);
	Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Surface->SetCanEverAffectNavigation(false);
	Surface->SetCastShadow(false);
	if (CubeMesh.Succeeded())
	{
		Surface->SetStaticMesh(CubeMesh.Object);
	}

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetMobility(EComponentMobility::Movable);
	Glow->SetCastShadows(false);

	Beacon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beacon"));
	Beacon->SetupAttachment(RootComponent);
	Beacon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Beacon->SetCanEverAffectNavigation(false);
	Beacon->SetCastShadow(false);
	Beacon->SetVisibility(false);
	if (CubeMesh.Succeeded())
	{
		Beacon->SetStaticMesh(CubeMesh.Object);
	}
}

void AAbyssPortal_AF::Setup(const FPortalSpec_AF& InSpec)
{
	Spec = InSpec;
	State = Spec.bActive ? EPortalState_AF::Active : EPortalState_AF::Silhouette;
}

void AAbyssPortal_AF::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		BuildLook();
	}
}

void AAbyssPortal_AF::OnRepSpec()
{
	BuildLook();
}

void AAbyssPortal_AF::BuildLook()
{
	if (bBuilt)
	{
		return;
	}
	bBuilt = true;

	const FVector Middle(0.0f, 0.0f, OutlineRadius + 150.0f);
	const TArray<FVector2D> Points = AbyssGenerator_AF::MakePortalOutline(Spec.Type, Spec.Seed);
	// A passed portal is broken (2026-11-09): pieces are gone, the rest hang askew or lie at its foot. Same on every machine.
	FRandomStream Damage(Spec.Seed + Spec.Site * 977 + 31);
	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		if (!AbyssGenerator_AF::HasOutlineSegment(Spec.Type, Spec.Seed, Index))
		{
			continue;
		}
		// The face of the portal looks along X, so its outline lies in the YZ plane.
		const FVector2D A = Points[Index] * OutlineRadius;
		const FVector2D B = Points[(Index + 1) % Points.Num()] * OutlineRadius;
		const FVector2D Along = B - A;
		FVector Place = Middle + FVector(0.0f, (A.X + B.X) * 0.5f, (A.Y + B.Y) * 0.5f);
		FRotator Turn = FRotationMatrix::MakeFromXY(FVector::ForwardVector, FVector(0.0f, Along.X, Along.Y)).Rotator();
		const FVector Scale(PortalLook_AF::OutlineThickness / 100.0f, (Along.Size() + PortalLook_AF::OutlineThickness) / 100.0f, PortalLook_AF::OutlineThickness / 100.0f);
		if (Spec.bSpent)
		{
			const float Roll = Damage.FRand();
			if (Roll < PortalLook_AF::BrokenShare)
			{
				continue;
			}
			if (Roll < PortalLook_AF::BrokenShare + 0.2f)
			{
				// Fallen: the piece lies on the ground in front of the portal.
				Place = FVector(Damage.FRandRange(60.0f, 500.0f), Place.Y * Damage.FRandRange(0.6f, 1.3f), PortalLook_AF::OutlineThickness * 0.5f);
				Turn = FRotator(0.0f, 90.0f + Damage.FRandRange(-40.0f, 40.0f), Damage.FRandRange(-8.0f, 8.0f));
			}
			else
			{
				// Still hanging, but knocked out of line.
				Place += FVector(Damage.FRandRange(-40.0f, 40.0f), Damage.FRandRange(-40.0f, 40.0f), Damage.FRandRange(-70.0f, 10.0f));
				Turn += FRotator(Damage.FRandRange(-12.0f, 12.0f), Damage.FRandRange(-10.0f, 10.0f), Damage.FRandRange(-14.0f, 14.0f));
			}
		}
		Outline->AddInstance(FTransform(Turn, Place, Scale));
	}

	const FString Key = PortalLook_AF::GetMaterialKey(Spec);
	const FString RingPath = FString::Printf(TEXT("/Game/Afterform/Materials/MI_Portal%s.MI_Portal%s"), *Key, *Key);
	UMaterialInterface* RingMaterial = LoadObject<UMaterialInterface>(nullptr, *RingPath);
	if (RingMaterial)
	{
		// A closed portal keeps its shape and a faint light of its world: it reads as a promise, not as an open door.
		UMaterialInstanceDynamic* RingGlow = UMaterialInstanceDynamic::Create(RingMaterial, this);
		// The dark void needs a clear outline of the world's color; a passed portal is only faintly lit.
		RingGlow->SetScalarParameterValue(TEXT("FlatGlow"), Spec.bActive ? PortalLook_AF::OpenGlow : PortalLook_AF::ClosedGlow);
		Outline->SetMaterial(0, RingGlow);
	}

	// A silhouette keeps only a dim hint of its world; an open portal has a surface and a strong light.
	const FLinearColor Color = PortalLook_AF::GetColor(Spec);
	Glow->SetRelativeLocation(Middle + FVector(500.0f, 0.0f, 0.0f));
	Glow->SetLightColor(Color);
	Glow->SetAttenuationRadius(Spec.bActive ? 3000.0f : 1400.0f);
	Glow->SetIntensity(Spec.bActive ? 6000.0f : Spec.bSpent ? 150.0f : 700.0f);

	// No pillars of light in the Abyss (owner, 2026-11-09, fourth round): its portals are found by looking, over the hills of the
	// field, and marked by the players themselves (APlayerController_AF portal marks). An exit of a dimension keeps its 400 m pillar.
	const bool bInAbyss = Spec.Action == EPortalAction_AF::Enter || TActorIterator<AAbyssDirector_AF>(GetWorld());
	if (!bInAbyss)
	{
		Beacon->SetVisibility(true);
		Beacon->SetRelativeLocation(FVector(0.0f, 0.0f, 20000.0f));
		Beacon->SetRelativeScale3D(FVector(1.6f, 1.6f, 400.0f));
		const FString BeamPath = FString::Printf(TEXT("/Game/Afterform/Materials/MI_Beam%s.MI_Beam%s"), *Key, *Key);
		if (UMaterialInterface* BeamMaterial = LoadObject<UMaterialInterface>(nullptr, *BeamPath))
		{
			Beacon->SetMaterial(0, BeamMaterial);
		}
	}

	Surface->SetVisibility(Spec.bActive);
	if (Spec.bActive)
	{
		// Voxels of the surface fill exactly the inside of the outline, so the color never spills past a star's points.
		TArray<FVector2D> Inside;
		for (const FVector2D& Point : Points)
		{
			Inside.Add(Point * OutlineRadius * PortalLook_AF::SurfaceInset);
		}
		const float Step = PortalLook_AF::SurfaceVoxel;
		const int32 Reach = FMath::CeilToInt(OutlineRadius * 1.3f / Step);
		FRandomStream Ripple(Spec.Seed + 7);
		TArray<FTransform> Voxels;
		for (int32 Row = -Reach; Row <= Reach; ++Row)
		{
			for (int32 Column = -Reach; Column <= Reach; ++Column)
			{
				const FVector2D Cell(Column * Step, Row * Step);
				if (PortalLook_AF::IsInside(Inside, Cell))
				{
					// A slight depth step per voxel: the surface reads as voxels, not as glass.
					const FVector Place = Middle + FVector(Ripple.FRandRange(-6.0f, 6.0f), Cell.X, Cell.Y);
					Voxels.Add(FTransform(FRotator::ZeroRotator, Place, FVector(0.06f, Step / 100.0f, Step / 100.0f)));
				}
			}
		}
		Surface->AddInstances(Voxels, false);
		// The voxels glow softly in the world's color, dimmer than the outline: the shape reads first, the color second.
		if (RingMaterial)
		{
			UMaterialInstanceDynamic* Fill = UMaterialInstanceDynamic::Create(RingMaterial, this);
			Fill->SetScalarParameterValue(TEXT("FlatGlow"), PortalLook_AF::FillGlow);
			Surface->SetMaterial(0, Fill);
		}
	}
}

FLinearColor AAbyssPortal_AF::GetLightColor() const
{
	return PortalLook_AF::GetColor(Spec);
}

void AAbyssPortal_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority())
	{
		UpdateCharge(DeltaSeconds);
	}

	// The charge shows on the portal itself: the light swells, the card only repeats it.
	if (Spec.bActive)
	{
		// A calm swell, never a flash (owner, 2026-11-09).
		Glow->SetIntensity(FMath::Lerp(6000.0f, 11000.0f, Charge));
	}
}

void AAbyssPortal_AF::UpdateCharge(float DeltaSeconds)
{
	if (State != EPortalState_AF::Active && State != EPortalState_AF::Charging)
	{
		return;
	}
	AGameMode_AF* GameMode = GetWorld()->GetAuthGameMode<AGameMode_AF>();
	if (!GameMode)
	{
		return;
	}

	const TArray<AHeroCharacter_AF*> Heroes = GameMode->GetAllHeroes();
	int32 Living = 0;
	int32 Holding = 0;
	for (const AHeroCharacter_AF* Hero : Heroes)
	{
		if (Hero && Hero->IsAlive())
		{
			++Living;
			bool bHolds = Hero->IsInteractHeld();
#if WITH_DEV_AUTOMATION_TESTS
			bHolds |= bHeldByTest;
#endif
			Holding += bHolds && FVector::Dist2D(Hero->GetActorLocation(), GetActorLocation()) <= UseRadius ? 1 : 0;
		}
	}

	if (Holding * 2 <= Living)
	{
		// Letting go loses the charge at the same pace: a choice can still change.
		Charge = FMath::Max(Charge - DeltaSeconds / ChargeTime, 0.0f);
		State = Charge > 0.0f ? EPortalState_AF::Charging : EPortalState_AF::Active;
		return;
	}

	State = EPortalState_AF::Charging;
	Charge = FMath::Min(Charge + DeltaSeconds / ChargeTime, 1.0f);
	if (Charge >= 1.0f)
	{
		State = EPortalState_AF::Transition;
		URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
		if (Spec.Action == EPortalAction_AF::Return)
		{
			if (Run)
			{
				Run->FinishAttempt(Run->GetRun().bCulminationDone ? EAttemptOutcome_AF::Victory : EAttemptOutcome_AF::Returned);
			}
			GameMode->BeginReturnHome();
		}
		else if (Spec.Action == EPortalAction_AF::Resume)
		{
			GameMode->BeginResume();
		}
		else if (Spec.Action == EPortalAction_AF::FinalRift)
		{
			GameMode->BeginFinale();
		}
		else if (Spec.Action == EPortalAction_AF::ToAbyss)
		{
			// Back to the Abyss (owner, 2026-11-09): the file learns of it now, so a crash resumes there.
			if (Run)
			{
				Run->NoteBackInAbyss();
				Run->Checkpoint(Heroes);
			}
			GameMode->BeginPortalTravel(AbyssGenerator_AF::AbyssMap);
		}
		else
		{
			// A portal cannot be taken back (GDD 23.14.1): the file learns of it now, not at the end of the transition.
			if (Run)
			{
				Run->EnterPortal(Spec);
				Run->Checkpoint(Heroes);
			}
			GameMode->BeginPortalTravel(AbyssGenerator_AF::GetDimensionMap(Spec.Dimension));
		}
	}
}

void AAbyssPortal_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AAbyssPortal_AF, Spec);
	DOREPLIFETIME(AAbyssPortal_AF, State);
	DOREPLIFETIME(AAbyssPortal_AF, Charge);
	DOREPLIFETIME(AAbyssPortal_AF, TeamMarks);
}

void AAbyssPortal_AF::SetTeamMark(int32 PlayerId, bool bMarked)
{
	if (bMarked)
	{
		TeamMarks.AddUnique(PlayerId);
	}
	else
	{
		TeamMarks.Remove(PlayerId);
	}
}
