#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Attributes/AttributeSetBase_AF.h"
#include "CombatSet_AF.generated.h"

/**
 * Offensive and defensive multipliers used by the damage calculation (UDamageExecution_AF).
 * Artifacts, curses and Return Tree nodes change these values through gameplay effects
 * instead of touching ability code.
 */
UCLASS()
class AFTERFORM_API UCombatSet_AF : public UAttributeSetBase_AF
{
	GENERATED_BODY()

public:
	UCombatSet_AF();

	EL_ATTRIBUTE_ACCESSORS(UCombatSet_AF, AttackPower);
	EL_ATTRIBUTE_ACCESSORS(UCombatSet_AF, PosturePower);
	EL_ATTRIBUTE_ACCESSORS(UCombatSet_AF, DamageReduction);
	EL_ATTRIBUTE_ACCESSORS(UCombatSet_AF, BlockReduction);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

protected:
	UFUNCTION()
	void OnRepAttackPower(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRepPosturePower(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRepDamageReduction(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRepBlockReduction(const FGameplayAttributeData& OldValue);

private:
	/** Multiplier for outgoing health damage. 1 = normal, 1.5 = +50%. */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRepAttackPower, Category = "Afterform|Combat", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData AttackPower;

	/** Multiplier for outgoing posture damage. 1 = normal. */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRepPosturePower, Category = "Afterform|Combat", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData PosturePower;

	/** Share of incoming health damage that is ignored, from 0 (none) to 0.9 (90%). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRepDamageReduction, Category = "Afterform|Combat", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData DamageReduction;

	/** Share of incoming health damage removed by a normal (not perfect) block, from 0 to 1. */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRepBlockReduction, Category = "Afterform|Combat", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData BlockReduction;
};
