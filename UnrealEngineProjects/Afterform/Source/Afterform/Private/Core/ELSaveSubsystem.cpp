#include "Core/ELSaveSubsystem.h"

#include "Afterform.h"
#include "Engine/GameInstance.h"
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
	static const TCHAR* const SettingNames[] = { TEXT("Afterform.CameraShake"), TEXT("Afterform.DamageNumbers"), TEXT("Afterform.HUDScale") };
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
	LoadSettings();
	LoadSaveIndex();
	LoadProfile(GetActiveSlot());
}

void UELSaveSubsystem::Deinitialize()
{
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
	Index->ActiveSlot = FMath::Clamp(Index->ActiveSlot, 1, ELSaveFiles::ProfileSlots);
}

void UELSaveSubsystem::LoadProfile(int32 Slot)
{
	Index->ActiveSlot = FMath::Clamp(Slot, 1, ELSaveFiles::ProfileSlots);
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
