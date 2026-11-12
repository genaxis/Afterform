#include "World/FallZone_AF.h"

#include "Characters/CharacterBase_AF.h"
#include "Components/BoxComponent.h"
#include "Core/GameMode_AF.h"
#include "Engine/World.h"

AFallZone_AF::AFallZone_AF()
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
	Box->OnComponentBeginOverlap.AddDynamic(this, &AFallZone_AF::OnBoxOverlap);
}

void AFallZone_AF::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Box->SetBoxExtent(Extent);
}

void AFallZone_AF::OnBoxOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	ACharacterBase_AF* Character = Cast<ACharacterBase_AF>(OtherActor);
	// A team already leaving the map (the jump into the Well of the Interworld: the fall goes on until the Abyss is loaded)
	// is not set back (owner, 2026-11-12: "the jump puts me back on the platform").
	const AGameMode_AF* GameMode = GetWorld()->GetAuthGameMode<AGameMode_AF>();
	if (HasAuthority() && Character && !(GameMode && GameMode->IsLeavingMap()))
	{
		Character->HandleFallIntoAbyss(bHarmless);
	}
}
