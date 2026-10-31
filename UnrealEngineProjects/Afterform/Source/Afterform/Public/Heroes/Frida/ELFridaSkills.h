#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ELAbilityAwakening.h"
#include "AbilitySystem/Abilities/ELAbilityRanged.h"
#include "Core/ELTypes.h"
#include "ELFridaSkills.generated.h"

class AELHeroCharacter;

/** Frida's active abilities and Awakening (prototype kit, written into GDD 18.7). */

/**
 * Q - Ashel: Ashen Toll (RT_FRIDA_A03, RT_FRIDA_E01, RT_FRIDA_E02): within 12 m the strongest effect of every hero drops one tier
 * and hazard zones are half as strong for 5 s. Each effect lowered gives a charge; a tier III effect drops two tiers for one charge.
 */
UCLASS()
class AFTERFORM_API UELAbilityFridaToll : public UELGameplayAbility
{
	GENERATED_BODY()

public:
	UELAbilityFridaToll();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The bell has rung. */
	UFUNCTION()
	void OnFinished();

	/** How far it reaches (cm) and seconds the zones stay weak. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "100"))
	float TollRadius = 1200.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "0"))
	float ZoneSeconds = 5.0f;
};

/**
 * X - Vela: Prayer Veil (RT_FRIDA_A04): for 1 Grace the hero under the crosshair within 25 m (or Frida herself) gains a shield of
 * 30 for 6 s, and the effect taken off that hero last cannot build up again for as long.
 */
UCLASS()
class AFTERFORM_API UELAbilityFridaVeil : public UELAbilityRangedBase
{
	GENERATED_BODY()

public:
	UELAbilityFridaVeil();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** The pose is over. */
	UFUNCTION()
	void OnFinished();

	/** The ally under the crosshair, or null. */
	AELHeroCharacter* FindAimedAlly() const;

	/** How far it reaches (cm), the shield, seconds of the shield and the protection. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "100"))
	float VeilRange = 2500.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "0"))
	float ShieldAmount = 30.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "0.5"))
	float VeilSeconds = 6.0f;
};

/**
 * C - Living Filter (Frida's special action, a prototype reading of GDD 13.6): for 2 Grace she takes every negative effect off the
 * heroes within 15 m and holds them one tier lower for 3 s, without their damage. Then they burst out in a wave of 9 m: 8 damage and
 * 12 posture for every tier taken, at most 40 and 60. Alone she takes only her own.
 */
UCLASS()
class AFTERFORM_API UELAbilityFridaFilter : public UELGameplayAbility
{
	GENERATED_BODY()

public:
	UELAbilityFridaFilter();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual FText GetFailureHint() const override;

protected:
	/** The wave bursts out. */
	UFUNCTION()
	void OnReleased();

	/** Tiers of negative effects on heroes in reach right now. */
	int32 CountTiersInReach(const AActor* Frida) const;

	/** How far she takes (cm), seconds she holds them, radius of the wave (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "100"))
	float TakeRadius = 1500.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "0.1"))
	float HoldSeconds = 3.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "100"))
	float WaveRadius = 900.0f;

	/** Damage and posture of the wave for every tier taken, and their limits. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "0"))
	float DamagePerTier = 8.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "0"))
	float PosturePerTier = 12.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "0"))
	float MaxDamage = 40.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "0"))
	float MaxPosture = 60.0f;

private:
	/** Tiers taken and the effects she holds (server). */
	int32 TiersTaken = 0;
	TArray<EELStatusEffect> Held;
};

/**
 * Z - Awakening "Sanctuary of the Last Bell" (RT_FRIDA_P01): a sanctuary of 12 m where she stands, for 10 s: heroes inside build
 * negative effects up 70% slower, enemies inside take 40% more posture damage.
 */
UCLASS()
class AFTERFORM_API UELAbilityFridaLastBell : public UELAbilityAwakening
{
	GENERATED_BODY()

public:
	UELAbilityFridaLastBell();

protected:
	virtual void OnAwaken() override;

	/** Radius of the sanctuary (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Frida", meta = (ClampMin = "100"))
	float SanctuaryRadius = 1200.0f;
};
