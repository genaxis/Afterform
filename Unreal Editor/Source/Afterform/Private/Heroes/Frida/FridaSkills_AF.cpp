#include "Heroes/Frida/FridaSkills_AF.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "World/FridaGear_AF.h"
#include "World/StatusZone_AF.h"

// ------------------------------------------------------------------------------------------------
// Q - Ashen Toll
// ------------------------------------------------------------------------------------------------

UAbilityFridaToll_AF::UAbilityFridaToll_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "FridaToll", "Ashen Toll");
	HudIcon = TEXT("AshenToll");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	CooldownDuration = 8.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillQ;
}

void UAbilityFridaToll_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Frida = GetELCharacter();
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	if (!Frida || !AbilitySystem || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	PlayMotionEverywhere(VoxelClips_AF::SkillToll, 0.7f);
	if (ActorInfo->IsNetAuthority())
	{
		const FVector Center = Frida->GetActorLocation();
		bool bFound = false;
		float Grace = AbilitySystem->GetGameplayAttributeValue(UResourceSet_AF::GetResourceAttribute(), bFound);
		int32 Lowered = 0;
		for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It; ++It)
		{
			UStatusEffectsComponent_AF* Status = It->GetStatusEffects();
			EStatusEffect_AF Effect;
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
		for (TActorIterator<AStatusZone_AF> It(GetWorld()); It; ++It)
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
		AFridaPulse_AF::Play(Frida, Center, TollRadius);
	}
	UAbilityTask_WaitDelay* PoseTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.5f);
	PoseTask->OnFinish.AddDynamic(this, &UAbilityFridaToll_AF::OnFinished);
	PoseTask->ReadyForActivation();
}

void UAbilityFridaToll_AF::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// X - Prayer Veil
// ------------------------------------------------------------------------------------------------

UAbilityFridaVeil_AF::UAbilityFridaVeil_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "FridaVeil", "Prayer Veil");
	HudIcon = TEXT("PrayerVeil");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	ResourceCost = 1.0f;
	CooldownDuration = 12.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillX;
}

AHeroCharacter_AF* UAbilityFridaVeil_AF::FindAimedAlly() const
{
	FVector Eye;
	FRotator View;
	const AActor* Frida = GetAvatarActorFromActorInfo();
	if (!Frida || !GetAimViewPoint(Eye, View))
	{
		return nullptr;
	}
	const FVector Direction = View.Vector();
	AHeroCharacter_AF* Best = nullptr;
	float BestSide = 300.0f;
	for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It; ++It)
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

void UAbilityFridaVeil_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AHeroCharacter_AF* Frida = Cast<AHeroCharacter_AF>(GetAvatarActorFromActorInfo());
	if (!Frida || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	AHeroCharacter_AF* Ally = FindAimedAlly();
	AHeroCharacter_AF* Target = Ally ? Ally : Frida;
	if (Ally)
	{
		Frida->FaceLocation(Ally->GetActorLocation());
	}
	PlayMotionEverywhere(VoxelClips_AF::SkillVeil, 0.6f);
	if (ActorInfo->IsNetAuthority())
	{
		Target->AddShield(ShieldAmount, VeilSeconds, ShieldAmount);
		if (UAbilitySystemComponent_AF* TargetSystem = Target->GetELAbilitySystem())
		{
			TargetSystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateVeiled), VeilSeconds, true);
		}
		if (UStatusEffectsComponent_AF* Status = Target->GetStatusEffects())
		{
			Status->ProtectFromLastCleansed(VeilSeconds);
		}
		AFridaPulse_AF::Play(Frida, Target->GetActorLocation(), 300.0f);
	}
	UAbilityTask_WaitDelay* PoseTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.45f);
	PoseTask->OnFinish.AddDynamic(this, &UAbilityFridaVeil_AF::OnFinished);
	PoseTask->ReadyForActivation();
}

void UAbilityFridaVeil_AF::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// C - Living Filter
// ------------------------------------------------------------------------------------------------

UAbilityFridaFilter_AF::UAbilityFridaFilter_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "FridaFilter", "Living Filter");
	HudIcon = TEXT("LivingFilter");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	ResourceCost = 2.0f;
	CooldownDuration = 14.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillC;
}

FText UAbilityFridaFilter_AF::GetFailureHint() const
{
	return NSLOCTEXT("Afterform", "FridaFilterNone", "No effects to take in");
}

