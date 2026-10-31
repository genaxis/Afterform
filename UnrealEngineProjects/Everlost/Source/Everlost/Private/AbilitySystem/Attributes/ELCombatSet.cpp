#include "AbilitySystem/Attributes/ELCombatSet.h"

#include "Net/UnrealNetwork.h"

UELCombatSet::UELCombatSet()
{
	InitAttackPower(1.0f);
	InitPosturePower(1.0f);
	InitDamageReduction(0.0f);
	InitBlockReduction(0.75f);
}

void UELCombatSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UELCombatSet, AttackPower, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UELCombatSet, PosturePower, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UELCombatSet, DamageReduction, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UELCombatSet, BlockReduction, COND_None, REPNOTIFY_Always);
}

void UELCombatSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetAttackPowerAttribute() || Attribute == GetPosturePowerAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetDamageReductionAttribute())
	{
		// Never allow full immunity through stacking: the cap keeps every hit meaningful.
		NewValue = FMath::Clamp(NewValue, 0.0f, 0.9f);
	}
	else if (Attribute == GetBlockReductionAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, 1.0f);
	}
}

void UELCombatSet::OnRepAttackPower(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UELCombatSet, AttackPower, OldValue);
}

void UELCombatSet::OnRepPosturePower(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UELCombatSet, PosturePower, OldValue);
}

void UELCombatSet::OnRepDamageReduction(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UELCombatSet, DamageReduction, OldValue);
}

void UELCombatSet::OnRepBlockReduction(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UELCombatSet, BlockReduction, OldValue);
}
