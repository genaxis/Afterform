#include "World/CallistoBanner_AF.h"

#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

ACallistoBanner_AF::ACallistoBanner_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	InitialLifeSpan = Lifetime;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	BannerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BannerMesh"));
	BannerMesh->SetupAttachment(Root);
	BannerMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BannerMesh->SetCanEverAffectNavigation(false);
	// The model's origin is its middle: half its 5.5 m above the ground.
	BannerMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 275.0f));
}

void ACallistoBanner_AF::BeginPlay()
{
	Super::BeginPlay();
	const TCHAR* Path = TEXT("/Game/Afterform/Art/Characters/Callisto/SM_Morf.SM_Morf");
	if (UStaticMesh* Morf = LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		BannerMesh->SetStaticMesh(Morf);
	}
	SetBackBannerVisible(false);
}

void ACallistoBanner_AF::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetBackBannerVisible(true);
	Super::EndPlay(EndPlayReason);
}

void ACallistoBanner_AF::SetBackBannerVisible(bool bVisible) const
{
	const UVoxelAnimator_AF* Animator = Callisto ? Callisto->GetVoxelAnimator() : nullptr;
	if (!Animator)
	{
		return;
	}
	for (UStaticMeshComponent* Weapon : Animator->GetWeaponComponents())
	{
		if (Weapon && Weapon->GetStaticMesh() && Weapon->GetStaticMesh()->GetName().Contains(TEXT("Morf")))
		{
			Weapon->SetVisibility(bVisible);
		}
	}
}

void ACallistoBanner_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority() || !Callisto)
	{
		return;
	}
	ScanClock -= DeltaSeconds;
	if (ScanClock > 0.0f)
	{
		return;
	}
	ScanClock = 0.4f;

	for (TActorIterator<ACharacterBase_AF> It(GetWorld()); It; ++It)
	{
		ACharacterBase_AF* Character = *It;
		UAbilitySystemComponent_AF* AbilitySystem = Character->GetELAbilitySystem();
		if (!AbilitySystem || !Character->IsAlive() || FVector::Dist2D(Character->GetActorLocation(), GetActorLocation()) > BannerRadius)
		{
			continue;
		}
		// Enemies under it are marked, allies under it gain resources faster.
		const FGameplayTag Tag = Callisto->IsHostileTo(Character) ? GameplayTags_AF::StateMarked.GetTag() : GameplayTags_AF::StateUnderBanner.GetTag();
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(Tag), 0.7f, true);
	}
}

void ACallistoBanner_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ACallistoBanner_AF, Callisto, COND_InitialOnly);
}
