#include "Data/GameData_AF.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Characters/CharacterData_AF.h"
#include "Data/AchievementData_AF.h"
#include "Data/ArtifactData_AF.h"
#include "Data/DimensionData_AF.h"
#include "Data/EconomyData_AF.h"
#include "Data/RouteData_AF.h"
#include "Data/StatusData_AF.h"
#include "Modules/ModuleManager.h"
#include "UObject/WeakObjectPtr.h"

namespace GameDataPaths_AF
{
	/** Folder of the hero data assets. */
	static const TCHAR* const Heroes = TEXT("/Game/Afterform/Data/Heroes");

	/** The asset of the reward economy. */
	static const TCHAR* const Economy = TEXT("/Game/Afterform/Data/DA_Economy.DA_Economy");

	/** The asset of the artifacts. */
	static const TCHAR* const Artifacts = TEXT("/Game/Afterform/Data/DA_Artifacts.DA_Artifacts");

	/** The asset of the dimensions and portals. */
	static const TCHAR* const Dimensions = TEXT("/Game/Afterform/Data/DA_Dimensions.DA_Dimensions");

	/** The asset of Transition Tempo and Route Instability. */
	static const TCHAR* const Route = TEXT("/Game/Afterform/Data/DA_Route.DA_Route");

	/** The presentation of states and effects in the HUD. */
	static const TCHAR* const Statuses = TEXT("/Game/Afterform/Data/DA_Statuses.DA_Statuses");

	/** The asset of the profile achievements. */
	static const TCHAR* const Achievements = TEXT("/Game/Afterform/Data/DA_Achievements.DA_Achievements");

	/** Loads a config asset once and gives it again while it lives; the values of the class stand in until the asset is made. */
	template <typename TData>
	static const TData* Get(TWeakObjectPtr<const TData>& Loaded, const TCHAR* Path)
	{
		// Nothing else holds the asset, so it may be collected between uses: the weak pointer says when to load it again.
		if (!Loaded.IsValid())
		{
			Loaded = LoadObject<TData>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		return Loaded.IsValid() ? Loaded.Get() : GetDefault<TData>();
	}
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
	static TWeakObjectPtr<const UEconomyData_AF> Loaded;
	return GameDataPaths_AF::Get(Loaded, GameDataPaths_AF::Economy);
}

const UArtifactData_AF* GameData_AF::GetArtifacts()
{
	static TWeakObjectPtr<const UArtifactData_AF> Loaded;
	return GameDataPaths_AF::Get(Loaded, GameDataPaths_AF::Artifacts);
}

const UDimensionData_AF* GameData_AF::GetDimensions()
{
	static TWeakObjectPtr<const UDimensionData_AF> Loaded;
	return GameDataPaths_AF::Get(Loaded, GameDataPaths_AF::Dimensions);
}

const UAchievementData_AF* GameData_AF::GetAchievements()
{
	static TWeakObjectPtr<const UAchievementData_AF> Loaded;
	return GameDataPaths_AF::Get(Loaded, GameDataPaths_AF::Achievements);
}

const URouteData_AF* GameData_AF::GetRoute()
{
	static TWeakObjectPtr<const URouteData_AF> Loaded;
	return GameDataPaths_AF::Get(Loaded, GameDataPaths_AF::Route);
}

const UStatusData_AF* GameData_AF::GetStatuses()
{
	static TWeakObjectPtr<const UStatusData_AF> Loaded;
	return GameDataPaths_AF::Get(Loaded, GameDataPaths_AF::Statuses);
}
