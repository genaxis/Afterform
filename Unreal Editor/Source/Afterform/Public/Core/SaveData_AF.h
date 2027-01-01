#pragma once

#include "CoreMinimal.h"
#include "Core/Artifacts_AF.h"
#include "Core/RouteRules_AF.h"
#include "GameFramework/SaveGame.h"
#include "World/AbyssTypes_AF.h"
#include "SaveData_AF.generated.h"

/** What one player carries through an attempt (GDD 9.5). */
USTRUCT(BlueprintType)
struct FPlayerRun_AF
{
	GENERATED_BODY()

	/** Currencies of the attempt. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	FWallet_AF Wallet;

	/** Artifacts of the attempt. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	TArray<EArtifact_AF> Artifacts;

	/** Health when the hero left the last map, 0..1; below zero = nothing stored yet. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	float HealthFraction = -1.0f;

	/** Resource when the hero left the last map. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	float Resource = 0.0f;

	/** Ultimate charge when the hero left the last map. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	float UltimateCharge = 0.0f;

	/** Class path of the hero this player plays in the attempt. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	FString HeroPath;

	/** True when the second chance of this dimension is spent (GDD 23.15: a new dimension gives a new one). */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	bool bSecondChanceUsed = false;

	/** True when the Broken Halo has saved the hero in this dimension. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	bool bHaloUsed = false;
};

/** What the team has done in the current dimension and what a return to it must find again (GDD 23.16). */
USTRUCT(BlueprintType)
struct FDimensionProgress_AF
{
	GENERATED_BODY()

	/** True once the goal is done: the place stays cleared and pays nothing twice. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	bool bGoalDone = false;

	/** The free offers of the goal, as they stood: drawing them again could give a better set. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	TArray<FOffer_AF> Choice;

	/** True once the free choice is taken. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	bool bChoiceTaken = false;

	/** The shelves of the shop by place, with what was sold; empty while the shop is not open. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	TArray<FOffer_AF> Shop;

	/** Artifacts already offered here. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	TArray<EArtifact_AF> Offered;

	/** Rerolls done in this shop. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	int32 Rerolls = 0;

	/** Heroes who fell here (GDD 9.7: a repeated fall costs Tempo). */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	int32 Falls = 0;
};

/** The running attempt (GDD 9.5, 10.1): what the server knows about the route. */
USTRUCT(BlueprintType)
struct FRunState_AF
{
	GENERATED_BODY()

	/** Unique id of the attempt: it marks an attempt as banked, so a crash cannot pay it twice. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	FString RunId;

	/** Seed of the whole attempt, fixed at the jump; 0 = no attempt. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	int32 Seed = 0;

	/** Portals passed so far (RouteDepth of the sheet PORTAL DATA). */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	int32 RouteDepth = 0;

	/** The last portal entered. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	FPortalSpec_AF EnteredPortal;

	/** Dimensions already played in this attempt. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	TArray<int32> VisitedDimensions;

	/** True once the goal of the culmination is done. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	bool bCulminationDone = false;

	/** True while the team stands in the Abyss between two dimensions (owner, 2026-11-09): a resumed attempt starts there. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	bool bInAbyss = false;

	/** Places of the Abyss portals already gone through in this attempt (FPortalSpec_AF::Site). */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	TArray<int32> SpentSites;

	/** Transition Tempo, 0..100 (GDD 9.7). */
	// Serialized defaults also apply to older saves that omitted this property. BeginAttempt reads the current tuning.
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	int32 Tempo = 20;

	/** Route Instability, 0..100 (GDD 9.8). */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	float Instability = 0.0f;

	/** Progress in the current dimension. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	FDimensionProgress_AF Dimension;

	/** Each player's part of the attempt, by player key. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	TMap<FString, FPlayerRun_AF> Players;
};

/**
 * What a profile has done, counted for good (owner, 2026-11-09: profiles collect statistics of everything). The server tells
 * each player's own machine through APlayerController_AF::ClientNoteStat, so a guest's numbers land in the guest's profile.
 * Added in schema 4; older profiles start from zero.
 */
USTRUCT(BlueprintType)
struct FProfileStats_AF
{
	GENERATED_BODY()

	/** Enemies this player finished, of every kind. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Profile")
	int32 EnemiesDefeated = 0;

	/** Elites among them. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Profile")
	int32 ElitesDefeated = 0;

	/** Bosses among them (mini-bosses, dimension bosses, Guardians). */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Profile")
	int32 BossesDefeated = 0;

	/** Times the hero's health ran out. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Profile")
	int32 Deaths = 0;

	/** Goals of dimensions reached with this player in the team. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Profile")
	int32 DimensionsCleared = 0;

	/** Portals of the Abyss passed. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Profile")
	int32 PortalsEntered = 0;

	/** Artifacts taken. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Profile")
	int32 ArtifactsTaken = 0;

	/** Echoes earned in attempts (before any loss). */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Profile")
	int32 EchoesEarned = 0;

