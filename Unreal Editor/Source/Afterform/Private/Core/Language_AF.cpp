// The language of the game (LOC-02): the main menu (Settings) and the console command Afterform.Language switch it.
// A built game remembers the choice in GameUserSettings.ini, where the engine reads it at the next start; with no choice it follows
// the language of Windows. In the editor the choice is a preview of the game's texts and is not saved.

#include "Core/Language_AF.h"

#include "Afterform.h"
#include "HAL/IConsoleManager.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/TextLocalizationManager.h"
#include "Kismet/KismetInternationalizationLibrary.h"

namespace Language_AF
{
	/** Languages the game has. */
	static const TCHAR* const Cultures[] = { TEXT("en"), TEXT("ru") };

	/** The preview language the menu chose in the editor (the engine does not report the one in use, only its settings). */
	static FString EditorPreview;

	void SetLanguage(const FString& RawCulture)
	{
		const FString Culture = RawCulture.ToLower();
		bool bKnown = false;
		for (const TCHAR* Known : Cultures)
		{
			bKnown |= Culture == Known;
		}
		if (!bKnown)
		{
			UE_LOG(LogAfterform, Display, TEXT("Afterform.Language en | ru"));
			return;
		}
#if WITH_EDITOR
		if (GIsEditor)
		{
			// English is the native language of the texts: no preview at all; any other is a preview.
			EditorPreview = Culture;
			if (Culture == Cultures[0])
			{
				FTextLocalizationManager::Get().DisableGameLocalizationPreview();
			}
			else
			{
				FTextLocalizationManager::Get().EnableGameLocalizationPreview(Culture);
			}
			return;
		}
#endif
		UKismetInternationalizationLibrary::SetCurrentCulture(Culture, true);
	}

	FString GetLanguage()
	{
#if WITH_EDITOR
		// In the editor the game's texts follow the preview language, whoever turned it on (the menu or a test).
		if (GIsEditor)
		{
			// English asked for is English at once (owner, 2026-11-09: the line said Russian, the texts were English). The engine
			// loads a language's texts in the background and keeps its preview flag up while it does, even while it goes back to
			// English; the menu rebuilt its lines right after the press and read that flag as Russian.
			if (EditorPreview == Cultures[0] || !FTextLocalizationManager::Get().IsGameLocalizationPreviewEnabled())
			{
				return Cultures[0];
			}
			// A preview a test turned on itself counts as Russian, the only other language.
			return EditorPreview.IsEmpty() ? FString(Cultures[1]) : EditorPreview;
		}
#endif
		const FString Current = FInternationalization::Get().GetCurrentLanguage()->GetTwoLetterISOLanguageName();
		for (const TCHAR* Known : Cultures)
		{
			if (Current == Known)
			{
				return Current;
			}
		}
		return Cultures[0];
	}

	FString GetNextLanguage(int32 Step)
	{
		const int32 Count = UE_ARRAY_COUNT(Cultures);
		int32 Index = 0;
		const FString Current = GetLanguage();
		for (int32 Known = 0; Known < Count; ++Known)
		{
			Index = Current == Cultures[Known] ? Known : Index;
		}
		return Cultures[((Index + Step) % Count + Count) % Count];
	}

	FText GetLanguageName(const FString& Culture)
	{
		// Not translated on purpose: each language is written in itself, so a player who cannot read the current one still finds theirs.
		return Culture == TEXT("ru") ? FText::AsCultureInvariant(TEXT("\u0420\u0443\u0441\u0441\u043a\u0438\u0439")) : FText::AsCultureInvariant(TEXT("English"));
	}

	/** The console command's arguments. */
	static void SetLanguageFromConsole(const TArray<FString>& Arguments)
	{
		SetLanguage(Arguments.Num() > 0 ? Arguments[0] : FString());
	}

	/** The console command. */
	static FAutoConsoleCommand LanguageCommand(TEXT("Afterform.Language"), TEXT("Language of the game: en or ru. A built game remembers it."),
		FConsoleCommandWithArgsDelegate::CreateStatic(&SetLanguageFromConsole));
}

#if WITH_EDITOR
// Texts in assets (enemy names, hero cards, zone labels) are written by Utilities/CreateTestContent.py, and Python gives them no
// localization key, so the gatherer skips them. Afterform.Loc.KeyAssetTexts gives each such text of our classes a key in the
// namespace AfterformData and saves the asset. CreateTestContent.py and Utilities/Localize.ps1 run it; running it twice changes nothing.
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Blueprint.h"
#include "Engine/World.h"
#include "FileHelpers.h"
#include "UObject/UObjectHash.h"

namespace AssetTexts_AF
{
	/** Namespace of every text the command keys. */
	static const TCHAR* const Namespace = TEXT("AfterformData");

