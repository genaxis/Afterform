#include "AbilitySystem/AbilitySet_AF.h"

#include "AbilitySystem/Abilities/GameplayAbility_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Afterform.h"
#include "GameplayEffect.h"

void FAbilitySetGrantedHandles_AF::TakeFromAbilitySystem(UAbilitySystemComponent_AF* AbilitySystem)
{
	if (!AbilitySystem || !AbilitySystem->IsOwnerActorAuthoritative())
	{
		return;
	}

	for (const FGameplayAbilitySpecHandle& Handle : AbilitySpecHandles)
	{
		if (Handle.IsValid())
		{
			AbilitySystem->ClearAbility(Handle);
		}
	}

	for (const FActiveGameplayEffectHandle& Handle : EffectHandles)
	{
		if (Handle.IsValid())
		{
			AbilitySystem->RemoveActiveGameplayEffect(Handle);
		}
	}

	AbilitySystem->RemoveLooseGameplayTags(GrantedTags, 1, EGameplayTagReplicationState::TagOnly);

	AbilitySpecHandles.Reset();
	EffectHandles.Reset();
	GrantedTags.Reset();
}

void UAbilitySet_AF::GiveToAbilitySystem(UAbilitySystemComponent_AF* AbilitySystem, FAbilitySetGrantedHandles_AF* OutGrantedHandles, UObject* SourceObject) const
{
	if (!AbilitySystem || !AbilitySystem->IsOwnerActorAuthoritative())
	{
		return;
	}

	for (const FAbilitySetAbility_AF& Entry : GrantedAbilities)
	{
		if (!Entry.Ability)
		{
			UE_LOG(LogAfterform, Warning, TEXT("Ability set %s has an empty ability entry."), *GetNameSafe(this));
			continue;
		}

		FGameplayAbilitySpec Spec(Entry.Ability, Entry.AbilityLevel, INDEX_NONE, SourceObject);
		if (Entry.InputTag.IsValid())
		{
			// The input tag travels with the spec; the ability system matches pressed inputs against it.
			Spec.GetDynamicSpecSourceTags().AddTag(Entry.InputTag);
		}

		const FGameplayAbilitySpecHandle Handle = AbilitySystem->GiveAbility(Spec);
		if (OutGrantedHandles)
		{
			OutGrantedHandles->AbilitySpecHandles.Add(Handle);
		}
	}

	for (const FAbilitySetEffect_AF& Entry : GrantedEffects)
	{
		if (!Entry.Effect)
		{
			continue;
		}

		const UGameplayEffect* Effect = Entry.Effect->GetDefaultObject<UGameplayEffect>();
		const FActiveGameplayEffectHandle Handle = AbilitySystem->ApplyGameplayEffectToSelf(Effect, Entry.EffectLevel, AbilitySystem->MakeEffectContext());
		if (OutGrantedHandles)
		{
			OutGrantedHandles->EffectHandles.Add(Handle);
		}
	}

	if (!GrantedTags.IsEmpty())
	{
		// TagOnly replication: clients also see the tags, so predicted abilities read the same Return Tree state.
		AbilitySystem->AddLooseGameplayTags(GrantedTags, 1, EGameplayTagReplicationState::TagOnly);
		if (OutGrantedHandles)
		{
			OutGrantedHandles->GrantedTags.AppendTags(GrantedTags);
		}
	}
}
