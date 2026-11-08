#include "World/Afterimage_AF.h"

#include "Characters/CharacterBase_AF.h"
#include "Components/PoseableMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"

AAfterimage_AF::AAfterimage_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Body = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCanEverAffectNavigation(false);
	Body->SetCastShadow(false);
}


/** A copy of a static-mesh body (2026-11-08) under Parent, placed as the source body sits on its actor, tinted. */
static UStaticMeshComponent* CopyStaticBody_AF(AActor* Owner, USceneComponent* Parent, const AActor* SourceActor, const UStaticMeshComponent* SourceStatic,
	float Scale, const FLinearColor& Tint, float TintAmount)
{
	UStaticMeshComponent* Copy = NewObject<UStaticMeshComponent>(Owner);
	Copy->SetStaticMesh(SourceStatic->GetStaticMesh());
	Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Copy->SetCanEverAffectNavigation(false);
	Copy->SetCastShadow(false);
	Copy->SetupAttachment(Parent);
	Copy->RegisterComponent();
	FTransform Relative = SourceStatic->GetComponentTransform().GetRelativeTransform(SourceActor->GetActorTransform());
	Relative.SetScale3D(Relative.GetScale3D() * Scale);
	Copy->SetRelativeTransform(Relative);
	if (UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(SourceStatic->GetMaterial(0), Copy))
	{
		Material->SetVectorParameterValue(TEXT("TintColor"), Tint);
		Material->SetScalarParameterValue(TEXT("TintAmount"), TintAmount);
		for (int32 Slot = 0; Slot < Copy->GetNumMaterials(); ++Slot)
		{
			Copy->SetMaterial(Slot, Material);
		}
	}
	return Copy;
}

void AAfterimage_AF::BeginPlay()
{
	Super::BeginPlay();
	SetLifeSpan(Lifetime);

	// The hero's body as it stands now: the same model, the same place under the capsule, the same pose.
	if (const UStaticMeshComponent* SourceStatic = Source ? Cast<UStaticMeshComponent>(Source->GetBodyMeshForEffects()) : nullptr)
	{
		CopyStaticBody_AF(this, Body, Source, SourceStatic, 1.0f, FLinearColor(1.0f, 0.15f, 0.2f), 0.75f);
		return;
	}
	const UPoseableMeshComponent* SourceBody = Source ? Cast<UPoseableMeshComponent>(Source->GetBodyMeshForEffects()) : nullptr;
	if (!SourceBody || !SourceBody->GetSkinnedAsset())
	{
		Destroy();
		return;
	}
	Body->SetSkinnedAssetAndUpdate(SourceBody->GetSkinnedAsset());
	Body->SetRelativeTransform(SourceBody->GetRelativeTransform());
	Body->BoneSpaceTransforms = SourceBody->BoneSpaceTransforms;
	Body->MarkRefreshTransformDirty();
	Body->RefreshBoneTransforms();

	// Tinted Nemo's red through the voxel material's hit-flash parameters.
	for (int32 Index = 0; Index < SourceBody->GetNumMaterials(); ++Index)
	{
		Body->SetMaterial(Index, SourceBody->GetMaterial(Index));
	}
	if (UMaterialInstanceDynamic* Material = Body->CreateDynamicMaterialInstance(0))
	{
		Material->SetVectorParameterValue(TEXT("TintColor"), FLinearColor(1.0f, 0.15f, 0.2f));
		Material->SetScalarParameterValue(TEXT("TintAmount"), 0.75f);
	}
}

void AAfterimage_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Elapsed += DeltaSeconds;
	// A broken hologram: it flickers, more and more often as it fades.
	const float Rate = FMath::Lerp(6.0f, 20.0f, FMath::Clamp(Elapsed / Lifetime, 0.0f, 1.0f));
	Body->SetVisibility(FMath::Fmod(Elapsed * Rate, 1.0f) < 0.65f, true);
}

void AAfterimage_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AAfterimage_AF, Source, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AAfterimage_AF, Lifetime, COND_InitialOnly);
}
