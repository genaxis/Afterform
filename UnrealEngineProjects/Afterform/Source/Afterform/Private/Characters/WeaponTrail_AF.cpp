#include "Characters/WeaponTrail_AF.h"

#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace TrailLook_AF
{
	/** The engine cube is 100 cm wide. */
	static constexpr float CubeUnit = 100.0f;

	/** Each strip is two boxes along the blade, so the inner part (slow) is narrower than the outer (fast). */
	static constexpr int32 PiecesPerStrip = 2;

	/** The trail of the swing material, and the plain one when it is missing. */
	static const TCHAR* MaterialPath = TEXT("/Game/Afterform/Materials/M_Trail.M_Trail");
}

UWeaponTrail_AF::UWeaponTrail_AF()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetUsingAbsoluteLocation(true);
	SetUsingAbsoluteRotation(true);
	SetUsingAbsoluteScale(true);
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCanEverAffectNavigation(false);
	SetCastShadow(false);
	NumCustomDataFloats = 1;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		SetStaticMesh(CubeMesh.Object);
	}
}

void UWeaponTrail_AF::Begin(const FLinearColor& Color)
{
	bHasLast = false;
	if (!TrailMaterial)
	{
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TrailLook_AF::MaterialPath))
		{
			TrailMaterial = UMaterialInstanceDynamic::Create(Base, this);
			SetMaterial(0, TrailMaterial);
		}
	}
	if (TrailMaterial)
	{
		TrailMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	}
}

void UWeaponTrail_AF::AddSample(const FVector& Base, const FVector& Tip)
{
	// A blade that did not move makes no strip (a still hold of a pose).
	if (bHasLast && (FVector::DistSquared(Tip, LastTip) > FMath::Square(2.0f) || FVector::DistSquared(Base, LastBase) > FMath::Square(2.0f)))
	{
		FStrip Strip;
		Strip.BaseA = LastBase;
		Strip.TipA = LastTip;
		Strip.BaseB = Base;
		Strip.TipB = Tip;
		Strips.Add(Strip);
	}
	LastBase = Base;
	LastTip = Tip;
	bHasLast = true;
}

void UWeaponTrail_AF::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	for (FStrip& Strip : Strips)
	{
		Strip.Age += DeltaTime;
	}
	Strips.RemoveAll([this](const FStrip& Strip) { return Strip.Age >= Lifetime; });
	Rebuild();
}

void UWeaponTrail_AF::Rebuild()
{
	const int32 Wanted = Strips.Num() * TrailLook_AF::PiecesPerStrip;
	if (GetInstanceCount() != Wanted)
	{
		ClearInstances();
		TArray<FTransform> Empty;
		Empty.Init(FTransform::Identity, Wanted);
		AddInstances(Empty, false, true);
	}
	if (Wanted == 0)
	{
		return;
	}
	TArray<FTransform> Boxes;
	Boxes.Reserve(Wanted);
	for (const FStrip& Strip : Strips)
	{
		const float Fade = 1.0f - Strip.Age / Lifetime;
		for (int32 Piece = 0; Piece < TrailLook_AF::PiecesPerStrip; ++Piece)
		{
			const float From = float(Piece) / TrailLook_AF::PiecesPerStrip;
			const float To = float(Piece + 1) / TrailLook_AF::PiecesPerStrip;
			const FVector InA = FMath::Lerp(Strip.BaseA, Strip.TipA, From);
			const FVector OutA = FMath::Lerp(Strip.BaseA, Strip.TipA, To);
			const FVector InB = FMath::Lerp(Strip.BaseB, Strip.TipB, From);
			const FVector OutB = FMath::Lerp(Strip.BaseB, Strip.TipB, To);
			// A box from the inner edge to the outer one, across the motion between the two frames.
			const FVector Along = ((OutA + OutB) - (InA + InB)) * 0.5f;
			const FVector Across = ((InB + OutB) - (InA + OutA)) * 0.5f;
			const float Length = Along.Size();
			const float Width = Across.Size();
			const FVector Middle = (InA + OutA + InB + OutB) * 0.25f;
			const FRotator Turn = Length > 0.1f && Width > 0.1f ? FRotationMatrix::MakeFromXY(Along, Across).Rotator() : FRotator::ZeroRotator;
			// Old strips shrink toward their middle as they fade.
			const FVector Scale(FMath::Max(Length, 1.0f) / TrailLook_AF::CubeUnit, FMath::Max(Width, 1.0f) * (0.4f + 0.6f * Fade) / TrailLook_AF::CubeUnit, Thickness / TrailLook_AF::CubeUnit);
			Boxes.Add(FTransform(Turn, Middle, Scale));
		}
	}
	BatchUpdateInstancesTransforms(0, Boxes, true, false, true);
	for (int32 Index = 0; Index < Strips.Num(); ++Index)
	{
		const float Fade = 1.0f - Strips[Index].Age / Lifetime;
		for (int32 Piece = 0; Piece < TrailLook_AF::PiecesPerStrip; ++Piece)
		{
			SetCustomDataValue(Index * TrailLook_AF::PiecesPerStrip + Piece, 0, Fade, Index == Strips.Num() - 1 && Piece == TrailLook_AF::PiecesPerStrip - 1);
		}
	}
}
