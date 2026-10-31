#include "Heroes/Gark/ELGarkAbilities.h"

#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterBase.h"
#include "Core/ELGameplayTags.h"

UELAbilityGarkTrionCombo::UELAbilityGarkTrionCombo()
{
	DisplayName = NSLOCTEXT("Afterform", "GarkTrionCombo", "Trion");
	HudIcon = TEXT("Poleaxe");

	Steps.Reset();

	// Trion is longer than Nesk: wide sweeps 7.6 m deep that catch up to three enemies, a bit slower.
	FELMeleeStep First;
	First.Hit.Damage = 15.0f;
	First.Hit.PostureDamage = 10.0f;
	First.Hit.DamageType = ELGameplayTags::DamageTypeWeapon;
	First.Range = 760.0f;
	First.Radius = 380.0f;
	First.HitArc = 150.0f;
	First.ActiveTime = 0.1f;
	First.MaxTargets = 3;
	First.WindupTime = 0.26f;
	First.RecoveryTime = 0.35f;
	First.SwingArc = 120.0f;
	Steps.Add(First);

	FELMeleeStep Second = First;
	Second.Hit.Damage = 17.0f;
	Second.Hit.PostureDamage = 12.0f;
	Second.SwingArc = -120.0f;
	Steps.Add(Second);

	// The third sweep goes all around the front: a reaping blow.
	FELMeleeStep Third = First;
	Third.Hit.Damage = 28.0f;
	Third.Hit.PostureDamage = 24.0f;
	Third.HitArc = 200.0f;
	Third.SwingArc = 200.0f;
	Third.WindupTime = 0.4f;
	Third.RecoveryTime = 0.55f;
	Third.ActiveTime = 0.12f;
	Steps.Add(Third);
}

UELAbilityGarkHeavyBlow::UELAbilityGarkHeavyBlow()
{
	DisplayName = NSLOCTEXT("Afterform", "GarkHeavyBlow", "Executioner's Blow");
	HudIcon = TEXT("SwordHeavy");
	Strike.Hit.Damage = 36.0f;
	Strike.Hit.PostureDamage = 50.0f;
	Strike.Range = 820.0f;
	Strike.HitArc = 90.0f;
	Strike.WindupTime = 0.65f;
	Strike.RecoveryTime = 0.6f;
	EmpowerResourceCost = 0.0f;
}

UELAbilityGarkGuard::UELAbilityGarkGuard()
{
	DisplayName = NSLOCTEXT("Afterform", "GarkGuard", "Haft Guard");
	HudIcon = TEXT("Shield");
	PerfectBlockWindow = 0.18f;
	PerfectBlockCounterPosture = 35.0f;
}

UELAbilityGarkSentence::UELAbilityGarkSentence()
{
	DisplayName = NSLOCTEXT("Afterform", "GarkSentence", "Sentence");
	ActivationPolicy = EELAbilityActivationPolicy::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// A passive keeps listening whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UELAbilityGarkSentence::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilityTask_WaitGameplayEvent* HitTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ELGameplayTags::EventHitConfirmed, nullptr, false, true);
	HitTask->EventReceived.AddDynamic(this, &UELAbilityGarkSentence::OnHitConfirmed);
	HitTask->ReadyForActivation();

	UAbilityTask_WaitGameplayEvent* BlockTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ELGameplayTags::EventPerfectBlock, nullptr, false, true);
	BlockTask->EventReceived.AddDynamic(this, &UELAbilityGarkSentence::OnPerfectBlock);
	BlockTask->ReadyForActivation();
}

void UELAbilityGarkSentence::OnHitConfirmed(FGameplayEventData Payload)
{
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	const AELCharacterBase* Target = Cast<AELCharacterBase>(Payload.Target.Get());
	// A blocked or evaded hit did not land: no reward.
	if (!AbilitySystem || !Target || Payload.EventMagnitude <= 0.0f)
	{
		return;
	}
	const bool bSentenced = Target->HasGameplayTag(ELGameplayTags::StateSentenced);
	if (!Target->IsAlive())
	{
		// The condemned fell: the sentence is carried out.
		if (bSentenced)
		{
			AbilitySystem->Heal(HealOnSentencedDeath);
		}
		return;
	}
	if (Target->GetHealth() < Target->GetMaxHealth() * WoundedShare || bSentenced)
	{
		AbilitySystem->ChangeResource(bSentenced ? PerSentencedHit : PerWoundedHit);
	}
}

void UELAbilityGarkSentence::OnPerfectBlock(FGameplayEventData Payload)
{
	if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
	{
		AbilitySystem->ChangeResource(PerPerfectBlock);
	}
}
