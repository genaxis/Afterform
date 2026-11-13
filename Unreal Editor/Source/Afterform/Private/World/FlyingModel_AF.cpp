#include "World/FlyingModel_AF.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"

AFlyingModel_AF::AFlyingModel_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(false);

	ModelMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ModelMesh"));
	RootComponent = ModelMesh;
	ModelMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ModelMesh->SetCanEverAffectNavigation(false);
}

void AFlyingModel_AF::Configure(UStaticMesh* InModel, const FVector& InStart, const FVector& InEnd, float InDuration, float InArcHeight, float InScale)
{
	Model = InModel;
	Start = InStart;
	End = InEnd;
	Duration = FMath::Max(InDuration, 0.05f);
	ArcHeight = InArcHeight;
	ModelScale = InScale;
}

void AFlyingModel_AF::BeginPlay()
{
	Super::BeginPlay();
	ModelMesh->SetStaticMesh(Model);
	ModelMesh->SetWorldScale3D(FVector(ModelScale));
	PlaceAt(0.0f);
	SetLifeSpan(Duration + 0.1f);
}

void AFlyingModel_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Elapsed += DeltaSeconds;
	PlaceAt(FMath::Clamp(Elapsed / Duration, 0.0f, 1.0f));
}

void AFlyingModel_AF::PlaceAt(float Alpha)
{
	// A parabola over the straight line: highest (ArcHeight) in the middle.
	auto PointAt = [this](float T) { return FMath::Lerp(Start, End, T) + FVector(0.0f, 0.0f, ArcHeight * 4.0f * T * (1.0f - T)); };
	const FVector Here = PointAt(Alpha);
	// The way it flies here: from a moment before to a moment after.
	const FVector Direction = (PointAt(FMath::Min(Alpha + 0.02f, 1.0f)) - PointAt(FMath::Max(Alpha - 0.02f, 0.0f))).GetSafeNormal();
	// The model's front is -Y: turn it a quarter so -Y lies along the flight.
	const FRotator Facing = (Direction.IsNearlyZero() ? (End - Start).GetSafeNormal() : Direction).Rotation();
	// Gear with a length has it along +X since 2026-11-12 (the rule of Utilities/VoxToFbx.py): such a model flies point first as it is.
	const UStaticMeshComponent* Shown = FindComponentByClass<UStaticMeshComponent>();
	const FVector Size = Shown && Shown->GetStaticMesh() ? Shown->GetStaticMesh()->GetBoundingBox().GetSize() : FVector::ZeroVector;
	const bool bLongAlongX = Size.X > Size.Y * 1.5f && Size.X > Size.Z * 1.5f;
	SetActorLocationAndRotation(Here, Facing + FRotator(0.0f, bLongAlongX ? 0.0f : 90.0f, 0.0f));
}

void AFlyingModel_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AFlyingModel_AF, Model, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AFlyingModel_AF, Start, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AFlyingModel_AF, End, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AFlyingModel_AF, Duration, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AFlyingModel_AF, ArcHeight, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AFlyingModel_AF, ModelScale, COND_InitialOnly);
}
