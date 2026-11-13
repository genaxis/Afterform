#pragma once

#include "CoreMinimal.h"
#include "Core/Achievements_AF.h"
#include "Core/SaveData_AF.h"
#include "Engine/EngineBaseTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SaveSubsystem_AF.generated.h"

class UNetDriver;

/**
 * The save system of a running game (GDD 23): holds the open profile, writes it, the attempt and the settings through SaveFiles_AF.
 * During automated tests it reads and writes nothing, unless a test turns on Afterform.Save.TestSlots: tests never touch a real profile.
 * URunSubsystem_AF decides when something is confirmed; this class only keeps it safe.
 */
UCLASS()
class AFTERFORM_API USaveSubsystem_AF : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** The subsystem of the running game (null outside one). */
	static USaveSubsystem_AF* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Opens the index, or starts one. */
	void LoadSaveIndex();

	/** Slot of the open profile, from 1. */
	int32 GetActiveSlot() const { return Index ? Index->ActiveSlot : 1; }

	/** Opens a profile; a slot without a file starts a new one. */
	void LoadProfile(int32 Slot);

	/** Opens a profile and remembers it as the one the next launch continues. */
	void OpenProfile(int32 Slot);

	/** Starts a new profile in the next free slot (there is no limit), named Nickname, writes it and opens it; returns its slot. */
	int32 CreateProfile(const FString& Nickname = FString());

	/** A profile to read (the profile page): the open one, or its file read once; null when there is none. */
	const UProfileSave_AF* PeekProfile(int32 Slot);

	/** The name of the open profile as players see it: its nickname, or "Profile N" for a profile never named. */
	FString GetNickname() const;

	/** The name of a profile line of the list. */
	static FString GetEntryName(const FProfileEntry_AF& Entry);

	/** A name offered for a new profile: this computer's user name (the player changes it). */
	static FString GetSuggestedNickname();

	/** Cleans a typed name: letters, digits, single spaces and - _ . only, at most MaxNicknameLength. */
	static FString CleanNickname(const FString& Typed);

	/** The longest nickname. */
	static constexpr int32 MaxNicknameLength = 20;

	/** Renames the open profile and writes it. */
	void SetNickname(const FString& Nickname);

	/**
	 * Counts an event in the open profile's statistics and gives the achievements it reached (owner, 2026-11-09). The file is
	 * written later (FlushStats): at a map change, at the end of an attempt, when the game closes, or a minute later.
	 * Returns the achievements earned by it.
	 */
	TArray<const FAchievement_AF*> AddStat(EStat_AF Stat, int32 Amount = 1);

	/** Adds playing time to the open profile. */
	void AddPlayTime(float Seconds);

	/** Writes the open profile when its statistics changed since the last write. */
	void FlushStats();

	/** Removes a save and its unfinished attempt for good; when it was the open one, the newest other save opens. */
	void DeleteProfile(int32 Slot);

	/** Every save, the newest first. */
	TArray<FProfileEntry_AF> GetProfiles() const;

	/** True when at least one save exists. */
	bool HasProfiles() const { return Index && Index->Profiles.Num() > 0; }

	/** True when the open profile has a file: a slot opened but never written is not a save yet. */
	bool IsProfileSaved() const;

	/** True once the player has passed the main menu in this launch; false sends the next hub back to it. */
	bool IsTitleDone() const { return bTitleDone; }

	/** Marks the main menu as passed or brings it back for the next hub. */
	void SetTitleDone(bool bDone) { bTitleDone = bDone; }

	/** Writes the settings of this machine now (the menu calls it after every change). */
	void SaveSettings();

	/** Why the last attempt to join a game failed (the engine brings the player back to the hub); taken once, then empty. */
	FText TakeConnectionError();

	/** Address of the last game this machine joined ("" = none): the co-op page offers to rejoin it (GDD 22.13). */
	const FString& GetLastHost() const { return LastHost; }

	/** Remembers the address of a game this machine joins, with the settings of this machine. */
	void SetLastHost(const FString& Address);

private:
	/** The engine reports a lost or refused connection. */
	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type Failure, const FString& Error);

	/** The engine reports a travel that could not start. */
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type Failure, const FString& Error);

	/** Why the last join failed, until the hub shows it. */
	FText ConnectionError;

	/** Address of the last game this machine joined. */
	FString LastHost;

public:

	/** The open profile; never null after Initialize. */
	UProfileSave_AF* GetProfile() const { return Profile; }

	/** Writes the open profile; false when it failed or the file must stay as it is. */
	bool SaveProfileAtomic();

	/** Writes the attempt of the open profile. */
	bool SaveRunState(const FRunState_AF& State);

	/** Reads the attempt of the open profile; false when there is none it could continue. */
	bool LoadRunSave(FRunState_AF& OutState);

	/** Removes the attempt of the open profile: it has ended. */
	void ClearRunSave();

	/** What the player should know about the last opening of the profile; empty when all went well. */
	const FText& GetLoadNote() const { return LoadNote; }

private:
	/** True when files may be touched now. */
	bool IsEnabled() const;

	/** Writes the index. */
	void SaveIndex();

	/** Gives the console settings their saved values. */
	void LoadSettings();

	/** Adds to the index every profile file it does not list (a lost or old index), and drops lines whose file is gone. */
	void RescanProfiles();

	/** True once the main menu was passed in this launch. */
	bool bTitleDone = false;

	/** True when the statistics changed and the profile has not been written since. */
	bool bStatsDirty = false;

	/** Real time of the last write of the statistics. */
	double LastStatsWrite = 0.0;

	/** A map is about to load: the statistics are written first. */
	void HandlePreLoadMap(const FString& MapName);

	/** Handle of the map delegate. */
	FDelegateHandle PreLoadMapHandle;

	/** The last profile read by PeekProfile that is not the open one. */
	UPROPERTY(Transient)
	TObjectPtr<UProfileSave_AF> Peeked;

	/** Its slot. */
	int32 PeekedSlot = 0;

	/** The list of profiles. */
	UPROPERTY(Transient)
	TObjectPtr<USaveIndex_AF> Index;

	/** The open profile. */
	UPROPERTY(Transient)
	TObjectPtr<UProfileSave_AF> Profile;

	/** Header of the index file. */
	FSaveHeader_AF IndexHeader;

	/** Header of the profile file. */
	FSaveHeader_AF ProfileHeader;

	/** Header of the run file. */
	FSaveHeader_AF RunHeader;

	/** True when the profile file must not be overwritten: a later version of the game wrote it. */
	bool bProfileLocked = false;

	/** Id of this launch of the game. */
	FString SessionId;

	/** What the player should know about the last opening of the profile. */
	FText LoadNote;
};
