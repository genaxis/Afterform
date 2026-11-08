#include "World/ELAbyssPortal.h"

#include "Characters/ELHeroCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/ELGameMode.h"
#include "Core/ELRunSubsystem.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "World/ELAbyssGenerator.h"

namespace ELPortalLook
{
	/** Thickness of the outline in cm: it reads from the far side of the Abyss. */
	static constexpr float OutlineThickness = 110.0f;

	/** Glow of a closed outline; an open one has 0.9. */
	static constexpr float ClosedGlow = 0.16f;

	/** Light of a portal: the trace of its world (ArtData PALETTES 5.3.3); exits have their own colors. */
	static FLinearColor GetColor(const FELPortalSpec& Spec)
	{
		if (Spec.Action == EELPortalAction::Return)
		{
			return FLinearColor(FColor(0x45, 0xD6, 0xD0));
		}
		if (Spec.Action == EELPortalAction::FinalRift)
		{
			// The Heart of the Rift: the pale gold of the Obelisk.
			return FLinearColor(FColor(0xF2, 0xE6, 0xC8));
		}
		if (Spec.Action == EELPortalAction::Deeper || Spec.Action == EELPortalAction::Resume)
		{
			return FLinearColor(FColor(0xC8, 0x6A, 0x32));
		}
		switch (Spec.World)
		{
		case EELPortalWorld::Mnemora:
			return FLinearColor(FColor(0x91, 0xB7, 0xE8));
		case EELPortalWorld::NarKael:
			return FLinearColor(FColor(0xC1, 0x3B, 0xFF));
		default:
			return FLinearColor(FColor(0xA9, 0xD6, 0x53));
		}
	}

	/** Name part of the portal's materials. */
	static const TCHAR* GetMaterialKey(const FELPortalSpec& Spec)
	{
		if (Spec.Action == EELPortalAction::Return)
		{
			return TEXT("Return");
		}
		if (Spec.Action == EELPortalAction::FinalRift)
		{
			return TEXT("Heart");
		}
		if (Spec.Action == EELPortalAction::Deeper || Spec.Action == EELPortalAction::Resume)
		{
			return TEXT("Deeper");
		}
		switch (Spec.World)
		{
		case EELPortalWorld::Mnemora:
			return TEXT("Mnemora");
		case EELPortalWorld::NarKael:
			return TEXT("NarKael");
		default:
			return TEXT("Eydora");
		}
	}
}

AELAbyssPortal::AELAbyssPortal()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	Outline = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Outline"));
	Outline->SetupAttachment(RootComponent);
	Outline->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Outline->SetCanEverAffectNavigation(false);
	if (CubeMesh.Succeeded())
	{
		Outline->SetStaticMesh(CubeMesh.Object);
	}

	// The cylinder stands on its side, facing the same way as the portal.
	Surface = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Surface"));
	Surface->SetupAttachment(RootComponent);
	Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Surface->SetCanEverAffectNavigation(false);
	Surface->SetCastShadow(false);
	Surface->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	if (CylinderMesh.Succeeded())
	{
		Surface->SetStaticMesh(CylinderMesh.Object);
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

void AELAbyssPortal::Setup(const FELPortalSpec& InSpec)
{
	Spec = InSpec;
	State = Spec.bActive ? EELPortalState::Active : EELPortalState::Silhouette;
}

void AELAbyssPortal::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		BuildLook();
	}
}

void AELAbyssPortal::OnRepSpec()
{
	BuildLook();
}

