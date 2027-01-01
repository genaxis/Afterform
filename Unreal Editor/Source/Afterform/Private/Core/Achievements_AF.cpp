#include "Core/Achievements_AF.h"

#include "Core/SaveData_AF.h"
#include "Data/GameData_AF.h"

namespace Achievements_AF
{
	const TArray<FAchievement_AF>& GetAll()
	{
		return GameData_AF::GetAchievements()->Achievements;
	}

	/** Reads the configured profile counter for an achievement. */
	static int32 ReadProgress(const UProfileSave_AF& Profile, EAchievementProgress_AF Counter)
	{
		switch (Counter)
		{
		case EAchievementProgress_AF::EnemiesDefeated:
			return Profile.Stats.EnemiesDefeated;
		case EAchievementProgress_AF::ElitesDefeated:
			return Profile.Stats.ElitesDefeated;
		case EAchievementProgress_AF::BossesDefeated:
			return Profile.Stats.BossesDefeated;
		case EAchievementProgress_AF::GuardiansDefeated:
			return Profile.GuardiansDefeated.Num();
		case EAchievementProgress_AF::DimensionsCleared:
			return Profile.Stats.DimensionsCleared;
		case EAchievementProgress_AF::ArtifactsTaken:
			return Profile.Stats.ArtifactsTaken;
		case EAchievementProgress_AF::SafeReturns:
			return Profile.Returns + Profile.Victories;
		case EAchievementProgress_AF::Deaths:
			return Profile.Stats.Deaths;
		case EAchievementProgress_AF::FinalesWon:
			return Profile.FinalesWon;
		}
		return 0;
	}

	int32 GetProgress(const UProfileSave_AF* Profile, FName Id)
	{
		if (!Profile)
		{
			return 0;
		}
		const FAchievement_AF* Achievement = GetAll().FindByPredicate([Id](const FAchievement_AF& Each)
		{
			return Each.Id == Id;
		});
		return Achievement ? ReadProgress(*Profile, Achievement->Progress) : 0;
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
			if (!Each.Id.IsNone() && Each.Goal > 0 && !Profile->Achievements.Contains(Each.Id)
				&& ReadProgress(*Profile, Each.Progress) >= Each.Goal)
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
