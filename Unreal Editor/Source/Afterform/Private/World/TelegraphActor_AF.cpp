#include "World/TelegraphActor_AF.h"

#include "Characters/EnemyCharacter_AF.h"
#include "Components/StaticMeshComponent.h"
#include "Core/AudioSubsystem_AF.h"
#include "Core/DebugSubsystem_AF.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"

namespace TelegraphStyle_AF
{
	/** Height of the marker above the ground, to avoid flickering with the floor. */
	static constexpr float GroundOffset = 2.0f;

	/** Engine basic shapes are 100 cm wide. */
	static constexpr float ShapeUnit = 100.0f;

	/** The danger area: its edge stays bright on any ground (GDD 5.12), physical danger #FF5A32 (ArtData, TELEGRAPHS). */
	static const FLinearColor OutlineColor(1.0f, 0.1f, 0.03f);

	/** Bright fill: the timing. Enemy danger is always brighter than allied effects (GDD 14.9). */
	static const FLinearColor FillColor(1.0f, 0.18f, 0.04f);

	/** A false silhouette's warning: pale mirage violet, never as bright as real danger. */
	static const FLinearColor FalseOutlineColor(0.16f, 0.1f, 0.22f);
	static const FLinearColor FalseFillColor(0.42f, 0.3f, 0.55f);

	/** Safe islands of a mirage field: cold cyan (GDD 5: Silicon Terraces), drawn above the danger. */
	static const FLinearColor IslandOutlineColor(0.2f, 0.9f, 1.0f);
	static const FLinearColor IslandFillColor(0.04f, 0.22f, 0.26f);

	/** Width of the bright edge in cm: the same on a small circle and on a whole arena (6 voxels at the game's scale). */
	static constexpr float EdgeWidth = 60.0f;

	/** How much of the ground shows through: the area, the growing fill, and the dark floor of an island. */
	static constexpr float AreaOpacity = 0.16f;
	static constexpr float FillOpacity = 0.45f;
	static constexpr float IslandFillOpacity = 0.6f;

	/** The edge is drawn this much brighter than its color, to clear the 35% of GDD 5.12 in grayscale. */
	static constexpr float RealEdgeBrightness = 3.0f;
	static constexpr float QuietEdgeBrightness = 1.6f;

	/** A boss telegraph this long or longer counts as a big one and ducks the sound mix (GDD 24.3); GDD 5.8: boss windups start at 1.3 s. */
	static constexpr float BigBossTelegraphTime = 1.0f;

	/** Islands sit this much higher than other markers, so the field under them does not hide them. */
	static constexpr float IslandLift = 4.0f;
}

ATelegraphActor_AF::ATelegraphActor_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(false);
	// Three times human scale: a warning must reach a guest as far as its attacker does (see ACharacterBase_AF).
	SetNetCullDistanceSquared(FMath::Square(45000.0f));

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	OutlineMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OutlineMesh"));
	OutlineMesh->SetupAttachment(Root);
	OutlineMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OutlineMesh->SetCastShadow(false);

	FillMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FillMesh"));
	FillMesh->SetupAttachment(Root);
	FillMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FillMesh->SetCastShadow(false);

}

void ATelegraphActor_AF::Configure(ETelegraphShape_AF InShape, float InSize, float InReach, float InDuration, ETelegraphStyle_AF InStyle)
{
	Shape = InShape;
	Size = FMath::Max(InSize, 10.0f);
	Reach = FMath::Max(InReach, 0.0f);
	Duration = FMath::Max(InDuration, 0.05f);
	Style = InStyle;
}

FVector ATelegraphActor_AF::GetAreaCenter() const
{
	// A circle sits Reach ahead of the actor; a line runs from it forward over Reach.
	const float Ahead = Shape == ETelegraphShape_AF::Circle ? Reach : Reach * 0.5f;
	return GetActorLocation() + GetActorForwardVector() * Ahead;
}

