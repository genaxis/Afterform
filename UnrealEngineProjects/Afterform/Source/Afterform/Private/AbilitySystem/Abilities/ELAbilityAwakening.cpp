#include "AbilitySystem/Abilities/ELAbilityAwakening.h"

#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELVoxelAnimator.h"
#include "Core/ELGameplayTags.h"

UELAbilityAwakening::UELAbilityAwakening()
{
	HudIcon = TEXT("Ultimate");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilityAwakening));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateMantling);
	// A Masked Eel's mask (River of Captured Faces) keeps the Awakening shut while it clings.
	ActivationBlockedTags.AddTag(ELGameplayTags::StateMasked);
}

bool UELAbilityAwakening::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags))
	{
		return false;
	}

	// The Awakening needs the whole ultimate charge.
	const UAbilitySystemComponent* AbilitySystem = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	bool bFoundCharge = false;
	bool bFoundMax = false;
	const float Charge = AbilitySystem ? AbilitySystem->GetGameplayAttributeValue(UELResourceSet::GetUltimateChargeAttribute(), bFoundCharge) : 0.0f;
	const float MaxCharge = AbilitySystem ? AbilitySystem->GetGameplayAttributeValue(UELResourceSet::GetMaxUltimateChargeAttribute(), bFoundMax) : 0.0f;
	return bFoundCharge && bFoundMax && MaxCharge > 0.0f && Charge >= MaxCharge - KINDA_SMALL_NUMBER;
}

void UELAbilityAwakening::ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	Super::ApplyCost(Handle, ActorInfo, ActivationInfo);
	if (ActorInfo && ActorInfo->IsNetAuthority())
	{
		if (UELAbilitySystemComponent* AbilitySystem = Cast<UELAbilitySystemComponent>(ActorInfo->AbilitySystemComponent.Get()))
		{
			bool bFound = false;
			const float MaxCharge = AbilitySystem->GetGameplayAttributeValue(UELResourceSet::GetMaxUltimateChargeAttribute(), bFound);
			AbilitySystem->ChangeResource(0.0f, -MaxCharge);
		}
	}
}

void UELAbilityAwakening::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// The change of rules is a state on the hero: it lasts after this ability has ended.
	if (ActorInfo->IsNetAuthority())
	{
		if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(AwakenedTag), Duration, true);
		}
		OnAwaken();
	}
	// The hero raises the weapon to the sky (each weapon style has its own Awaken clip).
	PlayMotionEverywhere(ELVoxelClips::Awaken, 0.9f);
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}