	/** True when this class or struct is declared by the game module (blueprints count by their native parent). */
	static bool IsOurs(const UStruct* Type)
	{
		while (const UClass* AsClass = Cast<UClass>(Type))
		{
			if (AsClass->HasAnyClassFlags(CLASS_Native))
			{
				break;
			}
			Type = AsClass->GetSuperClass();
		}
		return Type && Type->GetOutermost()->GetName() == TEXT("/Script/Afterform");
	}

	/** Gives one text a key when it has none. Returns 1 when the text changed. */
	static int32 KeyText(FText& Text, const FString& Key)
	{
		const TOptional<FString> OldKey = FTextInspector::GetKey(Text);
		const bool bHasKey = OldKey.IsSet() && !OldKey.GetValue().IsEmpty() && !Text.IsCultureInvariant();
		if (Text.IsEmpty() || bHasKey)
		{
			return 0;
		}
		Text = FText::AsLocalizable_Advanced(Namespace, Key, Text.ToString());
		return 1;
	}

	static int32 KeyValue(FProperty* Property, void* Value, const FString& Path);

	/** Keys the texts of one object or struct value. Only properties our module declares are walked. */
	static int32 KeyContainer(const UStruct* Type, void* Container, const FString& Path)
	{
		int32 Changed = 0;
		for (TFieldIterator<FProperty> It(Type); It; ++It)
		{
			FProperty* Property = *It;
			if (!IsOurs(Property->GetOwnerStruct()))
			{
				continue;
			}
			for (int32 Index = 0; Index < Property->ArrayDim; ++Index)
			{
				const FString Name = Property->ArrayDim > 1 ? FString::Printf(TEXT("%s.%s%d"), *Path, *Property->GetName(), Index) : Path + TEXT(".") + Property->GetName();
				Changed += KeyValue(Property, Property->ContainerPtrToValuePtr<void>(Container, Index), Name);
			}
		}
		return Changed;
	}

	/** Keys one property value: a text, a struct of ours or an array of either. */
	static int32 KeyValue(FProperty* Property, void* Value, const FString& Path)
	{
		if (CastField<FTextProperty>(Property))
		{
			return KeyText(*static_cast<FText*>(Value), Path);
		}
		if (const FStructProperty* StructProperty = CastField<FStructProperty>(Property))
		{
			return IsOurs(StructProperty->Struct) ? KeyContainer(StructProperty->Struct, Value, Path) : 0;
		}
		if (const FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
		{
			int32 Changed = 0;
			FScriptArrayHelper Items(ArrayProperty, Value);
			for (int32 Index = 0; Index < Items.Num(); ++Index)
			{
				Changed += KeyValue(ArrayProperty->Inner, Items.GetRawPtr(Index), FString::Printf(TEXT("%s%d"), *Path, Index));
			}
			return Changed;
		}
		return 0;
	}

	/** The console command: loads data assets, blueprints and maps of /Game/Afterform, keys their texts, saves what changed. */
	static void KeyAssetTexts()
	{
		IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		Registry.SearchAllAssets(true);
		TArray<FAssetData> Assets;
		Registry.GetAssetsByPath(TEXT("/Game/Afterform"), Assets, true);

		TArray<UPackage*> Changed;
		int32 Texts = 0;
		for (const FAssetData& Asset : Assets)
		{
			// Meshes, textures and clips hold no texts of ours: only our data assets, blueprints and maps are opened.
			const FTopLevelAssetPath ClassPath = Asset.AssetClassPath;
			const bool bWanted = ClassPath.GetPackageName() == TEXT("/Script/Afterform") || ClassPath == UBlueprint::StaticClass()->GetClassPathName()
				|| ClassPath == UWorld::StaticClass()->GetClassPathName();
			if (!bWanted)
			{
				continue;
			}
			UPackage* Package = LoadPackage(nullptr, *Asset.PackageName.ToString(), LOAD_None);
			if (!Package)
			{
				continue;
			}
			TArray<UObject*> Objects;
			GetObjectsWithPackage(Package, Objects, true);
			int32 PackageTexts = 0;
			for (UObject* Object : Objects)
			{
				if (IsOurs(Object->GetClass()))
				{
					PackageTexts += KeyContainer(Object->GetClass(), Object, Object->GetPathName(Package));
				}
			}
			if (PackageTexts > 0)
			{
				Package->MarkPackageDirty();
				Changed.AddUnique(Package);
				Texts += PackageTexts;
			}
		}
		if (Changed.Num() > 0)
		{
			UEditorLoadingAndSavingUtils::SavePackages(Changed, true);
		}
		UE_LOG(LogAfterform, Display, TEXT("KeyAssetTexts: %d texts keyed in %d assets"), Texts, Changed.Num());
	}

	/** The console command. */
	static FAutoConsoleCommand KeyCommand(TEXT("Afterform.Loc.KeyAssetTexts"), TEXT("Gives the texts of /Game/Afterform assets localization keys (editor only)."),
		FConsoleCommandDelegate::CreateStatic(&KeyAssetTexts));
}
#endif
