#include "Core/ELPlayerController.h"

#include "Characters/ELHeroCharacter.h"
#include "Core/ELPlayerState.h"
#include "Core/ELRunSubsystem.h"

#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Core/ELDebugSubsystem.h"
#include "Core/ELPlayerState.h"
#include "Core/ELSaveSubsystem.h"
#include "UI/ELControlsReference.h"
#include "Engine/World.h"
#include "Core/ELSessionSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"

const TCHAR* AELPlayerController::HubMap = TEXT("/Game/Afterform/Maps/L_ELInterworld");

namespace ELMenuRules
{
	/** 0 skips the main menu at the start (quick checks in the editor); the game always shows it. */
	static TAutoConsoleVariable<int32> CVarTitle(TEXT("Afterform.Menu.Title"), 1,
		TEXT("1 = the main menu greets the player at the start of the game, 0 = the game starts in the Interworld at once."));
}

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

void AELPlayerController::ClientNoteGuardian_Implementation(FName Code)
{
	UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	if (Run && Run->NoteGuardian(Code))
	{
		ClientShowMessage(NSLOCTEXT("Afterform", "FinaleOpened", "Three Guardians have fallen: the Heart of the Rift opens in the Interworld"), 6.0f);
	}
}

void AELPlayerController::ClientNoteFinale_Implementation()
{
	if (UELRunSubsystem* Run = UELRunSubsystem::Get(this))
	{
		Run->NoteFinale();
	}
}

void AELPlayerController::PawnLeavingGame()
{
	UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	if (AELHeroCharacter* Hero = Cast<AELHeroCharacter>(GetPawn()); Run && Hero && HasAuthority())
	{
		Run->StoreHeroes({ Hero });
	}
	Super::PawnLeavingGame();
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

	// The co-op pages follow the network search of this machine.
	if (UELSessionSubsystem* Sessions = IsLocalController() ? UELSessionSubsystem::Get(this) : nullptr)
	{
		SessionsHandle = Sessions->OnChanged.AddUObject(this, &AELPlayerController::OnSessionsChanged);
	}

	// A new map has a new player state: it learns again what the player has returned.
	ShareReturnTree();

	// GDD 4.2: the hero and the attack direction stay visible - no looking from under the floor or straight down.
	if (PlayerCameraManager)
	{
		PlayerCameraManager->ViewPitchMin = CameraPitchMin;
		PlayerCameraManager->ViewPitchMax = CameraPitchMax;
	}

	if (ShouldShowTitle())
	{
		OpenMenu(EELMenuPage::Title);
	}
	else if (UELSaveSubsystem* Save = IsLocalController() ? UELSaveSubsystem::Get(this) : nullptr)
	{
		// A game that started anywhere else (a map opened on its own, a test, a guest) has passed the main menu.
		Save->SetTitleDone(true);

		// The viewport keeps the input mode of the last map: after the menu (New game, Load, Join) the mouse would stay a
		// free cursor and the camera would not turn. A new map of play always starts in game input.
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());

		// A failed join brings the player back here: say why, instead of a silent return.
		const FText Error = Save->TakeConnectionError();
		if (!Error.IsEmpty())
		{
			ClientShowMessage(Error, 8.0f);
		}
	}
}

bool AELPlayerController::ShouldShowTitle() const
{
	const UELSaveSubsystem* Save = UELSaveSubsystem::Get(this);
	const UWorld* World = GetWorld();
	return IsLocalController() && Save && !Save->IsTitleDone() && !GIsAutomationTesting && World && GetNetMode() == NM_Standalone
		&& World->GetMapName().Contains(FPackageName::GetShortName(HubMap)) && ELMenuRules::CVarTitle.GetValueOnGameThread() != 0
		&& !FString(FCommandLine::Get()).Contains(TEXT("SmokeRun"));
}

void AELPlayerController::OpenMenu(EELMenuPage Page)
{
	const bool bWasOpen = Menu.IsOpen();
	if (Page == EELMenuPage::Title || Page == EELMenuPage::Pause)
	{
		Menu.SetInGame(Page == EELMenuPage::Pause);
	}
	Menu.Open(Page, this);
	if (Menu.IsOpen() && !bWasOpen)
	{
		SetFreeCursor(true);
		// Single player: a menu pauses the fight (GDD 21.15: Esc - pause). In co-op the game goes on.
		if (GetNetMode() == NM_Standalone && !IsPaused())
		{
			bPausedByMenu = SetPause(true);
		}
	}
	else if (!Menu.IsOpen() && bWasOpen)
	{
		bFreeCursorPinned = false;
		SetFreeCursor(false);
		if (bPausedByMenu)
		{
			SetPause(false);
			bPausedByMenu = false;
		}
	}
}

