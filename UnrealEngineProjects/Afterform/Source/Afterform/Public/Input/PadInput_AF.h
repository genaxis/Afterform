#pragma once

#include "CoreMinimal.h"

class APlayerController;

/**
 * Gamepad settings and button prompts (owner's gamepad test of 2026-11-07: the sticks did not work, and the interface
 * showed only keyboard keys). The values live in console variables, so the menu changes them and the save subsystem
 * keeps them: Afterform.Pad.DeadZone, Afterform.Pad.LookSpeed, Afterform.Pad.InvertY, Afterform.Prompts.
 */
namespace PadInput_AF
{
	/** Which buttons the interface shows. */
	enum class EPromptDevice : uint8
	{
		/** Keyboard and mouse keys. */
		Keyboard,

		/** Xbox gamepad buttons. */
		Gamepad
	};

	/** The prompt setting: 0 = follow the last used device, 1 = keyboard and mouse, 2 = Xbox gamepad. */
	AFTERFORM_API int32 GetPromptSetting();

	/** Which buttons to show to this player now (the setting, or the device it touched last). */
	AFTERFORM_API EPromptDevice GetPromptDevice(const APlayerController* Player);

	/** Radial dead zone of the sticks, 0..0.5 (share of the full tilt that does nothing). */
	AFTERFORM_API float GetDeadZone();

	/** Camera speed of the right stick, x1 = the normal speed. */
	AFTERFORM_API float GetLookSpeed();

	/** True when pushing the right stick up looks down. */
	AFTERFORM_API bool IsLookInverted();

	/**
	 * A stick value with the radial dead zone taken out: zero inside it, then rescaled so the edge of the zone is 0 and the
	 * full tilt is 1. Keyboard values (whole steps) pass unchanged. Never longer than 1.
	 */
	AFTERFORM_API FVector2D ApplyDeadZone(const FVector2D& Value);

	/** Camera turning speeds of the right stick at full tilt, degrees per second at x1. */
	inline constexpr float LookYawSpeed = 230.0f;
	inline constexpr float LookPitchSpeed = 150.0f;

	/** Response curve of the right stick: small tilts aim finely, a full tilt turns fast. */
	inline constexpr float LookCurve = 1.7f;
}
