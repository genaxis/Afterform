#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Attributes/AttributeSetBase_AF.h"
#include "HealthSet_AF.generated.h"

/**
 * Survival attributes shared by heroes and enemies: health and posture (GDD 14.5, 14.8).
 * Incoming damage arrives through the "meta" attributes Damage / PostureDamage / Healing:
 * they are temporary inputs, converted into real Health / Posture changes on the server.
 */
UCLASS()
class AFTERFORM_API UHealthSet_AF : public UAttributeSetBase_AF
{
	GENERATED_BODY()

public:
	UHealthSet_AF();

	EL_ATTRIBUTE_ACCESSORS(UHealthSet_AF, Health);
	EL_ATTRIBUTE_ACCESSORS(UHealthSet_AF, MaxHealth);
	EL_ATTRIBUTE_ACCESSORS(UHealthSet_AF, Posture);
	EL_ATTRIBUTE_ACCESSORS(UHealthSet_AF, MaxPosture);
	EL_ATTRIBUTE_ACCESSORS(UHealthSet_AF, Shield);
	EL_ATTRIBUTE_ACCESSORS(UHealthSet_AF, Damage);
	EL_ATTRIBUTE_ACCESSORS(UHealthSet_AF, PostureDamage);
	EL_ATTRIBUTE_ACCESSORS(UHealthSet_AF, Healing);

	/** Raised on the server once, when health reaches zero. */
	mutable FAttributeEvent_AF OnOutOfHealth;

	/** Raised on the server when posture reaches zero (the target becomes "Open"). */
	mutable FAttributeEvent_AF OnPostureBroken;

	/** Raised on the server whenever health actually decreased. Magnitude is the lost amount. */
	mutable FAttributeEvent_AF OnDamageTaken;

	/** Returns true while health is above zero. */
	bool IsAlive() const { return GetHealth() > 0.0f; }

	/** Restores "alive" bookkeeping after a revive or the Return Protocol, so death can be detected again. */
	void ResetOutOfHealthFlag() const { bOutOfHealth = false; }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

protected:
	UFUNCTION()
	void OnRepHealth(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRepMaxHealth(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRepPosture(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRepMaxPosture(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRepShield(const FGameplayAttributeData& OldValue);

private:
	/** Current health. Zero means death (or Soul Form / Return Protocol for heroes). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRepHealth, Category = "Afterform|Health", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Health;

	/** Maximum health. */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRepMaxHealth, Category = "Afterform|Health", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData MaxHealth;

	/** Current posture: how much pressure the actor can still withstand. At zero the actor becomes Open. */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRepPosture, Category = "Afterform|Posture", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Posture;

	/** Maximum posture. */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRepMaxPosture, Category = "Afterform|Posture", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData MaxPosture;

	/** A shield (Frida): it takes hits before health does; damage over time of negative effects goes past it. */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRepShield, Category = "Afterform|Health", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Shield;

	/** Meta attribute (server only): incoming health damage, converted into a Health decrease. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Meta", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Damage;

	/** Meta attribute (server only): incoming posture damage, converted into a Posture decrease. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Meta", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData PostureDamage;

	/** Meta attribute (server only): incoming healing, converted into a Health increase. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Meta", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Healing;

	/** True after OnOutOfHealth was raised, so death is reported only once. */
	mutable bool bOutOfHealth = false;
};