bool ATelegraphActor_AF::IsInsideArea(const FVector& WorldLocation, float ExtraRadius) const
{
	// Work in the telegraph's local space: X forward, Y right.
	const FVector Local = GetActorTransform().InverseTransformPosition(WorldLocation);
	if (Shape == ETelegraphShape_AF::Circle)
	{
		return FVector2D(Local.X - Reach, Local.Y).Size() <= Size + ExtraRadius;
	}

	return Local.X >= -ExtraRadius && Local.X <= Reach + ExtraRadius && FMath::Abs(Local.Y) <= Size + ExtraRadius;
}

void ATelegraphActor_AF::BeginPlay()
{
	Super::BeginPlay();

	static const TCHAR* CylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	static const TCHAR* CubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Shape == ETelegraphShape_AF::Circle ? CylinderPath : CubePath);
	OutlineMesh->SetStaticMesh(Mesh);
	FillMesh->SetStaticMesh(Mesh);

	// Loaded here, not in the constructor: a material found by a constructor stays locked and Utilities/CreateMaterials.py cannot rebuild it.
	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Afterform/Materials/M_Telegraph.M_Telegraph")))
	{
		const bool bIsland = Style == ETelegraphStyle_AF::SafeIsland || Style == ETelegraphStyle_AF::FalseIsland;
		const bool bFalse = Style == ETelegraphStyle_AF::FalseDanger;
		const FLinearColor EdgeColor = bIsland ? TelegraphStyle_AF::IslandOutlineColor : bFalse ? TelegraphStyle_AF::FalseOutlineColor : TelegraphStyle_AF::OutlineColor;
		const bool bCircle = Shape == ETelegraphShape_AF::Circle;
		OutlineMaterial = UMaterialInstanceDynamic::Create(Material, this);
		OutlineMaterial->SetVectorParameterValue(TEXT("Color"), EdgeColor);
		OutlineMaterial->SetVectorParameterValue(TEXT("EdgeColor"), EdgeColor);
		OutlineMaterial->SetScalarParameterValue(TEXT("Brightness"), bIsland || !bFalse ? TelegraphStyle_AF::RealEdgeBrightness : TelegraphStyle_AF::QuietEdgeBrightness);
		OutlineMaterial->SetScalarParameterValue(TEXT("FillOpacity"), TelegraphStyle_AF::AreaOpacity);
		OutlineMaterial->SetScalarParameterValue(TEXT("EdgeWidth"), TelegraphStyle_AF::EdgeWidth);
		OutlineMaterial->SetScalarParameterValue(TEXT("Round"), bCircle ? 1.0f : 0.0f);
		OutlineMaterial->SetScalarParameterValue(TEXT("HalfX"), bCircle ? Size : Reach * 0.5f);
		OutlineMaterial->SetScalarParameterValue(TEXT("HalfY"), Size);
		OutlineMesh->SetMaterial(0, OutlineMaterial);

		// The fill has no edge of its own (a width below zero): it only shows how much time is left.
		FillMaterial = UMaterialInstanceDynamic::Create(Material, this);
		FillMaterial->SetVectorParameterValue(TEXT("Color"), bIsland ? TelegraphStyle_AF::IslandFillColor : bFalse ? TelegraphStyle_AF::FalseFillColor : TelegraphStyle_AF::FillColor);
		FillMaterial->SetScalarParameterValue(TEXT("Brightness"), 1.0f);
		FillMaterial->SetScalarParameterValue(TEXT("FillOpacity"), bIsland ? TelegraphStyle_AF::IslandFillOpacity : TelegraphStyle_AF::FillOpacity);
		FillMaterial->SetScalarParameterValue(TEXT("EdgeWidth"), -1.0f);
		FillMesh->SetMaterial(0, FillMaterial);
	}

	UpdateMeshes(0.0f);
	SetLifeSpan(Duration + 0.5f);

	// A mirage's false warning is no reason to duck anything.
	const AEnemyCharacter_AF* Enemy = Cast<AEnemyCharacter_AF>(GetOwner());
	const bool bBig = Enemy && Enemy->IsBoss() && Duration >= TelegraphStyle_AF::BigBossTelegraphTime && Style == ETelegraphStyle_AF::Danger;
	UAudioSubsystem_AF* Audio = bBig ? UAudioSubsystem_AF::Get(this) : nullptr;
	if (Audio)
	{
		Audio->NoteBossTelegraph(true);
		bHoldsBossMix = true;
	}
}

