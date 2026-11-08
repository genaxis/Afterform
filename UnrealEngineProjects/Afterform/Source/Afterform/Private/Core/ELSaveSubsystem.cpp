#include "Core/ELSaveSubsystem.h"

#include "Afterform.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CoreMisc.h"
#include "Misc/Guid.h"

namespace ELSaveKinds
{
	/** Values of FELSaveHeader::FileType. */
	static const TCHAR* Index = TEXT("SaveIndex");
	static const TCHAR* Profile = TEXT("ProfileSave");
	static const TCHAR* Run = TEXT("RunSave");
	static const TCHAR* Settings = TEXT("SettingsSave");

	/** Settings of this machine that exist so far: all are console values. */
	static const TCHAR* const SettingNames[] = { TEXT("Afterform.CameraShake"), TEXT("Afterform.DamageNumbers"), TEXT("Afterform.HUDScale"),
		TEXT("Afterform.Prompts"), TEXT("Afterform.Pad.DeadZone"), TEXT("Afterform.Pad.LookSpeed"), TEXT("Afterform.Pad.InvertY") };
}

UELSaveSubsystem* UELSaveSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UELSaveSubsystem>() : nullptr;
}

bool UELSaveSubsystem::IsEnabled() const
{
	return !GIsAutomationTesting || ELSaveFiles::UsesTestSlots();
}

void UELSaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	SessionId = FGuid::NewGuid().ToString(EGuidFormats::Digits);
	if (GEngine)
	{
		GEngine->OnNetworkFailure().AddUObject(this, &UELSaveSubsystem::HandleNetworkFailure);
		GEngine->OnTravelFailure().AddUObject(this, &UELSaveSubsystem::HandleTravelFailure);
	}
	LoadSettings();
	LoadSaveIndex();
	LoadProfile(GetActiveSlot());
}

void UELSaveSubsystem::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type Failure, const FString& Error)
{
	if (World && World->GetGameInstance() == GetGameInstance())
	{
		// GDD 22.15: a guest whose host is gone is told so plainly, and that the game can be joined again.
		const bool bHostGone = NetDriver && NetDriver->ServerConnection && (Failure == ENetworkFailure::ConnectionLost || Failure == ENetworkFailure::ConnectionTimeout);
		ConnectionError = bHostGone ? NSLOCTEXT("Afterform", "HostSevered", "The host thread has been severed: the host's game is gone. When it is back, rejoin it from the Co-op page.")
			: FText::Format(NSLOCTEXT("Afterform", "JoinFailed", "Could not play together: {0}"), FText::FromString(Error));
	}
}

void UELSaveSubsystem::SetLastHost(const FString& Address)
{
	if (LastHost != Address)
	{
		LastHost = Address;
		SaveSettings();
	}
}

void UELSaveSubsystem::HandleTravelFailure(UWorld* World, ETravelFailure::Type Failure, const FString& Error)
{
	if (World && World->GetGameInstance() == GetGameInstance())
	{
		ConnectionError = FText::Format(NSLOCTEXT("Afterform", "JoinFailed", "Could not play together: {0}"), FText::FromString(Error));
	}
}

FText UELSaveSubsystem::TakeConnectionError()
{
	FText Error = ConnectionError;
	ConnectionError = FText::GetEmpty();
	return Error;
}

void UELSaveSubsystem::Deinitialize()
{
	if (GEngine)
	{
		GEngine->OnNetworkFailure().RemoveAll(this);
		GEngine->OnTravelFailure().RemoveAll(this);
	}
	SaveSettings();
	Super::Deinitialize();
}

