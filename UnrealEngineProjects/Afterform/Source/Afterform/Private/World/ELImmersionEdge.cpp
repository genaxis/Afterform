#include "World/ELImmersionEdge.h"

#include "Characters/ELHeroCharacter.h"
#include "Core/ELGameMode.h"
#include "Core/ELRunSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AELImmersionEdge::AELImmersionEdge()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AELImmersionEdge::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AELGameMode* GameMode = HasAuthority() && !bJumped ? GetWorld()->GetAuthGameMode<AELGameMode>() : nullptr;
	if (!GameMode)
	{
		return;
	}

	const FBox Area = FBox::BuildAABB(GetActorLocation(), Extent);
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		if (Area.IsInside(It->GetActorLocation()))
		{
			bJumped = true;
			if (UELRunSubsystem* Run = UELRunSubsystem::Get(this))
			{
				Run->BeginAttempt();
			}
			GameMode->BeginDive(TargetMap);
			return;
		}
	}
}
