#include "Heroes/Gark/GarkAbilities_AF.h"

#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Core/GameplayTags_AF.h"

UAbilityGarkTrionCombo_AF::UAbilityGarkTrionCombo_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "GarkTrionCombo", "Trion");
	HudIcon = TEXT("Poleaxe");

	Steps.Reset();

	// Trion is longer than Nesk: wide sweeps 7.6 m deep that catch up to three enemies, a bit slower.
	FMeleeStep_AF First;
	First.Hit.Damage = 15.0f;
	First.Hit.PostureDamage = 10.0f;
	First.Hit.DamageType = GameplayTags_AF::DamageTypeWeapon;
	First.Range = 760.0f;
	First.Radius = 380.0f;
	First.HitArc = 150.0f;
	First.ActiveTime = 0.1f;
	First.MaxTargets = 3;
	First.WindupTime = 0.26f;
	First.RecoveryTime = 0.35f;
	First.SwingArc = 120.0f;
	Steps.Add(First);

	FMeleeStep_AF Second = First;
	Second.Hit.Damage = 17.0f;
	Second.Hit.PostureDamage = 12.0f;
	Second.SwingArc = -120.0f;
	Steps.Add(Second);

	// The third sweep goes all around the front: a reaping blow.
	FMeleeStep_AF Third = First;
	Third.Hit.Damage = 28.0f;
	Third.Hit.PostureDamage = 24.0f;
	Third.HitArc = 200.0f;
	Third.SwingArc = 200.0f;
	Third.WindupTime = 0.4f;
	Third.RecoveryTime = 0.55f;
	Third.ActiveTime = 0.12f;
	Steps.Add(Third);
}

UAbilityGarkHeavyBlow_AF::UAbilityGarkHeavyBlow_AF()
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

UAbilityGarkGuard_AF::UAbilityGarkGuard_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "GarkGuard", "Haft Guard");
	HudIcon = TEXT("Shield");
	PerfectBlockWindow = 0.18f;
	PerfectBlockCounterPosture = 35.0f;
}

UAbilityGarkSentence_AF::UAbilityGarkSentence_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "GarkSentence", "Sentence");
	ActivationPolicy = EAbilityActivationPolicy_AF::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// A passive keeps listening whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UAbilityGarkSentence_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilityTask_WaitGameplayEvent* HitTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, GameplayTags_AF::EventHitConfirmed, nullptr, false, true);
	HitTask->EventReceived.AddDynamic(this, &UAbilityGarkSentence_AF::OnHitConfirmed);
	HitTask->ReadyForActivation();

	UAbilityTask_WaitGameplayEvent* BlockTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, GameplayTags_AF::EventPerfectBlock, nullptr, false, true);
	BlockTask->EventReceived.AddDynamic(this, &UAbilityGarkSentence_AF::OnPerfectBlock);
	BlockTask->ReadyForActivation();
}

void UAbilityGarkSentence_AF::OnHitConfirmed(FGameplayEventData Payload)
{
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	const ACharacterBase_AF* Target = Cast<ACharacterBase_AF>(Payload.Target.Get());
	// A blocked or evaded hit did not land: no reward.
	if (!AbilitySystem || !Target || Payload.EventMagnitude <= 0.0f)
	{
		return;
	}
	const bool bSentenced = Target->HasGameplayTag(GameplayTags_AF::StateSentenced);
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

void UAbilityGarkSentence_AF::OnPerfectBlock(FGameplayEventData Payload)
{
	if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
	{
		AbilitySystem->ChangeResource(PerPerfectBlock);
	}
}
