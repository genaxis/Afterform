#include "World/ELAfterimage.h"

#include "Characters/ELCharacterBase.h"
#include "Components/PoseableMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"

AELAfterimage::AELAfterimage()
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

void AELAfterimage::BeginPlay()
{
	Super::BeginPlay();
	SetLifeSpan(Lifetime);

	// The hero's body as it stands now: the same model, the same place under the capsule, the same pose.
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

void AELAfterimage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Elapsed += DeltaSeconds;
	// A broken hologram: it flickers, more and more often as it fades.
	const float Rate = FMath::Lerp(6.0f, 20.0f, FMath::Clamp(Elapsed / Lifetime, 0.0f, 1.0f));
	Body->SetVisibility(FMath::Fmod(Elapsed * Rate, 1.0f) < 0.65f);
}

void AELAfterimage::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AELAfterimage, Source, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AELAfterimage, Lifetime, COND_InitialOnly);
}
