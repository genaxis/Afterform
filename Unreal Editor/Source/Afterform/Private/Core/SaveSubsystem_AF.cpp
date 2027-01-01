#include "Core/SaveSubsystem_AF.h"

#include "Afterform.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CoreMisc.h"
#include "Misc/Guid.h"
#include "UObject/UObjectGlobals.h"

namespace SaveKinds_AF
{
	/** Values of FSaveHeader_AF::FileType. */
	static const TCHAR* Index = TEXT("SaveIndex");
	static const TCHAR* Profile = TEXT("ProfileSave");
	static const TCHAR* Run = TEXT("RunSave");
	static const TCHAR* Settings = TEXT("SettingsSave");

	/** Settings of this machine that exist so far: all are console values. */
	static const TCHAR* const SettingNames[] = { TEXT("Afterform.CameraShake"), TEXT("Afterform.DamageNumbers"), TEXT("Afterform.HUDScale"),
		TEXT("Afterform.Prompts"), TEXT("Afterform.Pad.DeadZone"), TEXT("Afterform.Pad.LookSpeed"), TEXT("Afterform.Pad.InvertY"),
		TEXT("Afterform.Camera.FOV"), TEXT("Afterform.Outline"), TEXT("Afterform.Camera.Dither"), TEXT("Afterform.HitStop"), TEXT("Afterform.Mist") };

	/** Seconds between two writes of changed statistics while nothing else writes the profile. */
	static constexpr double StatsWriteInterval = 60.0;
}

USaveSubsystem_AF* USaveSubsystem_AF::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<USaveSubsystem_AF>() : nullptr;
}

bool USaveSubsystem_AF::IsEnabled() const
{
	return !GIsAutomationTesting || SaveFiles_AF::UsesTestSlots();
}

void USaveSubsystem_AF::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	SessionId = FGuid::NewGuid().ToString(EGuidFormats::Digits);
	if (GEngine)
	{
		GEngine->OnNetworkFailure().AddUObject(this, &USaveSubsystem_AF::HandleNetworkFailure);
		GEngine->OnTravelFailure().AddUObject(this, &USaveSubsystem_AF::HandleTravelFailure);
	}
	LoadSettings();
	LoadSaveIndex();
	LoadProfile(GetActiveSlot());
	PreLoadMapHandle = FCoreUObjectDelegates::PreLoadMap.AddUObject(this, &USaveSubsystem_AF::HandlePreLoadMap);
}

void USaveSubsystem_AF::HandlePreLoadMap(const FString& MapName)
{
	FlushStats();
}

const UProfileSave_AF* USaveSubsystem_AF::PeekProfile(int32 Slot)
{
	if (Slot == GetActiveSlot())
	{
		return Profile;
	}
	if (PeekedSlot != Slot || !Peeked)
	{
		PeekedSlot = Slot;
		Peeked = nullptr;
		if (IsEnabled())
		{
			const FSaveRead_AF Read = SaveFiles_AF::ReadBest(SaveFiles_AF::GetProfileName(Slot), SaveKinds_AF::Profile);
			Peeked = Cast<UProfileSave_AF>(Read.Data);
		}
	}
	return Peeked;
}

FString USaveSubsystem_AF::GetNickname() const
{
	if (Profile && !Profile->Nickname.IsEmpty())
	{
		return Profile->Nickname;
	}
	return FText::Format(NSLOCTEXT("Afterform", "ProfileUnnamed", "Profile {0}"), FText::AsNumber(GetActiveSlot(), &FNumberFormattingOptions::DefaultNoGrouping())).ToString();
}

FString USaveSubsystem_AF::GetEntryName(const FProfileEntry_AF& Entry)
{
	return !Entry.Nickname.IsEmpty() ? Entry.Nickname
		: FText::Format(NSLOCTEXT("Afterform", "ProfileUnnamed", "Profile {0}"), FText::AsNumber(Entry.Slot, &FNumberFormattingOptions::DefaultNoGrouping())).ToString();
}

FString USaveSubsystem_AF::GetSuggestedNickname()
{
	const FString Name = CleanNickname(FPlatformProcess::UserName(false)).TrimEnd();
	return Name.IsEmpty() ? FString(TEXT("Player")) : Name;
}

