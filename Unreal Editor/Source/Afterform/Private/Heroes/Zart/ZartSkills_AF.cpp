#include "Heroes/Zart/ZartSkills_AF.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Components/SceneComponent.h"
#include "Core/GameplayTags_AF.h"
#include "EngineUtils.h"
#include "Heroes/Zart/ZartCharacter_AF.h"

UAbilityZartRefill_AF::UAbilityZartRefill_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartRefill", "Charge Replenishment");
	HudIcon = TEXT("AnomalyRefill");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	CooldownDuration = 6.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillE;
}

void UAbilityZartRefill_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AZartCharacter_AF* Zart = Cast<AZartCharacter_AF>(GetELCharacter());
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	const bool bEnhanced = Zart && Zart->IsEnhanceHeld();
	if (!Zart || !AbilitySystem || (bEnhanced && Zart->GetResource() < 1.0f) || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	if (ActorInfo->IsNetAuthority())
	{
		Zart->RefillAnomalyCharges();
		if (bEnhanced)
		{
			AbilitySystem->ChangeResource(-1.0f);
			Zart->PrepareEnhancedAnomaly();
		}
	}
	PlayMotionEverywhere(VoxelClips_AF::SkillRefill, 0.7f);
	UAbilityTask_WaitDelay* PoseTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.55f);
	PoseTask->OnFinish.AddDynamic(this, &UAbilityZartRefill_AF::OnFinished);
	PoseTask->ReadyForActivation();
}

void UAbilityZartRefill_AF::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

UAbilityZartSmallAnomalies_AF::UAbilityZartSmallAnomalies_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartSmallAnomalies", "Small Anomalies");
	HudIcon = TEXT("SmallAnomalies");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	CooldownDuration = 12.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillC;

	Shot.Hit.Damage = 9.0f;
	Shot.Hit.PostureDamage = 5.0f;
	Shot.Hit.DamageType = GameplayTags_AF::DamageTypeProjectile;
	Shot.Speed = 6000.0f;
	Shot.Radius = 45.0f;
	Shot.Range = 18000.0f;
	Shot.Color = FLinearColor(0.75f, 0.65f, 0.35f);
	Shot.VisualLength = 80.0f;
	Shot.MaxTargets = 1;
}

FText UAbilityZartSmallAnomalies_AF::GetFailureHint() const
{
	return NSLOCTEXT("Afterform", "ZartNoAnomalyTarget", "No enemy under the crosshair");
}

void UAbilityZartSmallAnomalies_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AZartCharacter_AF* Zart = Cast<AZartCharacter_AF>(GetELCharacter());
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	Target = FindAimedTarget(Shot.Range, 250.0f);
	bEnhanced = Zart && Zart->IsEnhanceHeld();
	if (!Zart || !AbilitySystem || !Target.IsValid() || (bEnhanced && Zart->GetResource() < 2.0f) || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	if (ActorInfo->IsNetAuthority() && bEnhanced)
	{
		AbilitySystem->ChangeResource(-2.0f);
	}
	PlayMotionEverywhere(VoxelClips_AF::SkillSmallAnomalies, 0.75f);
	UAbilityTask_WaitDelay* ReleaseTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.35f);
	ReleaseTask->OnFinish.AddDynamic(this, &UAbilityZartSmallAnomalies_AF::OnReleased);
	ReleaseTask->ReadyForActivation();
}

void UAbilityZartSmallAnomalies_AF::OnReleased()
{
	AZartCharacter_AF* Zart = Cast<AZartCharacter_AF>(GetELCharacter());
	ACharacterBase_AF* ChosenTarget = Target.Get();
	if (Zart && ChosenTarget && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		FShotParameters_AF ReturningShot = Shot;
		ReturningShot.ReturnAfterSeconds = TargetLifetime;
		ReturningShot.ReturnHealingPerDamage = HealingPerDamage * (bEnhanced ? 2.0f : 1.0f);
		const int32 Count = AnomalyCount * (bEnhanced ? 2 : 1);
		const FVector Start = Zart->GetActorLocation() + FVector(0.0f, 0.0f, Zart->GetSimpleCollisionHalfHeight() * 0.25f);
		const FVector ToTarget = (ChosenTarget->GetActorLocation() - Start).GetSafeNormal();
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Angle = Count == 1 ? 0.0f : -15.0f + 30.0f * float(Index) / float(Count - 1);
			const FVector Direction = ToTarget.RotateAngleAxis(Angle, FVector::UpVector);
			FireShotAlong(ReturningShot, Start, Direction, 0.0f, ChosenTarget->GetRootComponent());
		}
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

UAbilityZartSummon_AF::UAbilityZartSummon_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartSummonAnomalies", "Summon Anomalies");
	HudIcon = TEXT("SummonAnomalies");
	Duration = 40.0f;
	AwakenedTag = GameplayTags_AF::StateAwakeningSummonAnomalies;
}

AHeroCharacter_AF* UAbilityZartSummon_AF::FindAimedAlly() const
{
	FVector Eye;
	FRotator View;
	const ACharacterBase_AF* Zart = GetELCharacter();
	if (!Zart || !GetAimViewPoint(Eye, View))
	{
		return nullptr;
	}
	AHeroCharacter_AF* Best = nullptr;
	float BestSide = 300.0f;
	for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It; ++It)
	{
		if (*It == Zart || !It->IsAlive() || FVector::Dist(It->GetActorLocation(), Zart->GetActorLocation()) > 12000.0f)
		{
			continue;
		}
		const FVector ToHero = It->GetActorLocation() - Eye;
		const float Along = FVector::DotProduct(ToHero, View.Vector());
		const float Side = (ToHero - View.Vector() * Along).Size();
		if (Along > 0.0f && Side < BestSide)
		{
			Best = *It;
			BestSide = Side;
		}
	}
	return Best;
}

void UAbilityZartSummon_AF::OnAwaken()
{
	AZartCharacter_AF* Zart = Cast<AZartCharacter_AF>(GetELCharacter());
	AHeroCharacter_AF* TargetHero = FindAimedAlly();
	AHeroCharacter_AF* Recipient = TargetHero ? TargetHero : Zart;
	if (Recipient)
	{
		if (UAbilitySystemComponent_AF* AbilitySystem = Recipient->GetELAbilitySystem())
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateAnomalyBlessing), Duration, true);
		}
	}
}
