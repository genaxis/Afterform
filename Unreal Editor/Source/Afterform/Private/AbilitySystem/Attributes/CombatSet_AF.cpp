#include "AbilitySystem/Attributes/CombatSet_AF.h"

#include "Net/UnrealNetwork.h"

UCombatSet_AF::UCombatSet_AF()
{
	InitAttackPower(1.0f);
	InitPosturePower(1.0f);
	InitDamageReduction(0.0f);
	InitBlockReduction(0.75f);
}

void UCombatSet_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UCombatSet_AF, AttackPower, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UCombatSet_AF, PosturePower, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UCombatSet_AF, DamageReduction, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UCombatSet_AF, BlockReduction, COND_None, REPNOTIFY_Always);
}

void UCombatSet_AF::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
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

void UCombatSet_AF::OnRepAttackPower(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UCombatSet_AF, AttackPower, OldValue);
}

void UCombatSet_AF::OnRepPosturePower(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UCombatSet_AF, PosturePower, OldValue);
}

void UCombatSet_AF::OnRepDamageReduction(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UCombatSet_AF, DamageReduction, OldValue);
}

void UCombatSet_AF::OnRepBlockReduction(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UCombatSet_AF, BlockReduction, OldValue);
}