FString USaveSubsystem_AF::CleanNickname(const FString& Typed)
{
	FString Clean;
	for (const TCHAR Character : Typed)
	{
		// Letters of the alphabets the pixel font has (Latin and Cyrillic), digits, single spaces and a few marks.
		const bool bLetter = FChar::IsAlpha(Character) || (Character >= 0x0400 && Character <= 0x04FF);
		const bool bMark = Character == TEXT('-') || Character == TEXT('_') || Character == TEXT('.');
		const bool bSpace = Character == TEXT(' ') && !Clean.IsEmpty() && !Clean.EndsWith(TEXT(" "));
		if ((bLetter || FChar::IsDigit(Character) || bMark || bSpace) && Clean.Len() < MaxNicknameLength)
		{
			Clean.AppendChar(Character);
		}
	}
	return Clean;
}

void USaveSubsystem_AF::SetNickname(const FString& Nickname)
{
	if (Profile)
	{
		Profile->Nickname = CleanNickname(Nickname).TrimEnd();
		SaveProfileAtomic();
	}
}

TArray<const FAchievement_AF*> USaveSubsystem_AF::AddStat(EStat_AF Stat, int32 Amount)
{
	if (!Profile || Amount <= 0)
	{
		return {};
	}
	Achievements_AF::AddStat(Profile, Stat, Amount);
	bStatsDirty = true;
	TArray<const FAchievement_AF*> New = Achievements_AF::Update(Profile);
	if (New.Num() > 0 || FPlatformTime::Seconds() - LastStatsWrite > SaveKinds_AF::StatsWriteInterval)
	{
		FlushStats();
	}
	return New;
}

void USaveSubsystem_AF::AddPlayTime(float Seconds)
{
	if (Profile && Seconds > 0.0f)
	{
		Profile->Stats.SecondsPlayed += Seconds;
		bStatsDirty = true;
		if (FPlatformTime::Seconds() - LastStatsWrite > SaveKinds_AF::StatsWriteInterval)
		{
			FlushStats();
		}
	}
}

void USaveSubsystem_AF::FlushStats()
{
	LastStatsWrite = FPlatformTime::Seconds();
	// A profile never written (the hub around the main menu before a choice) waits for the player to pick it.
	if (bStatsDirty && IsProfileSaved())
	{
		SaveProfileAtomic();
	}
}

void USaveSubsystem_AF::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type Failure, const FString& Error)
{
	if (World && World->GetGameInstance() == GetGameInstance())
	{
		// GDD 22.15: a guest whose host is gone is told so plainly, and that the game can be joined again.
		const bool bHostGone = NetDriver && NetDriver->ServerConnection && (Failure == ENetworkFailure::ConnectionLost || Failure == ENetworkFailure::ConnectionTimeout);
		ConnectionError = bHostGone ? NSLOCTEXT("Afterform", "HostSevered", "The host thread has been severed: the host's game is gone. When it is back, rejoin it from the Co-op page.")
			: FText::Format(NSLOCTEXT("Afterform", "JoinFailed", "Could not play together: {0}"), FText::FromString(Error));
	}
}

void USaveSubsystem_AF::SetLastHost(const FString& Address)
{
	if (LastHost != Address)
	{
		LastHost = Address;
		SaveSettings();
	}
}

void USaveSubsystem_AF::HandleTravelFailure(UWorld* World, ETravelFailure::Type Failure, const FString& Error)
{
	if (World && World->GetGameInstance() == GetGameInstance())
	{
		ConnectionError = FText::Format(NSLOCTEXT("Afterform", "JoinFailed", "Could not play together: {0}"), FText::FromString(Error));
	}
}

FText USaveSubsystem_AF::TakeConnectionError()
{
	FText Error = ConnectionError;
	ConnectionError = FText::GetEmpty();
	return Error;
}

