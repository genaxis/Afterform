#include "Core/SaveData_AF.h"

#include "Afterform.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/DateTime.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace SaveRules_AF
{
	/** On: tests read and write their own files, with this prefix. */
	static TAutoConsoleVariable<int32> TestSlots(TEXT("Afterform.Save.TestSlots"), 0, TEXT("1: saves use test files. Only tests turn this on."));

	/** The first bytes of every save file: "AFFS". */
	static constexpr uint32 FileMagic = 0x53464641;

	/** Bytes of a SHA-1 hash. */
	static constexpr int32 HashSize = 20;

	/** The part in front of the header: magic, size of the header, hash of the header. */
	static constexpr int32 PrefixSize = 8 + HashSize;

	/** Version of the game's content inside saves. */
	static const TCHAR* ContentVersion = TEXT("1");

	/** A hash as text. */
	static FString MakeHash(const TArray<uint8>& Bytes)
	{
		uint8 Hash[HashSize];
		FSHA1::HashBuffer(Bytes.GetData(), Bytes.Num(), Hash);
		return BytesToHex(Hash, HashSize);
	}

	/** The bytes of a whole file. */
	static TArray<uint8> PackFile(FSaveHeader_AF& Header, const TArray<uint8>& Body)
	{
		TArray<uint8> HeaderBytes;
		FMemoryWriter HeaderWriter(HeaderBytes);
		Header.Serialize(HeaderWriter);

		uint8 Hash[HashSize];
		FSHA1::HashBuffer(HeaderBytes.GetData(), HeaderBytes.Num(), Hash);
		Header.HeaderHash = BytesToHex(Hash, HashSize);

		TArray<uint8> Bytes;
		FMemoryWriter Writer(Bytes);
		uint32 Magic = FileMagic;
		int32 HeaderSize = HeaderBytes.Num();
		Writer << Magic;
		Writer << HeaderSize;
		Writer.Serialize(Hash, HashSize);
		Writer.Serialize(HeaderBytes.GetData(), HeaderBytes.Num());
		if (Body.Num() > 0)
		{
			Writer.Serialize(const_cast<uint8*>(Body.GetData()), Body.Num());
		}
		return Bytes;
	}
}

void FSaveHeader_AF::Serialize(FArchive& Archive)
{
	Archive << FileType;
	Archive << SaveSystemVersion;
	Archive << SaveSchemaVersion;
	Archive << ContentVersion;
	Archive << GameVersion;
	Archive << BuildNumber;
	Archive << CreatedUtc;
	Archive << LastSavedUtc;
	Archive << ProfileId;
	Archive << AccountId;
	Archive << DeviceId;
	Archive << SessionId;
	Archive << CloudRevision;
	Archive << SaveCounter;
	Archive << DataHash;
	Archive << bWasMigrated;
	Archive << PreviousSchemaVersion;
}

FString SaveFiles_AF::GetProfileName(int32 Slot)
{
	return FString::Printf(TEXT("AfterformProfileSlot%02d"), Slot);
}

FString SaveFiles_AF::GetRunName(int32 Slot)
{
	return FString::Printf(TEXT("AfterformRunSlot%02d"), Slot);
}

TArray<int32> SaveFiles_AF::FindProfileSlots()
{
	// Main files only: AfterformProfileSlot07.sav, never its Backup / Temp / MigrationBackup copies.
	const FString Prefix = TEXT("AfterformProfileSlot");
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *GetPath(Prefix + TEXT("*")), true, false);
	const FString TestPrefix = UsesTestSlots() ? TEXT("Test") : TEXT("");
	TArray<int32> Slots;
	for (const FString& File : Files)
	{
		FString Digits = FPaths::GetBaseFilename(File);
		if (!Digits.RemoveFromStart(TestPrefix + Prefix) || Digits.IsEmpty() || !Digits.IsNumeric() || Digits.Contains(TEXT(".")))
		{
			continue;
		}
		const int32 Slot = FCString::Atoi(*Digits);
		if (Slot >= 1 && Slot <= MaxProfileSlot)
		{
			Slots.AddUnique(Slot);
		}
	}
	Slots.Sort();
	return Slots;
}

FString SaveFiles_AF::GetIndexName()
{
	return TEXT("AfterformSaveIndex");
}

FString SaveFiles_AF::GetSettingsName()
{
	return TEXT("AfterformSettingsLocal");
}

