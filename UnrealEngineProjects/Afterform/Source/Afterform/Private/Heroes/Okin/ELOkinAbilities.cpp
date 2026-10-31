#include "Heroes/Okin/ELOkinAbilities.h"

#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterBase.h"
#include "Core/ELGameplayTags.h"
#include "Heroes/Okin/ELOkinCharacter.h"

// ------------------------------------------------------------------------------------------------
// Toria
// ------------------------------------------------------------------------------------------------

UELAbilityOkinToria::UELAbilityOkinToria()
{
	DisplayName = NSLOCTEXT("Afterform", "OkinToria", "Toria");
	HudIcon = TEXT("Toria");
	ActivationBlockedTags.AddTag(ELGameplayTags::StatePointingArm);

	Steps.Reset();
	FELMeleeStep First;
	First.Hit.Damage = 14.0f;
	First.Hit.PostureDamage = 20.0f;
	First.Hit.DamageType = ELGameplayTags::DamageTypeWeapon;
	First.Range = 750.0f;
	First.Radius = 240.0f;
	First.HitArc = 60.0f;
	First.ActiveTime = 0.0f;
	First.MaxTargets = 2;
	First.WindupTime = 0.3f;
	First.RecoveryTime = 0.35f;
	First.SwingArc = 20.0f;
	Steps.Add(First);

	FELMeleeStep Second = First;
	Second.Hit.Damage = 15.0f;
	Second.SwingArc = -20.0f;
	Steps.Add(Second);

	// The third blow is the palm coming down from above.
	FELMeleeStep Third = First;
	Third.Hit.Damage = 24.0f;
	Third.Hit.PostureDamage = 40.0f;
	Third.HitArc = 90.0f;
	Third.MaxTargets = 3;
	Third.WindupTime = 0.42f;
	Third.RecoveryTime = 0.5f;
	Third.SwingArc = 170.0f;
	Steps.Add(Third);
}

UELAbilityOkinGuard::UELAbilityOkinGuard()
{
	DisplayName = NSLOCTEXT("Afterform", "OkinGuard", "Guard");
	HudIcon = TEXT("Shield");
	ActivationBlockedTags.AddTag(ELGameplayTags::StatePointingArm);
}

// ------------------------------------------------------------------------------------------------
// Authority
// ------------------------------------------------------------------------------------------------

UELAbilityOkinAuthority::UELAbilityOkinAuthority()
{
	DisplayName = NSLOCTEXT("Afterform", "OkinAuthority", "Authority");
	ActivationPolicy = EELAbilityActivationPolicy::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// A passive keeps listening whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UELAbilityOkinAuthority::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilityTask_WaitGameplayEvent* HitTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ELGameplayTags::EventHitConfirmed, nullptr, false, true);
	HitTask->EventReceived.AddDynamic(this, &UELAbilityOkinAuthority::OnHitConfirmed);
	HitTask->ReadyForActivation();

	UAbilityTask_WaitGameplayEvent* BlockTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ELGameplayTags::EventPerfectBlock, nullptr, false, true);
	BlockTask->EventReceived.AddDynamic(this, &UELAbilityOkinAuthority::OnPerfectBlock);
	BlockTask->ReadyForActivation();
}

void UELAbilityOkinAuthority::OnHitConfirmed(FGameplayEventData Payload)
{
	const AELOkinCharacter* Okin = Cast<AELOkinCharacter>(GetAvatarActorFromActorInfo());
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	const AELCharacterBase* Target = Cast<AELCharacterBase>(Payload.Target.Get());
	if (!Okin || !AbilitySystem || !Target || Payload.EventMagnitude <= 0.0f)
	{
		return;
	}
	if (Okin->GetMark() != Target)
	{
		AbilitySystem->ChangeResource(OtherHitAuthority);
	}

	// Nobody had touched this enemy: Okin came first.
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bFirstBlow = Target->GetHealth() + Payload.EventMagnitude >= Target->GetMaxHealth() - 0.5f;
	if (bFirstBlow && Now - LastStandFirstTime >= StandFirstCooldown)
	{
		LastStandFirstTime = Now;
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateStandFirst), StandFirstSeconds, true);
	}
}

void UELAbilityOkinAuthority::OnPerfectBlock(FGameplayEventData Payload)
{
	if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
	{
		AbilitySystem->ChangeResource(PerfectBlockAuthority);
	}
}
