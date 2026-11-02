#include "Core/ELPlayerController.h"

#include "Core/ELPlayerState.h"
#include "Core/ELRunSubsystem.h"

#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Core/ELDebugSubsystem.h"
#include "Core/ELPlayerState.h"
#include "UI/ELControlsReference.h"
#include "Engine/World.h"

void AELPlayerController::ClientShowMessage_Implementation(const FText& Message, float Duration)
{
	CenterMessage = Message;
	CenterMessageEndTime = GetWorld() ? GetWorld()->GetTimeSeconds() + Duration : 0.0f;
}

void AELPlayerController::ShareReturnTree()
{
	const UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	if (!Run || !IsLocalController())
	{
		return;
	}
	if (HasAuthority())
	{
		ServerSetTreeNodes_Implementation(Run->GetTreeNodes());
	}
	else
	{
		ServerSetTreeNodes(Run->GetTreeNodes());
	}
}

void AELPlayerController::ServerSetTreeNodes_Implementation(const TArray<FString>& Nodes)
{
	if (AELPlayerState* TreeOwner = GetPlayerState<AELPlayerState>())
	{
		TreeOwner->SetTreeNodes(Nodes);
	}
}

void AELPlayerController::ClientBankAttempt_Implementation(const FELWallet& Kept, const FString& RunId, int32 Depth, uint8 Outcome)
{
	if (UELRunSubsystem* Run = UELRunSubsystem::Get(this))
	{
		Run->BankForGuest(Kept, RunId, Depth, (EELAttemptOutcome)Outcome);
	}
}

namespace ELDamageNumbersSettings
{
	/** GDD 21.22: damage numbers must be configurable (1 = shown, 0 = off). */
	static TAutoConsoleVariable<int32> CVarDamageNumbers(TEXT("Afterform.DamageNumbers"), 1,
		TEXT("Floating damage numbers of your own hits: 1 = shown, 0 = off (GDD 21.22)."));
}

void AELPlayerController::ClientNotifyHit_Implementation(bool bWeakPoint, float Damage, FVector_NetQuantize Location, bool bBrokeGuard, AActor* Target)
{
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	LastHitTime = Now;
	bLastHitWeakPoint = bWeakPoint;

	DamageNumbers.RemoveAll([Now](const FELDamageNumber& Number) { return Now - Number.Time > DamageNumberLifetime; });
	if (ELDamageNumbersSettings::CVarDamageNumbers.GetValueOnGameThread() == 0 || Damage <= 0.0f)
	{
		return;
	}

	// A quick follow-up on the same target grows its number (and makes it pop again) instead of adding another.
	FELDamageNumber* Same = Target ? DamageNumbers.FindByPredicate([Target, Now](const FELDamageNumber& Number)
	{
		return Number.Target.Get() == Target && Now - Number.Time < DamageNumberMergeTime;
	}) : nullptr;
	if (Same)
	{
		Same->Damage += Damage;
		Same->Location = Location;
		Same->bWeakPoint |= bWeakPoint;
		Same->bBrokeGuard |= bBrokeGuard;
		Same->Time = Now;
		++Same->Hits;
		return;
	}

	// Numbers of different targets alive together sit at alternating sides so they do not cover each other.
	FELDamageNumber Number;
	Number.Location = Location;
	Number.Damage = Damage;
	Number.bWeakPoint = bWeakPoint;
	Number.bBrokeGuard = bBrokeGuard;
	Number.Time = Now;
	Number.StartTime = Now;
	Number.Target = Target;
	static const float Sides[] = { 50.0f, -50.0f, 110.0f, -110.0f };
	Number.Side = Sides[DamageNumbers.Num() % UE_ARRAY_COUNT(Sides)];
	DamageNumbers.Add(Number);
}

void AELPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// A new map has a new player state: it learns again what the player has returned.
	ShareReturnTree();

	// GDD 4.2: the hero and the attack direction stay visible - no looking from under the floor or straight down.
	if (PlayerCameraManager)
	{
		PlayerCameraManager->ViewPitchMin = CameraPitchMin;
		PlayerCameraManager->ViewPitchMax = CameraPitchMax;
	}
}

void AELPlayerController::SetControlsOpen(bool bOpen)
{
	if (bControlsOpen == bOpen)
	{
		return;
	}
	bControlsOpen = bOpen;
	// Single player: reading the controls pauses the fight (GDD 21.15: Esc - pause). In co-op the game goes on.
	if (bOpen && GetNetMode() == NM_Standalone && !IsPaused())
	{
		bPausedByControls = SetPause(true);
	}
	else if (!bOpen && bPausedByControls)
	{
		SetPause(false);
		bPausedByControls = false;
	}
}