bool SaveFiles_AF::UsesTestSlots()
{
	return SaveRules_AF::TestSlots.GetValueOnGameThread() != 0;
}

FString SaveFiles_AF::GetPath(const FString& Name, const TCHAR* Suffix)
{
	return FPaths::ProjectSavedDir() / TEXT("SaveGames") / (UsesTestSlots() ? TEXT("Test") : TEXT("")) + Name + Suffix + TEXT(".sav");
}

FSaveHeader_AF SaveFiles_AF::MakeHeader(const FString& FileType, const FString& ProfileId)
{
	FSaveHeader_AF Header;
	Header.FileType = FileType;
	Header.SaveSchemaVersion = SchemaVersion;
	Header.ContentVersion = SaveRules_AF::ContentVersion;
	GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Header.GameVersion, GGameIni);
	Header.BuildNumber = (int32)FEngineVersion::Current().GetChangelist();
	Header.CreatedUtc = FDateTime::UtcNow().ToIso8601();
	Header.ProfileId = ProfileId;
	Header.DeviceId = FPlatformMisc::GetLoginId();
	return Header;
}

bool SaveFiles_AF::ValidateSaveData(const FString& Path, FSaveHeader_AF& OutHeader, TArray<uint8>& OutBody)
{
	TArray<uint8> Bytes;
	if (!IFileManager::Get().FileExists(*Path) || !FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent) || Bytes.Num() < SaveRules_AF::PrefixSize)
	{
		return false;
	}

	// Nothing is parsed before its hash matches: a damaged file can hold any numbers.
	FMemoryReader Reader(Bytes);
	uint32 Magic = 0;
	int32 HeaderSize = 0;
	uint8 StoredHash[SaveRules_AF::HashSize];
	Reader << Magic;
	Reader << HeaderSize;
	Reader.Serialize(StoredHash, SaveRules_AF::HashSize);
	if (Magic != SaveRules_AF::FileMagic || HeaderSize <= 0 || HeaderSize > Bytes.Num() - SaveRules_AF::PrefixSize)
	{
		return false;
	}

	const TArray<uint8> HeaderBytes(Bytes.GetData() + SaveRules_AF::PrefixSize, HeaderSize);
	uint8 Hash[SaveRules_AF::HashSize];
	FSHA1::HashBuffer(HeaderBytes.GetData(), HeaderBytes.Num(), Hash);
	if (FMemory::Memcmp(Hash, StoredHash, SaveRules_AF::HashSize) != 0)
	{
		return false;
	}

	FMemoryReader HeaderReader(HeaderBytes);
	OutHeader.Serialize(HeaderReader);
	OutHeader.HeaderHash = BytesToHex(Hash, SaveRules_AF::HashSize);

	const int32 BodyStart = SaveRules_AF::PrefixSize + HeaderSize;
	OutBody = TArray<uint8>(Bytes.GetData() + BodyStart, Bytes.Num() - BodyStart);
	return SaveRules_AF::MakeHash(OutBody) == OutHeader.DataHash;
}

bool SaveFiles_AF::WriteAtomic(const FString& Name, USaveGame* Data, FSaveHeader_AF& Header)
{
	TArray<uint8> Body;
	if (!UGameplayStatics::SaveGameToMemory(Data, Body))
	{
		return false;
	}

	++Header.SaveCounter;
	Header.LastSavedUtc = FDateTime::UtcNow().ToIso8601();
	Header.DataHash = SaveRules_AF::MakeHash(Body);
	const TArray<uint8> Bytes = SaveRules_AF::PackFile(Header, Body);

	const FString MainPath = GetPath(Name);
	const FString BackupPath = GetPath(Name, TEXT("Backup"));
	const FString TempPath = GetPath(Name, TEXT("Temp"));
	IFileManager& Files = IFileManager::Get();
	if (!FFileHelper::SaveArrayToFile(Bytes, *TempPath))
	{
		return false;
	}

	FSaveHeader_AF Check;
	TArray<uint8> CheckBody;
	if (!ValidateSaveData(TempPath, Check, CheckBody) || Check.SaveCounter != Header.SaveCounter)
	{
		Files.Delete(*TempPath, false, true, true);
		return false;
	}

	// A damaged main file must not push the last good copy out.
	FSaveHeader_AF OldHeader;
	TArray<uint8> OldBody;
	if (ValidateSaveData(MainPath, OldHeader, OldBody))
	{
		Files.Move(*BackupPath, *MainPath, true, true);
	}
	return Files.Move(*MainPath, *TempPath, true, true);
}