void ATelegraphActor_AF::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bHoldsBossMix)
	{
		if (UAudioSubsystem_AF* Audio = UAudioSubsystem_AF::Get(this))
		{
			Audio->NoteBossTelegraph(false);
		}
		bHoldsBossMix = false;
	}
	Super::EndPlay(EndPlayReason);
}

void ATelegraphActor_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Elapsed += DeltaSeconds;
	UpdateMeshes(FMath::Clamp(Elapsed / Duration, 0.0f, 1.0f));

	// Debug: telegraphs can be hidden on this machine (the hit area does not change: only the drawing).
	SetActorHiddenInGame(!UDebugSubsystem_AF::AreEnemyTelegraphsShown(this));

	// Mirages flicker (a false warning, a false island); real danger and the true island stay steady.
	if (Style == ETelegraphStyle_AF::FalseDanger || Style == ETelegraphStyle_AF::FalseIsland)
	{
		OutlineMesh->SetVisibility(FMath::Fmod(Elapsed * 6.0f, 1.0f) < 0.6f);
	}
}

void ATelegraphActor_AF::UpdateMeshes(float FillAlpha)
{
	const float Thin = 0.02f;
	if (Shape == ETelegraphShape_AF::Circle)
	{
		// An island is a ring over the field: its fill only darkens the ground inside it, it does not grow.
		const bool bIsland = Style == ETelegraphStyle_AF::SafeIsland || Style == ETelegraphStyle_AF::FalseIsland;
		const float Lift = bIsland ? TelegraphStyle_AF::IslandLift : 0.0f;
		const float Diameter = Size * 2.0f / TelegraphStyle_AF::ShapeUnit;
		OutlineMesh->SetRelativeLocation(FVector(Reach, 0.0f, TelegraphStyle_AF::GroundOffset + Lift));
		OutlineMesh->SetRelativeScale3D(FVector(Diameter, Diameter, Thin));

		const float FillDiameter = bIsland ? Diameter * 0.86f : FMath::Max(Diameter * FillAlpha, 0.01f);
		FillMesh->SetRelativeLocation(FVector(Reach, 0.0f, TelegraphStyle_AF::GroundOffset + 1.0f + Lift));
		FillMesh->SetRelativeScale3D(FVector(FillDiameter, FillDiameter, Thin));
	}
	else
	{
		const float Length = Reach / TelegraphStyle_AF::ShapeUnit;
		const float Width = Size * 2.0f / TelegraphStyle_AF::ShapeUnit;
		OutlineMesh->SetRelativeLocation(FVector(Reach * 0.5f, 0.0f, TelegraphStyle_AF::GroundOffset));
		OutlineMesh->SetRelativeScale3D(FVector(Length, Width, Thin));

		// The fill runs from the enemy to the far end.
		const float FillLength = FMath::Max(Reach * FillAlpha, 1.0f);
		FillMesh->SetRelativeLocation(FVector(FillLength * 0.5f, 0.0f, TelegraphStyle_AF::GroundOffset + 1.0f));
		FillMesh->SetRelativeScale3D(FVector(FillLength / TelegraphStyle_AF::ShapeUnit, Width, Thin));
	}
}

void ATelegraphActor_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ATelegraphActor_AF, Shape, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ATelegraphActor_AF, Size, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ATelegraphActor_AF, Reach, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ATelegraphActor_AF, Duration, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ATelegraphActor_AF, Style, COND_InitialOnly);
}