void UELSaveSubsystem::LoadSaveIndex()
{
	const FELSaveRead Read = IsEnabled() ? ELSaveFiles::ReadBest(ELSaveFiles::GetIndexName(), ELSaveKinds::Index) : FELSaveRead();
	Index = Cast<UELSaveIndex>(Read.Data);
	IndexHeader = Read.Header;

	// The index is only a list: a lost one costs nothing, the profiles stay in their own files.
	if (!Index)
	{
		Index = NewObject<UELSaveIndex>(this);
		IndexHeader = ELSaveFiles::MakeHeader(ELSaveKinds::Index, FString());
	}
	Index->ActiveSlot = FMath::Clamp(Index->ActiveSlot, 1, ELSaveFiles::MaxProfileSlot);
	RescanProfiles();
}

void UELSaveSubsystem::RescanProfiles()
{
	if (!IsEnabled())
	{
		return;
	}
	const TArray<int32> Slots = ELSaveFiles::FindProfileSlots();
	const int32 Before = Index->Profiles.Num();
	Index->Profiles.RemoveAll([&Slots](const FELProfileEntry& Entry) { return !Slots.Contains(Entry.Slot); });
	bool bChanged = Index->Profiles.Num() != Before;
	for (const int32 Slot : Slots)
	{
		if (Index->Profiles.ContainsByPredicate([Slot](const FELProfileEntry& Entry) { return Entry.Slot == Slot; }))
		{
			continue;
		}
		// A save the list forgot: its own file tells what the line needs.
		const FELSaveRead Read = ELSaveFiles::ReadBest(ELSaveFiles::GetProfileName(Slot), ELSaveKinds::Profile);
		FELProfileEntry& Entry = Index->Profiles.AddDefaulted_GetRef();
		Entry.Slot = Slot;
		Entry.LastSavedUtc = Read.Header.LastSavedUtc;
		if (const UELProfileSave* Found = Cast<UELProfileSave>(Read.Data))
		{
			Entry.ProfileId = Found->ProfileId;
			Entry.BestDepth = Found->BestDepth;
			Entry.HeroPath = Found->HeroPath;
			Entry.AttemptsTotal = Found->AttemptsTotal;
			Entry.Echoes = Found->Banked.Echoes;
		}
		bChanged = true;
	}
	if (bChanged)
	{
		SaveIndex();
	}
}

TArray<FELProfileEntry> UELSaveSubsystem::GetProfiles() const
{
	TArray<FELProfileEntry> Profiles = Index ? Index->Profiles : TArray<FELProfileEntry>();
	// Times are ISO strings, so the text order is the time order; equal times fall back to the higher slot (the later one).
	Profiles.Sort([](const FELProfileEntry& A, const FELProfileEntry& B)
	{
		return A.LastSavedUtc != B.LastSavedUtc ? A.LastSavedUtc > B.LastSavedUtc : A.Slot > B.Slot;
	});
	return Profiles;
}

bool UELSaveSubsystem::IsProfileSaved() const
{
	return Index && Index->Profiles.ContainsByPredicate([this](const FELProfileEntry& Entry) { return Entry.Slot == Index->ActiveSlot; });
}

void UELSaveSubsystem::OpenProfile(int32 Slot)
{
	LoadProfile(Slot);
	if (IsEnabled())
	{
		SaveIndex();
	}
}

int32 UELSaveSubsystem::CreateProfile()
{
	// The next number after every save there is or was in the list: a removed save's number is not reused at once.
	int32 Slot = 1;
	for (const FELProfileEntry& Entry : Index->Profiles)
	{
		Slot = FMath::Max(Slot, Entry.Slot + 1);
	}
	for (const int32 Existing : IsEnabled() ? ELSaveFiles::FindProfileSlots() : TArray<int32>())
	{
		Slot = FMath::Max(Slot, Existing + 1);
	}
	Slot = FMath::Min(Slot, ELSaveFiles::MaxProfileSlot);
	if (IsEnabled())
	{
		ELSaveFiles::DeleteAll(ELSaveFiles::GetProfileName(Slot));
		ELSaveFiles::DeleteAll(ELSaveFiles::GetRunName(Slot));
	}
	LoadProfile(Slot);
	SaveProfileAtomic();
	return Slot;
}