	/** Seconds played with this profile open. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Profile")
	float SecondsPlayed = 0.0f;
};

/** One line of the save index. */
USTRUCT()
struct FProfileEntry_AF
{
	GENERATED_BODY()

	/** Profile slot, from 1. */
	UPROPERTY()
	int32 Slot = 0;

	/** Id of the profile in that slot. */
	UPROPERTY()
	FString ProfileId;

	/** When the profile was last written, UTC. */
	UPROPERTY()
	FString LastSavedUtc;

	/** Deepest dimension the profile reached. */
	UPROPERTY()
	int32 BestDepth = 0;

	/** Class path of the hero chosen last, for the list of saves. */
	UPROPERTY()
	FString HeroPath;

	/** Attempts ended, for the list of saves. */
	UPROPERTY()
	int32 AttemptsTotal = 0;

	/** Banked Echoes, for the list of saves. */
	UPROPERTY()
	int32 Echoes = 0;

	/** The player's name of the profile (schema 4), for the list of profiles. */
	UPROPERTY()
	FString Nickname;

	/** Enemies defeated, for the list of profiles. */
	UPROPERTY()
	int32 EnemiesDefeated = 0;
};

/** The list of profiles (AfterformSaveIndex.sav). */
UCLASS()
class AFTERFORM_API USaveIndex_AF : public USaveGame
{
	GENERATED_BODY()

public:
	/** Profile slot the game opens, from 1. */
	UPROPERTY()
	int32 ActiveSlot = 1;

	/** Profiles that exist. */
	UPROPERTY()
	TArray<FProfileEntry_AF> Profiles;
};

/** Permanent progress (AfterformProfileSlot01.sav, GDD 23.24): only what exists in the game so far. */
UCLASS()
class AFTERFORM_API UProfileSave_AF : public USaveGame
{
	GENERATED_BODY()

public:
	/** Id of the profile: a run save belongs to one. */
	UPROPERTY()
	FString ProfileId;

	/** Banked currencies of the person at this machine (GDD 19.2). */
	UPROPERTY()
	FWallet_AF Banked;

	/** Class path of the hero chosen last. */
	UPROPERTY()
	FString HeroPath;

	/** Id of the last attempt paid into this profile: such an attempt is never paid again. */
	UPROPERTY()
	FString LastBankedRunId;

	/** Attempts won. */
	UPROPERTY()
	int32 Victories = 0;

	/** Attempts ended by a safe return. */
	UPROPERTY()
	int32 Returns = 0;

	/** Attempts lost. */
	UPROPERTY()
	int32 Defeats = 0;

	/** All attempts ended; added in schema 2, the migration fills it. */
	UPROPERTY()
	int32 AttemptsTotal = 0;

	/** Deepest dimension reached. */
	UPROPERTY()
	int32 BestDepth = 0;

	/** Ids of the Return Tree nodes returned for good (GDD 18.1), every hero's in one list. */
	UPROPERTY()
	TArray<FString> TreeNodes;

	/** Codes of the Guardians defeated in attempts (GDD 26.4: three open the Heart of the Rift); added in schema 3. */
	UPROPERTY()
	TArray<FString> GuardiansDefeated;

	/** Times the Heart of the Rift was closed; added in schema 3. */
	UPROPERTY()
	int32 FinalesWon = 0;

	/** True when the player agreed to cloud saves; nothing is sent without it (GDD 23.26). */
	UPROPERTY()
	bool bCloudConsent = false;

	/** The player's name (owner, 2026-11-09: a profile is named by its nickname; the other players see it); schema 4. */
	UPROPERTY()
	FString Nickname;

	/** Everything this profile has done (schema 4). */
	UPROPERTY()
	FProfileStats_AF Stats;

	/** Ids of the achievements earned (Achievements_AF), schema 4. */
	UPROPERTY()
	TArray<FName> Achievements;
};

/** The running attempt (AfterformRunSlot01.sav). */
UCLASS()
class AFTERFORM_API URunSave_AF : public USaveGame
{
	GENERATED_BODY()

public:
	/** The attempt as it stood at the last confirmed moment. */
	UPROPERTY()
	FRunState_AF Run;
};

/** Settings of this machine (AfterformSettingsLocal.sav): never go to the profile or the cloud. */
UCLASS()
class AFTERFORM_API ULocalSettingsSave_AF : public USaveGame
{
	GENERATED_BODY()

public:
	/** Values of the settings by console name. */
	UPROPERTY()
	TMap<FString, float> Values;

