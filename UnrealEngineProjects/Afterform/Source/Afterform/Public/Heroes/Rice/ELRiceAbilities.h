#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ELAbilityGun.h"
#include "Heroes/Gwil/ELGwilAbilities.h"
#include "ELRiceAbilities.generated.h"

class UELAbilitySystemComponent;

/**
 * Rice (GDD 12.4, 13.8, 18.9): the acrobat with two pistols, Lexon (right hand) and Dikon (left hand). Resource: Heat
 * (0-100). It rises with every shot and cools 25 a second after half a second without firing. At 100 the pistols jam for
 * 2 s (State.Overheated). Letting the pistols cool from 70+ for 0.6 s makes the next shot a critical one (State.ColdRelease).
 */
namespace ELRiceRules
{
	/** Heat of Rice now (0 when unknown). */
	AFTERFORM_API float GetHeat(const UAbilitySystemComponent* AbilitySystem);

	/**
	 * Server: Rice fired something that brings Heat. Hovering (and Amber Rain) halves it. At 100 the pistols jam.
	 * Remembers the shot, so cooling waits for a pause.
	 */
	AFTERFORM_API void AddHeat(UELAbilitySystemComponent* AbilitySystem, AActor* Rice, float Heat);

	/** Damage multiplier of a cold release shot. */
	constexpr float ColdReleaseMultiplier = 1.6f;

	/** Seconds the pistols stay jammed. */
	constexpr float JamSeconds = 2.0f;
}

/** Lexon and Dikon: a quick shot from the right and the left pistol in turn. Each brings 4 Heat. */
UCLASS()
class AFTERFORM_API UELAbilityRiceShot : public UELAbilityGunShot
{
	GENERATED_BODY()

public:
	UELAbilityRiceShot();

protected:
	/** The cold release shot is a critical one (and spends the release). */
	virtual void ModifyShot(FELShotParameters& InOutShot) override;

	/** The shot heats the pistols. */
	virtual void OnShotFired() override;

	/** Amber Rain: the pistols fire 50% faster. */
	virtual float GetInterval() const override;

	/** Heat each shot brings. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice", meta = (ClampMin = "0"))
	float HeatPerShot = 4.0f;
};

/** Hold LMB: the pistols fire without pause while the key is held (the Heat climbs quickly). */
UCLASS()
class AFTERFORM_API UELAbilityRiceStream : public UELAbilityRiceShot
{
	GENERATED_BODY()

public:
	UELAbilityRiceStream();
};

/** RMB: aiming (a closer camera; Rice does not mark). */
UCLASS()
class AFTERFORM_API UELAbilityRiceAim : public UELAbilityAim
{
	GENERATED_BODY()

public:
	UELAbilityRiceAim();
};

/** V: a kick that pushes a close enemy off balance (the same kick as Gwil's). */
UCLASS()
class AFTERFORM_API UELAbilityRiceKick : public UELAbilityGwilKick
{
	GENERATED_BODY()

public:
	UELAbilityRiceKick();
};

/**
 * Heat (GDD 18.9, RT_RICE_A01: heat control): cools Rice's pistols 25 a second after half a second without firing, and
 * gives the cold release when he stopped firing at 70-99 Heat and waited 0.6 s.
 */
UCLASS()
class AFTERFORM_API UELAbilityRiceHeat : public UELGameplayAbility
{
	GENERATED_BODY()

public:
	UELAbilityRiceHeat();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** One step of cooling (every StepSeconds). */
	UFUNCTION()
	void OnStep();

	/** Seconds between two cooling steps. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice", meta = (ClampMin = "0.02"))
	float StepSeconds = 0.1f;

	/** Heat lost per second while cooling, and the pause before cooling starts (s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice", meta = (ClampMin = "0"))
	float CoolPerSecond = 25.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice", meta = (ClampMin = "0"))
	float CoolDelay = 0.5f;

	/** The cold release: the Heat the pistols must have had (at least), the pause it needs (s) and how long it waits (s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice", meta = (ClampMin = "0"))
	float ReleaseHeat = 70.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice", meta = (ClampMin = "0"))
	float ReleasePause = 0.6f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Rice", meta = (ClampMin = "0.1"))
	float ReleaseSeconds = 4.0f;
};