void USaveSubsystem_AF::Deinitialize()
{
	if (GEngine)
	{
		GEngine->OnNetworkFailure().RemoveAll(this);
		GEngine->OnTravelFailure().RemoveAll(this);
	}
	SaveSettings();
	FlushStats();
	FCoreUObjectDelegates::PreLoadMap.Remove(PreLoadMapHandle);
	Super::Deinitialize();
}

void USaveSubsystem_AF::LoadSaveIndex()
{
	const FSaveRead_AF Read = IsEnabled() ? SaveFiles_AF::ReadBest(SaveFiles_AF::GetIndexName(), SaveKinds_AF::Index) : FSaveRead_AF();
	Index = Cast<USaveIndex_AF>(Read.Data);
	IndexHeader = Read.Header;

	// The index is only a list: a lost one costs nothing, the profiles stay in their own files.
	if (!Index)
	{
		Index = NewObject<USaveIndex_AF>(this);
		IndexHeader = SaveFiles_AF::MakeHeader(SaveKinds_AF::Index, FString());
	}
	Index->ActiveSlot = FMath::Clamp(Index->ActiveSlot, 1, SaveFiles_AF::MaxProfileSlot);
	RescanProfiles();
}

void USaveSubsystem_AF::RescanProfiles()
{
	if (!IsEnabled())
	{
		return;
	}
	const TArray<int32> Slots = SaveFiles_AF::FindProfileSlots();
	const int32 Before = Index->Profiles.Num();
	Index->Profiles.RemoveAll([&Slots](const FProfileEntry_AF& Entry) { return !Slots.Contains(Entry.Slot); });
	bool bChanged = Index->Profiles.Num() != Before;
	for (const int32 Slot : Slots)
	{
		if (Index->Profiles.ContainsByPredicate([Slot](const FProfileEntry_AF& Entry) { return Entry.Slot == Slot; }))
		{
			continue;
		}
		// A save the list forgot: its own file tells what the line needs.
		const FSaveRead_AF Read = SaveFiles_AF::ReadBest(SaveFiles_AF::GetProfileName(Slot), SaveKinds_AF::Profile);
		FProfileEntry_AF& Entry = Index->Profiles.AddDefaulted_GetRef();
		Entry.Slot = Slot;
		Entry.LastSavedUtc = Read.Header.LastSavedUtc;
		if (const UProfileSave_AF* Found = Cast<UProfileSave_AF>(Read.Data))
		{
			Entry.ProfileId = Found->ProfileId;
			Entry.BestDepth = Found->BestDepth;
			Entry.HeroPath = Found->HeroPath;
			Entry.AttemptsTotal = Found->AttemptsTotal;
			Entry.Echoes = Found->Banked.Echoes;
			Entry.Nickname = Found->Nickname;
			Entry.EnemiesDefeated = Found->Stats.EnemiesDefeated;
		}
		bChanged = true;
	}
	if (bChanged)
	{
		SaveIndex();
	}
}

TArray<FProfileEntry_AF> USaveSubsystem_AF::GetProfiles() const
{
	TArray<FProfileEntry_AF> Profiles = Index ? Index->Profiles : TArray<FProfileEntry_AF>();
	// Times are ISO strings, so the text order is the time order; equal times fall back to the higher slot (the later one).
	Profiles.Sort([](const FProfileEntry_AF& A, const FProfileEntry_AF& B)
	{
		return A.LastSavedUtc != B.LastSavedUtc ? A.LastSavedUtc > B.LastSavedUtc : A.Slot > B.Slot;
	});
	return Profiles;
}

bool USaveSubsystem_AF::IsProfileSaved() const
{
	return Index && Index->Profiles.ContainsByPredicate([this](const FProfileEntry_AF& Entry) { return Entry.Slot == Index->ActiveSlot; });
}

void USaveSubsystem_AF::OpenProfile(int32 Slot)
{
	LoadProfile(Slot);
	if (IsEnabled())
	{
		SaveIndex();
	}
}

