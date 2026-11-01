// The sound mix of GDD 24.3: the rules switch at the right moments and really change the volume of the sound categories.
// The switches are checked in every run. The volumes need an audio device, so a -NoSound run skips them:
// -ExecCmds="Automation RunTests Afterform.Audio; Quit" without -NoSound checks them too.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AudioDevice.h"
#include "AudioThread.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Core/ELAudioSubsystem.h"
#include "Core/ELGameMode.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Sound/SoundClass.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/ELTelegraphActor.h"

namespace ELAudioTestUtils
{
	/** Returns the running PIE world, if any. */
	static UWorld* GetPlayWorld()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == EWorldType::PIE && Context.World())
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	/** Volume the audio device gives a category right now, or a negative value when there is no device. */
	static float GetClassVolume(UWorld* World, const TCHAR* Name)
	{
		FAudioDevice* Device = World ? World->GetAudioDeviceRaw() : nullptr;
		USoundClass* SoundClass = LoadObject<USoundClass>(nullptr, *FString::Printf(TEXT("/Game/Afterform/Audio/Classes/SC_%s.SC_%s"), Name, Name));
		if (!Device || !SoundClass)
		{
			return -1.0f;
		}
		float Volume = -1.0f;
		float* VolumeResult = &Volume;
		FAudioThread::RunCommandOnAudioThread([Device, SoundClass, VolumeResult]()
		{
			if (const FSoundClassProperties* Properties = Device->GetSoundClassCurrentProperties(SoundClass))
			{
				*VolumeResult = Properties->Volume;
			}
		}, TStatId());
		FAudioCommandFence Fence;
		Fence.BeginFence();
		Fence.Wait();
		return Volume;
	}

	/** Compares a category's volume with the expected one; without a device it only notes the skip. */
	static void CheckVolume(FAutomationTestBase& Test, UWorld* World, const TCHAR* Name, float Expected)
	{
		const float Volume = GetClassVolume(World, Name);
		if (Volume < 0.0f)
		{
			Test.AddInfo(FString::Printf(TEXT("No audio device or category: volume of %s not checked"), Name));
			return;
		}
		Test.AddInfo(FString::Printf(TEXT("Category %s: volume %.2f"), Name, Volume));
		Test.TestNearlyEqual(FString::Printf(TEXT("Volume of %s"), Name), Volume, Expected, 0.03f);
	}
}

using namespace ELAudioTestUtils;

