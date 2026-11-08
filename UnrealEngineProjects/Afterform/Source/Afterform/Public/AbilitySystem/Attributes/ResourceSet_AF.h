#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Attributes/AttributeSetBase_AF.h"
#include "ResourceSet_AF.generated.h"

/**
 * The hero's personal resource (GDD 12.5, 14.4) and the ultimate charge.
 * The attribute itself is generic; its meaning comes from the hero:
 * Hans calls it Resolve, Gwil calls it Focus, Calisto calls it Order, and so on.
 * How it is gained and spent is decided by each hero's abilities, never by this class.
 */
UCLASS()
class AFTERFORM_API UResourceSet_AF : public UAttributeSetBase_AF
{
	GENERATED_BODY()

public:
	UResourceSet_AF();

	EL_ATTRIBUTE_ACCESSORS(UResourceSet_AF, Resource);
	EL_ATTRIBUTE_ACCESSORS(UResourceSet_AF, MaxResource);
	EL_ATTRIBUTE_ACCESSORS(UResourceSet_AF, UltimateCharge);
	EL_ATTRIBUTE_ACCESSORS(UResourceSet_AF, MaxUltimateCharge);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

protected:
	UFUNCTION()
	void OnRepResource(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRepMaxResource(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRepUltimateCharge(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRepMaxUltimateCharge(const FGameplayAttributeData& OldValue);

private:
	/** Current amount of the hero's personal resource (Resolve, Focus, Order...). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRepResource, Category = "Afterform|Resource", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Resource;

	/** Maximum amount of the personal resource. */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRepMaxResource, Category = "Afterform|Resource", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData MaxResource;

	/** Current ultimate charge. It never carries over between runs (GDD 14.2). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRepUltimateCharge, Category = "Afterform|Ultimate", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData UltimateCharge;

	/** Ultimate charge required to use the ultimate. */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRepMaxUltimateCharge, Category = "Afterform|Ultimate", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData MaxUltimateCharge;
};
