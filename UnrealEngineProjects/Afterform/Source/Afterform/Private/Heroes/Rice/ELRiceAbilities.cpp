#include "Heroes/Rice/ELRiceAbilities.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Core/ELGameplayTags.h"
#include "Heroes/Rice/ELRiceCharacter.h"

float ELRiceRules::GetHeat(const UAbilitySystemComponent* AbilitySystem)
{
	bool bFound = false;
	const float Heat = AbilitySystem ? AbilitySystem->GetGameplayAttributeValue(UELResourceSet::GetResourceAttribute(), bFound) : 0.0f;
	return bFound ? Heat : 0.0f;
}

void ELRiceRules::AddHeat(UELAbilitySystemComponent* AbilitySystem, AActor* Rice, float Heat)
{
	if (!AbilitySystem)
	{
		return;
	}
	// Sessil's hover lets the pistols breathe: half the Heat.
	if (AbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateHovering) || AbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateAwakeningAmberRain))
	{
		Heat *= 0.5f;
	}
	AbilitySystem->ChangeResource(Heat);
	bool bFound = false;
	const float MaxHeat = AbilitySystem->GetGameplayAttributeValue(UELResourceSet::GetMaxResourceAttribute(), bFound);
	const float HeatNow = GetHeat(AbilitySystem);
	if (bFound && HeatNow >= MaxHeat - KINDA_SMALL_NUMBER && !AbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateOverheated))
	{
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateOverheated), JamSeconds, true);
	}
	if (AELRiceCharacter* Character = Cast<AELRiceCharacter>(Rice))
	{
		Character->NoteShot(HeatNow);
	}
}

// ------------------------------------------------------------------------------------------------
// Pistols
// ------------------------------------------------------------------------------------------------

UELAbilityRiceShot::UELAbilityRiceShot()
{
	DisplayName = NSLOCTEXT("Afterform", "RiceShot", "Lexon & Dikon");
	HudIcon = TEXT("Pistols");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilityAttackLight));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateOverheated);

	// Light quick shots, right and left in turn.
	bAlternateHands = true;
	KickArc = 20.0f;
	Interval = 0.12f;
	MuzzleOffset = FVector(150.0f, 60.0f, 130.0f);
	Shot.Hit.Damage = 6.0f;
	Shot.Hit.PostureDamage = 3.0f;
	Shot.Hit.DamageType = ELGameplayTags::DamageTypeProjectile;
	Shot.Color = FLinearColor(1.0f, 0.75f, 0.3f);
	Shot.VisualLength = 120.0f;
}

void UELAbilityRiceShot::ModifyShot(FELShotParameters& InOutShot)
{
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	if (AbilitySystem && AbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateColdRelease))
	{
		// The cold pistols bite: a critical shot, bright and long.
		InOutShot.Hit.Damage *= ELRiceRules::ColdReleaseMultiplier;
		InOutShot.Hit.PostureDamage *= ELRiceRules::ColdReleaseMultiplier;
		InOutShot.Color = FLinearColor(1.0f, 0.95f, 0.7f);
		InOutShot.VisualLength *= 2.0f;
		AbilitySystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(ELGameplayTags::StateColdRelease));
	}
}

void UELAbilityRiceShot::OnShotFired()
{
	ELRiceRules::AddHeat(GetELAbilitySystem(), GetAvatarActorFromActorInfo(), HeatPerShot);
}

float UELAbilityRiceShot::GetInterval() const
{
	return OwnerHasTag(ELGameplayTags::StateAwakeningAmberRain) ? Interval / 1.5f : Interval;
}

UELAbilityRiceStream::UELAbilityRiceStream()
{
	DisplayName = NSLOCTEXT("Afterform", "RiceStream", "Bullet Stream");
	HudIcon = TEXT("PistolsStream");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilityAttackHeavy));
	ActivationPolicy = EELAbilityActivationPolicy::WhileInputActive;
	// The stream takes over from the tap shot.
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackLight);
	Interval = 0.11f;
}

UELAbilityRiceAim::UELAbilityRiceAim()
{
	DisplayName = NSLOCTEXT("Afterform", "RiceAim", "Aim");
	// Rice aims, he does not scout.
	MarkAimTime = 1000.0f;
}

UELAbilityRiceKick::UELAbilityRiceKick()
{
	DisplayName = NSLOCTEXT("Afterform", "RiceKick", "Kick");
}

// ------------------------------------------------------------------------------------------------
// Heat
// ------------------------------------------------------------------------------------------------

UELAbilityRiceHeat::UELAbilityRiceHeat()
{
	DisplayName = NSLOCTEXT("Afterform", "RiceHeat", "Heat");
	ActivationPolicy = EELAbilityActivationPolicy::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// A passive keeps working whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UELAbilityRiceHeat::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	OnStep();
}

void UELAbilityRiceHeat::OnStep()
{
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	AELRiceCharacter* Rice = Cast<AELRiceCharacter>(GetAvatarActorFromActorInfo());
	if (AbilitySystem && Rice)
	{
		const float Pause = Rice->GetSecondsSinceShot();
		// A pause after hot fire: the next shot will be a cold release.
		if (!Rice->bColdReleaseGiven && Pause >= ReleasePause && Rice->GetHeatAtLastShot() >= ReleaseHeat
			&& !AbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateOverheated))
		{
			Rice->bColdReleaseGiven = true;
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateColdRelease), ReleaseSeconds, true);
		}
		// Cooling waits for a pause in the fire.
		if (Pause >= CoolDelay && ELRiceRules::GetHeat(AbilitySystem) > 0.0f)
		{
			AbilitySystem->ChangeResource(-CoolPerSecond * StepSeconds);
		}
	}
	UAbilityTask_WaitDelay* StepTask = UAbilityTask_WaitDelay::WaitDelay(this, StepSeconds);
	StepTask->OnFinish.AddDynamic(this, &UELAbilityRiceHeat::OnStep);
	StepTask->ReadyForActivation();
}