int32 USaveSubsystem_AF::CreateProfile(const FString& Nickname)
{
	// The next number after every save there is or was in the list: a removed save's number is not reused at once.
	int32 Slot = 1;
	for (const FProfileEntry_AF& Entry : Index->Profiles)
	{
		Slot = FMath::Max(Slot, Entry.Slot + 1);
	}
	for (const int32 Existing : IsEnabled() ? SaveFiles_AF::FindProfileSlots() : TArray<int32>())
	{
		Slot = FMath::Max(Slot, Existing + 1);
	}
	Slot = FMath::Min(Slot, SaveFiles_AF::MaxProfileSlot);
	if (IsEnabled())
	{
		SaveFiles_AF::DeleteAll(SaveFiles_AF::GetProfileName(Slot));
		SaveFiles_AF::DeleteAll(SaveFiles_AF::GetRunName(Slot));
	}
	LoadProfile(Slot);
	Profile->Nickname = CleanNickname(Nickname).TrimEnd();
	SaveProfileAtomic();
	return Slot;
}

void USaveSubsystem_AF::DeleteProfile(int32 Slot)
{
	Peeked = nullptr;
	PeekedSlot = 0;
	if (IsEnabled())
	{
		SaveFiles_AF::DeleteAll(SaveFiles_AF::GetProfileName(Slot));
		SaveFiles_AF::DeleteAll(SaveFiles_AF::GetRunName(Slot));
	}
	Index->Profiles.RemoveAll([Slot](const FProfileEntry_AF& Entry) { return Entry.Slot == Slot; });
	if (Index->ActiveSlot == Slot)
	{
		const TArray<FProfileEntry_AF> Left = GetProfiles();
		LoadProfile(Left.Num() > 0 ? Left[0].Slot : 1);
	}
	if (IsEnabled())
	{
		SaveIndex();
	}
}

void USaveSubsystem_AF::LoadProfile(int32 Slot)
{
	Index->ActiveSlot = FMath::Clamp(Slot, 1, SaveFiles_AF::MaxProfileSlot);
	bProfileLocked = false;
	LoadNote = FText::GetEmpty();
	Profile = nullptr;

	const FString Name = SaveFiles_AF::GetProfileName(Index->ActiveSlot);
	FSaveRead_AF Read = IsEnabled() ? SaveFiles_AF::ReadBest(Name, SaveKinds_AF::Profile) : FSaveRead_AF();
	if (Read.Data && SaveFiles_AF::MigrateProfile(Name, Read))
	{
		Profile = Cast<UProfileSave_AF>(Read.Data);
		ProfileHeader = Read.Header;
	}
	else if (Read.Result == ESaveLoad_AF::TooNew || Read.Data)
	{
		// A later version wrote it, or the migration failed: the file stays untouched and this launch does not write over it.
		bProfileLocked = true;
		LoadNote = NSLOCTEXT("Afterform", "SaveLocked", "This profile cannot be opened by this version. It stays untouched, and progress of this launch is not saved.");
	}
	else if (Read.Result == ESaveLoad_AF::Damaged)
	{
		SaveFiles_AF::SetAside(Name);
		LoadNote = NSLOCTEXT("Afterform", "SaveDamaged", "The profile was damaged. It is kept aside, a new one begins.");
	}

	if (Read.Result == ESaveLoad_AF::Restored && Profile)
	{
		LoadNote = NSLOCTEXT("Afterform", "SaveRestored", "The profile was restored from its copy.");
	}
	if (!Profile)
	{
		Profile = NewObject<UProfileSave_AF>(this);
		Profile->ProfileId = FGuid::NewGuid().ToString(EGuidFormats::Digits);
		ProfileHeader = SaveFiles_AF::MakeHeader(SaveKinds_AF::Profile, Profile->ProfileId);
	}
	UE_LOG(LogAfterform, Log, TEXT("Profile slot %d opened, read result %d."), Index->ActiveSlot, (int32)Read.Result);
}