/** Runs a lambda once as a latent step. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELAudioStep, TFunction<void()>, Step);
bool FELAudioStep::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELAudioMixTest, "Afterform.Audio.Mix",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELAudioMixTest::RunTest(const FString& Parameters)
{
	TestNotNull(TEXT("Boss telegraph mix exists"), LoadObject<UObject>(nullptr, TEXT("/Game/Afterform/Audio/Mix/MIX_ELBossTelegraph.MIX_ELBossTelegraph")));
	TestNotNull(TEXT("Soul Form mix exists"), LoadObject<UObject>(nullptr, TEXT("/Game/Afterform/Audio/Mix/MIX_ELSoulForm.MIX_ELSoulForm")));
	for (const TCHAR* Name : { TEXT("Master"), TEXT("Music"), TEXT("Ambience"), TEXT("Player"), TEXT("Enemy"), TEXT("Boss"), TEXT("Portal"), TEXT("Soul"), TEXT("UI"), TEXT("Status"), TEXT("Voice") })
	{
		TestNotNull(*FString::Printf(TEXT("Category %s exists"), Name), LoadObject<USoundClass>(nullptr, *FString::Printf(TEXT("/Game/Afterform/Audio/Classes/SC_%s.SC_%s"), Name, Name)));
	}

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELTestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));

	// A shared handle: the telegraphs live between the steps.
	TSharedRef<TWeakObjectPtr<AELTelegraphActor>> BossTelegraph = MakeShared<TWeakObjectPtr<AELTelegraphActor>>();

	ADD_LATENT_AUTOMATION_COMMAND(FELAudioStep([this, BossTelegraph]()
	{
		UWorld* World = GetPlayWorld();
		UELAudioSubsystem* Audio = UELAudioSubsystem::Get(World);
		if (!TestNotNull(TEXT("Audio subsystem"), Audio))
		{
			return;
		}
		TestFalse(TEXT("No boss mix at the start"), Audio->IsBossTelegraphMixOn());
		CheckVolume(*this, World, TEXT("Ambience"), 1.0f);

		AELEnemyCharacter* Boss = nullptr;
		AELEnemyCharacter* Common = nullptr;
		for (TActorIterator<AELEnemyCharacter> It(World); It; ++It)
		{
			(It->IsBoss() ? Boss : Common) = *It;
		}
		if (!TestNotNull(TEXT("A boss on the arena"), Boss) || !TestNotNull(TEXT("A common enemy on the arena"), Common))
		{
			return;
		}

		// A common enemy's telegraph and a short boss swing change nothing: only a big boss telegraph ducks the mix.
		const FTransform Spot(FVector(0.0f, 0.0f, 10.0f));
		AELTelegraphActor* CommonTelegraph = World->SpawnActorDeferred<AELTelegraphActor>(AELTelegraphActor::StaticClass(), Spot, Common);
		CommonTelegraph->Configure(EELTelegraphShape::Circle, 300.0f, 0.0f, 3.0f);
		CommonTelegraph->FinishSpawning(Spot);
		AELTelegraphActor* ShortTelegraph = World->SpawnActorDeferred<AELTelegraphActor>(AELTelegraphActor::StaticClass(), Spot, Boss);
		ShortTelegraph->Configure(EELTelegraphShape::Circle, 300.0f, 0.0f, 0.5f);
		ShortTelegraph->FinishSpawning(Spot);
		TestFalse(TEXT("Small telegraphs leave the mix alone"), Audio->IsBossTelegraphMixOn());

		AELTelegraphActor* Telegraph = World->SpawnActorDeferred<AELTelegraphActor>(AELTelegraphActor::StaticClass(), Spot, Boss);
		Telegraph->Configure(EELTelegraphShape::Circle, 900.0f, 0.0f, 20.0f);
		Telegraph->FinishSpawning(Spot);
		*BossTelegraph = Telegraph;
		TestTrue(TEXT("A big boss telegraph turns the mix on"), Audio->IsBossTelegraphMixOn());
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FELAudioStep([this, BossTelegraph]()
	{
		UWorld* World = GetPlayWorld();
		// GDD 24.3 and 24.1: ambience -25..40%, secondary enemies -15..25%, boss signals are never ducked.
		CheckVolume(*this, World, TEXT("Ambience"), 0.68f);
		CheckVolume(*this, World, TEXT("Enemy"), 0.8f);
		CheckVolume(*this, World, TEXT("Boss"), 1.0f);
		CheckVolume(*this, World, TEXT("Status"), 1.0f);
		if (AELTelegraphActor* Telegraph = BossTelegraph->Get())
		{
			Telegraph->Destroy();
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELAudioStep([this]()
	{
		UWorld* World = GetPlayWorld();
		UELAudioSubsystem* Audio = UELAudioSubsystem::Get(World);
		TestFalse(TEXT("The mix leaves with the telegraph"), Audio && Audio->IsBossTelegraphMixOn());
		CheckVolume(*this, World, TEXT("Ambience"), 1.0f);

		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		AELHeroCharacter* Hero = PlayerController ? Cast<AELHeroCharacter>(PlayerController->GetPawn()) : nullptr;
		AELGameMode* GameMode = World ? World->GetAuthGameMode<AELGameMode>() : nullptr;
		if (TestNotNull(TEXT("Hero and game mode"), Hero && GameMode ? Hero : nullptr))
		{
			GameMode->StartSoulForm(Hero);
			TestTrue(TEXT("Hero is in Soul Form"), Hero->IsInSoulForm());
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELAudioStep([this]()
	{
		UWorld* World = GetPlayWorld();
		UELAudioSubsystem* Audio = UELAudioSubsystem::Get(World);
		TestTrue(TEXT("Soul Form turns its mix on"), Audio && Audio->IsSoulFormMixOn());
		// The fight goes muffled, soul sounds come closer, boss signals stay.
		CheckVolume(*this, World, TEXT("Enemy"), 0.65f);
		CheckVolume(*this, World, TEXT("Soul"), 1.25f);
		CheckVolume(*this, World, TEXT("Boss"), 1.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
