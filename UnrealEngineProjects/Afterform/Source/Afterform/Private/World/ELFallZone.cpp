#include "World/ELFallZone.h"

#include "Characters/ELCharacterBase.h"
#include "Components/BoxComponent.h"

AELFallZone::AELFallZone()
{
	PrimaryActorTick.bCanEverTick = false;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Box->SetGenerateOverlapEvents(true);
	Box->SetCanEverAffectNavigation(false);
	Box->SetBoxExtent(Extent);
	Box->OnComponentBeginOverlap.AddDynamic(this, &AELFallZone::OnBoxOverlap);
}

void AELFallZone::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Box->SetBoxExtent(Extent);
}

void AELFallZone::OnBoxOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	AELCharacterBase* Character = Cast<AELCharacterBase>(OtherActor);
	if (HasAuthority() && Character)
	{
		Character->HandleFallIntoAbyss(bHarmless);
	}
}