bool USaveSubsystem_AF::SaveProfileAtomic()
{
	// A profile read for its page may be the one written now: it is read again when shown.
	Peeked = nullptr;
	PeekedSlot = 0;
	Achievements_AF::Update(Profile);
	if (!IsEnabled() || bProfileLocked)
	{
		return false;
	}
	ProfileHeader.SessionId = SessionId;
	if (!SaveFiles_AF::WriteAtomic(SaveFiles_AF::GetProfileName(Index->ActiveSlot), Profile, ProfileHeader))
	{
		UE_LOG(LogAfterform, Error, TEXT("The profile could not be written."));
		return false;
	}

	FProfileEntry_AF* Entry = Index->Profiles.FindByPredicate([this](const FProfileEntry_AF& Other) { return Other.Slot == Index->ActiveSlot; });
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
	Entry->Nickname = Profile->Nickname;
	Entry->EnemiesDefeated = Profile->Stats.EnemiesDefeated;
	SaveIndex();
	bStatsDirty = false;
	return true;
}

void USaveSubsystem_AF::SaveIndex()
{
	IndexHeader.SessionId = SessionId;
	SaveFiles_AF::WriteAtomic(SaveFiles_AF::GetIndexName(), Index, IndexHeader);
}

bool USaveSubsystem_AF::SaveRunState(const FRunState_AF& State)
{
	if (!IsEnabled() || bProfileLocked)
	{
		return false;
	}
	if (RunHeader.FileType.IsEmpty())
	{
		RunHeader = SaveFiles_AF::MakeHeader(SaveKinds_AF::Run, Profile->ProfileId);
	}
	RunHeader.SessionId = SessionId;
	URunSave_AF* Data = NewObject<URunSave_AF>(this);
	Data->Run = State;
	const bool bWritten = SaveFiles_AF::WriteAtomic(SaveFiles_AF::GetRunName(Index->ActiveSlot), Data, RunHeader);
	if (!bWritten)
	{
		UE_LOG(LogAfterform, Error, TEXT("The attempt could not be written."));
	}
	return bWritten;
}

bool USaveSubsystem_AF::LoadRunSave(FRunState_AF& OutState)
{
	if (!IsEnabled() || bProfileLocked)
	{
		return false;
	}
	const FString Name = SaveFiles_AF::GetRunName(Index->ActiveSlot);
	const FSaveRead_AF Read = SaveFiles_AF::ReadBest(Name, SaveKinds_AF::Run);
	const URunSave_AF* Data = Cast<URunSave_AF>(Read.Data);
	RunHeader = FSaveHeader_AF();
	if (!Data || Read.Header.ProfileId != Profile->ProfileId || Data->Run.RunId == Profile->LastBankedRunId)
	{
		// An attempt nobody can continue, or one the profile has already been paid for: a crash between the two writes of a return.
		SaveFiles_AF::DeleteAll(Name);
		return false;
	}
	RunHeader = Read.Header;
	OutState = Data->Run;
	return true;
}

void USaveSubsystem_AF::ClearRunSave()
{
	RunHeader = FSaveHeader_AF();
	if (IsEnabled() && !bProfileLocked)
	{
		SaveFiles_AF::DeleteAll(SaveFiles_AF::GetRunName(Index->ActiveSlot));
	}
}

void USaveSubsystem_AF::LoadSettings()
{
	const FSaveRead_AF Read = IsEnabled() ? SaveFiles_AF::ReadBest(SaveFiles_AF::GetSettingsName(), SaveKinds_AF::Settings) : FSaveRead_AF();
	const ULocalSettingsSave_AF* Data = Cast<ULocalSettingsSave_AF>(Read.Data);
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

void USaveSubsystem_AF::SaveSettings()
{
	if (!IsEnabled())
	{
		return;
	}
	ULocalSettingsSave_AF* Data = NewObject<ULocalSettingsSave_AF>(this);
	Data->LastHost = LastHost;
	for (const TCHAR* SettingName : SaveKinds_AF::SettingNames)
	{
		if (const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(SettingName))
		{
			Data->Values.Add(SettingName, Variable->GetFloat());
		}
	}
	const FSaveRead_AF Old = SaveFiles_AF::ReadBest(SaveFiles_AF::GetSettingsName(), SaveKinds_AF::Settings);
	FSaveHeader_AF Header = Old.Data ? Old.Header : SaveFiles_AF::MakeHeader(SaveKinds_AF::Settings, FString());
	Header.SessionId = SessionId;
	SaveFiles_AF::WriteAtomic(SaveFiles_AF::GetSettingsName(), Data, Header);
}
