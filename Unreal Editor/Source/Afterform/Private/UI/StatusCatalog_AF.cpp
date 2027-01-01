#include "UI/StatusCatalog_AF.h"

#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Data/GameData_AF.h"
#include "GameplayEffect.h"

namespace StatusCatalogData_AF
{
	/** Longest time left and its full length of the effects granting Tag (0, 0 when nothing timed grants it). */
	static void FindTime(const UAbilitySystemComponent* AbilitySystem, const FGameplayTag& Tag, float& OutLeft, float& OutDuration)
	{
		OutLeft = 0.0f;
		OutDuration = 0.0f;
		if (!AbilitySystem)
		{
			return;
		}
		for (const TPair<float, float>& Pair : AbilitySystem->GetActiveEffectsTimeRemainingAndDuration(
			FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag))))
		{
			if (Pair.Key > OutLeft)
			{
				OutLeft = Pair.Key;
				OutDuration = Pair.Value;
			}
		}
	}
}

const TCHAR* StatusCatalog_AF::TierNumeral(int32 Tier)
{
	return Tier >= 3 ? TEXT("III") : Tier == 2 ? TEXT("II") : Tier == 1 ? TEXT("I") : TEXT("");
}

FActiveStatus_AF StatusCatalog_AF::DescribeEffect(EStatusEffect_AF Effect, int32 Tier)
{
	FActiveStatus_AF Status;
	const FTieredStatusLook_AF* Entry = GameData_AF::GetStatuses()->FindEffect(Effect);
	if (!Entry)
	{
		const UStatusData_AF* Defaults = GetDefault<UStatusData_AF>();
		Entry = Defaults->FindEffect(Effect);
		if (!Entry)
		{
			Effect = EStatusEffect_AF::Weakening;
			Entry = Defaults->FindEffect(Effect);
		}
	}

	Status.Icon = Entry->Look.Icon;
	Status.Name = Entry->Look.Name;
	Status.Color = Entry->Look.Color;
	Status.Kind = EStatusKind_AF::Debuff;
	Status.Tier = Tier;
	const int32 Index = FMath::Clamp(Tier, 1, 3);
	Status.Description = Entry->Look.Description;
	if (Index >= 3 && !Entry->TierThreeDescription.IsEmpty())
	{
		Status.Description = Entry->TierThreeDescription;
	}
	else if (Index >= 2 && !Entry->TierTwoDescription.IsEmpty())
	{
		Status.Description = Entry->TierTwoDescription;
	}

	switch (Effect)
	{
	case EStatusEffect_AF::Burning:
	case EStatusEffect_AF::Poison:
	case EStatusEffect_AF::Bleeding:
		Status.Description = FText::Format(Status.Description,
			FText::AsNumber(UStatusEffectsComponent_AF::GetTierInfo(Effect, Index).DamagePerSecond));
		break;
	case EStatusEffect_AF::Distortion:
		Status.Description = FText::Format(Status.Description,
			FText::AsNumber(UStatusEffectsComponent_AF::GetDodgeVeerForTier(Index)),
			FText::AsNumber(UStatusEffectsComponent_AF::GetInputDelayForTier(Index)));
		break;
	case EStatusEffect_AF::Weakening:
		Status.Description = FText::Format(Status.Description,
			FText::AsNumber(UStatusEffectsComponent_AF::GetWeakeningDamageMultiplierForTier(Index) * 100.0f));
		break;
	default:
		break;
	}
	return Status;
}

TArray<FActiveStatus_AF> StatusCatalog_AF::Gather(const AHeroCharacter_AF* Hero)
{
	using namespace StatusCatalogData_AF;
	TArray<FActiveStatus_AF> Result;
	if (!Hero)
	{
		return Result;
	}
	const UAbilitySystemComponent_AF* AbilitySystem = Hero->GetELAbilitySystem();
	const UStatusData_AF* Data = GameData_AF::GetStatuses();

	// Negative effects (GDD 14.12): tier, time left, buildup; a building effect below tier I shows too, dimmed.
	if (const UStatusEffectsComponent_AF* Effects = Hero->GetStatusEffects())
	{
		for (const EStatusEffect_AF Effect : UStatusEffectsComponent_AF::GetHandledEffects())
		{
			const int32 Tier = Effects->GetEffectTier(Effect);
			const float Buildup = Effects->GetBuildup(Effect);
			if (Tier == 0 && Buildup < 1.0f)
			{
				continue;
			}
			FActiveStatus_AF Status = DescribeEffect(Effect, Tier);
			Status.Buildup = FMath::Clamp(Buildup / 300.0f, 0.0f, 1.0f);
			Status.bBlink = Tier >= 3;
			Status.bSynergy = Effects->HasSynergy(Effect);
			if (Tier > 0)
			{
				FindTime(AbilitySystem, UStatusEffectsComponent_AF::GetTierTag(Effect, Tier), Status.TimeLeft, Status.Duration);
			}
			else
			{
				Status.Description = FText::Format(Data->BuildingDescription, Status.Description);
			}
			Result.Add(Status);
		}
	}

	// Plain states: debuffs, then buffs (the list order).
	for (const FTaggedStatusLook_AF& Entry : Data->TaggedStates)
	{
		if (!Hero->HasGameplayTag(Entry.Tag))
		{
			continue;
		}
		FActiveStatus_AF Status;
		Status.Icon = Entry.Look.Icon;
		Status.Name = Entry.Look.Name;
		Status.Description = Entry.Look.Description;
		Status.Kind = Entry.Kind;
		Status.Color = Entry.Look.Color;
		Status.bBlink = Entry.bBlink;
		FindTime(AbilitySystem, Entry.Tag, Status.TimeLeft, Status.Duration);
		Result.Add(Status);
	}

	// Modes: walking (N). Jogging is the normal state and running shows on the hero itself.
	if (Hero->IsWalkMode())
	{
		FActiveStatus_AF Status;
		Status.Icon = Data->WalkMode.Icon;
		Status.Name = Data->WalkMode.Name;
		Status.Description = Data->WalkMode.Description;
		Status.Kind = EStatusKind_AF::Mode;
		Status.Color = Data->WalkMode.Color;
		Result.Add(Status);
	}
	return Result;
}
