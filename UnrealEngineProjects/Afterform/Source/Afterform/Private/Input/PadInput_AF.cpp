#include "Input/PadInput_AF.h"

#include "Core/PlayerController_AF.h"
#include "HAL/IConsoleManager.h"

namespace PadInputValues_AF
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

int32 PadInput_AF::GetPromptSetting()
{
	return FMath::Clamp(PadInputValues_AF::CVarPrompts.GetValueOnGameThread(), 0, 2);
}

PadInput_AF::EPromptDevice PadInput_AF::GetPromptDevice(const APlayerController* Player)
{
	switch (GetPromptSetting())
	{
	case 1:
		return EPromptDevice::Keyboard;
	case 2:
		return EPromptDevice::Gamepad;
	default:
	{
		const APlayerController_AF* Player_AF = Cast<APlayerController_AF>(Player);
		return Player_AF && Player_AF->IsUsingGamepad() ? EPromptDevice::Gamepad : EPromptDevice::Keyboard;
	}
	}
}

float PadInput_AF::GetDeadZone()
{
	// 0-100% on the menu slider (owner, 2026-11-09); a full dead zone leaves only the last hair of the stick (0.98).
	return FMath::Clamp(PadInputValues_AF::CVarDeadZone.GetValueOnGameThread(), 0.0f, 0.98f);
}

float PadInput_AF::GetLookSpeed()
{
	// 0-200% on the menu slider (owner, 2026-11-09): 0 stops the stick camera.
	return FMath::Clamp(PadInputValues_AF::CVarLookSpeed.GetValueOnGameThread(), 0.0f, 3.0f);
}

bool PadInput_AF::IsLookInverted()
{
	return PadInputValues_AF::CVarInvertY.GetValueOnGameThread() != 0;
}

FVector2D PadInput_AF::ApplyDeadZone(const FVector2D& Value)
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
