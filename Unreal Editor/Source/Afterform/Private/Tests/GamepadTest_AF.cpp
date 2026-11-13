// The gamepad (owner's test of 2026-11-07: the sticks did not work, the screen showed only keyboard keys): the radial dead
// zone, the camera turned by the right stick at a speed, a button for every action, the Xbox prompts and their setting.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/HeroCharacter_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/PlayerController_AF.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "HAL/IConsoleManager.h"
#include "Input/InputConfig_AF.h"
#include "Input/PadInput_AF.h"
#include "InputMappingContext.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "UI/ControlsReference_AF.h"

namespace GamepadTestUtils_AF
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

	/** The player controller and hero of the first player. */
	static APlayerController_AF* GetPlayer()
	{
		UWorld* World = GetPlayWorld();
		return World ? Cast<APlayerController_AF>(World->GetFirstPlayerController()) : nullptr;
	}

	static AHeroCharacter_AF* GetHero()
	{
		APlayerController_AF* Player = GetPlayer();
		return Player ? Cast<AHeroCharacter_AF>(Player->GetPawn()) : nullptr;
	}

	/** The input subsystem of the first player. */
	static UEnhancedInputLocalPlayerSubsystem* GetInput()
	{
		APlayerController_AF* Player = GetPlayer();
		return Player && Player->GetLocalPlayer() ? Player->GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	}

	/** True when the layout maps the key to the action. */
	static bool Maps(const UInputConfig_AF* Config, const UInputAction* Action, const FKey& Key)
	{
		for (const FEnhancedActionKeyMapping& Mapping : Config->MappingContext->GetMappings())
		{
			if (Mapping.Action == Action && Mapping.Key == Key)
			{
				return true;
			}
		}
		return false;
	}

	/** What the test remembers between steps. */
	struct FState
	{
		float Yaw = 0.0f;
		FVector Start = FVector::ZeroVector;
	};
}

