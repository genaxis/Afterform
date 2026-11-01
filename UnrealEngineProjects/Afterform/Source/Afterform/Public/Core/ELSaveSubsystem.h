#pragma once

#include "CoreMinimal.h"
#include "Core/ELSaveData.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ELSaveSubsystem.generated.h"

/**
 * The save system of a running game (GDD 23): holds the open profile, writes it, the attempt and the settings through ELSaveFiles.
 * During automated tests it reads and writes nothing, unless a test turns on Afterform.Save.TestSlots: tests never touch a real profile.
 * UELRunSubsystem decides when something is confirmed; this class only keeps it safe.
 */
UCLASS()
class AFTERFORM_API UELSaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** The subsystem of the running game (null outside one). */
	static UELSaveSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Opens the index, or starts one. */
	void LoadSaveIndex();

	/** Slot of the open profile, from 1. */
	int32 GetActiveSlot() const { return Index ? Index->ActiveSlot : 1; }

	/** Opens a profile; a slot without a file starts a new one. */
	void LoadProfile(int32 Slot);

	/** The open profile; never null after Initialize. */
	UELProfileSave* GetProfile() const { return Profile; }

	/** Writes the open profile; false when it failed or the file must stay as it is. */
	bool SaveProfileAtomic();

	/** Writes the attempt of the open profile. */
	bool SaveRunState(const FELRunState& State);

	/** Reads the attempt of the open profile; false when there is none it could continue. */
	bool LoadRunSave(FELRunState& OutState);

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

	/** Writes the console settings. */
	void SaveSettings();

	/** The list of profiles. */
	UPROPERTY(Transient)
	TObjectPtr<UELSaveIndex> Index;

	/** The open profile. */
	UPROPERTY(Transient)
	TObjectPtr<UELProfileSave> Profile;

	/** Header of the index file. */
	FELSaveHeader IndexHeader;

	/** Header of the profile file. */
	FELSaveHeader ProfileHeader;

	/** Header of the run file. */
	FELSaveHeader RunHeader;

	/** True when the profile file must not be overwritten: a later version of the game wrote it. */
	bool bProfileLocked = false;

	/** Id of this launch of the game. */
	FString SessionId;

	/** What the player should know about the last opening of the profile. */
	FText LoadNote;
};
