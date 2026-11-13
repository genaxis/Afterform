#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/Object.h"
#include "InputConfig_AF.generated.h"

class UInputAction;
class UInputMappingContext;

/** One ability input action and the gameplay tag it sends to the ability system. */
USTRUCT()
struct AFTERFORM_API FAbilityInputBinding_AF
{
	GENERATED_BODY()

	/** Enhanced Input action. */
	UPROPERTY()
	TObjectPtr<UInputAction> Action;

	/** Input tag sent to the ability system (InputTag.*). */
	UPROPERTY()
	FGameplayTag InputTag;

	/** True for actions that use a Hold trigger: their "press" is the Triggered event, not Started. */
	UPROPERTY()
	bool bPressOnTriggered = false;

	/**
	 * Action whose Completed event means "released". Empty = Action itself.
	 * Hold actions fire Completed right after triggering, so they listen to the plain button action instead
	 * (needed to release a drawn bow when the button actually goes up).
	 */
	UPROPERTY()
	TObjectPtr<UInputAction> ReleaseAction;
};

/**
 * Default keyboard / mouse / gamepad layout of Afterform (GDD 21.15, 21.16), built in code.
 * This makes the game playable without any input assets. Later the same actions can be
 * moved into editor assets to support key remapping (GDD 21.17).
 */
UCLASS(Transient)
class AFTERFORM_API UInputConfig_AF : public UObject
{
	GENERATED_BODY()

public:
	/** Creates the default layout. Outer keeps the created objects alive. */
	static UInputConfig_AF* CreateDefaultConfig(UObject* Outer);

	/** Mapping context with every default key. */
	UPROPERTY()
	TObjectPtr<UInputMappingContext> MappingContext;

	/** Movement (2D axis). */
	UPROPERTY()
	TObjectPtr<UInputAction> MoveAction;

	/** Camera look with the mouse (2D axis, counts of the mouse). */
	UPROPERTY()
	TObjectPtr<UInputAction> LookAction;

	/** Camera look with the right stick (2D axis, -1..1): a turning speed, so it is scaled by time (owner's gamepad test, 2026-11-07). */
	UPROPERTY()
	TObjectPtr<UInputAction> LookPadAction;

	/** Sprint while held (Left Shift / left stick click). The normal pace is a jog. */
	UPROPERTY()
	TObjectPtr<UInputAction> SprintAction;

	/** Walk mode on / off (N). */
	UPROPERTY()
	TObjectPtr<UInputAction> WalkAction;

	/** Ping (middle mouse button / D-pad up). */
	UPROPERTY()
	TObjectPtr<UInputAction> PingAction;

	/** Actions that drive abilities through input tags. */
	UPROPERTY()
	TArray<FAbilityInputBinding_AF> AbilityBindings;

private:
	/** Creates one input action object. */
	UInputAction* MakeAction(const TCHAR* Name, bool bAxis2D);

	/**
	 * Creates a button action bound to InputTag with the given keys. HoldSeconds > 0 turns it into a hold action.
	 * ReleaseAction: see FAbilityInputBinding_AF::ReleaseAction.
	 */
	UInputAction* AddAbilityAction(const TCHAR* Name, const FGameplayTag& InputTag, const TArray<FKey>& Keys, float HoldSeconds = 0.0f, UInputAction* ReleaseAction = nullptr);
};