void AELPlayerController::RunMenuLine(int32 Index, int32 Step)
{
	if (!Menu.GetItems().IsValidIndex(Index) || !Menu.GetItems()[Index].bEnabled)
	{
		return;
	}
	Menu.Select(Index);
	const FELMenuItem Item = Menu.GetItems()[Index];
	UELSaveSubsystem* Save = UELSaveSubsystem::Get(this);
	UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	if (Item.bAdjustable)
	{
		ELMenuSettings::Change(Item.Command, Step, this);
		Menu.Refresh(this);
		return;
	}
	switch (Item.Command)
	{
	case EELMenuCommand::Continue:
	{
		if (!Save)
		{
			return;
		}
		const TArray<FELProfileEntry> Profiles = Save->GetProfiles();
		StartGame(Save->IsProfileSaved() ? Save->GetActiveSlot() : Profiles.Num() > 0 ? Profiles[0].Slot : 1);
		break;
	}
	case EELMenuCommand::NewGame:
		if (Save)
		{
			if (Run && Run->IsAttemptRunning())
			{
				Run->LeaveAttempt();
			}
			const int32 Slot = Save->CreateProfile();
			Save->SetTitleDone(true);
			if (Run)
			{
				Run->UseProfile(Slot);
			}
			UGameplayStatics::OpenLevel(this, FName(HubMap));
		}
		break;
	case EELMenuCommand::LoadSave:
		StartGame(Item.Slot);
		break;
	case EELMenuCommand::OpenSaves:
		Menu.Open(EELMenuPage::Saves, this);
		break;
	case EELMenuCommand::DeleteSave:
		Menu.SetPendingSlot(Item.Slot);
		Menu.Open(EELMenuPage::ConfirmDelete, this);
		break;
	case EELMenuCommand::OpenCoop:
		Menu.Open(EELMenuPage::Coop, this);
		break;
	case EELMenuCommand::OpenJoin:
		Menu.Open(EELMenuPage::Join, this);
		break;
	case EELMenuCommand::OpenBrowse:
		Menu.Open(EELMenuPage::Browse, this);
		if (UELSessionSubsystem* Sessions = UELSessionSubsystem::Get(this))
		{
			Sessions->FindGames();
		}
		break;
	case EELMenuCommand::SearchAgain:
		if (UELSessionSubsystem* Sessions = UELSessionSubsystem::Get(this))
		{
			Sessions->FindGames();
		}
		break;
	case EELMenuCommand::PasteAddress:
	{
		FString Clipboard;
		FPlatformApplicationMisc::ClipboardPaste(Clipboard);
		Menu.SetAddress(Clipboard);
		Menu.Refresh(this);
		break;
	}
	case EELMenuCommand::Host:
	case EELMenuCommand::Join:
	case EELMenuCommand::JoinFound:
	case EELMenuCommand::Rejoin:
		if (Save)
		{
			// Each player's progress lives on their own machine (GDD 23.3): playing together needs a save here too.
			if (!Save->IsProfileSaved())
			{
				Save->CreateProfile();
			}
			Save->SetTitleDone(true);
			if (Run)
			{
				Run->UseProfile(Save->GetActiveSlot());
			}
			UELSessionSubsystem* Sessions = UELSessionSubsystem::Get(this);
			if (Item.Command == EELMenuCommand::Host)
			{
				// The hub as a listen server, announced on the network once it is loaded.
				if (Sessions)
				{
					Sessions->HostGame(HubMap);
				}
				else
				{
					UGameplayStatics::OpenLevel(this, FName(HubMap), true, TEXT("listen"));
				}
			}
			else if (Item.Command == EELMenuCommand::JoinFound && Sessions)
			{
				Sessions->JoinFound(Item.Slot);
			}
			else if (Item.Command == EELMenuCommand::Rejoin)
			{
				if (Sessions)
				{
					Sessions->JoinAddress(Save->GetLastHost());
				}
				else
				{
					UGameplayStatics::OpenLevel(this, FName(*Save->GetLastHost()));
				}
			}
			else if (!Menu.GetAddress().IsEmpty())
			{
				// The same as the console's "open <address>": the engine connects and loads the host's map.
				if (Sessions)
				{
					Sessions->JoinAddress(Menu.GetAddress());
				}
				else
				{
					UGameplayStatics::OpenLevel(this, FName(*Menu.GetAddress()));
				}
			}
		}
		break;
	case EELMenuCommand::OpenSettings:
		Menu.Open(EELMenuPage::Settings, this);
		break;
	case EELMenuCommand::OpenControls:
		Menu.Open(EELMenuPage::Controls, this);
		break;
	case EELMenuCommand::Resume:
		OpenMenu(EELMenuPage::None);
		break;
	case EELMenuCommand::LeaveToTitle:
		Menu.Open(EELMenuPage::ConfirmLeave, this);
		break;
	case EELMenuCommand::Quit:
		UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
		break;
	case EELMenuCommand::Yes:
		if (Menu.GetPage() == EELMenuPage::ConfirmDelete && Save)
		{
			Save->DeleteProfile(Menu.GetPendingSlot());
			if (Run && !Run->IsAttemptRunning())
			{
				Run->ReloadProfile();
			}
			Menu.Open(Save->HasProfiles() ? EELMenuPage::Saves : EELMenuPage::Title, this);
		}
		else if (Menu.GetPage() == EELMenuPage::ConfirmLeave)
		{
			LeaveToTitle();
		}
		break;
	case EELMenuCommand::Back:
		OpenMenu(Menu.GetParentPage());
		break;
	default:
		break;
	}
}

