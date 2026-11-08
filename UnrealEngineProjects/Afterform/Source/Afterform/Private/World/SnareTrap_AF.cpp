#include "World/SnareTrap_AF.h"

#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ASnareTrap_AF::ASnareTrap_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	TrapMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TrapMesh"));
	RootComponent = TrapMesh;
	TrapMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TrapMesh->SetCanEverAffectNavigation(false);
	TrapMesh->SetCastShadow(false);

	// A coral disc until BeginPlay finds the voxel model (SM_CoralSnare).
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

void ASnareTrap_AF::BeginPlay()
{
	Super::BeginPlay();
	SetLifeSpan(Lifetime);

	// The voxel coral ring keeps its own colors; without it the placeholder disc is coral pink.
	if (UStaticMesh* Model = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Afterform/Art/Characters/Gwil/SM_CoralSnare.SM_CoralSnare")))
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

void ASnareTrap_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (!HasAuthority() || bSprung || Age < ArmTime)
	{
		return;
	}

	const ACharacterBase_AF* TrapOwner = Placer.Get();
	for (TActorIterator<ACharacterBase_AF> It(GetWorld()); It; ++It)
	{
		const FVector Feet = It->GetActorLocation() - FVector(0.0f, 0.0f, It->GetSimpleCollisionHalfHeight());
		const bool bEnemy = TrapOwner ? TrapOwner->IsHostileTo(*It) : It->GetTeam() == ETeam_AF::Enemies;
		if (bEnemy && It->IsAlive() && FVector::Dist2D(Feet, GetActorLocation()) <= Radius + It->GetSimpleCollisionRadius() * 0.5f
			&& FMath::Abs(Feet.Z - GetActorLocation().Z) <= 300.0f)
		{
			Spring(*It);
			return;
		}
	}
}

void ASnareTrap_AF::Spring(ACharacterBase_AF* Victim)
{
	UAbilitySystemComponent_AF* AbilitySystem = Victim ? Victim->GetELAbilitySystem() : nullptr;
	if (!AbilitySystem)
	{
		return;
	}
	bSprung = true;

	// Bosses are too big for the coral (GDD 14.14: control on bosses is replaced with reduced versions): only the mark.
	const AEnemyCharacter_AF* Enemy = Cast<AEnemyCharacter_AF>(Victim);
	if (Enemy && !Enemy->IsBoss())
	{
		if (Enemy->IsElite())
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateSlowed), EliteSlowSeconds, true);
		}
		else
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateRooted), RootSeconds, true);
		}
	}
	AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateMarked), MarkSeconds, true);

	// The coral closes and withers a moment later (so the snap can be seen).
	SetLifeSpan(0.6f);
	TrapMesh->SetRelativeScale3D(TrapMesh->GetRelativeScale3D() * FVector(0.6f, 0.6f, 1.6f));
}