using namespace GamepadTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FPadStep_AF, TFunction<void()>, Step);
bool FPadStep_AF::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGamepadTest_AF, "Afterform.Map.Gamepad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGamepadTest_AF::RunTest(const FString& Parameters)
{
	// The dead zone itself: a resting stick does nothing, a full tilt is 1, keyboard steps pass.
	TestTrue(TEXT("A slightly worn stick at rest does nothing"), PadInput_AF::ApplyDeadZone(FVector2D(0.12f, 0.08f)).IsNearlyZero());
	TestEqual(TEXT("A full tilt stays a full tilt"), (float)PadInput_AF::ApplyDeadZone(FVector2D(0.0f, 1.0f)).Size(), 1.0f, 0.001f);
	TestEqual(TEXT("W stays a whole step"), (float)PadInput_AF::ApplyDeadZone(FVector2D(0.0f, 1.0f)).Y, 1.0f, 0.001f);
	TestEqual(TEXT("W + D is not faster than W"), (float)PadInput_AF::ApplyDeadZone(FVector2D(1.0f, 1.0f)).Size(), 1.0f, 0.001f);
	TestTrue(TEXT("Just past the zone the hero creeps"), PadInput_AF::ApplyDeadZone(FVector2D(0.0f, 0.3f)).Y < 0.2f);

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_TestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	// Every action has a button on the gamepad; the sticks are mapped to movement and the camera.
	ADD_LATENT_AUTOMATION_COMMAND(FPadStep_AF([this]()
	{
		const AHeroCharacter_AF* Hero = GetHero();
		const UInputConfig_AF* Config = Hero ? Hero->GetInputConfig() : nullptr;
		if (!TestNotNull(TEXT("The hero has its layout"), Config))
		{
			return;
		}
		TestTrue(TEXT("The left stick moves"), Maps(Config, Config->MoveAction, EKeys::Gamepad_Left2D));
		TestTrue(TEXT("The right stick turns the camera by speed"), Config->LookPadAction && Maps(Config, Config->LookPadAction, EKeys::Gamepad_Right2D));
		TestFalse(TEXT("The right stick is not read as mouse counts"), Maps(Config, Config->LookAction, EKeys::Gamepad_Right2D));
		for (const FAbilityInputBinding_AF& Binding : Config->AbilityBindings)
		{
			TestFalse(FString::Printf(TEXT("%s has a gamepad button"), *Binding.InputTag.ToString()), ControlsReference_AF::KeyFor(Hero, Binding.InputTag, true).IsEmpty());
		}
		TestEqual(TEXT("Y is the Awakening"), ControlsReference_AF::KeyFor(Hero, GameplayTags_AF::InputTagUltimate, true), FString(TEXT("Y")));
		TestEqual(TEXT("B is the dodge"), ControlsReference_AF::KeyFor(Hero, GameplayTags_AF::InputTagAbilityOne, true), FString(TEXT("B")));
	}));

	// The prompts follow the setting: 2 = Xbox, 1 = keyboard; 0 = the device touched last.
	ADD_LATENT_AUTOMATION_COMMAND(FPadStep_AF([this]()
	{
		IConsoleVariable* Prompts = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Prompts"));
		APlayerController_AF* Player = GetPlayer();
		if (!TestNotNull(TEXT("Prompt setting"), Prompts) || !Player)
		{
			return;
		}
		Prompts->Set(2, ECVF_SetByCode);
		TestTrue(TEXT("Setting Xbox shows gamepad buttons"), PadInput_AF::GetPromptDevice(Player) == PadInput_AF::EPromptDevice::Gamepad);
		Prompts->Set(1, ECVF_SetByCode);
		TestTrue(TEXT("Setting keyboard shows keys"), PadInput_AF::GetPromptDevice(Player) == PadInput_AF::EPromptDevice::Keyboard);
		Prompts->Set(0, ECVF_SetByCode);
		TestTrue(TEXT("By default the keyboard, until a gamepad is touched"), PadInput_AF::GetPromptDevice(Player) == PadInput_AF::EPromptDevice::Keyboard);
	}));

	// A full tilt of the right stick for one second turns the camera at its speed (about 230 degrees a second), not at
	// hundreds of degrees per frame as the mouse scale did.
	TSharedRef<FState> State = MakeShared<FState>();
	ADD_LATENT_AUTOMATION_COMMAND(FPadStep_AF([State]()
	{
		APlayerController_AF* Player = GetPlayer();
		const AHeroCharacter_AF* Hero = GetHero();
		UEnhancedInputLocalPlayerSubsystem* Input = GetInput();
		if (Player && Hero && Input)
		{
			State->Yaw = Player->GetControlRotation().Yaw;
			Input->StartContinuousInputInjectionForAction(Hero->GetInputConfig()->LookPadAction, FInputActionValue(FVector2D(1.0f, 0.0f)), {}, {});
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FPadStep_AF([this, State]()
	{
		APlayerController_AF* Player = GetPlayer();
		const AHeroCharacter_AF* Hero = GetHero();
		UEnhancedInputLocalPlayerSubsystem* Input = GetInput();
		if (!Player || !Hero || !Input)
		{
			return;
		}
		Input->StopContinuousInputInjectionForAction(Hero->GetInputConfig()->LookPadAction);
		// Unwound over a full second: a turn of 230 degrees reads as -130 after the wrap, so measure the travelled angle.
		float Turned = FRotator::NormalizeAxis(Player->GetControlRotation().Yaw - State->Yaw);
		Turned = Turned < 0.0f ? Turned + 360.0f : Turned;
		TestTrue(FString::Printf(TEXT("The stick turns the camera at a playable speed (%.0f degrees in 1 s)"), Turned), Turned > 120.0f && Turned < 330.0f);
	}));

	// A resting stick that never reaches zero does not walk the hero; a full tilt does.
	ADD_LATENT_AUTOMATION_COMMAND(FPadStep_AF([State]()
	{
		const AHeroCharacter_AF* Hero = GetHero();
		UEnhancedInputLocalPlayerSubsystem* Input = GetInput();
		if (Hero && Input)
		{
			State->Start = Hero->GetActorLocation();
			Input->StartContinuousInputInjectionForAction(Hero->GetInputConfig()->MoveAction, FInputActionValue(FVector2D(0.06f, 0.1f)), {}, {});
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.8f));
	ADD_LATENT_AUTOMATION_COMMAND(FPadStep_AF([this, State]()
	{
		const AHeroCharacter_AF* Hero = GetHero();
		UEnhancedInputLocalPlayerSubsystem* Input = GetInput();
		if (!Hero || !Input)
		{
			return;
		}
		TestTrue(TEXT("A drifting stick does not move the hero"), FVector::Dist2D(Hero->GetActorLocation(), State->Start) < 50.0f);
		Input->StopContinuousInputInjectionForAction(Hero->GetInputConfig()->MoveAction);
		State->Start = Hero->GetActorLocation();
		Input->StartContinuousInputInjectionForAction(Hero->GetInputConfig()->MoveAction, FInputActionValue(FVector2D(0.0f, 1.0f)), {}, {});
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.8f));
	ADD_LATENT_AUTOMATION_COMMAND(FPadStep_AF([this, State]()
	{
		const AHeroCharacter_AF* Hero = GetHero();
		UEnhancedInputLocalPlayerSubsystem* Input = GetInput();
		if (!Hero || !Input)
		{
			return;
		}
		Input->StopContinuousInputInjectionForAction(Hero->GetInputConfig()->MoveAction);
		const float Moved = FVector::Dist2D(Hero->GetActorLocation(), State->Start);
		TestTrue(FString::Printf(TEXT("A full tilt walks the hero (%.0f cm)"), Moved), Moved > 500.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
