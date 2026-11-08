#include "World/ChainZone_AF.h"

#include "AbilitySystemComponent.h"
#include "Characters/CharacterBase_AF.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace ChainZoneStyle_AF
{
	/** Dark chain-gold of the disc and the warm light over it. */
	static const FLinearColor DiscColor(0.13f, 0.09f, 0.035f);
	static const FLinearColor LightColor(1.0f, 0.72f, 0.35f);
}

AChainZone_AF::AChainZone_AF()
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
	Light->SetLightColor(ChainZoneStyle_AF::LightColor);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (CylinderMesh.Succeeded())
	{
		DiscMesh->SetStaticMesh(CylinderMesh.Object);
	}
	if (BasicMaterial.Succeeded())
	{
		DiscMesh->SetMaterial(0, BasicMaterial.Object);
	}
}

void AChainZone_AF::BeginPlay()
{
	Super::BeginPlay();
	SetLifeSpan(Duration);

	// A thin disc of the zone's size (the engine cylinder is 100 x 100 cm); the light hangs 4 m above it.
	DiscMesh->SetWorldScale3D(FVector(Radius / 50.0f, Radius / 50.0f, 0.04f));
	Light->SetRelativeLocation(FVector(0.0f, 0.0f, 400.0f / 0.04f));
	Light->SetAttenuationRadius(Radius * 1.6f);
	Light->SetIntensity(120000.0f);
	if (UMaterialInterface* Material = DiscMesh->GetMaterial(0))
	{
		UMaterialInstanceDynamic* DiscMaterial = UMaterialInstanceDynamic::Create(Material, this);
		DiscMaterial->SetVectorParameterValue(TEXT("Color"), ChainZoneStyle_AF::DiscColor);
		DiscMesh->SetMaterial(0, DiscMaterial);
	}

	// Chain posts on the edge: Nesk's chains hold the ground (every machine places its own, they never move).
	if (GetNetMode() != NM_DedicatedServer)
	{
		UStaticMesh* PostModel = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Afterform/Art/Characters/Hans/SM_ChainZonePost.SM_ChainZonePost"));
		UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		for (int32 Index = 0; Index < PostCount; ++Index)
		{
			const float Angle = 2.0f * PI * Index / FMath::Max(PostCount, 1);
			const FVector Spot = GetActorLocation() + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * Radius;
			UStaticMeshComponent* Post = NewObject<UStaticMeshComponent>(this);
			Post->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Post->SetCanEverAffectNavigation(false);
			Post->SetUsingAbsoluteLocation(true);
			Post->SetUsingAbsoluteRotation(true);
			Post->SetUsingAbsoluteScale(true);
			Post->SetupAttachment(DiscMesh);
			Post->RegisterComponent();
			if (PostModel)
			{
				// The voxel post has its origin at the handle under its foot: it stands right on the ground.
				Post->SetStaticMesh(PostModel);
				Post->SetWorldLocationAndRotation(Spot, FRotator(0.0f, FMath::RadiansToDegrees(Angle), 0.0f));
			}
			else if (Cylinder)
			{
				Post->SetStaticMesh(Cylinder);
				Post->SetWorldLocation(Spot + FVector(0.0f, 0.0f, 150.0f));
				Post->SetWorldScale3D(FVector(0.4f, 0.4f, 3.0f));
			}
			Posts.Add(Post);
		}
	}
}

bool AChainZone_AF::IsInside(const FVector& Location) const
{
	const FVector Center = GetActorLocation();
	return FVector::Dist2D(Center, Location) <= Radius && FMath::Abs(Location.Z - Center.Z) <= 900.0f;
}

void AChainZone_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority())
	{
		return;
	}

	// Every living enemy standing in the zone is bound by the chains.
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> Inside;
	for (TActorIterator<ACharacterBase_AF> It(GetWorld()); It; ++It)
	{
		UAbilitySystemComponent* AbilitySystem = It->GetAbilitySystemComponent();
		const FVector Feet = It->GetActorLocation() - FVector(0.0f, 0.0f, It->GetSimpleCollisionHalfHeight());
		if (AbilitySystem && It->GetTeam() == ETeam_AF::Enemies && It->IsAlive() && IsInside(Feet))
		{
			Inside.Add(AbilitySystem);
		}
	}
	SyncBound(Inside);
}

void AChainZone_AF::SyncBound(const TArray<TWeakObjectPtr<UAbilitySystemComponent>>& Wanted)
{
	for (const TWeakObjectPtr<UAbilitySystemComponent>& Old : Bound)
	{
		if (UAbilitySystemComponent* Valid = Old.Get(); Valid && !Wanted.Contains(Old))
		{
			Valid->RemoveLooseGameplayTag(GameplayTags_AF::StateChainBound, 1, EGameplayTagReplicationState::TagOnly);
		}
	}
	for (const TWeakObjectPtr<UAbilitySystemComponent>& New : Wanted)
	{
		if (UAbilitySystemComponent* Valid = New.Get(); Valid && !Bound.Contains(New))
		{
			Valid->AddLooseGameplayTag(GameplayTags_AF::StateChainBound, 1, EGameplayTagReplicationState::TagOnly);
		}
	}
	Bound = Wanted;
}

void AChainZone_AF::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		SyncBound(TArray<TWeakObjectPtr<UAbilitySystemComponent>>());
	}
	Super::EndPlay(EndPlayReason);
}

void AChainZone_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AChainZone_AF, Radius, COND_InitialOnly);
}
