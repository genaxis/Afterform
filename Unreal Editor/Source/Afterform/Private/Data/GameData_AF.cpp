#include "Data/GameData_AF.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Characters/CharacterData_AF.h"
#include "Data/EconomyData_AF.h"
#include "Modules/ModuleManager.h"
#include "UObject/WeakObjectPtr.h"

namespace GameDataPaths_AF
{
	/** Folder of the hero data assets. */
	static const TCHAR* const Heroes = TEXT("/Game/Afterform/Data/Heroes");

	/** The asset of the reward economy. */
	static const TCHAR* const Economy = TEXT("/Game/Afterform/Data/DA_Economy.DA_Economy");
}

TArray<const UHeroData_AF*> GameData_AF::GetHeroes()
{
	TArray<const UHeroData_AF*> Heroes;
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	TArray<FAssetData> Assets;
	Registry.GetAssetsByPath(FName(GameDataPaths_AF::Heroes), Assets, false);
	for (const FAssetData& Asset : Assets)
	{
		// GetAsset loads the data when nobody holds it yet.
		if (const UHeroData_AF* Hero = Cast<UHeroData_AF>(Asset.GetAsset()))
		{
			Heroes.Add(Hero);
		}
	}
	Heroes.Sort([](const UHeroData_AF& A, const UHeroData_AF& B) { return A.HeroCode.LexicalLess(B.HeroCode); });
	return Heroes;
}

const UHeroData_AF* GameData_AF::FindHero(const FString& EnglishName)
{
	// Asked every frame by some views (the Return Tree's camera): the heroes found before are remembered by name.
	static TMap<FString, TWeakObjectPtr<const UHeroData_AF>> Known;
	if (const TWeakObjectPtr<const UHeroData_AF>* Found = Known.Find(EnglishName); Found && Found->IsValid())
	{
		return Found->Get();
	}
	for (const UHeroData_AF* Hero : GetHeroes())
	{
		if (Hero->DisplayName.BuildSourceString().Equals(EnglishName))
		{
			Known.Add(EnglishName, Hero);
			return Hero;
		}
	}
	return nullptr;
}

const UEconomyData_AF* GameData_AF::GetEconomy()
{
	// Nothing else holds the asset, so it may be collected between uses: the weak pointer says when to load it again.
	static TWeakObjectPtr<const UEconomyData_AF> Loaded;
	if (!Loaded.IsValid())
	{
		Loaded = LoadObject<UEconomyData_AF>(nullptr, GameDataPaths_AF::Economy, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	return Loaded.IsValid() ? Loaded.Get() : GetDefault<UEconomyData_AF>();
}
