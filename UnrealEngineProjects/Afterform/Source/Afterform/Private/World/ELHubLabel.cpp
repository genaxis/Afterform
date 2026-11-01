#include "World/ELHubLabel.h"

AELHubLabel::AELHubLabel()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}
