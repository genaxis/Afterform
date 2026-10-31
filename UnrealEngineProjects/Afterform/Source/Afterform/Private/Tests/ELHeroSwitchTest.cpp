// Regression check for hero switching: after Hans -> Gwil -> Hans the player must still control the hero
// through real key presses (W moves, E dodges). Keys go through the player controller like a keyboard would.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/ELHeroCharacter.h"
#include "Core/ELGameMode.h"
#include "Core/ELGameplayTags.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "InputCoreTypes.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

namespace ELHeroSwitchTestUtils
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

	/** First player controller of the PIE world. */
	static APlayerController* GetPlayerController()
	{
		UWorld* World = GetPlayWorld();
		return World ? World->GetFirstPlayerController() : nullptr;
	}

	/** Hero of the first player. */
	static AELHeroCharacter* GetHero()
	{
		APlayerController* PlayerController = GetPlayerController();
		return PlayerController ? Cast<AELHeroCharacter>(PlayerController->GetPawn()) : nullptr;
	}

	/** Presses or releases a key as if it came from the keyboard. */
	static void SendKey(const FKey& Key, EInputEvent Event)
	{
		if (APlayerController* PlayerController = GetPlayerController())
		{
			PlayerController->InputKey(FInputKeyEventArgs::CreateSimulated(Key, Event, Event == IE_Released ? 0.0f : 1.0f));
		}
	}

	/** Switches the first player's hero to the hero blueprint at Path (forced: enemies may be near). */
	static AELHeroCharacter* SwitchTo(const TCHAR* Path)
	{
		UWorld* World = GetPlayWorld();
		AELGameMode* GameMode = World ? World->GetAuthGameMode<AELGameMode>() : nullptr;
		UClass* HeroClass = LoadClass<AELHeroCharacter>(nullptr, Path);
		return GameMode && HeroClass ? GameMode->SwitchHero(GetHero(), HeroClass, true) : nullptr;
	}
}

using namespace ELHeroSwitchTestUtils;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELSwitchStep, TFunction<void()>, Step);
bool FELSwitchStep::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELHeroSwitchControlsTest, "Afterform.Map.HeroSwitchControls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELHeroSwitchControlsTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELTestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	// Checks that W moves the current hero and E makes it dodge, through real key input.
	auto CheckControls = [this](const FString& Label)
	{
		TSharedPtr<FVector> Start = MakeShared<FVector>();
		ADD_LATENT_AUTOMATION_COMMAND(FELSwitchStep([Start]()
		{
			if (AELHeroCharacter* Hero = GetHero())
			{
				Hero->SetActorLocation(FVector(0.0f, -900.0f, 400.0f), false, nullptr, ETeleportType::TeleportPhysics);
				Hero->GetController()->SetControlRotation(FRotator(0.0f, 90.0f, 0.0f));
				*Start = Hero->GetActorLocation();
			}
			SendKey(EKeys::W, IE_Pressed);
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
		ADD_LATENT_AUTOMATION_COMMAND(FELSwitchStep([this, Start, Label]()
		{
			SendKey(EKeys::W, IE_Released);
			const AELHeroCharacter* Hero = GetHero();
			const float Moved = Hero ? FVector::Dist2D(Hero->GetActorLocation(), *Start) : 0.0f;
			TestTrue(FString::Printf(TEXT("%s: W moves the hero (moved %.0f cm)"), *Label, Moved), Moved > 300.0f);
			SendKey(EKeys::E, IE_Pressed);
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.1f));
		ADD_LATENT_AUTOMATION_COMMAND(FELSwitchStep([this, Label]()
		{
			SendKey(EKeys::E, IE_Released);
			const AELHeroCharacter* Hero = GetHero();
			TestTrue(FString::Printf(TEXT("%s: E dodges"), *Label), Hero && Hero->HasGameplayTag(ELGameplayTags::StateDodging));
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	};

	CheckControls(TEXT("Hans at start"));
	ADD_LATENT_AUTOMATION_COMMAND(FELSwitchStep([this]()
	{
		TestNotNull(TEXT("Switched to Gwil"), SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_ELHeroGwil.BP_ELHeroGwil_C")));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	CheckControls(TEXT("Gwil"));
	ADD_LATENT_AUTOMATION_COMMAND(FELSwitchStep([this]()
	{
		TestNotNull(TEXT("Switched back to Hans"), SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_ELHeroHans.BP_ELHeroHans_C")));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	CheckControls(TEXT("Hans after Gwil"));
	ADD_LATENT_AUTOMATION_COMMAND(FELSwitchStep([this]()
	{
		TestNotNull(TEXT("Switched to Gwil again"), SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_ELHeroGwil.BP_ELHeroGwil_C")));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	CheckControls(TEXT("Gwil again"));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
