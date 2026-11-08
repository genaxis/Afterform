#include "AbilitySystem/Abilities/AbilityAwakening_AF.h"

#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Core/GameplayTags_AF.h"

UAbilityAwakening_AF::UAbilityAwakening_AF()
{
	HudIcon = TEXT("Ultimate");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilityAwakening));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateMantling);
	// A Masked Eel's mask (River of Captured Faces) keeps the Awakening shut while it clings.
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateMasked);
}

bool UAbilityAwakening_AF::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags))
	{
		return false;
	}

	// The Awakening needs the whole ultimate charge.
	const UAbilitySystemComponent* AbilitySystem = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	bool bFoundCharge = false;
	bool bFoundMax = false;
	const float Charge = AbilitySystem ? AbilitySystem->GetGameplayAttributeValue(UResourceSet_AF::GetUltimateChargeAttribute(), bFoundCharge) : 0.0f;
	const float MaxCharge = AbilitySystem ? AbilitySystem->GetGameplayAttributeValue(UResourceSet_AF::GetMaxUltimateChargeAttribute(), bFoundMax) : 0.0f;
	return bFoundCharge && bFoundMax && MaxCharge > 0.0f && Charge >= MaxCharge - KINDA_SMALL_NUMBER;
}

void UAbilityAwakening_AF::ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	Super::ApplyCost(Handle, ActorInfo, ActivationInfo);
	if (ActorInfo && ActorInfo->IsNetAuthority())
	{
		if (UAbilitySystemComponent_AF* AbilitySystem = Cast<UAbilitySystemComponent_AF>(ActorInfo->AbilitySystemComponent.Get()))
		{
			bool bFound = false;
			const float MaxCharge = AbilitySystem->GetGameplayAttributeValue(UResourceSet_AF::GetMaxUltimateChargeAttribute(), bFound);
			AbilitySystem->ChangeResource(0.0f, -MaxCharge);
		}
	}
}

void UAbilityAwakening_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// The change of rules is a state on the hero: it lasts after this ability has ended.
	if (ActorInfo->IsNetAuthority())
	{
		if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(AwakenedTag), Duration, true);
		}
		OnAwaken();
	}
	// The hero raises the weapon to the sky (each weapon style has its own Awaken clip).
	PlayMotionEverywhere(GetAwakenMotion(), 0.9f);
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

FName UAbilityAwakening_AF::GetAwakenMotion() const
{
	return VoxelClips_AF::Awaken;
}
