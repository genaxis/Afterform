#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/AbilityBlock_AF.h"
#include "AbilitySystem/Abilities/AbilityMelee_AF.h"
#include "AbilitySystem/Abilities/AbilityMovement_AF.h"
#include "FridaAbilities_AF.generated.h"

/**
 * Frida (GDD 12.4, 13.6, 18.7): the priestess who lowers effects, shields people and takes corruption on herself. Weapons: the
 * censer Oriss, the bell Ashel, the veil Vela. Resource: Grace (0-5 charges).
 */

/** LMB - Oriss: Censer Light (RT_FRIDA_A01): three swings; the third sends a wave of light 14 m ahead that also cleans heroes. */
UCLASS()
class AFTERFORM_API UAbilityFridaOriss_AF : public UAbilityMeleeCombo_AF
{
	GENERATED_BODY()

public:
	UAbilityFridaOriss_AF();

protected:
	virtual void OnStrikeImpact(const FMeleeStep_AF& Step) override;

	/** How far the wave goes (cm), its half width (cm), what it does to an enemy, the buildup it takes off a hero. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "100"))
	float WaveLength = 1400.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "10"))
	float WaveWidth = 200.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida")
	FHitParameters_AF WaveHit;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "0"))
	float WaveCleansing = 30.0f;
};

/** Hold LMB - Ashen Mark (RT_FRIDA_A02): a heavy swing marks the enemy for 8 s: every hero who strikes it gains a small shield. */
UCLASS()
class AFTERFORM_API UAbilityFridaMark_AF : public UAbilityHeavyAttack_AF
{
	GENERATED_BODY()

public:
	UAbilityFridaMark_AF();

protected:
	virtual void OnStrikeImpact(const FMeleeStep_AF& Step) override;

	/** Seconds of the mark. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "0.5"))
	float MarkSeconds = 8.0f;
};

/** RMB - Vela: guard with the veil; while it lasts negative effects build up half as fast. */
UCLASS()
class AFTERFORM_API UAbilityFridaGuard_AF : public UAbilityBlock_AF
{
	GENERATED_BODY()

public:
	UAbilityFridaGuard_AF();
};

/** E - Lamp Step (RT_FRIDA_M01): a dodge leaves a trail of light for 3 s; on it negative effects build up half as fast. */
UCLASS()
class AFTERFORM_API UAbilityFridaDodge_AF : public UAbilityDodge_AF
{
	GENERATED_BODY()

public:
	UAbilityFridaDodge_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** Seconds the trail stays and its radius (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "0.5"))
	float TrailSeconds = 3.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "100"))
	float TrailRadius = 800.0f;
};

/** Grace (passive, prototype rule): every 5th hit of Oriss gives a charge, so she has it where nobody carries an effect. */
UCLASS()
class AFTERFORM_API UAbilityFridaGrace_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityFridaGrace_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** A hit of Frida landed. */
	UFUNCTION()
	void OnHitConfirmed(FGameplayEventData Payload);

	/** Hits needed for a charge. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "1"))
	int32 HitsPerCharge = 5;

private:
	/** Hits counted toward the next charge. */
	int32 Hits = 0;
};
