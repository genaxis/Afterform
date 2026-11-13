#include "Characters/WeaponTrail_AF.h"

#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace TrailLook_AF
{
	/** The material of the trail (Utilities/CameraLook.py). */
	static const TCHAR* MaterialPath = TEXT("/Game/Afterform/Materials/M_Trail.M_Trail");

	/** The most pieces one frame's step is bent into (a very fast blow). */
	static constexpr int32 MaxPieces = 10;

	/** A point of a Catmull-Rom curve through P1 (Alpha 0) and P2 (Alpha 1), bent by its neighbours P0 and P3. */
	static FVector Curve(const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3, float Alpha)
	{
		const float Square = Alpha * Alpha;
		const float Cube = Square * Alpha;
		return 0.5f * ((2.0f * P1) + (P2 - P0) * Alpha + (2.0f * P0 - 5.0f * P1 + 4.0f * P2 - P3) * Square + (3.0f * P1 - P0 - 3.0f * P2 + P3) * Cube);
	}
}

UWeaponTrail_AF::UWeaponTrail_AF(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	SetUsingAbsoluteLocation(true);
	SetUsingAbsoluteRotation(true);
	SetUsingAbsoluteScale(true);
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCanEverAffectNavigation(false);
	SetCastShadow(false);
	bUseComplexAsSimpleCollision = false;
}

void UWeaponTrail_AF::Begin(const FLinearColor& Color)
{
	bOpen = false;
	if (!TrailMaterial)
	{
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TrailLook_AF::MaterialPath))
		{
			TrailMaterial = UMaterialInstanceDynamic::Create(Base, this);
		}
	}
	if (TrailMaterial)
	{
		TrailMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	}
}

void UWeaponTrail_AF::AddSample(const FVector& Base, const FVector& Tip)
{
	// A blade that did not move adds nothing new (a still hold of a pose): the newest sample just follows it.
	if (bOpen && Samples.Num() > 0 && FVector::DistSquared(Tip, Samples.Last().Tip) < FMath::Square(2.0f))
	{
		Samples.Last().Base = Base;
		Samples.Last().Tip = Tip;
		Samples.Last().Age = 0.0f;
		return;
	}
	FSample Sample;
	Sample.Base = Base;
	Sample.Tip = Tip;
	Sample.bStarts = !bOpen;
	Samples.Add(Sample);
	bOpen = true;
}

void UWeaponTrail_AF::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	for (FSample& Sample : Samples)
	{
		Sample.Age += DeltaTime;
	}
	// A sample stays while the piece after it still shows, so the oldest piece fades to nothing instead of vanishing.
	while (Samples.Num() > 0 && Samples[0].Age >= Lifetime && (Samples.Num() < 2 || Samples[1].bStarts || Samples[1].Age >= Lifetime))
	{
		Samples.RemoveAt(0);
	}
	Rebuild();
}

void UWeaponTrail_AF::Rebuild()
{
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector2D> Coordinates;

	// One row of the ribbon: the inner edge and the tip, with their age for the material.
	auto AddRow = [&](const FVector& Base, const FVector& Tip, float Age)
	{
		const float Old = FMath::Clamp(Age / Lifetime, 0.0f, 1.0f);
		Vertices.Add(Base);
		Vertices.Add(Tip);
		Coordinates.Add(FVector2D(Old, 0.0f));
		Coordinates.Add(FVector2D(Old, 1.0f));
	};
	// Each ribbon is a run of samples from one that starts it to the next start; between two samples the path is bent into pieces.
	for (int32 Start = 0; Start < Samples.Num(); )
	{
		int32 Stop = Start + 1;
		while (Stop < Samples.Num() && !Samples[Stop].bStarts)
		{
			++Stop;
		}
		if (Stop - Start >= 2)
		{
			const int32 First = Vertices.Num();
			for (int32 Index = Start; Index + 1 < Stop; ++Index)
			{
				const FSample& Before = Samples[FMath::Max(Index - 1, Start)];
				const FSample& From = Samples[Index];
				const FSample& To = Samples[Index + 1];
				const FSample& After = Samples[FMath::Min(Index + 2, Stop - 1)];
				const int32 Pieces = FMath::Clamp(FMath::CeilToInt(FVector::Dist(From.Tip, To.Tip) / PieceLength), 1, TrailLook_AF::MaxPieces);
				for (int32 Piece = 0; Piece < Pieces; ++Piece)
				{
					const float Alpha = float(Piece) / Pieces;
					AddRow(TrailLook_AF::Curve(Before.Base, From.Base, To.Base, After.Base, Alpha), TrailLook_AF::Curve(Before.Tip, From.Tip, To.Tip, After.Tip, Alpha),
						FMath::Lerp(From.Age, To.Age, Alpha));
				}
			}
			AddRow(Samples[Stop - 1].Base, Samples[Stop - 1].Tip, Samples[Stop - 1].Age);
			const int32 Rows = (Vertices.Num() - First) / 2;
			for (int32 Row = 0; Row + 1 < Rows; ++Row)
			{
				const int32 Corner = First + Row * 2;
				Triangles.Append({ Corner, Corner + 1, Corner + 3, Corner, Corner + 3, Corner + 2 });
			}
		}
		Start = Stop;
	}

	if (Triangles.Num() == 0)
	{
		ClearAllMeshSections();
		return;
	}
	TArray<FVector> Normals;
	TArray<FLinearColor> Colors;
	TArray<FProcMeshTangent> Tangents;
	Normals.Init(FVector::UpVector, Vertices.Num());
	Colors.Init(FLinearColor::White, Vertices.Num());
	Tangents.Init(FProcMeshTangent(1.0f, 0.0f, 0.0f), Vertices.Num());
	CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, Coordinates, Colors, Tangents, false);
	if (TrailMaterial)
	{
		SetMaterial(0, TrailMaterial);
	}
}
