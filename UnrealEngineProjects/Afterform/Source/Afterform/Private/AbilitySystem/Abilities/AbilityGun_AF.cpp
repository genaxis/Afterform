#include "AbilitySystem/Abilities/AbilityGun_AF.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Core/GameplayTags_AF.h"

UAbilityGunShot_AF::UAbilityGunShot_AF()
{
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	Shot.Speed = 18000.0f;
	Shot.Radius = 22.0f;
	Shot.Range = 12000.0f;
	Shot.VisualLength = 160.0f;
}

void UAbilityGunShot_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();

	// The hand that fires: the muzzle sits on its side of the body.
	const bool bLeft = bAlternateHands ? bLeftNext : bFromLeftHand;
	bLeftNext = !bLeftNext;
	MuzzleOffset.Y = FMath::Abs(MuzzleOffset.Y) * (bLeft ? -1.0f : 1.0f);

	if (ActorInfo->IsNetAuthority())
	{
		FShotParameters_AF Final = Shot;
		ModifyShot(Final);
		FireShot(Final);
		OnShotFired();
	}
	// The kick of the hand (or of both).
	const float Arc = KickArc == 0.0f ? 0.0f : (bLeft ? -FMath::Abs(KickArc) : FMath::Abs(KickArc));
	PlaySwingEverywhere(FMath::Min(FMath::Max(GetInterval() * 1.6f, 0.18f), 0.6f), Arc, IsHeavyShot());

	UAbilityTask_WaitDelay* IntervalTask = UAbilityTask_WaitDelay::WaitDelay(this, GetInterval());
	IntervalTask->OnFinish.AddDynamic(this, &UAbilityGunShot_AF::OnIntervalOver);
	IntervalTask->ReadyForActivation();
}

void UAbilityGunShot_AF::OnIntervalOver()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
