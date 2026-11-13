#include "Core/AudioSubsystem_AF.h"

#include "Characters/HeroCharacter_AF.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundMix.h"

UAudioSubsystem_AF* UAudioSubsystem_AF::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UAudioSubsystem_AF>() : nullptr;
}

bool UAudioSubsystem_AF::ShouldCreateSubsystem(UObject* Outer) const
{
	// A dedicated server has no one to play sound to.
	return !IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(Outer);
}

bool UAudioSubsystem_AF::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UAudioSubsystem_AF::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	BossTelegraphMix = LoadObject<USoundMix>(nullptr, TEXT("/Game/Afterform/Audio/Mix/MIX_BossTelegraph.MIX_BossTelegraph"));
	SoulFormMix = LoadObject<USoundMix>(nullptr, TEXT("/Game/Afterform/Audio/Mix/MIX_SoulForm.MIX_SoulForm"));
}

void UAudioSubsystem_AF::Deinitialize()
{
	SetMix(BossTelegraphMix, false, bBossTelegraphMixOn);
	SetMix(SoulFormMix, false, bSoulFormMixOn);
	Super::Deinitialize();
}

void UAudioSubsystem_AF::NoteBossTelegraph(bool bStarted)
{
	BossTelegraphCount = FMath::Max(BossTelegraphCount + (bStarted ? 1 : -1), 0);
	SetMix(BossTelegraphMix, BossTelegraphCount > 0, bBossTelegraphMixOn);
}

void UAudioSubsystem_AF::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	const AHeroCharacter_AF* Hero = PlayerController ? Cast<AHeroCharacter_AF>(PlayerController->GetPawn()) : nullptr;
	SetMix(SoulFormMix, Hero && Hero->IsInSoulForm(), bSoulFormMixOn);
}

TStatId UAudioSubsystem_AF::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAudioSubsystem_AF, STATGROUP_Tickables);
}

void UAudioSubsystem_AF::SetMix(USoundMix* Mix, bool bOn, bool& bCurrentlyOn)
{
	if (!Mix || bOn == bCurrentlyOn)
	{
		return;
	}
	bCurrentlyOn = bOn;
	if (bOn)
	{
		UGameplayStatics::PushSoundMixModifier(GetWorld(), Mix);
	}
	else
	{
		UGameplayStatics::PopSoundMixModifier(GetWorld(), Mix);
	}
}
