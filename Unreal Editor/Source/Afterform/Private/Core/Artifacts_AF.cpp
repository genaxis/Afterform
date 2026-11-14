#include "Core/Artifacts_AF.h"

#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/PlayerState_AF.h"
#include "Data/EconomyData_AF.h"
#include "Data/GameData_AF.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Math/RandomStream.h"
#include "World/AbyssTypes_AF.h"
#include "World/FridaGear_AF.h"

const TArray<EArtifact_AF>& Artifacts_AF::GetAll()
{
	static const TArray<EArtifact_AF> All = { EArtifact_AF::ExecutionShard, EArtifact_AF::BrokenHalo, EArtifact_AF::VesselOfEchoes, EArtifact_AF::TornCrown,
		EArtifact_AF::MarkOfFinalStrike, EArtifact_AF::WeakPointSeal, EArtifact_AF::AshOfFirstReturn };
	return All;
}

const FArtifactInfo_AF& Artifacts_AF::GetInfo(EArtifact_AF Artifact)
{
	static const TMap<EArtifact_AF, FArtifactInfo_AF> Infos = {
		{ EArtifact_AF::ExecutionShard, { NSLOCTEXT("Afterform", "ArtExecution", "Execution Shard"), NSLOCTEXT("Afterform", "FamAttack", "Attack"),
			NSLOCTEXT("Afterform", "ArtExecutionText", "Killing an elite releases a short damage wave"), ERarity_AF::Rare, 310, 1 } },
		{ EArtifact_AF::BrokenHalo, { NSLOCTEXT("Afterform", "ArtHalo", "Broken Halo"), NSLOCTEXT("Afterform", "FamDefense", "Defense"),
			NSLOCTEXT("Afterform", "ArtHaloText", "The first lethal hit in a dimension leaves you at 1 health, shaken"), ERarity_AF::Rare, 310, 1 } },
		{ EArtifact_AF::VesselOfEchoes, { NSLOCTEXT("Afterform", "ArtVessel", "Vessel of Echoes"), NSLOCTEXT("Afterform", "FamResource", "Resource"),
			NSLOCTEXT("Afterform", "ArtVesselText", "Resource gained over the maximum turns into Awakening charge"), ERarity_AF::Common, 120, 0 } },
		{ EArtifact_AF::TornCrown, { NSLOCTEXT("Afterform", "ArtCrown", "Torn Crown"), NSLOCTEXT("Afterform", "FamCursed", "Cursed"),
			NSLOCTEXT("Afterform", "ArtCrownText", "+25% damage to elites, but elites attack 30% more often"), ERarity_AF::Cursed, 155, 0 } },
		{ EArtifact_AF::MarkOfFinalStrike, { NSLOCTEXT("Afterform", "ArtMark", "Mark of the Final Strike"), NSLOCTEXT("Afterform", "FamAttack2", "Attack"),
			NSLOCTEXT("Afterform", "ArtMarkText", "Finishing an enemy restores 10% of your resource"), ERarity_AF::Uncommon, 190, 0 } },
		{ EArtifact_AF::WeakPointSeal, { NSLOCTEXT("Afterform", "ArtSeal", "Weak-Point Seal"), NSLOCTEXT("Afterform", "FamAttack3", "Attack"),
			NSLOCTEXT("Afterform", "ArtSealText", "The first strike on a marked target deals +50% posture damage"), ERarity_AF::Uncommon, 190, 0 } },
		{ EArtifact_AF::AshOfFirstReturn, { NSLOCTEXT("Afterform", "ArtAsh", "Ash of the First Return"), NSLOCTEXT("Afterform", "FamDefense2", "Defense"),
			NSLOCTEXT("Afterform", "ArtAshText", "After the second chance nothing can stun you for 6 seconds"), ERarity_AF::Uncommon, 190, 0 } },
	};
	static const FArtifactInfo_AF Nothing;
	const FArtifactInfo_AF* Found = Infos.Find(Artifact);
	return Found ? *Found : Nothing;
}

