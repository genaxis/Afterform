#include "Core/ELAudioSubsystem.h"

#include "Characters/ELHeroCharacter.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundMix.h"

UELAudioSubsystem* UELAudioSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UELAudioSubsystem>() : nullptr;
}

bool UELAudioSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	// A dedicated server has no one to play sound to.
	return !IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(Outer);
}

bool UELAudioSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UELAudioSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	BossTelegraphMix = LoadObject<USoundMix>(nullptr, TEXT("/Game/Afterform/Audio/Mix/MIX_ELBossTelegraph.MIX_ELBossTelegraph"));
	SoulFormMix = LoadObject<USoundMix>(nullptr, TEXT("/Game/Afterform/Audio/Mix/MIX_ELSoulForm.MIX_ELSoulForm"));
}

void UELAudioSubsystem::Deinitialize()
{
	SetMix(BossTelegraphMix, false, bBossTelegraphMixOn);
	SetMix(SoulFormMix, false, bSoulFormMixOn);
	Super::Deinitialize();
}

void UELAudioSubsystem::NoteBossTelegraph(bool bStarted)
{
	BossTelegraphCount = FMath::Max(BossTelegraphCount + (bStarted ? 1 : -1), 0);
	SetMix(BossTelegraphMix, BossTelegraphCount > 0, bBossTelegraphMixOn);
}

void UELAudioSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	const AELHeroCharacter* Hero = PlayerController ? Cast<AELHeroCharacter>(PlayerController->GetPawn()) : nullptr;
	SetMix(SoulFormMix, Hero && Hero->IsInSoulForm(), bSoulFormMixOn);
}

TStatId UELAudioSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UELAudioSubsystem, STATGROUP_Tickables);
}

void UELAudioSubsystem::SetMix(USoundMix* Mix, bool bOn, bool& bCurrentlyOn)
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
