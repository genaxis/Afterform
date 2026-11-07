#include "Core/ELArtifacts.h"

#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "AbilitySystem/Effects/ELGameplayEffects.h"
#include "Characters/ELCharacterData.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Core/ELGameplayTags.h"
#include "Core/ELPlayerState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Math/RandomStream.h"
#include "World/ELAbyssTypes.h"
#include "World/ELFridaGear.h"

const TArray<EELArtifact>& ELArtifacts::GetAll()
{
	static const TArray<EELArtifact> All = { EELArtifact::ExecutionShard, EELArtifact::BrokenHalo, EELArtifact::VesselOfEchoes, EELArtifact::TornCrown,
		EELArtifact::MarkOfFinalStrike, EELArtifact::WeakPointSeal, EELArtifact::AshOfFirstReturn };
	return All;
}

const FELArtifactInfo& ELArtifacts::GetInfo(EELArtifact Artifact)
{
	static const TMap<EELArtifact, FELArtifactInfo> Infos = {
		{ EELArtifact::ExecutionShard, { NSLOCTEXT("Afterform", "ArtExecution", "Execution Shard"), NSLOCTEXT("Afterform", "FamAttack", "Attack"),
			NSLOCTEXT("Afterform", "ArtExecutionText", "Killing an elite releases a short damage wave"), EELRarity::Rare, 310, 1 } },
		{ EELArtifact::BrokenHalo, { NSLOCTEXT("Afterform", "ArtHalo", "Broken Halo"), NSLOCTEXT("Afterform", "FamDefense", "Defense"),
			NSLOCTEXT("Afterform", "ArtHaloText", "The first lethal hit in a dimension leaves you at 1 health, shaken"), EELRarity::Rare, 310, 1 } },
		{ EELArtifact::VesselOfEchoes, { NSLOCTEXT("Afterform", "ArtVessel", "Vessel of Echoes"), NSLOCTEXT("Afterform", "FamResource", "Resource"),
			NSLOCTEXT("Afterform", "ArtVesselText", "Resource gained over the maximum turns into Awakening charge"), EELRarity::Common, 120, 0 } },
		{ EELArtifact::TornCrown, { NSLOCTEXT("Afterform", "ArtCrown", "Torn Crown"), NSLOCTEXT("Afterform", "FamCursed", "Cursed"),
			NSLOCTEXT("Afterform", "ArtCrownText", "+25% damage to elites, but elites attack 30% more often"), EELRarity::Cursed, 155, 0 } },
		{ EELArtifact::MarkOfFinalStrike, { NSLOCTEXT("Afterform", "ArtMark", "Mark of the Final Strike"), NSLOCTEXT("Afterform", "FamAttack2", "Attack"),
			NSLOCTEXT("Afterform", "ArtMarkText", "Finishing an enemy restores 10% of your resource"), EELRarity::Uncommon, 190, 0 } },
		{ EELArtifact::WeakPointSeal, { NSLOCTEXT("Afterform", "ArtSeal", "Weak-Point Seal"), NSLOCTEXT("Afterform", "FamAttack3", "Attack"),
			NSLOCTEXT("Afterform", "ArtSealText", "The first strike on a marked target deals +50% posture damage"), EELRarity::Uncommon, 190, 0 } },
		{ EELArtifact::AshOfFirstReturn, { NSLOCTEXT("Afterform", "ArtAsh", "Ash of the First Return"), NSLOCTEXT("Afterform", "FamDefense2", "Defense"),
			NSLOCTEXT("Afterform", "ArtAshText", "After the second chance nothing can stun you for 6 seconds"), EELRarity::Uncommon, 190, 0 } },
	};
	static const FELArtifactInfo Nothing;
	const FELArtifactInfo* Found = Infos.Find(Artifact);
	return Found ? *Found : Nothing;
}