void UELSaveSubsystem::DeleteProfile(int32 Slot)
{
	if (IsEnabled())
	{
		ELSaveFiles::DeleteAll(ELSaveFiles::GetProfileName(Slot));
		ELSaveFiles::DeleteAll(ELSaveFiles::GetRunName(Slot));
	}
	Index->Profiles.RemoveAll([Slot](const FELProfileEntry& Entry) { return Entry.Slot == Slot; });
	if (Index->ActiveSlot == Slot)
	{
		const TArray<FELProfileEntry> Left = GetProfiles();
		LoadProfile(Left.Num() > 0 ? Left[0].Slot : 1);
	}
	if (IsEnabled())
	{
		SaveIndex();
	}
}

void UELSaveSubsystem::LoadProfile(int32 Slot)
{
	Index->ActiveSlot = FMath::Clamp(Slot, 1, ELSaveFiles::MaxProfileSlot);
	bProfileLocked = false;
	LoadNote = FText::GetEmpty();
	Profile = nullptr;

	const FString Name = ELSaveFiles::GetProfileName(Index->ActiveSlot);
	FELSaveRead Read = IsEnabled() ? ELSaveFiles::ReadBest(Name, ELSaveKinds::Profile) : FELSaveRead();
	if (Read.Data && ELSaveFiles::MigrateProfile(Name, Read))
	{
		Profile = Cast<UELProfileSave>(Read.Data);
		ProfileHeader = Read.Header;
	}
	else if (Read.Result == EELSaveLoad::TooNew || Read.Data)
	{
		// A later version wrote it, or the migration failed: the file stays untouched and this launch does not write over it.
		bProfileLocked = true;
		LoadNote = NSLOCTEXT("Afterform", "SaveLocked", "This profile cannot be opened by this version. It stays untouched, and progress of this launch is not saved.");
	}
	else if (Read.Result == EELSaveLoad::Damaged)
	{
		ELSaveFiles::SetAside(Name);
		LoadNote = NSLOCTEXT("Afterform", "SaveDamaged", "The profile was damaged. It is kept aside, a new one begins.");
	}

	if (Read.Result == EELSaveLoad::Restored && Profile)
	{
		LoadNote = NSLOCTEXT("Afterform", "SaveRestored", "The profile was restored from its copy.");
	}
	if (!Profile)
	{
		Profile = NewObject<UELProfileSave>(this);
		Profile->ProfileId = FGuid::NewGuid().ToString(EGuidFormats::Digits);
		ProfileHeader = ELSaveFiles::MakeHeader(ELSaveKinds::Profile, Profile->ProfileId);
	}
	UE_LOG(LogAfterform, Log, TEXT("Profile slot %d opened, read result %d."), Index->ActiveSlot, (int32)Read.Result);
}

bool UELSaveSubsystem::SaveProfileAtomic()
{
	if (!IsEnabled() || bProfileLocked)
	{
		return false;
	}
	ProfileHeader.SessionId = SessionId;
	if (!ELSaveFiles::WriteAtomic(ELSaveFiles::GetProfileName(Index->ActiveSlot), Profile, ProfileHeader))
	{
		UE_LOG(LogAfterform, Error, TEXT("The profile could not be written."));
		return false;
	}

	FELProfileEntry* Entry = Index->Profiles.FindByPredicate([this](const FELProfileEntry& Other) { return Other.Slot == Index->ActiveSlot; });
	if (!Entry)
	{
		Entry = &Index->Profiles.AddDefaulted_GetRef();
		Entry->Slot = Index->ActiveSlot;
	}
	Entry->ProfileId = Profile->ProfileId;
	Entry->LastSavedUtc = ProfileHeader.LastSavedUtc;
	Entry->BestDepth = Profile->BestDepth;
	Entry->HeroPath = Profile->HeroPath;
	Entry->AttemptsTotal = Profile->AttemptsTotal;
	Entry->Echoes = Profile->Banked.Echoes;
	SaveIndex();
	return true;
}

