#include "Data/AchievementData_AF.h"

UAchievementData_AF::UAchievementData_AF()
{
	Achievements = {
		{ TEXT("FirstStrike"), NSLOCTEXT("Afterform", "AchFirstStrike", "First Strike"), NSLOCTEXT("Afterform", "AchFirstStrikeDesc", "Defeat an enemy"), 1, EAchievementProgress_AF::EnemiesDefeated },
		{ TEXT("HundredForms"), NSLOCTEXT("Afterform", "AchHundredForms", "A Hundred Broken Forms"), NSLOCTEXT("Afterform", "AchHundredFormsDesc", "Defeat 100 enemies"), 100, EAchievementProgress_AF::EnemiesDefeated },
		{ TEXT("ThousandForms"), NSLOCTEXT("Afterform", "AchThousandForms", "A Thousand Broken Forms"), NSLOCTEXT("Afterform", "AchThousandFormsDesc", "Defeat 1000 enemies"), 1000, EAchievementProgress_AF::EnemiesDefeated },
		{ TEXT("EliteHunter"), NSLOCTEXT("Afterform", "AchEliteHunter", "Elite Hunter"), NSLOCTEXT("Afterform", "AchEliteHunterDesc", "Defeat 10 elites"), 10, EAchievementProgress_AF::ElitesDefeated },
		{ TEXT("BossBreaker"), NSLOCTEXT("Afterform", "AchBossBreaker", "Breaker of Masters"), NSLOCTEXT("Afterform", "AchBossBreakerDesc", "Defeat a boss"), 1, EAchievementProgress_AF::BossesDefeated },
		{ TEXT("LawBreaker"), NSLOCTEXT("Afterform", "AchLawBreaker", "Law Breaker"), NSLOCTEXT("Afterform", "AchLawBreakerDesc", "Defeat a Dimension Guardian"), 1, EAchievementProgress_AF::GuardiansDefeated },
		{ TEXT("WorldWalker"), NSLOCTEXT("Afterform", "AchWorldWalker", "Walker of Worlds"), NSLOCTEXT("Afterform", "AchWorldWalkerDesc", "Reach the goal of 10 dimensions"), 10, EAchievementProgress_AF::DimensionsCleared },
		{ TEXT("Collector"), NSLOCTEXT("Afterform", "AchCollector", "Collector of Remains"), NSLOCTEXT("Afterform", "AchCollectorDesc", "Take 25 artifacts"), 25, EAchievementProgress_AF::ArtifactsTaken },
		{ TEXT("WayHome"), NSLOCTEXT("Afterform", "AchWayHome", "The Way Home"), NSLOCTEXT("Afterform", "AchWayHomeDesc", "Come back from an attempt alive"), 1, EAchievementProgress_AF::SafeReturns },
		{ TEXT("Stubborn"), NSLOCTEXT("Afterform", "AchStubborn", "Stubborn Soul"), NSLOCTEXT("Afterform", "AchStubbornDesc", "Fall 10 times and keep going"), 10, EAchievementProgress_AF::Deaths },
		{ TEXT("HeartClosed"), NSLOCTEXT("Afterform", "AchHeartClosed", "The Closed Heart"), NSLOCTEXT("Afterform", "AchHeartClosedDesc", "Close the Heart of the Rift"), 1, EAchievementProgress_AF::FinalesWon },
	};
}
