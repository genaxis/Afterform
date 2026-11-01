#include "Core/ELRunSubsystem.h"

#include "Characters/ELHeroCharacter.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"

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

UClass* UELRunSubsystem::FindHero(const APlayerState* Player) const
{
	const TSubclassOf<AELHeroCharacter>* Found = Player ? ChosenHeroes.Find(MakePlayerKey(Player)) : nullptr;
	return Found ? Found->Get() : nullptr;
}
