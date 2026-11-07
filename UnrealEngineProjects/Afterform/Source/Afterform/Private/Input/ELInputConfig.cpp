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

	// ---------- Camera: the mouse turns by its counts, the right stick by a speed (AELHeroCharacter::InputLookPad) ----------
	Config->LookAction = Config->MakeAction(TEXT("IA_ELLook"), true);
	Context->MapKey(Config->LookAction, EKeys::Mouse2D);
	Config->LookPadAction = Config->MakeAction(TEXT("IA_ELLookPad"), true);
	Context->MapKey(Config->LookPadAction, EKeys::Gamepad_Right2D);

	// ---------- Pace and ping (not abilities) ----------
	// No run key since 2026-11-02: the run builds up by itself and Shift only dashes (IA_ELDash below).
	Config->SprintAction = Config->MakeAction(TEXT("IA_ELSprint"), false);
	Config->WalkAction = Config->MakeAction(TEXT("IA_ELWalk"), false);
	Context->MapKey(Config->WalkAction, EKeys::N);
	Context->MapKey(Config->WalkAction, EKeys::Gamepad_DPad_Left);
	Config->PingAction = Config->MakeAction(TEXT("IA_ELPing"), false);
	Context->MapKey(Config->PingAction, EKeys::MiddleMouseButton);
	Context->MapKey(Config->PingAction, EKeys::Gamepad_DPad_Up);

	// ---------- Actions (GDD 21.15 keyboard, 21.16 gamepad) ----------
	// Movement of 2026-11-02 (the Deadlock way): Shift dashes, Ctrl slides out of a run, Space jumps and jumps again in the
	// air. E is the hero's own dodge (only some heroes have one since 2026-11-07).
	// The Xbox layout of 2026-11-07 (every action has a button): A jump, B dodge, X interact, Y Awakening, RB / LB the
	// abilities Q / X, RT attack (hold = heavy), LT stance or aim, L3 dash, R3 slide, D-pad: up ping, down special,
	// left walk, right melee; Menu = pause, View = the controls reference.
	Config->AddAbilityAction(TEXT("IA_ELJump"), ELGameplayTags::InputTagJump, { EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom });
	Config->AddAbilityAction(TEXT("IA_ELDash"), ELGameplayTags::InputTagDash, { EKeys::LeftShift, EKeys::Gamepad_LeftThumbstick });
	Config->AddAbilityAction(TEXT("IA_ELSlide"), ELGameplayTags::InputTagSlide, { EKeys::LeftControl, EKeys::Gamepad_RightThumbstick });
	UInputAction* PrimaryAction = Config->AddAbilityAction(TEXT("IA_ELAttackPrimary"), ELGameplayTags::InputTagAttackPrimary, { EKeys::LeftMouseButton, EKeys::Gamepad_RightTrigger });
	Config->AddAbilityAction(TEXT("IA_ELAttackHeavy"), ELGameplayTags::InputTagAttackHeavy, { EKeys::LeftMouseButton, EKeys::Gamepad_RightTrigger }, 0.35f, PrimaryAction);
	Config->AddAbilityAction(TEXT("IA_ELAttackSecondary"), ELGameplayTags::InputTagAttackSecondary, { EKeys::RightMouseButton, EKeys::Gamepad_LeftTrigger });
	Config->AddAbilityAction(TEXT("IA_ELAttackMelee"), ELGameplayTags::InputTagAttackMelee, { EKeys::V, EKeys::Gamepad_DPad_Right });
	Config->AddAbilityAction(TEXT("IA_ELAbilityOne"), ELGameplayTags::InputTagAbilityOne, { EKeys::E, EKeys::Gamepad_FaceButton_Right });
	Config->AddAbilityAction(TEXT("IA_ELAbilityTwo"), ELGameplayTags::InputTagAbilityTwo, { EKeys::Q, EKeys::Gamepad_RightShoulder });
	Config->AddAbilityAction(TEXT("IA_ELAbilityThree"), ELGameplayTags::InputTagAbilityThree, { EKeys::X, EKeys::Gamepad_LeftShoulder });
	Config->AddAbilityAction(TEXT("IA_ELSpecial"), ELGameplayTags::InputTagSpecial, { EKeys::C, EKeys::Gamepad_DPad_Down });
	Config->AddAbilityAction(TEXT("IA_ELUltimate"), ELGameplayTags::InputTagUltimate, { EKeys::Z, EKeys::Gamepad_FaceButton_Top });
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
