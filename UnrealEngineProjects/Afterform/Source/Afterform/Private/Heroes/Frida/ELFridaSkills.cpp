#include "Heroes/Frida/ELFridaSkills.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterBase.h"
#include "Characters/ELHeroCharacter.h"
#include "Characters/ELStatusEffectsComponent.h"
#include "Characters/ELVoxelAnimator.h"
#include "Core/ELGameplayTags.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "World/ELFridaGear.h"
#include "World/ELStatusZone.h"

// ------------------------------------------------------------------------------------------------
// Q - Ashen Toll
// ------------------------------------------------------------------------------------------------

UELAbilityFridaToll::UELAbilityFridaToll()
{
	DisplayName = NSLOCTEXT("Afterform", "FridaToll", "Ashen Toll");
	HudIcon = TEXT("AshenToll");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	CooldownDuration = 8.0f;
	CooldownTag = ELGameplayTags::CooldownSkillQ;
}

void UELAbilityFridaToll::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Frida = GetELCharacter();
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	if (!Frida || !AbilitySystem || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	PlayMotionEverywhere(ELVoxelClips::SkillToll, 0.7f);
	if (ActorInfo->IsNetAuthority())
	{
		const FVector Center = Frida->GetActorLocation();
		bool bFound = false;
		float Grace = AbilitySystem->GetGameplayAttributeValue(UELResourceSet::GetResourceAttribute(), bFound);
		int32 Lowered = 0;
		for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
		{
			UELStatusEffectsComponent* Status = It->GetStatusEffects();
			EELStatusEffect Effect;
			if (!Status || !It->IsAlive() || FVector::Dist2D(It->GetActorLocation(), Center) > TollRadius || !Status->FindStrongestEffect(Effect))
			{
				continue;
			}
			// Minor Purification: a charge of Grace takes a strong effect down one more tier.
			int32 Levels = 1;
			if (Status->GetEffectTier(Effect) >= 3 && Grace >= 1.0f)
			{
				AbilitySystem->ChangeResource(-1.0f);
				Grace -= 1.0f;
				Levels = 2;
			}
			Status->LowerEffect(Effect, Levels);
			++Lowered;
		}
		for (TActorIterator<AELStatusZone> It(GetWorld()); It; ++It)
		{
			if (!It->bDrains && FVector::Dist2D(It->GetActorLocation(), Center) <= It->Radius + TollRadius)
			{
				It->WeakenFor(ZoneSeconds);
			}
		}
		if (Lowered > 0)
		{
			AbilitySystem->ChangeResource(static_cast<float>(Lowered));
		}
		AELFridaPulse::Play(Frida, Center, TollRadius);
	}
	UAbilityTask_WaitDelay* PoseTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.5f);
	PoseTask->OnFinish.AddDynamic(this, &UELAbilityFridaToll::OnFinished);
	PoseTask->ReadyForActivation();
}

void UELAbilityFridaToll::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// X - Prayer Veil
// ------------------------------------------------------------------------------------------------

UELAbilityFridaVeil::UELAbilityFridaVeil()
{
	DisplayName = NSLOCTEXT("Afterform", "FridaVeil", "Prayer Veil");
	HudIcon = TEXT("PrayerVeil");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	ResourceCost = 1.0f;
	CooldownDuration = 12.0f;
	CooldownTag = ELGameplayTags::CooldownSkillX;
}

AELHeroCharacter* UELAbilityFridaVeil::FindAimedAlly() const
{
	FVector Eye;
	FRotator View;
	const AActor* Frida = GetAvatarActorFromActorInfo();
	if (!Frida || !GetAimViewPoint(Eye, View))
	{
		return nullptr;
	}
	const FVector Direction = View.Vector();
	AELHeroCharacter* Best = nullptr;
	float BestSide = 300.0f;
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		if (*It == Frida || !It->IsAlive() || FVector::Dist(It->GetActorLocation(), Frida->GetActorLocation()) > VeilRange)
		{
			continue;
		}
		const FVector ToHero = It->GetActorLocation() - Eye;
		const float Along = FVector::DotProduct(ToHero, Direction);
		const float Side = (ToHero - Direction * Along).Size();
		if (Along > 0.0f && Side < BestSide)
		{
			Best = *It;
			BestSide = Side;
		}
	}
	return Best;
}

void UELAbilityFridaVeil::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELHeroCharacter* Frida = Cast<AELHeroCharacter>(GetAvatarActorFromActorInfo());
	if (!Frida || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	AELHeroCharacter* Ally = FindAimedAlly();
	AELHeroCharacter* Target = Ally ? Ally : Frida;
	if (Ally)
	{
		Frida->FaceLocation(Ally->GetActorLocation());
	}
	PlayMotionEverywhere(ELVoxelClips::SkillVeil, 0.6f);
	if (ActorInfo->IsNetAuthority())
	{
		Target->AddShield(ShieldAmount, VeilSeconds, ShieldAmount);
		if (UELAbilitySystemComponent* TargetSystem = Target->GetELAbilitySystem())
		{
			TargetSystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateVeiled), VeilSeconds, true);
		}
		if (UELStatusEffectsComponent* Status = Target->GetStatusEffects())
		{
			Status->ProtectFromLastCleansed(VeilSeconds);
		}
		AELFridaPulse::Play(Frida, Target->GetActorLocation(), 300.0f);
	}
	UAbilityTask_WaitDelay* PoseTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.45f);
	PoseTask->OnFinish.AddDynamic(this, &UELAbilityFridaVeil::OnFinished);
	PoseTask->ReadyForActivation();
}