FText Artifacts_AF::GetRarityName(ERarity_AF Rarity)
{
	switch (Rarity)
	{
	case ERarity_AF::Uncommon:
		return NSLOCTEXT("Afterform", "RarityUncommon", "Uncommon");
	case ERarity_AF::Rare:
		return NSLOCTEXT("Afterform", "RarityRare", "Rare");
	case ERarity_AF::Epic:
		return NSLOCTEXT("Afterform", "RarityEpic", "Epic");
	case ERarity_AF::Legendary:
		return NSLOCTEXT("Afterform", "RarityLegendary", "Legendary");
	case ERarity_AF::Cursed:
		return NSLOCTEXT("Afterform", "RarityCursed", "Cursed");
	default:
		return NSLOCTEXT("Afterform", "RarityCommon", "Common");
	}
}

FLinearColor Artifacts_AF::GetRarityColor(ERarity_AF Rarity)
{
	switch (Rarity)
	{
	case ERarity_AF::Uncommon:
		return FLinearColor(FColor(0x6E, 0xD6, 0x6A));
	case ERarity_AF::Rare:
		return FLinearColor(FColor(0x4B, 0xA3, 0xFF));
	case ERarity_AF::Epic:
		return FLinearColor(FColor(0xA8, 0x6B, 0xFF));
	case ERarity_AF::Legendary:
		return FLinearColor(FColor(0xF0, 0xB8, 0x4A));
	case ERarity_AF::Cursed:
		return FLinearColor(FColor(0xB1, 0x2C, 0x6B));
	default:
		return FLinearColor(FColor(0xA7, 0xAD, 0xB8));
	}
}

bool Artifacts_AF::IsElite(const AEnemyCharacter_AF* Enemy)
{
	const UEnemyData_AF* Data = Enemy ? Enemy->GetEnemyData() : nullptr;
	return Data && Data->EnemyCode.ToString().StartsWith(TEXT("ELITE"));
}

APlayerState_AF* Artifacts_AF::FindOwner(const UAbilitySystemComponent* AbilitySystem)
{
	return AbilitySystem ? Cast<APlayerState_AF>(AbilitySystem->GetOwnerActor()) : nullptr;
}

bool Artifacts_AF::HeroHas(const AHeroCharacter_AF* Hero, EArtifact_AF Artifact)
{
	const APlayerState_AF* Player = Hero ? Hero->GetPlayerState<APlayerState_AF>() : nullptr;
	return Player && Player->HasArtifact(Artifact);
}

namespace ArtifactRolls_AF
{
	/** Rolls one row of the reward table (UEconomyData_AF). */
	static FWallet_AF RollRow(const FRewardRow_AF& Row)
	{
		FWallet_AF Reward;
		if (FMath::FRand() >= Row.Chance)
		{
			return Reward;
		}
		Reward.Echoes = FMath::RandRange(Row.EchoesMin, Row.EchoesMax);
		Reward.Memories = FMath::FRand() < Row.MemoriesChance ? FMath::RandRange(Row.MemoriesMin, Row.MemoriesMax) : 0;
		Reward.Sparks = Row.Sparks + (FMath::FRand() < Row.ExtraSparkChance ? 1 : 0);
		Reward.Seals = FMath::FRand() < Row.SealsChance ? FMath::RandRange(Row.SealsMin, Row.SealsMax) : 0;
		return Reward;
	}
}

FWallet_AF Artifacts_AF::RollEnemyReward(const AEnemyCharacter_AF* Enemy)
{
	if (!Enemy || Enemy->IsDecoy())
	{
		return FWallet_AF();
	}
	// The numbers are data (DA_Economy); the logic only decides which row an enemy reads.
	const EEnemyRole_AF Role = Enemy->GetRole();
	const ERewardSource_AF Source = Role == EEnemyRole_AF::Guardian ? ERewardSource_AF::Guardian : Role == EEnemyRole_AF::Boss ? ERewardSource_AF::Boss
		: Role == EEnemyRole_AF::MiniBoss ? ERewardSource_AF::MiniBoss : IsElite(Enemy) ? ERewardSource_AF::Elite : ERewardSource_AF::Common;
	return ArtifactRolls_AF::RollRow(GameData_AF::GetEconomy()->FindReward(Source));
}

FWallet_AF Artifacts_AF::RollGoalReward()
{
	return ArtifactRolls_AF::RollRow(GameData_AF::GetEconomy()->FindReward(ERewardSource_AF::Goal));
}

FRarityOdds_AF Artifacts_AF::GetGoalOdds(EPortalType_AF Portal, bool bBoss, bool bPerfectTempo)
{
	const UEconomyData_AF* Economy = GameData_AF::GetEconomy();
	return bBoss ? Economy->BossOdds : bPerfectTempo ? Economy->PerfectTempoOdds : Economy->FindPortalOdds(Portal);
}