FText ELArtifacts::GetRarityName(EELRarity Rarity)
{
	switch (Rarity)
	{
	case EELRarity::Uncommon:
		return NSLOCTEXT("Afterform", "RarityUncommon", "Uncommon");
	case EELRarity::Rare:
		return NSLOCTEXT("Afterform", "RarityRare", "Rare");
	case EELRarity::Epic:
		return NSLOCTEXT("Afterform", "RarityEpic", "Epic");
	case EELRarity::Legendary:
		return NSLOCTEXT("Afterform", "RarityLegendary", "Legendary");
	case EELRarity::Cursed:
		return NSLOCTEXT("Afterform", "RarityCursed", "Cursed");
	default:
		return NSLOCTEXT("Afterform", "RarityCommon", "Common");
	}
}

FLinearColor ELArtifacts::GetRarityColor(EELRarity Rarity)
{
	switch (Rarity)
	{
	case EELRarity::Uncommon:
		return FLinearColor(FColor(0x6E, 0xD6, 0x6A));
	case EELRarity::Rare:
		return FLinearColor(FColor(0x4B, 0xA3, 0xFF));
	case EELRarity::Epic:
		return FLinearColor(FColor(0xA8, 0x6B, 0xFF));
	case EELRarity::Legendary:
		return FLinearColor(FColor(0xF0, 0xB8, 0x4A));
	case EELRarity::Cursed:
		return FLinearColor(FColor(0xB1, 0x2C, 0x6B));
	default:
		return FLinearColor(FColor(0xA7, 0xAD, 0xB8));
	}
}

bool ELArtifacts::IsElite(const AELEnemyCharacter* Enemy)
{
	const UELEnemyData* Data = Enemy ? Enemy->GetEnemyData() : nullptr;
	return Data && Data->EnemyCode.ToString().StartsWith(TEXT("ELITE"));
}

AELPlayerState* ELArtifacts::FindOwner(const UAbilitySystemComponent* AbilitySystem)
{
	return AbilitySystem ? Cast<AELPlayerState>(AbilitySystem->GetOwnerActor()) : nullptr;
}

bool ELArtifacts::HeroHas(const AELHeroCharacter* Hero, EELArtifact Artifact)
{
	const AELPlayerState* Player = Hero ? Hero->GetPlayerState<AELPlayerState>() : nullptr;
	return Player && Player->HasArtifact(Artifact);
}

FELWallet ELArtifacts::RollEnemyReward(const AELEnemyCharacter* Enemy)
{
	FELWallet Reward;
	if (!Enemy || Enemy->IsDecoy())
	{
		return Reward;
	}
	const EELEnemyRole Role = Enemy->GetRole();
	if (Role == EELEnemyRole::Guardian)
	{
		Reward.Echoes = FMath::RandRange(500, 750);
		Reward.Memories = FMath::RandRange(4, 5);
		Reward.Sparks = 2;
		Reward.Seals = FMath::RandRange(8, 12);
	}
	else if (Role == EELEnemyRole::Boss)
	{
		Reward.Echoes = FMath::RandRange(350, 500);
		Reward.Memories = 3;
		Reward.Sparks = 1 + (FMath::FRand() < 0.35f ? 1 : 0);
		Reward.Seals = FMath::RandRange(3, 6);
	}
	else if (Role == EELEnemyRole::MiniBoss)
	{
		Reward.Echoes = FMath::RandRange(220, 320);
		Reward.Memories = 2;
		Reward.Sparks = FMath::FRand() < 0.6f ? 1 : 0;
		Reward.Seals = FMath::FRand() < 0.2f ? FMath::RandRange(1, 2) : 0;
	}
	else if (IsElite(Enemy))
	{
		Reward.Echoes = FMath::RandRange(45, 70);
		Reward.Memories = FMath::FRand() < 0.25f ? 1 : 0;
		Reward.Sparks = FMath::FRand() < 0.08f ? 1 : 0;
	}
	else if (FMath::FRand() < 0.12f)
	{
		Reward.Echoes = FMath::RandRange(3, 7);
	}
	return Reward;
}

