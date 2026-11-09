#include "Core/Achievements_AF.h"

#include "Core/SaveData_AF.h"

namespace Achievements_AF
{
	const TArray<FAchievement_AF>& GetAll()
	{
		// Built on first use, so the texts follow the language of the moment they are first shown; FText changes with a switch.
		static const TArray<FAchievement_AF> All = {
			{ TEXT("FirstStrike"), NSLOCTEXT("Afterform", "AchFirstStrike", "First Strike"), NSLOCTEXT("Afterform", "AchFirstStrikeDesc", "Defeat an enemy"), 1 },
			{ TEXT("HundredForms"), NSLOCTEXT("Afterform", "AchHundredForms", "A Hundred Broken Forms"), NSLOCTEXT("Afterform", "AchHundredFormsDesc", "Defeat 100 enemies"), 100 },
			{ TEXT("ThousandForms"), NSLOCTEXT("Afterform", "AchThousandForms", "A Thousand Broken Forms"), NSLOCTEXT("Afterform", "AchThousandFormsDesc", "Defeat 1000 enemies"), 1000 },
			{ TEXT("EliteHunter"), NSLOCTEXT("Afterform", "AchEliteHunter", "Elite Hunter"), NSLOCTEXT("Afterform", "AchEliteHunterDesc", "Defeat 10 elites"), 10 },
			{ TEXT("BossBreaker"), NSLOCTEXT("Afterform", "AchBossBreaker", "Breaker of Masters"), NSLOCTEXT("Afterform", "AchBossBreakerDesc", "Defeat a boss"), 1 },
			{ TEXT("LawBreaker"), NSLOCTEXT("Afterform", "AchLawBreaker", "Law Breaker"), NSLOCTEXT("Afterform", "AchLawBreakerDesc", "Defeat a Dimension Guardian"), 1 },
			{ TEXT("WorldWalker"), NSLOCTEXT("Afterform", "AchWorldWalker", "Walker of Worlds"), NSLOCTEXT("Afterform", "AchWorldWalkerDesc", "Reach the goal of 10 dimensions"), 10 },
			{ TEXT("Collector"), NSLOCTEXT("Afterform", "AchCollector", "Collector of Remains"), NSLOCTEXT("Afterform", "AchCollectorDesc", "Take 25 artifacts"), 25 },
			{ TEXT("WayHome"), NSLOCTEXT("Afterform", "AchWayHome", "The Way Home"), NSLOCTEXT("Afterform", "AchWayHomeDesc", "Come back from an attempt alive"), 1 },
			{ TEXT("Stubborn"), NSLOCTEXT("Afterform", "AchStubborn", "Stubborn Soul"), NSLOCTEXT("Afterform", "AchStubbornDesc", "Fall 10 times and keep going"), 10 },
			{ TEXT("HeartClosed"), NSLOCTEXT("Afterform", "AchHeartClosed", "The Closed Heart"), NSLOCTEXT("Afterform", "AchHeartClosedDesc", "Close the Heart of the Rift"), 1 },
		};
		return All;
	}

	int32 GetProgress(const UProfileSave_AF* Profile, FName Id)
	{
		if (!Profile)
		{
			return 0;
		}
		const FProfileStats_AF& Stats = Profile->Stats;
		if (Id == TEXT("FirstStrike") || Id == TEXT("HundredForms") || Id == TEXT("ThousandForms"))
		{
			return Stats.EnemiesDefeated;
		}
		if (Id == TEXT("EliteHunter"))
		{
			return Stats.ElitesDefeated;
		}
		if (Id == TEXT("BossBreaker"))
		{
			return Stats.BossesDefeated;
		}
		if (Id == TEXT("LawBreaker"))
		{
			return Profile->GuardiansDefeated.Num();
		}
		if (Id == TEXT("WorldWalker"))
		{
			return Stats.DimensionsCleared;
		}
		if (Id == TEXT("Collector"))
		{
			return Stats.ArtifactsTaken;
		}
		if (Id == TEXT("WayHome"))
		{
			return Profile->Returns + Profile->Victories;
		}
		if (Id == TEXT("Stubborn"))
		{
			return Stats.Deaths;
		}
		if (Id == TEXT("HeartClosed"))
		{
			return Profile->FinalesWon;
		}
		return 0;
	}

	TArray<const FAchievement_AF*> Update(UProfileSave_AF* Profile)
	{
		TArray<const FAchievement_AF*> New;
		if (!Profile)
		{
			return New;
		}
		for (const FAchievement_AF& Each : GetAll())
		{
			if (!Profile->Achievements.Contains(Each.Id) && GetProgress(Profile, Each.Id) >= Each.Goal)
			{
				Profile->Achievements.Add(Each.Id);
				New.Add(&Each);
			}
		}
		return New;
	}

	void AddStat(UProfileSave_AF* Profile, EStat_AF Stat, int32 Amount)
	{
		if (!Profile || Amount <= 0)
		{
			return;
		}
		FProfileStats_AF& Stats = Profile->Stats;
		switch (Stat)
		{
		case EStat_AF::EliteDefeated:
			Stats.ElitesDefeated += Amount;
			Stats.EnemiesDefeated += Amount;
			break;
		case EStat_AF::BossDefeated:
			Stats.BossesDefeated += Amount;
			Stats.EnemiesDefeated += Amount;
			break;
		case EStat_AF::EnemyDefeated:
			Stats.EnemiesDefeated += Amount;
			break;
		case EStat_AF::Death:
			Stats.Deaths += Amount;
			break;
		case EStat_AF::DimensionCleared:
			Stats.DimensionsCleared += Amount;
			break;
		case EStat_AF::PortalEntered:
			Stats.PortalsEntered += Amount;
			break;
		case EStat_AF::ArtifactTaken:
			Stats.ArtifactsTaken += Amount;
			break;
		case EStat_AF::EchoesEarned:
			Stats.EchoesEarned += Amount;
			break;
		}
	}
}
