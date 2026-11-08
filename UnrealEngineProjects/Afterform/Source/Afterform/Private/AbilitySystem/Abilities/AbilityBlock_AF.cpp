#include "AbilitySystem/Abilities/AbilityBlock_AF.h"

#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Abilities/Tasks/AbilityTask_WaitInputRelease.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Core/GameplayTags_AF.h"
#include "GameFramework/CharacterMovementComponent.h"

// ------------------------------------------------------------------------------------------------
// Block
// ------------------------------------------------------------------------------------------------

UAbilityBlock_AF::UAbilityBlock_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "AbilityBlock", "Block");
	HudIcon = TEXT("Shield");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilityBlock));
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateBlocking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateAttacking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);

	// A short cooldown stops "mashing" the button to fish for perfect blocks.
	CooldownDuration = 0.35f;
	CooldownTag = GameplayTags_AF::CooldownBlock;
}

void UAbilityBlock_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Character = GetELCharacter();
	if (!Character || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// The hero itself turns State.Blocking into a slow strafe facing the camera (see AHeroCharacter_AF::UpdateMovementStance).
	if (ActorInfo->IsNetAuthority())
	{
		// The damage calculation runs on the server, so the server owns the perfect window.
		if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StatePerfectBlockWindow), PerfectBlockWindow);
		}

		UAbilityTask_WaitGameplayEvent* PerfectTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, GameplayTags_AF::EventPerfectBlock);
		PerfectTask->EventReceived.AddDynamic(this, &UAbilityBlock_AF::OnPerfectBlock);
		PerfectTask->ReadyForActivation();
	}

	UAbilityTask_WaitInputRelease* ReleaseTask = UAbilityTask_WaitInputRelease::WaitInputRelease(this, true);
	ReleaseTask->OnRelease.AddDynamic(this, &UAbilityBlock_AF::OnBlockReleased);
	ReleaseTask->ReadyForActivation();
}

void UAbilityBlock_AF::OnBlockReleased(float TimeHeld)
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UAbilityBlock_AF::OnPerfectBlock(FGameplayEventData Payload)
{
	// A perfect block fills the Awakening a little (GDD 14.2: ultimates are earned by correct actions).
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	if (AbilitySystem && !AbilitySystem->IsAwakened())
	{
		AbilitySystem->ChangeResource(0.0f, PerfectBlockUltimateCharge);
	}

	AActor* Attacker = const_cast<AActor*>(Payload.Instigator.Get());
	if (!Attacker || PerfectBlockCounterPosture <= 0.0f)
	{
		return;
	}

	FHitParameters_AF Counter;
	Counter.Damage = 0.0f;
	Counter.PostureDamage = PerfectBlockCounterPosture;
	Counter.DamageType = GameplayTags_AF::DamageTypeUnblockable;
	ApplyHitToTarget(Attacker, Counter);
}

// ------------------------------------------------------------------------------------------------
// Resource passive
// ------------------------------------------------------------------------------------------------

UAbilityResourcePassive_AF::UAbilityResourcePassive_AF()
{
	ActivationPolicy = EAbilityActivationPolicy_AF::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

	// A passive keeps listening whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UAbilityResourcePassive_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	for (const TPair<FGameplayTag, float>& Entry : ResourcePerEvent)
	{
		if (!Entry.Key.IsValid())
		{
			continue;
		}

		UAbilityTask_WaitGameplayEvent* EventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, Entry.Key, nullptr, false, true);
		EventTask->EventReceived.AddDynamic(this, &UAbilityResourcePassive_AF::OnResourceEvent);
		EventTask->ReadyForActivation();
	}
}

void UAbilityResourcePassive_AF::OnResourceEvent(FGameplayEventData Payload)
{
	const float* Gain = ResourcePerEvent.Find(Payload.EventTag);
	if (!Gain || FMath::IsNearlyZero(*Gain))
	{
		return;
	}

	// A hit that was blocked or evaded did not "land": no reward.
	if (Payload.EventTag == GameplayTags_AF::EventHitConfirmed && Payload.EventMagnitude <= 0.0f)
	{
		return;
	}

	if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
	{
		AbilitySystem->ChangeResource(GetEventGain(Payload.EventTag, *Gain));
	}
}
