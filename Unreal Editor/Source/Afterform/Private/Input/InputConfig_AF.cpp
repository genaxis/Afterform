#include "Input/InputConfig_AF.h"

#include "Core/GameplayTags_AF.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputTriggers.h"

UInputConfig_AF* UInputConfig_AF::CreateDefaultConfig(UObject* Outer)
{
	UInputConfig_AF* Config = NewObject<UInputConfig_AF>(Outer, TEXT("DefaultInputConfig_AF"));
	Config->MappingContext = NewObject<UInputMappingContext>(Config, TEXT("IMC_Default"));

	// ---------- Movement: WASD builds a 2D vector, the left stick already is one ----------
	Config->MoveAction = Config->MakeAction(TEXT("IA_Move"), true);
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

	// ---------- Camera: the mouse turns by its counts, the right stick by a speed (AHeroCharacter_AF::InputLookPad) ----------
	Config->LookAction = Config->MakeAction(TEXT("IA_Look"), true);
	Context->MapKey(Config->LookAction, EKeys::Mouse2D);
	Config->LookPadAction = Config->MakeAction(TEXT("IA_LookPad"), true);
	Context->MapKey(Config->LookPadAction, EKeys::Gamepad_Right2D);

	// ---------- Pace and ping (not abilities) ----------
	// No run key since 2026-11-02: the run builds up by itself and Shift only dashes (IA_Dash below).
	Config->SprintAction = Config->MakeAction(TEXT("IA_Sprint"), false);
	Config->WalkAction = Config->MakeAction(TEXT("IA_Walk"), false);
	Context->MapKey(Config->WalkAction, EKeys::N);
	Context->MapKey(Config->WalkAction, EKeys::Gamepad_DPad_Left);
	Config->PingAction = Config->MakeAction(TEXT("IA_Ping"), false);
	Context->MapKey(Config->PingAction, EKeys::MiddleMouseButton);
	Context->MapKey(Config->PingAction, EKeys::Gamepad_DPad_Up);

	// ---------- Actions (GDD 21.15 keyboard, 21.16 gamepad) ----------
	// Movement of 2026-11-02: Shift dashes, Ctrl slides out of a run, Space jumps and jumps again in the
	// air. E is the hero's own dodge (only some heroes have one since 2026-11-07).
	// The Xbox layout of 2026-11-07 (every action has a button): A jump, B dodge, X interact, Y Awakening, RB / LB the
	// abilities Q / X, RT attack (hold = heavy), LT stance or aim, L3 dash, R3 slide, D-pad: up ping, down special,
	// left walk, right melee; Menu = pause, View = the controls reference.
	Config->AddAbilityAction(TEXT("IA_Jump"), GameplayTags_AF::InputTagJump, { EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom });
	Config->AddAbilityAction(TEXT("IA_Dash"), GameplayTags_AF::InputTagDash, { EKeys::LeftShift, EKeys::Gamepad_LeftThumbstick });
	Config->AddAbilityAction(TEXT("IA_Slide"), GameplayTags_AF::InputTagSlide, { EKeys::LeftControl, EKeys::Gamepad_RightThumbstick });
	UInputAction* PrimaryAction = Config->AddAbilityAction(TEXT("IA_AttackPrimary"), GameplayTags_AF::InputTagAttackPrimary, { EKeys::LeftMouseButton, EKeys::Gamepad_RightTrigger });
	Config->AddAbilityAction(TEXT("IA_AttackHeavy"), GameplayTags_AF::InputTagAttackHeavy, { EKeys::LeftMouseButton, EKeys::Gamepad_RightTrigger }, 0.35f, PrimaryAction);
	Config->AddAbilityAction(TEXT("IA_AttackSecondary"), GameplayTags_AF::InputTagAttackSecondary, { EKeys::RightMouseButton, EKeys::Gamepad_LeftTrigger });
	Config->AddAbilityAction(TEXT("IA_AttackMelee"), GameplayTags_AF::InputTagAttackMelee, { EKeys::V, EKeys::Gamepad_DPad_Right });
	Config->AddAbilityAction(TEXT("IA_AbilityOne"), GameplayTags_AF::InputTagAbilityOne, { EKeys::E, EKeys::Gamepad_FaceButton_Right });
	Config->AddAbilityAction(TEXT("IA_AbilityTwo"), GameplayTags_AF::InputTagAbilityTwo, { EKeys::Q, EKeys::Gamepad_RightShoulder });
	Config->AddAbilityAction(TEXT("IA_AbilityThree"), GameplayTags_AF::InputTagAbilityThree, { EKeys::X, EKeys::Gamepad_LeftShoulder });
	Config->AddAbilityAction(TEXT("IA_Special"), GameplayTags_AF::InputTagSpecial, { EKeys::C, EKeys::Gamepad_DPad_Down });
	Config->AddAbilityAction(TEXT("IA_Ultimate"), GameplayTags_AF::InputTagUltimate, { EKeys::Z, EKeys::Gamepad_FaceButton_Top });
	Config->AddAbilityAction(TEXT("IA_ZartEnhance"), GameplayTags_AF::InputTagZartEnhance, { EKeys::ThumbMouseButton, EKeys::Gamepad_LeftShoulder });
	Config->AddAbilityAction(TEXT("IA_ZartAwakening"), GameplayTags_AF::InputTagZartAwakening, { EKeys::R, EKeys::Gamepad_FaceButton_Top });
	Config->AddAbilityAction(TEXT("IA_Interact"), GameplayTags_AF::InputTagInteract, { EKeys::F, EKeys::Gamepad_FaceButton_Left });

	return Config;
}

UInputAction* UInputConfig_AF::MakeAction(const TCHAR* Name, bool bAxis2D)
{
	UInputAction* Action = NewObject<UInputAction>(this, Name);
	Action->ValueType = bAxis2D ? EInputActionValueType::Axis2D : EInputActionValueType::Boolean;
	return Action;
}

UInputAction* UInputConfig_AF::AddAbilityAction(const TCHAR* Name, const FGameplayTag& InputTag, const TArray<FKey>& Keys, float HoldSeconds, UInputAction* ReleaseAction)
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

	FAbilityInputBinding_AF Binding;
	Binding.Action = Action;
	Binding.InputTag = InputTag;
	Binding.bPressOnTriggered = HoldSeconds > 0.0f;
	Binding.ReleaseAction = ReleaseAction;
	AbilityBindings.Add(Binding);
	return Action;
}
