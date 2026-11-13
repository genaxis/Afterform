#include "Heroes/Okin/OkinAbilities_AF.h"

#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Heroes/Okin/OkinCharacter_AF.h"

// ------------------------------------------------------------------------------------------------
// Toria
// ------------------------------------------------------------------------------------------------

UAbilityOkinToria_AF::UAbilityOkinToria_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "OkinToria", "Toria");
	HudIcon = TEXT("Toria");
	ActivationBlockedTags.AddTag(GameplayTags_AF::StatePointingArm);

	Steps.Reset();
	FMeleeStep_AF First;
	First.Hit.Damage = 14.0f;
	First.Hit.PostureDamage = 20.0f;
	First.Hit.DamageType = GameplayTags_AF::DamageTypeWeapon;
	First.Range = 750.0f;
	First.Radius = 240.0f;
	First.HitArc = 60.0f;
	First.ActiveTime = 0.0f;
	First.MaxTargets = 2;
	First.WindupTime = 0.3f;
	First.RecoveryTime = 0.35f;
	First.SwingArc = 20.0f;
	Steps.Add(First);

	FMeleeStep_AF Second = First;
	Second.Hit.Damage = 15.0f;
	Second.SwingArc = -20.0f;
	Steps.Add(Second);

	// The third blow is the palm coming down from above.
	FMeleeStep_AF Third = First;
	Third.Hit.Damage = 24.0f;
	Third.Hit.PostureDamage = 40.0f;
	Third.HitArc = 90.0f;
	Third.MaxTargets = 3;
	Third.WindupTime = 0.42f;
	Third.RecoveryTime = 0.5f;
	Third.SwingArc = 170.0f;
	Steps.Add(Third);
}

UAbilityOkinGuard_AF::UAbilityOkinGuard_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "OkinGuard", "Guard");
	HudIcon = TEXT("Shield");
	ActivationBlockedTags.AddTag(GameplayTags_AF::StatePointingArm);
}

// ------------------------------------------------------------------------------------------------
// Authority
// ------------------------------------------------------------------------------------------------

UAbilityOkinAuthority_AF::UAbilityOkinAuthority_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "OkinAuthority", "Authority");
	ActivationPolicy = EAbilityActivationPolicy_AF::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// A passive keeps listening whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UAbilityOkinAuthority_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilityTask_WaitGameplayEvent* HitTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, GameplayTags_AF::EventHitConfirmed, nullptr, false, true);
	HitTask->EventReceived.AddDynamic(this, &UAbilityOkinAuthority_AF::OnHitConfirmed);
	HitTask->ReadyForActivation();

	UAbilityTask_WaitGameplayEvent* BlockTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, GameplayTags_AF::EventPerfectBlock, nullptr, false, true);
	BlockTask->EventReceived.AddDynamic(this, &UAbilityOkinAuthority_AF::OnPerfectBlock);
	BlockTask->ReadyForActivation();
}

void UAbilityOkinAuthority_AF::OnHitConfirmed(FGameplayEventData Payload)
{
	const AOkinCharacter_AF* Okin = Cast<AOkinCharacter_AF>(GetAvatarActorFromActorInfo());
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	const ACharacterBase_AF* Target = Cast<ACharacterBase_AF>(Payload.Target.Get());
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
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateStandFirst), StandFirstSeconds, true);
	}
}

void UAbilityOkinAuthority_AF::OnPerfectBlock(FGameplayEventData Payload)
{
	if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
	{
		AbilitySystem->ChangeResource(PerfectBlockAuthority);
	}
}