void AELPlayerController::StartGame(int32 Slot)
{
	UELSaveSubsystem* Save = UELSaveSubsystem::Get(this);
	UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	if (!Save || !Run)
	{
		return;
	}
	Save->SetTitleDone(true);
	// The hub around the menu was built from the open save: playing that one needs no new map.
	if (Slot == Save->GetActiveSlot() && Save->IsProfileSaved() && !Run->IsAttemptRunning())
	{
		OpenMenu(EELMenuPage::None);
		return;
	}
	if (Run->IsAttemptRunning())
	{
		Run->LeaveAttempt();
	}
	Run->UseProfile(Slot);
	UGameplayStatics::OpenLevel(this, FName(HubMap));
}

void AELPlayerController::LeaveToTitle()
{
	if (UELRunSubsystem* Run = UELRunSubsystem::Get(this))
	{
		if (Run->IsAttemptRunning())
		{
			Run->LeaveAttempt();
		}
	}
	if (UELSaveSubsystem* Save = UELSaveSubsystem::Get(this))
	{
		Save->SetTitleDone(false);
	}
	// A host takes the others with it, a guest leaves the host: either way the next map is this machine's own hub.
	if (UELSessionSubsystem* Sessions = UELSessionSubsystem::Get(this))
	{
		Sessions->EndSession();
	}
	UGameplayStatics::OpenLevel(this, FName(HubMap));
}

