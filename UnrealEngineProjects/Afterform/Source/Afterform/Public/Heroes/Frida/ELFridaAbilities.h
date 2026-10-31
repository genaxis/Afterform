#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ELAbilityBlock.h"
#include "AbilitySystem/Abilities/ELAbilityMelee.h"
#include "AbilitySystem/Abilities/ELAbilityMovement.h"
#include "ELFridaAbilities.generated.h"

/**
 * Frida (GDD 12.4, 13.6, 18.7): the priestess who lowers effects, shields people and takes corruption on herself. Weapons: the
 * censer Oriss, the bell Ashel, the veil Vela. Resource: Grace (0-5 charges).
 */

/** LMB - Oriss: Censer Light (RT_FRIDA_A01): three swings; the third sends a wave of light 14 m ahead that also cleans heroes. */
UCLASS()
class AFTERFORM_API UELAbilityFridaOriss : public UELAbilityMeleeCombo
{
	GENERATED_BODY()

public:
	UELAbilityFridaOriss();

protected:
	virtual void OnStrikeImpact(const FELMeleeStep& Step) override;

	/** How far the wave goes (cm), its half width (cm), what it does to an enemy, the buildup it takes off a hero. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "100"))
	float WaveLength = 1400.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "10"))
	float WaveWidth = 200.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida")
	FELHitParameters WaveHit;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "0"))
	float WaveCleansing = 30.0f;
};

/** Hold LMB - Ashen Mark (RT_FRIDA_A02): a heavy swing marks the enemy for 8 s: every hero who strikes it gains a small shield. */
UCLASS()
class AFTERFORM_API UELAbilityFridaMark : public UELAbilityHeavyAttack
{
	GENERATED_BODY()

public:
	UELAbilityFridaMark();

protected:
	virtual void OnStrikeImpact(const FELMeleeStep& Step) override;

	/** Seconds of the mark. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "0.5"))
	float MarkSeconds = 8.0f;
};

/** RMB - Vela: guard with the veil; while it lasts negative effects build up half as fast. */
UCLASS()
class AFTERFORM_API UELAbilityFridaGuard : public UELAbilityBlock
{
	GENERATED_BODY()

public:
	UELAbilityFridaGuard();
};

/** E - Lamp Step (RT_FRIDA_M01): a dodge leaves a trail of light for 3 s; on it negative effects build up half as fast. */
UCLASS()
class AFTERFORM_API UELAbilityFridaDodge : public UELAbilityDodge
{
	GENERATED_BODY()

public:
	UELAbilityFridaDodge();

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
class AFTERFORM_API UELAbilityFridaGrace : public UELGameplayAbility
{
	GENERATED_BODY()

public:
	UELAbilityFridaGrace();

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