void AELPlayerController::SetControlsPage(int32 Page)
{
	ControlsPage = (Page % ELControlsReference::PageCount + ELControlsReference::PageCount) % ELControlsReference::PageCount;
}

bool AELPlayerController::HandleControlsKey(const FKey& Key)
{
	if (Key == EKeys::Right || Key == EKeys::D || Key == EKeys::MouseScrollDown || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::PageDown)
	{
		SetControlsPage(ControlsPage + 1);
		return true;
	}
	if (Key == EKeys::Left || Key == EKeys::A || Key == EKeys::MouseScrollUp || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::PageUp)
	{
		SetControlsPage(ControlsPage - 1);
		return true;
	}
	static const FKey PageKeys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five };
	for (int32 Page = 0; Page < UE_ARRAY_COUNT(PageKeys) && Page < ELControlsReference::PageCount; ++Page)
	{
		if (Key == PageKeys[Page])
		{
			SetControlsPage(Page);
			return true;
		}
	}
	if (Key == EKeys::Gamepad_FaceButton_Right)
	{
		SetControlsOpen(false);
		return true;
	}
	return false;
}

void AELPlayerController::SetFreeCursor(bool bShow)
{
	if (bFreeCursor == bShow)
	{
		return;
	}
	bFreeCursor = bShow;
	bShowMouseCursor = bShow;
	// The look input is a counter: one "ignore" while the cursor is out, taken back when it hides.
	SetIgnoreLookInput(bShow);
	if (bShow)
	{
		// Game and UI: keys and clicks still reach the hero, and the cursor stays visible while a button is held.
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		SetInputMode(Mode);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
	}
}

bool AELPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	// Left Alt: the cursor comes out while it is held; a short tap keeps it out until the next press.
	if (Params.Key == EKeys::LeftAlt)
	{
		const double Now = FPlatformTime::Seconds();
		if (Params.Event == IE_Pressed)
		{
			if (bFreeCursorPinned)
			{
				bFreeCursorPinned = false;
				FreeCursorPressTime = -1.0;
				SetFreeCursor(false);
			}
			else
			{
				FreeCursorPressTime = Now;
				SetFreeCursor(true);
			}
		}
		else if (Params.Event == IE_Released && FreeCursorPressTime >= 0.0)
		{
			bFreeCursorPinned = Now - FreeCursorPressTime < FreeCursorTapTime;
			FreeCursorPressTime = -1.0;
			SetFreeCursor(bFreeCursorPinned);
		}
		return true;
	}

	// The controls reference: F2 / Esc open and close it. While it is open, presses go to it, never to the hero
	// (releases still pass, so a key held when it opened does not stay "held" in the game).
	if (Params.Event == IE_Pressed && (Params.Key == EKeys::F2 || Params.Key == EKeys::Escape || Params.Key == EKeys::Gamepad_Special_Right))
	{
		SetControlsOpen(!bControlsOpen);
		return true;
	}
	if (bControlsOpen && Params.Event != IE_Released && Params.Key != EKeys::F1)
	{
		if (Params.Event == IE_Pressed)
		{
			HandleControlsKey(Params.Key);
		}
		return true;
	}

#if !UE_BUILD_SHIPPING
	UELDebugSubsystem* Debug = UELDebugSubsystem::Get(this);
	if (Debug && Params.Event == IE_Pressed)
	{
		// F1 is taken before the engine's debug bindings (which would switch the view to wireframe).
		if (Params.Key == EKeys::F1)
		{
			Debug->SetPanelOpen(!Debug->IsPanelOpen());
			return true;
		}
		static const FKey Digits[] = { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
		for (int32 Digit = 0; Debug->IsPanelOpen() && Digit < 10; ++Digit)
		{
			if (Params.Key == Digits[Digit])
			{
				Debug->HandlePanelKey(Digit);
				return true;
			}
		}
	}
#endif
	return Super::InputKey(Params);
}

void AELPlayerController::PostProcessInput(const float DeltaTime, const bool bGamePaused)
{
	if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
	{
		AbilitySystem->ProcessAbilityInput(DeltaTime, bGamePaused);
	}

	Super::PostProcessInput(DeltaTime, bGamePaused);
}

UELAbilitySystemComponent* AELPlayerController::GetELAbilitySystem() const
{
	const AELPlayerState* ELPlayerState = GetPlayerState<AELPlayerState>();
	return ELPlayerState ? ELPlayerState->GetELAbilitySystem() : nullptr;
}
