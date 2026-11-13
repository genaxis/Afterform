#include "AbilitySystem/Attributes/AttributeSetBase_AF.h"

void UAttributeSetBase_AF::AdjustForMaxChange(const FGameplayAttributeData& AffectedAttribute, const FGameplayAttributeData& MaxAttribute, float NewMaxValue, const FGameplayAttribute& AffectedAttributeProperty) const
{
	UAbilitySystemComponent* AbilitySystem = GetOwningAbilitySystemComponent();
	const float CurrentMaxValue = MaxAttribute.GetCurrentValue();
	if (!AbilitySystem || FMath::IsNearlyEqual(CurrentMaxValue, NewMaxValue) || CurrentMaxValue <= 0.0f)
	{
		return;
	}

	// Keep the same percentage: 50/100 health becomes 60/120 when the maximum grows to 120.
	const float CurrentValue = AffectedAttribute.GetCurrentValue();
	const float NewValue = CurrentValue * NewMaxValue / CurrentMaxValue;
	AbilitySystem->ApplyModToAttributeUnsafe(AffectedAttributeProperty, EGameplayModOp::Additive, NewValue - CurrentValue);
}