void AELAbyssPortal::BuildLook()
{
	if (bBuilt)
	{
		return;
	}
	bBuilt = true;

	const FVector Middle(0.0f, 0.0f, OutlineRadius + 150.0f);
	const TArray<FVector2D> Points = ELAbyssGenerator::MakePortalOutline(Spec.Type, Spec.Seed);
	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		if (!ELAbyssGenerator::HasOutlineSegment(Spec.Type, Spec.Seed, Index))
		{
			continue;
		}
		// The face of the portal looks along X, so its outline lies in the YZ plane.
		const FVector2D A = Points[Index] * OutlineRadius;
		const FVector2D B = Points[(Index + 1) % Points.Num()] * OutlineRadius;
		const FVector2D Along = B - A;
		const FVector Place = Middle + FVector(0.0f, (A.X + B.X) * 0.5f, (A.Y + B.Y) * 0.5f);
		const FRotator Turn = FRotationMatrix::MakeFromXY(FVector::ForwardVector, FVector(0.0f, Along.X, Along.Y)).Rotator();
		const FVector Scale(ELPortalLook::OutlineThickness / 100.0f, (Along.Size() + ELPortalLook::OutlineThickness) / 100.0f, ELPortalLook::OutlineThickness / 100.0f);
		Outline->AddInstance(FTransform(Turn, Place, Scale));
	}

	const FString Key = ELPortalLook::GetMaterialKey(Spec);
	const FString RingPath = FString::Printf(TEXT("/Game/Afterform/Materials/MI_ELPortal%s.MI_ELPortal%s"), *Key, *Key);
	if (UMaterialInterface* RingMaterial = LoadObject<UMaterialInterface>(nullptr, *RingPath))
	{
		// A closed portal keeps its shape and a faint light of its world: it reads as a promise, not as an open door.
		UMaterialInstanceDynamic* RingGlow = UMaterialInstanceDynamic::Create(RingMaterial, this);
		RingGlow->SetScalarParameterValue(TEXT("FlatGlow"), Spec.bActive ? 0.9f : ELPortalLook::ClosedGlow);
		Outline->SetMaterial(0, RingGlow);
	}

	// A silhouette keeps only a dim hint of its world; an open portal has a surface and a strong light.
	const FLinearColor Color = ELPortalLook::GetColor(Spec);
	Glow->SetRelativeLocation(Middle + FVector(500.0f, 0.0f, 0.0f));
	Glow->SetLightColor(Color);
	Glow->SetAttenuationRadius(Spec.bActive ? 3600.0f : 1800.0f);
	Glow->SetIntensity(Spec.bActive ? 9000.0f : 900.0f);

	if (Spec.Action != EELPortalAction::Enter)
	{
		// 400 m of light: it stands over everything in a dimension.
		Beacon->SetVisibility(true);
		Beacon->SetRelativeLocation(FVector(0.0f, 0.0f, 20000.0f));
		Beacon->SetRelativeScale3D(FVector(1.6f, 1.6f, 400.0f));
		const FString BeamPath = FString::Printf(TEXT("/Game/Afterform/Materials/MI_ELBeam%s.MI_ELBeam%s"), *Key, *Key);
		if (UMaterialInterface* BeamMaterial = LoadObject<UMaterialInterface>(nullptr, *BeamPath))
		{
			Beacon->SetMaterial(0, BeamMaterial);
		}
	}

	Surface->SetVisibility(Spec.bActive);
	if (Spec.bActive)
	{
		const float Diameter = OutlineRadius * 1.9f / 100.0f;
		Surface->SetRelativeLocation(Middle);
		Surface->SetRelativeScale3D(FVector(Diameter, Diameter, 0.04f));
		const FString SurfacePath = FString::Printf(TEXT("/Game/Afterform/Materials/MI_ELPortalSurface%s.MI_ELPortalSurface%s"), *Key, *Key);
		if (UMaterialInterface* SurfaceMaterial = LoadObject<UMaterialInterface>(nullptr, *SurfacePath))
		{
			Surface->SetMaterial(0, SurfaceMaterial);
		}
	}
}

void AELAbyssPortal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority())
	{
		UpdateCharge(DeltaSeconds);
	}

	// The charge shows on the portal itself: the light swells, the card only repeats it.
	if (Spec.bActive)
	{
		Glow->SetIntensity(FMath::Lerp(9000.0f, 42000.0f, Charge));
	}
}

void AELAbyssPortal::UpdateCharge(float DeltaSeconds)
{
	if (State != EELPortalState::Active && State != EELPortalState::Charging)
	{
		return;
	}
	AELGameMode* GameMode = GetWorld()->GetAuthGameMode<AELGameMode>();
	if (!GameMode)
	{
		return;
	}

	const TArray<AELHeroCharacter*> Heroes = GameMode->GetAllHeroes();
	int32 Living = 0;
	int32 Holding = 0;
	for (const AELHeroCharacter* Hero : Heroes)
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
		State = Charge > 0.0f ? EELPortalState::Charging : EELPortalState::Active;
		return;
	}

	State = EELPortalState::Charging;
	Charge = FMath::Min(Charge + DeltaSeconds / ChargeTime, 1.0f);
	if (Charge >= 1.0f)
	{
		State = EELPortalState::Transition;
		UELRunSubsystem* Run = UELRunSubsystem::Get(this);
		if (Spec.Action == EELPortalAction::Return)
		{
			if (Run)
			{
				Run->FinishAttempt(Run->GetRun().bCulminationDone ? EELAttemptOutcome::Victory : EELAttemptOutcome::Returned);
			}
			GameMode->BeginReturnHome();
		}
		else if (Spec.Action == EELPortalAction::Resume)
		{
			GameMode->BeginResume();
		}
		else if (Spec.Action == EELPortalAction::FinalRift)
		{
			GameMode->BeginFinale();
		}
		else
		{
			// A portal cannot be taken back (GDD 23.14.1): the file learns of it now, not at the end of the transition.
			if (Run)
			{
				Run->EnterPortal(Spec);
				Run->Checkpoint(Heroes);
			}
			GameMode->BeginPortalTravel(ELAbyssGenerator::GetDimensionMap(Spec.Dimension));
		}
	}
}

void AELAbyssPortal::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AELAbyssPortal, Spec);
	DOREPLIFETIME(AELAbyssPortal, State);
	DOREPLIFETIME(AELAbyssPortal, Charge);
}
