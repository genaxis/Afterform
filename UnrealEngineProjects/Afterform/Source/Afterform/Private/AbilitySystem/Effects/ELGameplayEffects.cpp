#include "AbilitySystem/Effects/ELGameplayEffects.h"

#include "AbilitySystem/Attributes/ELCombatSet.h"
#include "AbilitySystem/Attributes/ELHealthSet.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/Effects/ELDamageExecution.h"
#include "Core/ELGameplayTags.h"

namespace ELEffectHelpers
{
	/** Builds a modifier "Attribute += SetByCaller(DataTag)". */
	static FGameplayModifierInfo MakeSetByCallerModifier(const FGameplayAttribute& Attribute, const FGameplayTag& DataTag)
	{
		FSetByCallerFloat SetByCaller;
		SetByCaller.DataTag = DataTag;

		FGameplayModifierInfo Modifier;
		Modifier.Attribute = Attribute;
		Modifier.ModifierOp = EGameplayModOp::AddBase;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
		return Modifier;
	}

	/** Builds a modifier with a fixed number. */
	static FGameplayModifierInfo MakeFixedModifier(const FGameplayAttribute& Attribute, EGameplayModOp::Type Operation, float Value)
	{
		FGameplayModifierInfo Modifier;
		Modifier.Attribute = Attribute;
		Modifier.ModifierOp = Operation;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(Value));
		return Modifier;
	}

	/** Makes the effect last as many seconds as the Data.Duration SetByCaller value says. */
	static void UseSetByCallerDuration(UGameplayEffect& Effect)
	{
		FSetByCallerFloat SetByCaller;
		SetByCaller.DataTag = ELGameplayTags::DataDuration;

		Effect.DurationPolicy = EGameplayEffectDurationType::HasDuration;
		Effect.DurationMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
	}
}

UELDamageEffect::UELDamageEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FGameplayEffectExecutionDefinition Execution;
	Execution.CalculationClass = UELDamageExecution::StaticClass();
	Executions.Add(Execution);
}

UELResourceChangeEffect::UELResourceChangeEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	Modifiers.Add(ELEffectHelpers::MakeSetByCallerModifier(UELResourceSet::GetResourceAttribute(), ELGameplayTags::DataResource));
	Modifiers.Add(ELEffectHelpers::MakeSetByCallerModifier(UELResourceSet::GetUltimateChargeAttribute(), ELGameplayTags::DataUltimate));
}

UELHealEffect::UELHealEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	Modifiers.Add(ELEffectHelpers::MakeSetByCallerModifier(UELHealthSet::GetHealingAttribute(), ELGameplayTags::DataHealing));
}

UELTimedTagEffect::UELTimedTagEffect()
{
	ELEffectHelpers::UseSetByCallerDuration(*this);
}

UELReturnWeaknessEffect::UELReturnWeaknessEffect()
{
	ELEffectHelpers::UseSetByCallerDuration(*this);
	Modifiers.Add(ELEffectHelpers::MakeFixedModifier(UELCombatSet::GetAttackPowerAttribute(), EGameplayModOp::AddBase, -0.3f));
}

UELReturnScarEffect::UELReturnScarEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	Modifiers.Add(ELEffectHelpers::MakeFixedModifier(UELHealthSet::GetMaxHealthAttribute(), EGameplayModOp::MultiplyCompound, 0.9f));
}