FSaveRead_AF SaveFiles_AF::ReadBest(const FString& Name, const FString& FileType)
{
	FSaveRead_AF Read;
	const FString MainPath = GetPath(Name);
	const FString Paths[] = { MainPath, GetPath(Name, TEXT("Backup")), GetPath(Name, TEXT("Temp")) };

	// A temp file that passes the check is a write that lost only its last rename: it is the newest thing the game confirmed.
	FString BestPath;
	bool bAnyFile = false;
	for (const FString& Path : Paths)
	{
		bAnyFile |= IFileManager::Get().FileExists(*Path);
		FSaveHeader_AF Header;
		TArray<uint8> Body;
		if (ValidateSaveData(Path, Header, Body) && Header.FileType == FileType && (BestPath.IsEmpty() || Header.SaveCounter > Read.Header.SaveCounter))
		{
			BestPath = Path;
			Read.Header = MoveTemp(Header);
			Read.Body = MoveTemp(Body);
		}
	}

	if (BestPath.IsEmpty())
	{
		Read.Result = bAnyFile ? ESaveLoad_AF::Damaged : ESaveLoad_AF::Missing;
		return Read;
	}
	if (Read.Header.SaveSchemaVersion > SchemaVersion)
	{
		Read.Result = ESaveLoad_AF::TooNew;
		return Read;
	}
	Read.Data = UGameplayStatics::LoadGameFromMemory(Read.Body);
	Read.Result = !Read.Data ? ESaveLoad_AF::Damaged : BestPath == MainPath ? ESaveLoad_AF::Loaded : ESaveLoad_AF::Restored;
	return Read;
}

bool SaveFiles_AF::MigrateProfile(const FString& Name, FSaveRead_AF& Read)
{
	UProfileSave_AF* Profile = Cast<UProfileSave_AF>(Read.Data);
	const int32 Original = Read.Header.SaveSchemaVersion;
	if (!Profile || Original >= SchemaVersion)
	{
		return Profile != nullptr;
	}

	FSaveHeader_AF OldHeader = Read.Header;
	if (!FFileHelper::SaveArrayToFile(SaveRules_AF::PackFile(OldHeader, Read.Body), *GetPath(Name, TEXT("MigrationBackup"))))
	{
		return false;
	}

	// One step per version (GDD 23.20): v1 to v2 counts the attempts of the older fields; v2 to v3 adds the Guardians and the
	// Heart of the Rift, which start empty (no older attempt counted them).
	for (int32 Version = Original; Version < SchemaVersion; ++Version)
	{
		if (Version == 1)
		{
			Profile->AttemptsTotal = Profile->Victories + Profile->Returns + Profile->Defeats;
		}
		else if (Version == 2)
		{
			Profile->GuardiansDefeated.Reset();
			Profile->FinalesWon = 0;
		}
		else if (Version == 3)
		{
			// v3 to v4: profiles get a nickname (empty = "Profile N" until the player names it), statistics and achievements.
			Profile->Nickname.Reset();
			Profile->Stats = FProfileStats_AF();
			Profile->Achievements.Reset();
		}
	}

	Read.Header.SaveSchemaVersion = SchemaVersion;
	Read.Header.PreviousSchemaVersion = Original;
	Read.Header.bWasMigrated = true;
	const bool bWritten = WriteAtomic(Name, Profile, Read.Header);
	if (bWritten)
	{
		UE_LOG(LogAfterform, Log, TEXT("Save %s migrated from schema %d to %d."), *Name, Original, SchemaVersion);
	}
	return bWritten;
}

void SaveFiles_AF::DeleteAll(const FString& Name)
{
	IFileManager& Files = IFileManager::Get();
	for (const TCHAR* Suffix : { TEXT(""), TEXT("Backup"), TEXT("Temp"), TEXT("MigrationBackup"), TEXT("Damaged"), TEXT("BackupDamaged") })
	{
		Files.Delete(*GetPath(Name, Suffix), false, true, true);
	}
}

void SaveFiles_AF::SetAside(const FString& Name)
{
	IFileManager& Files = IFileManager::Get();
	Files.Move(*GetPath(Name, TEXT("Damaged")), *GetPath(Name), true, true);
	Files.Move(*GetPath(Name, TEXT("BackupDamaged")), *GetPath(Name, TEXT("Backup")), true, true);
	Files.Delete(*GetPath(Name, TEXT("Temp")), false, true, true);
}