FELWallet ELArtifacts::RollGoalReward()
{
	FELWallet Reward;
	Reward.Echoes = FMath::RandRange(100, 180);
	Reward.Memories = FMath::RandRange(1, 2);
	Reward.Sparks = FMath::FRand() < 0.15f ? 1 : 0;
	return Reward;
}

FELRarityOdds ELArtifacts::GetGoalOdds(EELPortalType Portal, bool bBoss, bool bPerfectTempo)
{
	if (bBoss)
	{
		return { 0, 10, 45, 35, 10, 10 };
	}
	if (bPerfectTempo)
	{
		return { 0, 15, 50, 28, 7, 5 };
	}
	switch (Portal)
	{
	case EELPortalType::Elite:
		return { 10, 35, 42, 12, 1, 8 };
	case EELPortalType::Treasure:
		return { 0, 25, 50, 22, 3, 5 };
	case EELPortalType::Event:
		return { 30, 35, 25, 8, 2, 10 };
	case EELPortalType::Cursed:
		return { 0, 20, 45, 25, 5, 25 };
	default:
		return { 25, 45, 25, 5, 0, 5 };
	}
}

EELRarity ELArtifacts::RollRarity(const FELRarityOdds& Odds, int32 RareBonus, int32 CursedBonus, FRandomStream& Random)
{
	if (Random.RandHelper(100) < Odds.Cursed + CursedBonus)
	{
		return EELRarity::Cursed;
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
			return (EELRarity)Index;
		}
	}
	return EELRarity::Common;
}

EELRarity ELArtifacts::RaiseRarity(EELRarity Rarity)
{
	return Rarity >= EELRarity::Legendary ? Rarity : (EELRarity)((int32)Rarity + 1);
}

EELArtifact ELArtifacts::TakeByRarity(TArray<EELArtifact>& Pool, EELRarity Rarity, FRandomStream& Random)
{
	if (Pool.IsEmpty())
	{
		return EELArtifact::None;
	}

	const auto Take = [&Pool, &Random](EELRarity Wanted)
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
			return EELArtifact::None;
		}
		const int32 Place = Places[Random.RandHelper(Places.Num())];
		const EELArtifact Artifact = Pool[Place];
		Pool.RemoveAt(Place);
		return Artifact;
	};

	if (Rarity == EELRarity::Cursed)
	{
		const EELArtifact Cursed = Take(EELRarity::Cursed);
		if (Cursed != EELArtifact::None)
		{
			return Cursed;
		}
		Rarity = EELRarity::Rare;
	}

	// The registry has no rarity for every step yet: down first, so a reward never promises more than the roll gave.
	for (int32 Step = (int32)Rarity; Step >= 0; --Step)
	{
		const EELArtifact Found = Take((EELRarity)Step);
		if (Found != EELArtifact::None)
		{
			return Found;
		}
	}
	for (int32 Step = (int32)Rarity + 1; Step <= (int32)EELRarity::Legendary; ++Step)
	{
		const EELArtifact Found = Take((EELRarity)Step);
		if (Found != EELArtifact::None)
		{
			return Found;
		}
	}

	// Only cursed goods are left.
	return Take(EELRarity::Cursed);
}

void ELArtifacts::ReleaseExecutionWave(AELHeroCharacter* Hero, const FVector& Location)
{
	UELAbilitySystemComponent* AbilitySystem = Hero ? Hero->GetELAbilitySystem() : nullptr;
	if (!AbilitySystem)
	{
		return;
	}
	AELFridaPulse::Play(Hero, Location, WaveRadius);
	for (TActorIterator<AELEnemyCharacter> It(Hero->GetWorld()); It; ++It)
	{
		if (!It->IsAlive() || FVector::Dist2D(It->GetActorLocation(), Location) > WaveRadius)
		{
			continue;
		}
		FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(UELDamageEffect::StaticClass(), 1.0f, AbilitySystem->MakeEffectContext());
		if (Spec.IsValid())
		{
			Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataDamage, WaveDamage);
			Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataPosture, 0.0f);
			AbilitySystem->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), It->GetAbilitySystemComponent());
		}
	}
}
