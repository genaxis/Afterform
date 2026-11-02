#include "AbilitySystem/Abilities/ELAbilityBlock.h"

#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Abilities/Tasks/AbilityTask_WaitInputRelease.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterBase.h"
#include "Core/ELGameplayTags.h"
#include "GameFramework/CharacterMovementComponent.h"

// ------------------------------------------------------------------------------------------------
// Block
// ------------------------------------------------------------------------------------------------

UELAbilityBlock::UELAbilityBlock()
{
	DisplayName = NSLOCTEXT("Afterform", "AbilityBlock", "Block");
	HudIcon = TEXT("Shield");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilityBlock));
	ActivationOwnedTags.AddTag(ELGameplayTags::StateBlocking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateAttacking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);

	// A short cooldown stops "mashing" the button to fish for perfect blocks.
	CooldownDuration = 0.35f;
	CooldownTag = ELGameplayTags::CooldownBlock;
}

void UELAbilityBlock::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Character = GetELCharacter();
	if (!Character || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// The hero itself turns State.Blocking into a slow strafe facing the camera (see AELHeroCharacter::UpdateMovementStance).
	if (ActorInfo->IsNetAuthority())
	{
		// The damage calculation runs on the server, so the server owns the perfect window.
		if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StatePerfectBlockWindow), PerfectBlockWindow);
		}

		UAbilityTask_WaitGameplayEvent* PerfectTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ELGameplayTags::EventPerfectBlock);
		PerfectTask->EventReceived.AddDynamic(this, &UELAbilityBlock::OnPerfectBlock);
		PerfectTask->ReadyForActivation();
	}

	UAbilityTask_WaitInputRelease* ReleaseTask = UAbilityTask_WaitInputRelease::WaitInputRelease(this, true);
	ReleaseTask->OnRelease.AddDynamic(this, &UELAbilityBlock::OnBlockReleased);
	ReleaseTask->ReadyForActivation();
}

void UELAbilityBlock::OnBlockReleased(float TimeHeld)
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UELAbilityBlock::OnPerfectBlock(FGameplayEventData Payload)
{
	// A perfect block fills the Awakening a little (GDD 14.2: ultimates are earned by correct actions).
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	if (AbilitySystem && !AbilitySystem->IsAwakened())
	{
		AbilitySystem->ChangeResource(0.0f, PerfectBlockUltimateCharge);
	}

	AActor* Attacker = const_cast<AActor*>(Payload.Instigator.Get());
	if (!Attacker || PerfectBlockCounterPosture <= 0.0f)
	{
		return;
	}

	FELHitParameters Counter;
	Counter.Damage = 0.0f;
	Counter.PostureDamage = PerfectBlockCounterPosture;
	Counter.DamageType = ELGameplayTags::DamageTypeUnblockable;
	ApplyHitToTarget(Attacker, Counter);
}

// ------------------------------------------------------------------------------------------------
// Resource passive
// ------------------------------------------------------------------------------------------------

UELAbilityResourcePassive::UELAbilityResourcePassive()
{
	ActivationPolicy = EELAbilityActivationPolicy::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

	// A passive keeps listening whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UELAbilityResourcePassive::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	for (const TPair<FGameplayTag, float>& Entry : ResourcePerEvent)
	{
		if (!Entry.Key.IsValid())
		{
			continue;
		}

		UAbilityTask_WaitGameplayEvent* EventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, Entry.Key, nullptr, false, true);
		EventTask->EventReceived.AddDynamic(this, &UELAbilityResourcePassive::OnResourceEvent);
		EventTask->ReadyForActivation();
	}
}

void UELAbilityResourcePassive::OnResourceEvent(FGameplayEventData Payload)
{
	const float* Gain = ResourcePerEvent.Find(Payload.EventTag);
	if (!Gain || FMath::IsNearlyZero(*Gain))
	{
		return;
	}

	// A hit that was blocked or evaded did not "land": no reward.
	if (Payload.EventTag == ELGameplayTags::EventHitConfirmed && Payload.EventMagnitude <= 0.0f)
	{
		return;
	}

	if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
	{
		AbilitySystem->ChangeResource(GetEventGain(Payload.EventTag, *Gain));
	}
}
