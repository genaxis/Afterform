#include "Core/ELRunSubsystem.h"

#include "Characters/ELHeroCharacter.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Math/RandomStream.h"
#include "World/ELAbyssGenerator.h"

namespace ELRunSettings
{
	/** Above 0: every attempt uses this seed, so a run can be repeated. */
	static TAutoConsoleVariable<int32> FixedSeed(TEXT("Afterform.Run.Seed"), 0, TEXT("Above 0: every attempt uses this seed."));
}

UELRunSubsystem* UELRunSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UELRunSubsystem>() : nullptr;
}

FString UELRunSubsystem::MakePlayerKey(const APlayerState* Player)
{
	return Player ? Player->GetPlayerName() : FString();
}

void UELRunSubsystem::RememberHero(const APlayerState* Player, TSubclassOf<AELHeroCharacter> HeroClass)
{
	if (Player && HeroClass)
	{
		ChosenHeroes.Add(MakePlayerKey(Player), HeroClass);
	}
}

void UELRunSubsystem::BeginAttempt()
{
	Run = FELRunState();
	const int32 Fixed = ELRunSettings::FixedSeed.GetValueOnGameThread();
	Run.Seed = Fixed > 0 ? Fixed : FMath::RandRange(1, MAX_int32 - 1);
}

void UELRunSubsystem::EnterPortal(const FELPortalSpec& Portal)
{
	Run.EnteredPortal = Portal;
	Run.VisitedDimensions.AddUnique(Portal.Dimension);
	++Run.RouteDepth;
}

int32 UELRunSubsystem::PickNextDimension() const
{
	TArray<int32> Left;
	for (int32 Dimension = 0; Dimension < ELAbyssGenerator::DimensionCount; ++Dimension)
	{
		if (!Run.VisitedDimensions.Contains(Dimension))
		{
			Left.Add(Dimension);
		}
	}
	if (Left.IsEmpty())
	{
		return 0;
	}
	FRandomStream Random(Run.Seed + Run.RouteDepth);
	return Left[Random.RandHelper(Left.Num())];
}

void UELRunSubsystem::FinishAttempt(EELAttemptOutcome Outcome)
{
	LastOutcome = Outcome;
	LastDepth = Run.RouteDepth;
	Run = FELRunState();
}

UClass* UELRunSubsystem::FindHero(const APlayerState* Player) const
{
	const TSubclassOf<AELHeroCharacter>* Found = Player ? ChosenHeroes.Find(MakePlayerKey(Player)) : nullptr;
	return Found ? Found->Get() : nullptr;
}