void UELSaveSubsystem::SaveIndex()
{
	IndexHeader.SessionId = SessionId;
	ELSaveFiles::WriteAtomic(ELSaveFiles::GetIndexName(), Index, IndexHeader);
}

bool UELSaveSubsystem::SaveRunState(const FELRunState& State)
{
	if (!IsEnabled() || bProfileLocked)
	{
		return false;
	}
	if (RunHeader.FileType.IsEmpty())
	{
		RunHeader = ELSaveFiles::MakeHeader(ELSaveKinds::Run, Profile->ProfileId);
	}
	RunHeader.SessionId = SessionId;
	UELRunSave* Data = NewObject<UELRunSave>(this);
	Data->Run = State;
	const bool bWritten = ELSaveFiles::WriteAtomic(ELSaveFiles::GetRunName(Index->ActiveSlot), Data, RunHeader);
	if (!bWritten)
	{
		UE_LOG(LogAfterform, Error, TEXT("The attempt could not be written."));
	}
	return bWritten;
}

bool UELSaveSubsystem::LoadRunSave(FELRunState& OutState)
{
	if (!IsEnabled() || bProfileLocked)
	{
		return false;
	}
	const FString Name = ELSaveFiles::GetRunName(Index->ActiveSlot);
	const FELSaveRead Read = ELSaveFiles::ReadBest(Name, ELSaveKinds::Run);
	const UELRunSave* Data = Cast<UELRunSave>(Read.Data);
	RunHeader = FELSaveHeader();
	if (!Data || Read.Header.ProfileId != Profile->ProfileId || Data->Run.RunId == Profile->LastBankedRunId)
	{
		// An attempt nobody can continue, or one the profile has already been paid for: a crash between the two writes of a return.
		ELSaveFiles::DeleteAll(Name);
		return false;
	}
	RunHeader = Read.Header;
	OutState = Data->Run;
	return true;
}

void UELSaveSubsystem::ClearRunSave()
{
	RunHeader = FELSaveHeader();
	if (IsEnabled() && !bProfileLocked)
	{
		ELSaveFiles::DeleteAll(ELSaveFiles::GetRunName(Index->ActiveSlot));
	}
}

void UELSaveSubsystem::LoadSettings()
{
	const FELSaveRead Read = IsEnabled() ? ELSaveFiles::ReadBest(ELSaveFiles::GetSettingsName(), ELSaveKinds::Settings) : FELSaveRead();
	const UELLocalSettingsSave* Data = Cast<UELLocalSettingsSave>(Read.Data);
	if (!Data)
	{
		return;
	}
	LastHost = Data->LastHost;
	for (const TPair<FString, float>& Setting : Data->Values)
	{
		if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(*Setting.Key))
		{
			Variable->Set(Setting.Value, ECVF_SetByConsole);
		}
	}
}

void UELSaveSubsystem::SaveSettings()
{
	if (!IsEnabled())
	{
		return;
	}
	UELLocalSettingsSave* Data = NewObject<UELLocalSettingsSave>(this);
	Data->LastHost = LastHost;
	for (const TCHAR* SettingName : ELSaveKinds::SettingNames)
	{
		if (const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(SettingName))
		{
			Data->Values.Add(SettingName, Variable->GetFloat());
		}
	}
	const FELSaveRead Old = ELSaveFiles::ReadBest(ELSaveFiles::GetSettingsName(), ELSaveKinds::Settings);
	FELSaveHeader Header = Old.Data ? Old.Header : ELSaveFiles::MakeHeader(ELSaveKinds::Settings, FString());
	Header.SessionId = SessionId;
	ELSaveFiles::WriteAtomic(ELSaveFiles::GetSettingsName(), Data, Header);
}
