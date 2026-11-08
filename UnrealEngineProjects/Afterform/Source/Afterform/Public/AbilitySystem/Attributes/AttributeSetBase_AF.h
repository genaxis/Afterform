#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AttributeSetBase_AF.generated.h"

/**
 * Generates the standard helper functions for one attribute:
 * GetXAttribute() (identifies the attribute), GetX() (current value), SetX() (base value), InitX() (initial value).
 */
#define EL_ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

/**
 * Native (non-dynamic) event raised by attribute sets when something important happens,
 * for example health reaching zero. Parameters: instigator actor, causer actor, effect spec, magnitude.
 */
DECLARE_MULTICAST_DELEGATE_FourParams(FAttributeEvent_AF, AActor* /*EffectInstigator*/, AActor* /*EffectCauser*/, const FGameplayEffectSpec* /*EffectSpec*/, float /*EffectMagnitude*/);

/** Common parent of all Afterform attribute sets. */
UCLASS(Abstract)
class AFTERFORM_API UAttributeSetBase_AF : public UAttributeSet
{
	GENERATED_BODY()

protected:
	/** Clamps a current value into [0, Maximum] after its maximum attribute changed, keeping the same fill percentage. */
	void AdjustForMaxChange(const FGameplayAttributeData& AffectedAttribute, const FGameplayAttributeData& MaxAttribute, float NewMaxValue, const FGameplayAttribute& AffectedAttributeProperty) const;
};