bool AELPlayerController::HandleMenuKey(const FKey& Key)
{
	if (Menu.GetPage() == EELMenuPage::Join)
	{
		static const FKey DigitKeys[] = { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
		static const FKey PadKeys[] = { EKeys::NumPadZero, EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive,
			EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine };
		for (int32 Digit = 0; Digit < 10; ++Digit)
		{
			if (Key == DigitKeys[Digit] || Key == PadKeys[Digit])
			{
				Menu.TypeAddress(TEXT('0') + Digit);
				Menu.Refresh(this);
				return true;
			}
		}
		if (Key == EKeys::Period || Key == EKeys::Decimal || Key == EKeys::Semicolon)
		{
			Menu.TypeAddress(Key == EKeys::Semicolon ? TEXT(':') : TEXT('.'));
			Menu.Refresh(this);
			return true;
		}
		if (Key == EKeys::BackSpace)
		{
			Menu.EraseAddress();
			Menu.Refresh(this);
			return true;
		}
		if (Key == EKeys::V && IsInputKeyDown(EKeys::LeftControl))
		{
			FString Clipboard;
			FPlatformApplicationMisc::ClipboardPaste(Clipboard);
			Menu.SetAddress(Clipboard);
			Menu.Refresh(this);
			return true;
		}
	}
	if (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up || Key == EKeys::MouseScrollUp)
	{
		Menu.Move(-1);
		return true;
	}
	if (Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down || Key == EKeys::MouseScrollDown)
	{
		Menu.Move(1);
		return true;
	}
	const bool bLeft = Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left;
	const bool bRight = Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_LeftStick_Right;
	if ((bLeft || bRight) && Menu.GetPage() == EELMenuPage::Controls)
	{
		Menu.TurnControlsTab(bLeft ? -1 : 1, this);
		return true;
	}
	if ((bLeft || bRight) && Menu.GetItems().IsValidIndex(Menu.GetSelected()) && Menu.GetItems()[Menu.GetSelected()].bAdjustable)
	{
		RunMenuLine(Menu.GetSelected(), bLeft ? -1 : 1);
		return true;
	}
	if (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom)
	{
		RunMenuLine(Menu.GetSelected());
		return true;
	}
	if ((Key == EKeys::Delete || Key == EKeys::Gamepad_FaceButton_Top) && Menu.GetPage() == EELMenuPage::Saves && Menu.GetItems().IsValidIndex(Menu.GetSelected()))
	{
		const FELMenuItem& Item = Menu.GetItems()[Menu.GetSelected()];
		if (Item.Command == EELMenuCommand::LoadSave)
		{
			Menu.SetPendingSlot(Item.Slot);
			Menu.Open(EELMenuPage::ConfirmDelete, this);
		}
		return true;
	}
	if (Key == EKeys::LeftMouseButton || Key == EKeys::RightMouseButton)
	{
		float MouseX = 0.0f;
		float MouseY = 0.0f;
		if (!GetMousePosition(MouseX, MouseY))
		{
			return true;
		}
		for (int32 Index = 0; Index < Menu.ItemBoxes.Num(); ++Index)
		{
			if (!Menu.ItemBoxes[Index].IsInside(FVector2D(MouseX, MouseY)))
			{
				continue;
			}
			const FELMenuItem& Item = Menu.GetItems()[Index];
			if (Key == EKeys::RightMouseButton)
			{
				if (Item.Command == EELMenuCommand::LoadSave)
				{
					Menu.SetPendingSlot(Item.Slot);
					Menu.Open(EELMenuPage::ConfirmDelete, this);
				}
				else if (Item.bAdjustable)
				{
					RunMenuLine(Index, -1);
				}
			}
			else
			{
				RunMenuLine(Index, 1);
			}
			break;
		}
		return true;
	}
	if (Key == EKeys::Gamepad_FaceButton_Right || (Key == EKeys::BackSpace && Menu.GetPage() != EELMenuPage::Join))
	{
		OpenMenu(Menu.GetParentPage());
		return true;
	}
	return false;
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

void AELPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UELSessionSubsystem* Sessions = UELSessionSubsystem::Get(this))
	{
		Sessions->OnChanged.Remove(SessionsHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void AELPlayerController::OnSessionsChanged()
{
	if (Menu.GetPage() == EELMenuPage::Browse || Menu.GetPage() == EELMenuPage::Coop)
	{
		Menu.Refresh(this);
	}
}

void AELPlayerController::NoteInputDevice(const FInputKeyEventArgs& Params)
{
	const bool bAnalog = Params.Key.IsAnalog();
	if (Params.Key.IsGamepadKey())
	{
		// A resting stick still sends tiny values: only a firm tilt or a button switches the prompts to the gamepad.
		if (!bAnalog ? Params.Event == IE_Pressed : FMath::Abs(Params.AmountDepressed) > 0.4f)
		{
			bUsingGamepad = true;
		}
	}
	else if (!bAnalog ? Params.Event == IE_Pressed : FMath::Abs(Params.AmountDepressed) > 2.0f)
	{
		bUsingGamepad = false;
	}
}

bool AELPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	NoteInputDevice(Params);

	// Left Alt: the cursor comes out while it is held; a short tap keeps it out until the next press. A menu keeps it out anyway.
	if (Params.Key == EKeys::LeftAlt && Menu.IsOpen())
	{
		return true;
	}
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

	// The controls reference: F2 opens and closes it, Esc closes it. While it is open, presses go to it, never to the hero
	// (releases still pass, so a key held when it opened does not stay "held" in the game).
	const bool bEscape = Params.Key == EKeys::Escape || Params.Key == EKeys::Gamepad_Special_Right;
	const bool bReferenceKey = Params.Key == EKeys::F2 || Params.Key == EKeys::Gamepad_Special_Left;
	if (Params.Event == IE_Pressed && ((bReferenceKey && !Menu.IsOpen()) || (bEscape && bControlsOpen)))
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

	// The menu: Esc opens the pause menu and steps back through pages; while a page is open, presses go to it.
	// The B button steps back in an open menu, like Esc (in the game it is the dodge).
	if (Params.Event == IE_Pressed && Params.Key == EKeys::Gamepad_FaceButton_Right && Menu.IsOpen() && Menu.GetParentPage() != Menu.GetPage())
	{
		OpenMenu(Menu.GetParentPage());
		return true;
	}
	if (Params.Event == IE_Pressed && bEscape)
	{
		OpenMenu(Menu.IsOpen() ? Menu.GetParentPage() : EELMenuPage::Pause);
		return true;
	}
	if (Menu.IsOpen() && Params.Event != IE_Released)
	{
		if (Params.Event == IE_Pressed || Params.Event == IE_Repeat)
		{
			HandleMenuKey(Params.Key);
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
