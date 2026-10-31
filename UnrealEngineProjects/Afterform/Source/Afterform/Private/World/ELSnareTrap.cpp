#include "World/ELSnareTrap.h"

#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELEnemyCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Core/ELGameplayTags.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AELSnareTrap::AELSnareTrap()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	TrapMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TrapMesh"));
	RootComponent = TrapMesh;
	TrapMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TrapMesh->SetCanEverAffectNavigation(false);
	TrapMesh->SetCastShadow(false);

	// A coral disc until BeginPlay finds the voxel model (SM_ELCoralSnare).
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (CylinderMesh.Succeeded())
	{
		TrapMesh->SetStaticMesh(CylinderMesh.Object);
		TrapMesh->SetRelativeScale3D(FVector(5.0f, 5.0f, 0.1f));
	}
	if (BasicMaterial.Succeeded())
	{
		TrapMesh->SetMaterial(0, BasicMaterial.Object);
	}
}

void AELSnareTrap::BeginPlay()
{
	Super::BeginPlay();
	SetLifeSpan(Lifetime);

	// The voxel coral ring keeps its own colors; without it the placeholder disc is coral pink.
	if (UStaticMesh* Model = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Afterform/Art/Characters/Gwil/SM_ELCoralSnare.SM_ELCoralSnare")))
	{
		TrapMesh->SetStaticMesh(Model);
		TrapMesh->SetRelativeScale3D(FVector::OneVector);
		TrapMesh->EmptyOverrideMaterials();
	}
	else if (UMaterialInterface* Material = TrapMesh->GetMaterial(0))
	{
		UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Material, this);
		Dynamic->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.9f, 0.35f, 0.32f));
		TrapMesh->SetMaterial(0, Dynamic);
	}
}

void AELSnareTrap::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (!HasAuthority() || bSprung || Age < ArmTime)
	{
		return;
	}

	const AELCharacterBase* TrapOwner = Placer.Get();
	for (TActorIterator<AELCharacterBase> It(GetWorld()); It; ++It)
	{
		const FVector Feet = It->GetActorLocation() - FVector(0.0f, 0.0f, It->GetSimpleCollisionHalfHeight());
		const bool bEnemy = TrapOwner ? TrapOwner->IsHostileTo(*It) : It->GetTeam() == EELTeam::Enemies;
		if (bEnemy && It->IsAlive() && FVector::Dist2D(Feet, GetActorLocation()) <= Radius + It->GetSimpleCollisionRadius() * 0.5f
			&& FMath::Abs(Feet.Z - GetActorLocation().Z) <= 300.0f)
		{
			Spring(*It);
			return;
		}
	}
}

void AELSnareTrap::Spring(AELCharacterBase* Victim)
{
	UELAbilitySystemComponent* AbilitySystem = Victim ? Victim->GetELAbilitySystem() : nullptr;
	if (!AbilitySystem)
	{
		return;
	}
	bSprung = true;

	// Bosses are too big for the coral (GDD 14.14: control on bosses is replaced with reduced versions): only the mark.
	const AELEnemyCharacter* Enemy = Cast<AELEnemyCharacter>(Victim);
	if (Enemy && !Enemy->IsBoss())
	{
		if (Enemy->IsElite())
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateSlowed), EliteSlowSeconds, true);
		}
		else
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateRooted), RootSeconds, true);
		}
	}
	AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateMarked), MarkSeconds, true);

	// The coral closes and withers a moment later (so the snap can be seen).
	SetLifeSpan(0.6f);
	TrapMesh->SetRelativeScale3D(TrapMesh->GetRelativeScale3D() * FVector(0.6f, 0.6f, 1.6f));
}
