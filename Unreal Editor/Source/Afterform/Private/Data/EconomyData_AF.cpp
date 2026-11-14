#include "Data/EconomyData_AF.h"

UEconomyData_AF::UEconomyData_AF()
{
	// The values a new asset starts with: Afterform_GameData, sheet ECONOMY (19.5, 19.6, 19.9). Edit them in DA_Economy.
	const auto Row = [](ERewardSource_AF Source, float Chance, int32 EchoesMin, int32 EchoesMax, float MemoriesChance, int32 MemoriesMin, int32 MemoriesMax,
		int32 Sparks, float ExtraSparkChance, float SealsChance, int32 SealsMin, int32 SealsMax)
	{
		FRewardRow_AF Reward;
		Reward.Source = Source;
		Reward.Chance = Chance;
		Reward.EchoesMin = EchoesMin;
		Reward.EchoesMax = EchoesMax;
		Reward.MemoriesChance = MemoriesChance;
		Reward.MemoriesMin = MemoriesMin;
		Reward.MemoriesMax = MemoriesMax;
		Reward.Sparks = Sparks;
		Reward.ExtraSparkChance = ExtraSparkChance;
		Reward.SealsChance = SealsChance;
		Reward.SealsMin = SealsMin;
		Reward.SealsMax = SealsMax;
		return Reward;
	};
	Rewards = {
		Row(ERewardSource_AF::Common, 0.12f, 3, 7, 0.0f, 0, 0, 0, 0.0f, 0.0f, 0, 0),
		Row(ERewardSource_AF::Elite, 1.0f, 45, 70, 0.25f, 1, 1, 0, 0.08f, 0.0f, 0, 0),
		Row(ERewardSource_AF::MiniBoss, 1.0f, 220, 320, 1.0f, 2, 2, 0, 0.6f, 0.2f, 1, 2),
		Row(ERewardSource_AF::Boss, 1.0f, 350, 500, 1.0f, 3, 3, 1, 0.35f, 1.0f, 3, 6),
		Row(ERewardSource_AF::Guardian, 1.0f, 500, 750, 1.0f, 4, 5, 2, 0.0f, 1.0f, 8, 12),
		Row(ERewardSource_AF::Goal, 1.0f, 100, 180, 1.0f, 1, 2, 0, 0.15f, 0.0f, 0, 0),
	};

	const auto Odds = [](int32 Common, int32 Uncommon, int32 Rare, int32 Epic, int32 Legendary, int32 Cursed)
	{
		FRarityOdds_AF Line;
		Line.Common = Common;
		Line.Uncommon = Uncommon;
		Line.Rare = Rare;
		Line.Epic = Epic;
		Line.Legendary = Legendary;
		Line.Cursed = Cursed;
		return Line;
	};
	const auto Portal = [](EPortalType_AF Type, const FRarityOdds_AF& Line)
	{
		FPortalOdds_AF Entry;
		Entry.Portal = Type;
		Entry.Odds = Line;
		return Entry;
	};
	BossOdds = Odds(0, 10, 45, 35, 10, 10);
	PerfectTempoOdds = Odds(0, 15, 50, 28, 7, 5);
	PortalOdds = {
		Portal(EPortalType_AF::Normal, Odds(25, 45, 25, 5, 0, 5)),
		Portal(EPortalType_AF::Elite, Odds(10, 35, 42, 12, 1, 8)),
		Portal(EPortalType_AF::Treasure, Odds(0, 25, 50, 22, 3, 5)),
		Portal(EPortalType_AF::Event, Odds(30, 35, 25, 8, 2, 10)),
		Portal(EPortalType_AF::Cursed, Odds(0, 20, 45, 25, 5, 25)),
	};
}

const FRewardRow_AF& UEconomyData_AF::FindReward(ERewardSource_AF Source) const
{
	static const FRewardRow_AF Nothing;
	const FRewardRow_AF* Found = Rewards.FindByPredicate([Source](const FRewardRow_AF& Row) { return Row.Source == Source; });
	return Found ? *Found : Nothing;
}

const FRarityOdds_AF& UEconomyData_AF::FindPortalOdds(EPortalType_AF Portal) const
{
	static const FRarityOdds_AF Nothing;
	const FPortalOdds_AF* Normal = nullptr;
	for (const FPortalOdds_AF& Row : PortalOdds)
	{
		if (Row.Portal == Portal)
		{
			return Row.Odds;
		}
		if (Row.Portal == EPortalType_AF::Normal)
		{
			Normal = &Row;
		}
	}
	return Normal ? Normal->Odds : Nothing;
}
