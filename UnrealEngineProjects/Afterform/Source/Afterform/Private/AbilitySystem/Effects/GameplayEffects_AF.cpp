#include "AbilitySystem/Effects/GameplayEffects_AF.h"

#include "AbilitySystem/Attributes/CombatSet_AF.h"
#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/Effects/DamageExecution_AF.h"
#include "Core/GameplayTags_AF.h"

namespace EffectHelpers_AF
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
		SetByCaller.DataTag = GameplayTags_AF::DataDuration;

		Effect.DurationPolicy = EGameplayEffectDurationType::HasDuration;
		Effect.DurationMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
	}
}

UDamageEffect_AF::UDamageEffect_AF()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FGameplayEffectExecutionDefinition Execution;
	Execution.CalculationClass = UDamageExecution_AF::StaticClass();
	Executions.Add(Execution);
}

UResourceChangeEffect_AF::UResourceChangeEffect_AF()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	Modifiers.Add(EffectHelpers_AF::MakeSetByCallerModifier(UResourceSet_AF::GetResourceAttribute(), GameplayTags_AF::DataResource));
	Modifiers.Add(EffectHelpers_AF::MakeSetByCallerModifier(UResourceSet_AF::GetUltimateChargeAttribute(), GameplayTags_AF::DataUltimate));
}

UHealEffect_AF::UHealEffect_AF()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	Modifiers.Add(EffectHelpers_AF::MakeSetByCallerModifier(UHealthSet_AF::GetHealingAttribute(), GameplayTags_AF::DataHealing));
}

UTimedTagEffect_AF::UTimedTagEffect_AF()
{
	EffectHelpers_AF::UseSetByCallerDuration(*this);
}

UReturnWeaknessEffect_AF::UReturnWeaknessEffect_AF()
{
	EffectHelpers_AF::UseSetByCallerDuration(*this);
	Modifiers.Add(EffectHelpers_AF::MakeFixedModifier(UCombatSet_AF::GetAttackPowerAttribute(), EGameplayModOp::AddBase, -0.3f));
}

UReturnScarEffect_AF::UReturnScarEffect_AF()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	Modifiers.Add(EffectHelpers_AF::MakeFixedModifier(UHealthSet_AF::GetMaxHealthAttribute(), EGameplayModOp::MultiplyCompound, 0.9f));
}
