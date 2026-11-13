#include "Heroes/Rice/RiceAbilities_AF.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Heroes/Rice/RiceCharacter_AF.h"

float RiceRules_AF::GetHeat(const UAbilitySystemComponent* AbilitySystem)
{
	bool bFound = false;
	const float Heat = AbilitySystem ? AbilitySystem->GetGameplayAttributeValue(UResourceSet_AF::GetResourceAttribute(), bFound) : 0.0f;
	return bFound ? Heat : 0.0f;
}

void RiceRules_AF::AddHeat(UAbilitySystemComponent_AF* AbilitySystem, AActor* Rice, float Heat)
{
	if (!AbilitySystem)
	{
		return;
	}
	// Sessil's hover lets the pistols breathe: half the Heat.
	if (AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateHovering) || AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateAwakeningAmberRain))
	{
		Heat *= 0.5f;
	}
	AbilitySystem->ChangeResource(Heat);
	bool bFound = false;
	const float MaxHeat = AbilitySystem->GetGameplayAttributeValue(UResourceSet_AF::GetMaxResourceAttribute(), bFound);
	const float HeatNow = GetHeat(AbilitySystem);
	if (bFound && HeatNow >= MaxHeat - KINDA_SMALL_NUMBER && !AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateOverheated))
	{
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateOverheated), JamSeconds, true);
	}
	if (ARiceCharacter_AF* Character = Cast<ARiceCharacter_AF>(Rice))
	{
		Character->NoteShot(HeatNow);
	}
}

// ------------------------------------------------------------------------------------------------
// Pistols
// ------------------------------------------------------------------------------------------------

UAbilityRiceShot_AF::UAbilityRiceShot_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "RiceShot", "Lexon & Dikon");
	HudIcon = TEXT("Pistols");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilityAttackLight));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateOverheated);

	// Light quick shots, right and left in turn.
	bAlternateHands = true;
	KickArc = 20.0f;
	Interval = 0.12f;
	MuzzleOffset = FVector(150.0f, 60.0f, 130.0f);
	Shot.Hit.Damage = 6.0f;
	Shot.Hit.PostureDamage = 3.0f;
	Shot.Hit.DamageType = GameplayTags_AF::DamageTypeProjectile;
	Shot.Color = FLinearColor(1.0f, 0.75f, 0.3f);
	Shot.VisualLength = 120.0f;
}

void UAbilityRiceShot_AF::ModifyShot(FShotParameters_AF& InOutShot)
{
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	if (AbilitySystem && AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateColdRelease))
	{
		// The cold pistols bite: a critical shot, bright and long.
		InOutShot.Hit.Damage *= RiceRules_AF::ColdReleaseMultiplier;
		InOutShot.Hit.PostureDamage *= RiceRules_AF::ColdReleaseMultiplier;
		InOutShot.Color = FLinearColor(1.0f, 0.95f, 0.7f);
		InOutShot.VisualLength *= 2.0f;
		AbilitySystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(GameplayTags_AF::StateColdRelease));
	}
}

void UAbilityRiceShot_AF::OnShotFired()
{
	RiceRules_AF::AddHeat(GetELAbilitySystem(), GetAvatarActorFromActorInfo(), HeatPerShot);
}

float UAbilityRiceShot_AF::GetInterval() const
{
	return OwnerHasTag(GameplayTags_AF::StateAwakeningAmberRain) ? Interval / 1.5f : Interval;
}

UAbilityRiceStream_AF::UAbilityRiceStream_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "RiceStream", "Bullet Stream");
	HudIcon = TEXT("PistolsStream");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilityAttackHeavy));
	ActivationPolicy = EAbilityActivationPolicy_AF::WhileInputActive;
	// The stream takes over from the tap shot.
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackLight);
	Interval = 0.11f;
}

UAbilityRiceAim_AF::UAbilityRiceAim_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "RiceAim", "Aim");
	// Rice aims, he does not scout.
	MarkAimTime = 1000.0f;
}

UAbilityRiceKick_AF::UAbilityRiceKick_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "RiceKick", "Kick");
}

// ------------------------------------------------------------------------------------------------
// Heat
// ------------------------------------------------------------------------------------------------

UAbilityRiceHeat_AF::UAbilityRiceHeat_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "RiceHeat", "Heat");
	ActivationPolicy = EAbilityActivationPolicy_AF::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// A passive keeps working whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UAbilityRiceHeat_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	OnStep();
}

void UAbilityRiceHeat_AF::OnStep()
{
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	ARiceCharacter_AF* Rice = Cast<ARiceCharacter_AF>(GetAvatarActorFromActorInfo());
	if (AbilitySystem && Rice)
	{
		const float Pause = Rice->GetSecondsSinceShot();
		// A pause after hot fire: the next shot will be a cold release.
		if (!Rice->bColdReleaseGiven && Pause >= ReleasePause && Rice->GetHeatAtLastShot() >= ReleaseHeat
			&& !AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateOverheated))
		{
			Rice->bColdReleaseGiven = true;
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateColdRelease), ReleaseSeconds, true);
		}
		// Cooling waits for a pause in the fire.
		if (Pause >= CoolDelay && RiceRules_AF::GetHeat(AbilitySystem) > 0.0f)
		{
			AbilitySystem->ChangeResource(-CoolPerSecond * StepSeconds);
		}
	}
	UAbilityTask_WaitDelay* StepTask = UAbilityTask_WaitDelay::WaitDelay(this, StepSeconds);
	StepTask->OnFinish.AddDynamic(this, &UAbilityRiceHeat_AF::OnStep);
	StepTask->ReadyForActivation();
}