ERarity_AF Artifacts_AF::RollRarity(const FRarityOdds_AF& Odds, int32 RareBonus, int32 CursedBonus, FRandomStream& Random)
{
	if (Random.RandHelper(100) < Odds.Cursed + CursedBonus)
	{
		return ERarity_AF::Cursed;
	}

	const int32 FromCommon = FMath::Min(Odds.Common, RareBonus);
	const int32 FromUncommon = FMath::Min(Odds.Uncommon, RareBonus - FromCommon);
	const int32 Weights[] = { Odds.Common - FromCommon, Odds.Uncommon - FromUncommon, Odds.Rare + FromCommon + FromUncommon, Odds.Epic, Odds.Legendary };
	int32 Total = 0;
	for (const int32 Weight : Weights)
	{
		Total += Weight;
	}

	// A row of the table need not add up to exactly 100: the cursed portal's gives 95.
	int32 Roll = Random.RandHelper(Total);
	for (int32 Index = 0; Index < (int32)UE_ARRAY_COUNT(Weights); ++Index)
	{
		Roll -= Weights[Index];
		if (Roll < 0)
		{
			return (ERarity_AF)Index;
		}
	}
	return ERarity_AF::Common;
}

ERarity_AF Artifacts_AF::RaiseRarity(ERarity_AF Rarity)
{
	return Rarity >= ERarity_AF::Legendary ? Rarity : (ERarity_AF)((int32)Rarity + 1);
}

EArtifact_AF Artifacts_AF::TakeByRarity(TArray<EArtifact_AF>& Pool, ERarity_AF Rarity, FRandomStream& Random)
{
	if (Pool.IsEmpty())
	{
		return EArtifact_AF::None;
	}

	const auto Take = [&Pool, &Random](ERarity_AF Wanted)
	{
		TArray<int32> Places;
		for (int32 Index = 0; Index < Pool.Num(); ++Index)
		{
			if (GetInfo(Pool[Index]).Rarity == Wanted)
			{
				Places.Add(Index);
			}
		}
		if (Places.IsEmpty())
		{
			return EArtifact_AF::None;
		}
		const int32 Place = Places[Random.RandHelper(Places.Num())];
		const EArtifact_AF Artifact = Pool[Place];
		Pool.RemoveAt(Place);
		return Artifact;
	};

	if (Rarity == ERarity_AF::Cursed)
	{
		const EArtifact_AF Cursed = Take(ERarity_AF::Cursed);
		if (Cursed != EArtifact_AF::None)
		{
			return Cursed;
		}
		Rarity = ERarity_AF::Rare;
	}

	// The registry has no rarity for every step yet: down first, so a reward never promises more than the roll gave.
	for (int32 Step = (int32)Rarity; Step >= 0; --Step)
	{
		const EArtifact_AF Found = Take((ERarity_AF)Step);
		if (Found != EArtifact_AF::None)
		{
			return Found;
		}
	}
	for (int32 Step = (int32)Rarity + 1; Step <= (int32)ERarity_AF::Legendary; ++Step)
	{
		const EArtifact_AF Found = Take((ERarity_AF)Step);
		if (Found != EArtifact_AF::None)
		{
			return Found;
		}
	}

	// Only cursed goods are left.
	return Take(ERarity_AF::Cursed);
}

void Artifacts_AF::ReleaseExecutionWave(AHeroCharacter_AF* Hero, const FVector& Location)
{
	UAbilitySystemComponent_AF* AbilitySystem = Hero ? Hero->GetELAbilitySystem() : nullptr;
	if (!AbilitySystem)
	{
		return;
	}
	AFridaPulse_AF::Play(Hero, Location, WaveRadius);
	for (TActorIterator<AEnemyCharacter_AF> It(Hero->GetWorld()); It; ++It)
	{
		if (!It->IsAlive() || FVector::Dist2D(It->GetActorLocation(), Location) > WaveRadius)
		{
			continue;
		}
		FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(UDamageEffect_AF::StaticClass(), 1.0f, AbilitySystem->MakeEffectContext());
		if (Spec.IsValid())
		{
			Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataDamage, WaveDamage);
			Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataPosture, 0.0f);
			AbilitySystem->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), It->GetAbilitySystemComponent());
		}
	}
}
