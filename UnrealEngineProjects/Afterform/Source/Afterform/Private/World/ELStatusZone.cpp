#include "World/ELStatusZone.h"

#include "Characters/ELCharacterBase.h"
#include "Characters/ELStatusEffectsComponent.h"
#include "Core/ELGameplayTags.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "World/ELZartGear.h"

AELStatusZone::AELStatusZone()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	DiscMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DiscMesh"));
	RootComponent = DiscMesh;
	DiscMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DiscMesh->SetCanEverAffectNavigation(false);
	DiscMesh->SetCastShadow(false);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(DiscMesh);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetCastShadows(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		DiscMesh->SetStaticMesh(CylinderMesh.Object);
	}
}

FLinearColor AELStatusZone::GetZoneColor() const
{
	// A grounding rod is a safe place: pale earth, never a danger color. A rift stabilizer: steady white-cyan.
	if (bDrains)
	{
		return Effect == EELStatusEffect::Distortion ? FLinearColor(0.75f, 0.95f, 1.0f) : FLinearColor(0.62f, 0.55f, 0.38f);
	}
	switch (Effect)
	{
	case EELStatusEffect::Shock:
		return FLinearColor(0.35f, 0.85f, 1.0f);
	case EELStatusEffect::Distortion:
		// A mirage field: mirage purple (GDD 5, Silicon Terraces).
		return FLinearColor(0.6f, 0.3f, 0.95f);
	case EELStatusEffect::Burning:
		return FLinearColor(1.0f, 0.35f, 0.05f);
	case EELStatusEffect::Weakening:
		return FLinearColor(0.45f, 0.2f, 0.7f);
	case EELStatusEffect::Bleeding:
		return FLinearColor(0.55f, 0.04f, 0.06f);
	default:
		return FLinearColor(0.25f, 0.85f, 0.2f);
	}
}

void AELStatusZone::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyLook();
}

void AELStatusZone::ApplyLook()
{
	// The engine cylinder is 100 cm wide and 100 cm high: a thin disc of the zone's size.
	DiscMesh->SetWorldScale3D(FVector(Radius / 50.0f, Radius / 50.0f, 0.06f));
	// The light hangs 3 m above the disc; the disc's own height scale (0.06) shrinks child offsets, so divide by it.
	Light->SetRelativeLocation(FVector(0.0f, 0.0f, 300.0f / 0.06f));
	Light->SetLightColor(GetZoneColor());
	Light->SetAttenuationRadius(Radius * 2.0f);
	Light->SetIntensity(80000.0f);
	Light->SetVisibility(bShowLight);
}

void AELStatusZone::BeginPlay()
{
	Super::BeginPlay();
	// Values may have been changed after construction (by scripts): size the visuals again.
	ApplyLook();
	// GDD 5.5: danger zones have their own outline material; it ignores the scene's light, so the zone reads anywhere.
	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Afterform/Materials/M_ELTelegraph.M_ELTelegraph")))
	{
		// A helpful rod keeps a quiet edge; a hazard's edge is as bright as a telegraph's.
		DiscMaterial = UMaterialInstanceDynamic::Create(Material, this);
		DiscMaterial->SetVectorParameterValue(TEXT("Color"), GetZoneColor());
		DiscMaterial->SetVectorParameterValue(TEXT("EdgeColor"), GetZoneColor());
		DiscMaterial->SetScalarParameterValue(TEXT("Brightness"), bDrains ? 1.2f : 2.4f);
		DiscMaterial->SetScalarParameterValue(TEXT("FillOpacity"), 0.28f);
		DiscMaterial->SetScalarParameterValue(TEXT("EdgeWidth"), 60.0f);
		DiscMaterial->SetScalarParameterValue(TEXT("Round"), 1.0f);
		DiscMaterial->SetScalarParameterValue(TEXT("HalfX"), Radius);
		DiscMaterial->SetScalarParameterValue(TEXT("HalfY"), Radius);
		DiscMesh->SetMaterial(0, DiscMaterial);
	}
}

bool AELStatusZone::IsInside(const FVector& Location) const
{
	const FVector Center = GetActorLocation();
	return FVector::Dist2D(Center, Location) <= Radius && Location.Z >= Center.Z - 100.0f && Location.Z <= Center.Z + Height;
}

void AELStatusZone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Zart's seal holds the zone down: it goes dark and does nothing (a helpful rod is no hazard: it stays on).
	const bool bSuppressed = !bDrains && AELZartSeal::SuppressesZone(this);
	DiscMesh->SetVisibility(!bSuppressed);
	Light->SetVisibility(bShowLight && !bSuppressed);
	if (bSuppressed)
	{
		return;
	}

	// Breathing light: the zone is alive and dangerous.
	if (bShowLight)
	{
		Light->SetIntensity(60000.0f + 40000.0f * (0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 2.0f)));
	}
	if (!HasAuthority())
	{
		return;
	}
	for (TActorIterator<AELCharacterBase> It(GetWorld()); It; ++It)
	{
		AELCharacterBase* Character = *It;
		if (!bAffectsEnemies && Character->GetTeam() == EELTeam::Enemies)
		{
			continue;
		}
		// Zart's carpet: a safe passage through the hazard.
		if (!bDrains && Character->HasGameplayTag(ELGameplayTags::StateSafePassage))
		{
			continue;
		}
		const FVector Feet = Character->GetActorLocation() - FVector(0.0f, 0.0f, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		if (Character->IsAlive() && Character->GetStatusEffects() && IsInside(Feet))
		{
			if (bDrains)
			{
				Character->GetStatusEffects()->ReduceBuildup(Effect, BuildupPerSecond * DeltaSeconds);
			}
			else
			{
				const float Strength = GetWorld()->GetTimeSeconds() < WeakenedUntil ? 0.5f : 1.0f;
				Character->GetStatusEffects()->AddBuildup(Effect, BuildupPerSecond * Strength * DeltaSeconds, this);
			}
		}
	}
}