int32 UAbilityFridaFilter_AF::CountTiersInReach(const AActor* Frida) const
{
	int32 Tiers = 0;
	for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It; ++It)
	{
		const UStatusEffectsComponent_AF* Status = It->GetStatusEffects();
		if (Status && It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), Frida->GetActorLocation()) <= TakeRadius)
		{
			for (const EStatusEffect_AF Effect : UStatusEffectsComponent_AF::GetHandledEffects())
			{
				Tiers += Status->GetEffectTier(Effect);
			}
		}
	}
	return Tiers;
}

void UAbilityFridaFilter_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// Nothing to take: nothing happens and nothing is spent.
	AHeroCharacter_AF* Frida = Cast<AHeroCharacter_AF>(GetAvatarActorFromActorInfo());
	if (!Frida || CountTiersInReach(Frida) == 0 || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	PlayMotionEverywhere(VoxelClips_AF::SkillFilter, HoldSeconds, true);
	TiersTaken = 0;
	Held.Reset();
	if (ActorInfo->IsNetAuthority())
	{
		UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
		UStatusEffectsComponent_AF* Own = Frida->GetStatusEffects();

		// What she will hold: of each effect the strongest tier found, one lower.
		TMap<EStatusEffect_AF, int32> HeldTiers;
		int32 EffectsTaken = 0;
		for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It; ++It)
		{
			UStatusEffectsComponent_AF* Status = It->GetStatusEffects();
			if (!Status || !It->IsAlive() || FVector::Dist2D(It->GetActorLocation(), Frida->GetActorLocation()) > TakeRadius)
			{
				continue;
			}
			for (const EStatusEffect_AF Effect : UStatusEffectsComponent_AF::GetHandledEffects())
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
		for (const TPair<EStatusEffect_AF, int32>& Pair : HeldTiers)
		{
			if (Own && Pair.Value > 0)
			{
				Own->HoldEffect(Pair.Key, Pair.Value);
				Held.Add(Pair.Key);
			}
		}
		if (AbilitySystem)
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateLivingFilter), HoldSeconds, true);
			AbilitySystem->ChangeResource(static_cast<float>(EffectsTaken));
		}
		AFridaPulse_AF::Play(Frida, Frida->GetActorLocation(), TakeRadius);
	}
	UAbilityTask_WaitDelay* HoldTask = UAbilityTask_WaitDelay::WaitDelay(this, HoldSeconds);
	HoldTask->OnFinish.AddDynamic(this, &UAbilityFridaFilter_AF::OnReleased);
	HoldTask->ReadyForActivation();
}

void UAbilityFridaFilter_AF::OnReleased()
{
	AHeroCharacter_AF* Frida = Cast<AHeroCharacter_AF>(GetAvatarActorFromActorInfo());
	if (Frida && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		if (UStatusEffectsComponent_AF* Own = Frida->GetStatusEffects())
		{
			for (const EStatusEffect_AF Effect : Held)
			{
				Own->ClearEffect(Effect);
			}
		}
		FHitParameters_AF Hit;
		Hit.Damage = FMath::Min(DamagePerTier * TiersTaken, MaxDamage);
		Hit.PostureDamage = FMath::Min(PosturePerTier * TiersTaken, MaxPosture);
		Hit.DamageType = GameplayTags_AF::DamageTypeWeapon;
		for (AActor* Enemy : FindTargetsAround(WaveRadius, 10))
		{
			ApplyHitToTarget(Enemy, Hit);
		}
		AFridaPulse_AF::Play(Frida, Frida->GetActorLocation(), WaveRadius);
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Z - Sanctuary of the Last Bell
// ------------------------------------------------------------------------------------------------

UAbilityFridaLastBell_AF::UAbilityFridaLastBell_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "FridaLastBell", "Sanctuary of the Last Bell");
	HudIcon = TEXT("LastBell");
	Duration = 10.0f;
	AwakenedTag = GameplayTags_AF::StateAwakeningLastBell;
}

void UAbilityFridaLastBell_AF::OnAwaken()
{
	if (ACharacterBase_AF* Frida = GetELCharacter())
	{
		const FVector Feet = Frida->GetActorLocation() - FVector(0.0f, 0.0f, Frida->GetSimpleCollisionHalfHeight());
		AFridaCircle_AF::Lay(Frida, Feet, SanctuaryRadius, Duration, true);
	}
}