	/** Address of the last game this machine joined: the co-op page offers to rejoin it (GDD 22.13). */
	UPROPERTY()
	FString LastHost;
};

/** The header of every save file (sheet SAVE DATA). */
struct AFTERFORM_API FSaveHeader_AF
{
	/** Kind of file: SaveIndex, ProfileSave, RunSave or SettingsSave. */
	FString FileType;

	/** Version of the file format itself. */
	int32 SaveSystemVersion = 1;

	/** Version of the data inside. */
	int32 SaveSchemaVersion = 0;

	/** Version of the game's content. */
	FString ContentVersion;

	/** Version of the game. */
	FString GameVersion;

	/** Build that wrote the file. */
	int32 BuildNumber = 0;

	/** When the file was first written, UTC. */
	FString CreatedUtc;

	/** When the file was last written, UTC. */
	FString LastSavedUtc;

	/** Owner profile. */
	FString ProfileId;

	/** Account; empty until the game has a store account. */
	FString AccountId;

	/** Machine that wrote the file. */
	FString DeviceId;

	/** Launch of the game that wrote the file. */
	FString SessionId;

	/** Revision in the cloud; 0 until cloud saves exist. */
	int32 CloudRevision = 0;

	/** Grows with every write: of two good copies the larger is newer. */
	int64 SaveCounter = 0;

	/** Hash of the data. */
	FString DataHash;

	/** Hash of this header; it is stored in front of the header, so a damaged header is never read. */
	FString HeaderHash;

	/** True when a migration has changed this file. */
	bool bWasMigrated = false;

	/** Schema the file had before its last migration. */
	int32 PreviousSchemaVersion = 0;

	/** Reads or writes every field but HeaderHash. */
	void Serialize(FArchive& Archive);
};

/** How a read of a save ended. */
enum class ESaveLoad_AF : uint8
{
	/** No file: a first launch. */
	Missing,

	/** The main file was good. */
	Loaded,

	/** The main file was lost or damaged; a copy was used. */
	Restored,

	/** Files exist, none of them is good. */
	Damaged,

	/** A later version of the game wrote it: left alone. */
	TooNew
};

/** The result of a read. */
struct FSaveRead_AF
{
	/** How the read ended. */
	ESaveLoad_AF Result = ESaveLoad_AF::Missing;

	/** The data, when there is any. */
	USaveGame* Data = nullptr;

	/** The header of the file used. */
	FSaveHeader_AF Header;

	/** The bytes of the data as they were in the file. */
	TArray<uint8> Body;
};

/** Files of the save system (GDD 23.19): any data object goes through one safe path. */
namespace SaveFiles_AF
{
	/** Schema of the data this build writes. */
	inline constexpr int32 SchemaVersion = 4;

	/** Saves are not limited (decision of 2026-11-02); this only guards the file names against nonsense numbers. */
	inline constexpr int32 MaxProfileSlot = 9999;

	/** Slot numbers of every profile file in the save folder, ascending: the files are the truth, the index is only a list. */
	AFTERFORM_API TArray<int32> FindProfileSlots();

	/** Base name of a profile file. */
	AFTERFORM_API FString GetProfileName(int32 Slot);

	/** Base name of a run file. */
	AFTERFORM_API FString GetRunName(int32 Slot);

	/** Base name of the index. */
	AFTERFORM_API FString GetIndexName();

	/** Base name of the local settings. */
	AFTERFORM_API FString GetSettingsName();

	/** Full path of a file; Suffix is empty, Backup, Temp or MigrationBackup. */
	AFTERFORM_API FString GetPath(const FString& Name, const TCHAR* Suffix = TEXT(""));

	/** True when tests use their own files (console value Afterform.Save.TestSlots). */
	AFTERFORM_API bool UsesTestSlots();

	/** A header for a new file of this build. */
	AFTERFORM_API FSaveHeader_AF MakeHeader(const FString& FileType, const FString& ProfileId);

	/** Checks a file: hashes of header and data; true fills the header and the bytes of the data. */
	AFTERFORM_API bool ValidateSaveData(const FString& Path, FSaveHeader_AF& OutHeader, TArray<uint8>& OutBody);

	/** Temp file, write, read back and check, main to backup, temp to main; the header gets its counter and hashes. */
	AFTERFORM_API bool WriteAtomic(const FString& Name, USaveGame* Data, FSaveHeader_AF& Header);

	/** Reads the newest good copy of main, backup and a finished temp file. */
	AFTERFORM_API FSaveRead_AF ReadBest(const FString& Name, const FString& FileType);

	/** Brings an older profile to this build step by step, after a copy of the old file; false leaves the old file alone. */
	AFTERFORM_API bool MigrateProfile(const FString& Name, FSaveRead_AF& Read);

	/** Removes a file and its copies. */
	AFTERFORM_API void DeleteAll(const FString& Name);

	/** Moves files nobody can read aside, for a rescue by hand: a profile is never reset silently. */
	AFTERFORM_API void SetAside(const FString& Name);
}