void UELAbilityFridaVeil::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// C - Living Filter
// ------------------------------------------------------------------------------------------------

UELAbilityFridaFilter::UELAbilityFridaFilter()
{
	DisplayName = NSLOCTEXT("Afterform", "FridaFilter", "Living Filter");
	HudIcon = TEXT("LivingFilter");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	ResourceCost = 2.0f;
	CooldownDuration = 14.0f;
	CooldownTag = ELGameplayTags::CooldownSkillC;
}

FText UELAbilityFridaFilter::GetFailureHint() const
{
	return NSLOCTEXT("Afterform", "FridaFilterNone", "No effects to take in");
}

int32 UELAbilityFridaFilter::CountTiersInReach(const AActor* Frida) const
{
	int32 Tiers = 0;
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		const UELStatusEffectsComponent* Status = It->GetStatusEffects();
		if (Status && It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), Frida->GetActorLocation()) <= TakeRadius)
		{
			for (const EELStatusEffect Effect : UELStatusEffectsComponent::GetHandledEffects())
			{
				Tiers += Status->GetEffectTier(Effect);
			}
		}
	}
	return Tiers;
}

void UELAbilityFridaFilter::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// Nothing to take: nothing happens and nothing is spent.
	AELHeroCharacter* Frida = Cast<AELHeroCharacter>(GetAvatarActorFromActorInfo());
	if (!Frida || CountTiersInReach(Frida) == 0 || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	PlayMotionEverywhere(ELVoxelClips::SkillFilter, HoldSeconds, true);
	TiersTaken = 0;
	Held.Reset();
	if (ActorInfo->IsNetAuthority())
	{
		UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
		UELStatusEffectsComponent* Own = Frida->GetStatusEffects();

		// What she will hold: of each effect the strongest tier found, one lower.
		TMap<EELStatusEffect, int32> HeldTiers;
		int32 EffectsTaken = 0;
		for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
		{
			UELStatusEffectsComponent* Status = It->GetStatusEffects();
			if (!Status || !It->IsAlive() || FVector::Dist2D(It->GetActorLocation(), Frida->GetActorLocation()) > TakeRadius)
			{
				continue;
			}
			for (const EELStatusEffect Effect : UELStatusEffectsComponent::GetHandledEffects())
			{
				const int32 Tier = Status->GetEffectTier(Effect);
				if (Tier > 0)
				{
					TiersTaken += Tier;
					++EffectsTaken;
					int32& Kept = HeldTiers.FindOrAdd(Effect);
					Kept = FMath::Max(Kept, Tier - 1);
					Status->LowerEffect(Effect, Tier);
				}
			}
		}
		for (const TPair<EELStatusEffect, int32>& Pair : HeldTiers)
		{
			if (Own && Pair.Value > 0)
			{
				Own->HoldEffect(Pair.Key, Pair.Value);
				Held.Add(Pair.Key);
			}
		}
		if (AbilitySystem)
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateLivingFilter), HoldSeconds, true);
			AbilitySystem->ChangeResource(static_cast<float>(EffectsTaken));
		}
		AELFridaPulse::Play(Frida, Frida->GetActorLocation(), TakeRadius);
	}
	UAbilityTask_WaitDelay* HoldTask = UAbilityTask_WaitDelay::WaitDelay(this, HoldSeconds);
	HoldTask->OnFinish.AddDynamic(this, &UELAbilityFridaFilter::OnReleased);
	HoldTask->ReadyForActivation();
}

void UELAbilityFridaFilter::OnReleased()
{
	AELHeroCharacter* Frida = Cast<AELHeroCharacter>(GetAvatarActorFromActorInfo());
	if (Frida && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		if (UELStatusEffectsComponent* Own = Frida->GetStatusEffects())
		{
			for (const EELStatusEffect Effect : Held)
			{
				Own->ClearEffect(Effect);
			}
		}
		FELHitParameters Hit;
		Hit.Damage = FMath::Min(DamagePerTier * TiersTaken, MaxDamage);
		Hit.PostureDamage = FMath::Min(PosturePerTier * TiersTaken, MaxPosture);
		Hit.DamageType = ELGameplayTags::DamageTypeWeapon;
		for (AActor* Enemy : FindTargetsAround(WaveRadius, 10))
		{
			ApplyHitToTarget(Enemy, Hit);
		}
		AELFridaPulse::Play(Frida, Frida->GetActorLocation(), WaveRadius);
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Z - Sanctuary of the Last Bell
// ------------------------------------------------------------------------------------------------

UELAbilityFridaLastBell::UELAbilityFridaLastBell()
{
	DisplayName = NSLOCTEXT("Afterform", "FridaLastBell", "Sanctuary of the Last Bell");
	HudIcon = TEXT("LastBell");
	Duration = 10.0f;
	AwakenedTag = ELGameplayTags::StateAwakeningLastBell;
}

void UELAbilityFridaLastBell::OnAwaken()
{
	if (AELCharacterBase* Frida = GetELCharacter())
	{
		const FVector Feet = Frida->GetActorLocation() - FVector(0.0f, 0.0f, Frida->GetSimpleCollisionHalfHeight());
		AELFridaCircle::Lay(Frida, Feet, SanctuaryRadius, Duration, true);
	}
}
