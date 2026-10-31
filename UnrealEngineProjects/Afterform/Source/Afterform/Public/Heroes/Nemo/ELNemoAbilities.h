#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ELAbilityBlock.h"
#include "AbilitySystem/Abilities/ELAbilityGun.h"
#include "AbilitySystem/Abilities/ELAbilityMelee.h"
#include "AbilitySystem/Abilities/ELAbilityRanged.h"
#include "ELNemoAbilities.generated.h"

/**
 * Nemo (GDD 12.4, 13.5, 18.6): the hybrid robot with two protocols - the blaster Vex (State.VexMode) and the saber Spek.
 * C switches them; LMB, hold LMB and RMB do something different in each (each key carries one ability per protocol,
 * shown and used only in its own). Resource: energy cells (0-5): every 3 Vex hits make a cell, the strong moves spend one.
 */
namespace ELNemoRules
{
	/** Spek's energy arc: how far it runs, how wide it is, how many it hits, and its hit. */
	constexpr float ArcLength = 1000.0f;
	constexpr float ArcWidth = 120.0f;
	constexpr int32 ArcTargets = 5;
	AFTERFORM_API FELHitParameters ArcHit();

	/** True during Shell Overload (Nemo's Awakening). */
	AFTERFORM_API bool IsOverloaded(const AActor* Nemo);

	/** Server: sends Spek's energy arc from Nemo's feet along his facing (hits up to ArcTargets, a red line shows it). */
	AFTERFORM_API void SendArc(const UELGameplayAbility& Ability, AActor* Nemo);
}

/** Vex: quick energy bolts from the left hand. Every third hit makes an energy cell. */
UCLASS()
class AFTERFORM_API UELAbilityNemoVexShot : public UELAbilityGunShot
{
	GENERATED_BODY()

public:
	UELAbilityNemoVexShot();

protected:
	/** Shell Overload makes bolts pierce two enemies. */
	virtual void ModifyShot(FELShotParameters& InOutShot) override;
};

/** Vex, hold: a charged beam; fully charged it spends a cell and pierces three enemies. */
UCLASS()
class AFTERFORM_API UELAbilityNemoVexBeam : public UELAbilityChargedShot
{
	GENERATED_BODY()

public:
	UELAbilityNemoVexBeam();
};

/** Vex, RMB: aiming (a closer camera; Nemo does not mark). */
UCLASS()
class AFTERFORM_API UELAbilityNemoVexAim : public UELAbilityAim
{
	GENERATED_BODY()

public:
	UELAbilityNemoVexAim();
};

/** Spek: three quick one-handed cuts; during Shell Overload every cut sends an energy arc ahead. */
UCLASS()
class AFTERFORM_API UELAbilityNemoSpekCombo : public UELAbilityMeleeCombo
{
	GENERATED_BODY()

public:
	UELAbilityNemoSpekCombo();

protected:
	virtual void OnStrikeImpact(const FELMeleeStep& Step) override;
};

/** Spek, hold: an overhead cut that spends a cell to send an energy arc 10 m ahead. */
UCLASS()
class AFTERFORM_API UELAbilityNemoSpekCut : public UELAbilityHeavyAttack
{
	GENERATED_BODY()

public:
	UELAbilityNemoSpekCut();

protected:
	virtual void OnStrikeImpact(const FELMeleeStep& Step) override;
};

/** Spek, RMB: parry with the saber. */
UCLASS()
class AFTERFORM_API UELAbilityNemoParry : public UELAbilityBlock
{
	GENERATED_BODY()

public:
	UELAbilityNemoParry();
};

/**
 * C - Protocol Switch (Nemo's special action, GDD 21.15): Vex <-> Spek at once. Switched within 1.5 s of a landed hit, the
 * first attack of the other weapon is stronger (the protocol bonus, State.ProtocolSurge).
 */
UCLASS()
class AFTERFORM_API UELAbilityNemoSwitch : public UELGameplayAbility
{
	GENERATED_BODY()

public:
	UELAbilityNemoSwitch();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** How soon after a hit a switch still gives the bonus (s), and how long the bonus waits (s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Nemo", meta = (ClampMin = "0"))
	float SurgeWindow = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Nemo", meta = (ClampMin = "0"))
	float SurgeSeconds = 2.5f;
};

/**
 * Energy cells (GDD 18.6, RT_NEMO_A01: every 3 blaster hits make a cell): counts Nemo's hits in Vex mode; during Shell
 * Overload every 2 hits make a cell and one more comes every second. Remembers Nemo's last hit for the protocol bonus.
 */
UCLASS()
class AFTERFORM_API UELAbilityNemoCells : public UELGameplayAbility
{
	GENERATED_BODY()

public:
	UELAbilityNemoCells();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** A hit of Nemo landed. */
	UFUNCTION()
	void OnHitConfirmed(FGameplayEventData Payload);

	/** Once a second: the cell of Shell Overload. */
	UFUNCTION()
	void OnSecond();

	/** Vex hits needed for a cell (and during Shell Overload). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Nemo", meta = (ClampMin = "1"))
	int32 HitsPerCell = 3;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Nemo", meta = (ClampMin = "1"))
	int32 OverloadHitsPerCell = 2;

private:
	/** Vex hits counted toward the next cell. */
	int32 VexHits = 0;
};
