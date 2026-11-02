#include "Input/ELInputConfig.h"

#include "Core/ELGameplayTags.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputTriggers.h"

UELInputConfig* UELInputConfig::CreateDefaultConfig(UObject* Outer)
{
	UELInputConfig* Config = NewObject<UELInputConfig>(Outer, TEXT("ELDefaultInputConfig"));
	Config->MappingContext = NewObject<UInputMappingContext>(Config, TEXT("IMC_ELDefault"));

	// ---------- Movement: WASD builds a 2D vector, the left stick already is one ----------
	Config->MoveAction = Config->MakeAction(TEXT("IA_ELMove"), true);
	UInputMappingContext* Context = Config->MappingContext;
	{
		// W: +Y (forward). The key gives X, so swap axes.
		FEnhancedActionKeyMapping& Forward = Context->MapKey(Config->MoveAction, EKeys::W);
		Forward.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Context));

		// S: -Y.
		FEnhancedActionKeyMapping& Back = Context->MapKey(Config->MoveAction, EKeys::S);
		Back.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Context));
		Back.Modifiers.Add(NewObject<UInputModifierNegate>(Context));

		// D: +X.
		Context->MapKey(Config->MoveAction, EKeys::D);

		// A: -X.
		FEnhancedActionKeyMapping& Left = Context->MapKey(Config->MoveAction, EKeys::A);
		Left.Modifiers.Add(NewObject<UInputModifierNegate>(Context));

		Context->MapKey(Config->MoveAction, EKeys::Gamepad_Left2D);
	}

	// ---------- Camera ----------
	Config->LookAction = Config->MakeAction(TEXT("IA_ELLook"), true);
	Context->MapKey(Config->LookAction, EKeys::Mouse2D);
	Context->MapKey(Config->LookAction, EKeys::Gamepad_Right2D);

	// ---------- Pace and ping (not abilities) ----------
	Config->SprintAction = Config->MakeAction(TEXT("IA_ELSprint"), false);
	// Shift also dashes (IA_ELDash below): the sprint must let the key through.
	Config->SprintAction->bConsumeInput = false;
	Context->MapKey(Config->SprintAction, EKeys::LeftShift);
	Context->MapKey(Config->SprintAction, EKeys::Gamepad_LeftThumbstick);
	Config->WalkAction = Config->MakeAction(TEXT("IA_ELWalk"), false);
	Context->MapKey(Config->WalkAction, EKeys::N);
	Config->PingAction = Config->MakeAction(TEXT("IA_ELPing"), false);
	Context->MapKey(Config->PingAction, EKeys::MiddleMouseButton);
	Context->MapKey(Config->PingAction, EKeys::Gamepad_DPad_Up);

	// ---------- Actions (GDD 21.15 keyboard, 21.16 gamepad) ----------
	// Movement of 2026-11-02 (the Deadlock way): Shift dashes on the press and keeps the sprint while held (the sprint action
	// above shares the key), Ctrl slides out of a run, Space jumps and jumps again in the air. The dodge stays on E.
	Config->AddAbilityAction(TEXT("IA_ELJump"), ELGameplayTags::InputTagJump, { EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom });
	Config->AddAbilityAction(TEXT("IA_ELDash"), ELGameplayTags::InputTagDash, { EKeys::LeftShift, EKeys::Gamepad_LeftThumbstick });
	Config->AddAbilityAction(TEXT("IA_ELSlide"), ELGameplayTags::InputTagSlide, { EKeys::LeftControl, EKeys::Gamepad_RightThumbstick });
	UInputAction* PrimaryAction = Config->AddAbilityAction(TEXT("IA_ELAttackPrimary"), ELGameplayTags::InputTagAttackPrimary, { EKeys::LeftMouseButton, EKeys::Gamepad_RightTrigger });
	Config->AddAbilityAction(TEXT("IA_ELAttackHeavy"), ELGameplayTags::InputTagAttackHeavy, { EKeys::LeftMouseButton, EKeys::Gamepad_RightTrigger }, 0.35f, PrimaryAction);
	Config->AddAbilityAction(TEXT("IA_ELAttackSecondary"), ELGameplayTags::InputTagAttackSecondary, { EKeys::RightMouseButton, EKeys::Gamepad_LeftTrigger });
	Config->AddAbilityAction(TEXT("IA_ELAttackMelee"), ELGameplayTags::InputTagAttackMelee, { EKeys::V });
	Config->AddAbilityAction(TEXT("IA_ELAbilityOne"), ELGameplayTags::InputTagAbilityOne, { EKeys::E, EKeys::Gamepad_RightShoulder, EKeys::Gamepad_FaceButton_Right });
	Config->AddAbilityAction(TEXT("IA_ELAbilityTwo"), ELGameplayTags::InputTagAbilityTwo, { EKeys::Q, EKeys::Gamepad_LeftShoulder });
	Config->AddAbilityAction(TEXT("IA_ELAbilityThree"), ELGameplayTags::InputTagAbilityThree, { EKeys::X });
	Config->AddAbilityAction(TEXT("IA_ELSpecial"), ELGameplayTags::InputTagSpecial, { EKeys::C, EKeys::Gamepad_FaceButton_Top });
	Config->AddAbilityAction(TEXT("IA_ELUltimate"), ELGameplayTags::InputTagUltimate, { EKeys::Z });
	Config->AddAbilityAction(TEXT("IA_ELInteract"), ELGameplayTags::InputTagInteract, { EKeys::F, EKeys::Gamepad_FaceButton_Left });

	return Config;
}

UInputAction* UELInputConfig::MakeAction(const TCHAR* Name, bool bAxis2D)
{
	UInputAction* Action = NewObject<UInputAction>(this, Name);
	Action->ValueType = bAxis2D ? EInputActionValueType::Axis2D : EInputActionValueType::Boolean;
	return Action;
}

UInputAction* UELInputConfig::AddAbilityAction(const TCHAR* Name, const FGameplayTag& InputTag, const TArray<FKey>& Keys, float HoldSeconds, UInputAction* ReleaseAction)
{
	UInputAction* Action = MakeAction(Name, false);

	// Several actions share a key (tap LMB = light attack, hold LMB = heavy attack): never swallow the key.
	Action->bConsumeInput = false;

	for (const FKey& Key : Keys)
	{
		FEnhancedActionKeyMapping& Mapping = MappingContext->MapKey(Action, Key);
		if (HoldSeconds > 0.0f)
		{
			UInputTriggerHold* Hold = NewObject<UInputTriggerHold>(MappingContext);
			Hold->HoldTimeThreshold = HoldSeconds;
			Hold->bIsOneShot = true;
			Mapping.Triggers.Add(Hold);
		}
	}

	FELAbilityInputBinding Binding;
	Binding.Action = Action;
	Binding.InputTag = InputTag;
	Binding.bPressOnTriggered = HoldSeconds > 0.0f;
	Binding.ReleaseAction = ReleaseAction;
	AbilityBindings.Add(Binding);
	return Action;
}
