#include "World/ELCallistoBanner.h"

#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterBase.h"
#include "Characters/ELVoxelAnimator.h"
#include "Components/StaticMeshComponent.h"
#include "Core/ELGameplayTags.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

AELCallistoBanner::AELCallistoBanner()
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

void AELCallistoBanner::BeginPlay()
{
	Super::BeginPlay();
	const TCHAR* Path = TEXT("/Game/Afterform/Art/Characters/Callisto/SM_ELMorf.SM_ELMorf");
	if (UStaticMesh* Morf = LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		BannerMesh->SetStaticMesh(Morf);
	}
	SetBackBannerVisible(false);
}

void AELCallistoBanner::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetBackBannerVisible(true);
	Super::EndPlay(EndPlayReason);
}

void AELCallistoBanner::SetBackBannerVisible(bool bVisible) const
{
	const UELVoxelAnimator* Animator = Callisto ? Callisto->GetVoxelAnimator() : nullptr;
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

void AELCallistoBanner::Tick(float DeltaSeconds)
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

	for (TActorIterator<AELCharacterBase> It(GetWorld()); It; ++It)
	{
		AELCharacterBase* Character = *It;
		UELAbilitySystemComponent* AbilitySystem = Character->GetELAbilitySystem();
		if (!AbilitySystem || !Character->IsAlive() || FVector::Dist2D(Character->GetActorLocation(), GetActorLocation()) > BannerRadius)
		{
			continue;
		}
		// Enemies under it are marked, allies under it gain resources faster.
		const FGameplayTag Tag = Callisto->IsHostileTo(Character) ? ELGameplayTags::StateMarked.GetTag() : ELGameplayTags::StateUnderBanner.GetTag();
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(Tag), 0.7f, true);
	}
}

void AELCallistoBanner::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AELCallistoBanner, Callisto, COND_InitialOnly);
}
