#include "World/VoidMist_AF.h"

#include "Components/ExponentialHeightFogComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "World/AbyssDirector_AF.h"
#include "World/FallZone_AF.h"

/** Setting of the menu (Graphics): the layers of mist under the maps. Off on a weak computer: see-through layers the size of the sky are costly. */
static TAutoConsoleVariable<int32> CVarMist_AF(TEXT("Afterform.Mist"), 1, TEXT("The layers of mist under the maps: 1 on, 0 off."));

namespace VoidMist_AF
{
	/** The material of the layers (Utilities/WorldLook.py). */
	static const TCHAR* MaterialPath = TEXT("/Game/Afterform/Materials/M_VoidMist.M_VoidMist");

	/** The engine's flat square, 100 cm a side, and how many times wider a layer is: 12 km, past any view. */
	static const TCHAR* PlanePath = TEXT("/Engine/BasicShapes/Plane.Plane");
	static constexpr float PlaneScale = 12000.0f;

	/** The top of the mist stands this far over the top of the map's fall zone (cm). */
	static constexpr float OverFallZone = 120.0f;

	/** In the Abyss: under the bottoms of its lowest blocks (cm); at -46 m it lay among the blocks, too high (owner, 2026-11-12). */
	static constexpr float AbyssLevel = -9500.0f;

	/** The color of a mist where the map has no fog. */
	static const FLinearColor PlainColor(0.045f, 0.055f, 0.075f);
}

AVoidMist_AF::AVoidMist_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

AVoidMist_AF* AVoidMist_AF::EnsureFor(UWorld* World)
{
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return nullptr;
	}
	for (TActorIterator<AVoidMist_AF> It(World); It; ++It)
	{
		return *It;
	}
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<AVoidMist_AF>(AVoidMist_AF::StaticClass(), FTransform::Identity, Parameters);
}

void AVoidMist_AF::BeginPlay()
{
	Super::BeginPlay();
	Build();
}

void AVoidMist_AF::SetLevel(float TopHeight)
{
	Level = TopHeight;
	bHasLevel = true;
	if (bBuilt)
	{
		SetActorLocation(FVector(GetActorLocation().X, GetActorLocation().Y, Level));
		// Tick shows the layers: it also knows the setting of the menu.
	}
}

void AVoidMist_AF::Build()
{
	bBuilt = true;
	UWorld* World = GetWorld();

	// Where: what the place says, else just over the highest fall zone of the map. A map with neither has no mist.
	if (!bHasLevel && TActorIterator<AAbyssDirector_AF>(World))
	{
		// The Abyss has its own level: its fall zone lies far deeper than its land.
		Level = VoidMist_AF::AbyssLevel;
		bHasLevel = true;
	}
	else if (!bHasLevel)
	{
		for (TActorIterator<AFallZone_AF> It(World); It; ++It)
		{
			FVector Origin;
			FVector Extent;
			It->GetActorBounds(false, Origin, Extent, true);
			const float Top = Origin.Z + Extent.Z + VoidMist_AF::OverFallZone;
			Level = bHasLevel ? FMath::Max(Level, Top) : Top;
			bHasLevel = true;
		}
	}

	// Which color: the map's fog, lifted to the mist's brightness.
	FLinearColor Color = VoidMist_AF::PlainColor;
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
	{
		if (const UExponentialHeightFogComponent* Fog = It->GetComponent())
		{
			const FLinearColor Glow = Fog->FogInscatteringLuminance;
			const float Strongest = FMath::Max3(Glow.R, Glow.G, Glow.B);
			if (Strongest > KINDA_SMALL_NUMBER)
			{
				// The hue of the fog at the mist's own brightness, pulled a little toward grey so it never glows.
				const FLinearColor Hue = Glow / Strongest;
				Color = FMath::Lerp(Hue, FLinearColor(0.6f, 0.6f, 0.6f), 0.35f) * Brightness;
			}
		}
		break;
	}

	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, VoidMist_AF::PlanePath);
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, VoidMist_AF::MaterialPath);
	if (!Plane || !Material)
	{
		return;
	}
	for (int32 Index = 0; Index < LayerCount; ++Index)
	{
		// From the top down: thin and full of holes above, thicker below, closed at the bottom.
		const float Depth = LayerCount > 1 ? float(Index) / float(LayerCount - 1) : 1.0f;
		UStaticMeshComponent* Layer = NewObject<UStaticMeshComponent>(this);
		Layer->SetStaticMesh(Plane);
		Layer->SetMobility(EComponentMobility::Movable);
		Layer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Layer->SetCastShadow(false);
		Layer->SetCanEverAffectNavigation(false);
		Layer->SetupAttachment(RootComponent);
		Layer->SetRelativeLocation(FVector(0.0f, 0.0f, -Index * LayerGap));
		Layer->SetRelativeScale3D(FVector(VoidMist_AF::PlaneScale, VoidMist_AF::PlaneScale, 1.0f));
		// Lower layers are drawn first, so the upper ones lie over them when seen from above.
		Layer->SetTranslucentSortPriority(-Index);
		Layer->RegisterComponent();
		UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Material, this);
		Dynamic->SetVectorParameterValue(TEXT("Color"), Color * FMath::Lerp(1.0f, 0.55f, Depth));
		Dynamic->SetScalarParameterValue(TEXT("Opacity"), FMath::Lerp(0.34f, 1.0f, Depth));
		Dynamic->SetScalarParameterValue(TEXT("Thin"), FMath::Square(Depth));
		Dynamic->SetScalarParameterValue(TEXT("Seed"), float(Index + 1));
		Dynamic->SetScalarParameterValue(TEXT("Cell"), CellSize * (1.0f + 0.35f * Index));
		Layer->SetMaterial(0, Dynamic);
		Layer->SetVisibility(false);
		MistLayers.Add(Layer);
		LayerMaterials.Add(Dynamic);
	}
	SetActorLocation(FVector(0.0f, 0.0f, Level));
}

void AVoidMist_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// The setting of the menu shows or hides the layers at once.
	const bool bShown = bHasLevel && CVarMist_AF.GetValueOnGameThread() != 0;
	if (bShown != bLayersShown)
	{
		bLayersShown = bShown;
		for (UStaticMeshComponent* Layer : MistLayers)
		{
			Layer->SetVisibility(bShown);
		}
	}

	// The sea has no edge: it stays under the camera (its cells are fixed in the world, so it does not seem to move).
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (bHasLevel && Player && Player->PlayerCameraManager)
	{
		const FVector Camera = Player->PlayerCameraManager->GetCameraLocation();
		SetActorLocation(FVector(Camera.X, Camera.Y, Level));
	}
}
