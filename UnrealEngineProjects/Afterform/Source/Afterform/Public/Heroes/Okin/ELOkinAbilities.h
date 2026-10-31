#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ELAbilityBlock.h"
#include "AbilitySystem/Abilities/ELAbilityMelee.h"
#include "ELOkinAbilities.generated.h"

/**
 * Okin (GDD 12.4, 13.26, 18.27): the leader who goes first, grabs the target and breaks its posture together with the team.
 * Weapon: the mechanical arm Toria. Resource: Authority (0-100).
 */

/** LMB - Toria: Mechanical Arm (RT_OKIN_A01): two punches and a palm, heavy on posture, with a noticeable delay. */
UCLASS()
class AFTERFORM_API UELAbilityOkinToria : public UELAbilityMeleeCombo
{
	GENERATED_BODY()

public:
	UELAbilityOkinToria();
};

/** RMB: guard with the forearm of Toria. */
UCLASS()
class AFTERFORM_API UELAbilityOkinGuard : public UELAbilityBlock
{
	GENERATED_BODY()

public:
	UELAbilityOkinGuard();
};

/**
 * Authority (passive): +2 for a hit on anything but the mark (hits on the mark count in AELOkinCharacter::NoteHitOnMark), +10
 * for a perfect block. Stand First (RT_OKIN_M02): the first blow on an enemy nobody has hit yet gives 3 s without interruption.
 */
UCLASS()
class AFTERFORM_API UELAbilityOkinAuthority : public UELGameplayAbility
{
	GENERATED_BODY()

public:
	UELAbilityOkinAuthority();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** A hit of Okin landed. */
	UFUNCTION()
	void OnHitConfirmed(FGameplayEventData Payload);

	/** A blow was blocked perfectly. */
	UFUNCTION()
	void OnPerfectBlock(FGameplayEventData Payload);

	/** Authority for a hit on anything but the mark, and for a perfect block. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Okin", meta = (ClampMin = "0"))
	float OtherHitAuthority = 2.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Okin", meta = (ClampMin = "0"))
	float PerfectBlockAuthority = 10.0f;

	/** Seconds of Stand First, and the least time between two of them. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Okin", meta = (ClampMin = "0"))
	float StandFirstSeconds = 3.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Okin", meta = (ClampMin = "0"))
	float StandFirstCooldown = 20.0f;

private:
	/** World time of the last Stand First. */
	float LastStandFirstTime = -100.0f;
};
