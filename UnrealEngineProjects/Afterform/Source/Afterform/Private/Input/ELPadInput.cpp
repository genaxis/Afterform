#include "Input/ELPadInput.h"

#include "Core/ELPlayerController.h"
#include "HAL/IConsoleManager.h"

namespace ELPadInputValues
{
	static TAutoConsoleVariable<float> CVarDeadZone(TEXT("Afterform.Pad.DeadZone"), 0.2f,
		TEXT("Radial dead zone of the gamepad sticks, 0..0.5 (share of the full tilt that does nothing)."), ECVF_Default);

	static TAutoConsoleVariable<float> CVarLookSpeed(TEXT("Afterform.Pad.LookSpeed"), 1.0f,
		TEXT("Camera speed of the right stick, 1 = normal."), ECVF_Default);

	static TAutoConsoleVariable<int32> CVarInvertY(TEXT("Afterform.Pad.InvertY"), 0,
		TEXT("1 = pushing the right stick up looks down."), ECVF_Default);

	static TAutoConsoleVariable<int32> CVarPrompts(TEXT("Afterform.Prompts"), 0,
		TEXT("Button prompts: 0 = the device used last, 1 = keyboard and mouse, 2 = Xbox gamepad."), ECVF_Default);
}

int32 ELPadInput::GetPromptSetting()
{
	return FMath::Clamp(ELPadInputValues::CVarPrompts.GetValueOnGameThread(), 0, 2);
}

ELPadInput::EPromptDevice ELPadInput::GetPromptDevice(const APlayerController* Player)
{
	switch (GetPromptSetting())
	{
	case 1:
		return EPromptDevice::Keyboard;
	case 2:
		return EPromptDevice::Gamepad;
	default:
	{
		const AELPlayerController* ELPlayer = Cast<AELPlayerController>(Player);
		return ELPlayer && ELPlayer->IsUsingGamepad() ? EPromptDevice::Gamepad : EPromptDevice::Keyboard;
	}
	}
}

float ELPadInput::GetDeadZone()
{
	return FMath::Clamp(ELPadInputValues::CVarDeadZone.GetValueOnGameThread(), 0.0f, 0.5f);
}

float ELPadInput::GetLookSpeed()
{
	return FMath::Clamp(ELPadInputValues::CVarLookSpeed.GetValueOnGameThread(), 0.2f, 3.0f);
}

bool ELPadInput::IsLookInverted()
{
	return ELPadInputValues::CVarInvertY.GetValueOnGameThread() != 0;
}

FVector2D ELPadInput::ApplyDeadZone(const FVector2D& Value)
{
	const float Length = Value.Size();
	const float Zone = GetDeadZone();
	if (Length <= Zone || Length <= KINDA_SMALL_NUMBER)
	{
		return FVector2D::ZeroVector;
	}
	// Whole keyboard steps (W + D gives a length of 1.41) only get their length cut to 1.
	const float Scaled = FMath::Clamp((Length - Zone) / FMath::Max(1.0f - Zone, 0.01f), 0.0f, 1.0f);
	return Value / Length * Scaled;
}
