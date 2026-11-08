#include "World/HubLabel_AF.h"

AHubLabel_AF::AHubLabel_AF()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}
