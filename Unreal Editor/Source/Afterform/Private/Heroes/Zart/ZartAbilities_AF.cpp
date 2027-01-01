#include "Heroes/Zart/ZartAbilities_AF.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitInputRelease.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Heroes/Zart/ZartCharacter_AF.h"

UAbilityZartMusta_AF::UAbilityZartMusta_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartMusta", "Musta");
	HudIcon = TEXT("Musta");

	Steps.Reset();
	FMeleeStep_AF First;
	First.Hit.Damage = 11.0f;
	First.Hit.PostureDamage = 9.0f;
	First.Hit.DamageType = GameplayTags_AF::DamageTypeWeapon;
	First.Range = 780.0f;
	First.Radius = 220.0f;
	First.HitArc = 50.0f;
	First.MaxTargets = 3;
	First.WindupTime = 0.22f;
	First.RecoveryTime = 0.3f;
	First.SwingArc = 20.0f;
	Steps.Add(First);

	FMeleeStep_AF Second = First;
	Second.Hit.Damage = 12.0f;
	Second.SwingArc = -20.0f;
	Steps.Add(Second);

	FMeleeStep_AF Third = First;
	Third.Hit.Damage = 17.0f;
	Third.Hit.PostureDamage = 16.0f;
	Third.HitArc = 70.0f;
	Third.WindupTime = 0.32f;
	Third.RecoveryTime = 0.45f;
	Third.SwingArc = 30.0f;
	Steps.Add(Third);
}

UAbilityZartAnomaly_AF::UAbilityZartAnomaly_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartAnomaly", "Anomaly");
	HudIcon = TEXT("Anomaly");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilityAttackHeavy));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);

	Shot.Hit.Damage = 18.0f;
	Shot.Hit.PostureDamage = 20.0f;
	Shot.Hit.DamageType = GameplayTags_AF::DamageTypeProjectile;
	Shot.Speed = 7600.0f;
	Shot.Radius = 80.0f;
	Shot.Range = 12000.0f;
	Shot.Color = FLinearColor(0.8f, 0.7f, 0.35f);
	Shot.VisualLength = 120.0f;
	Shot.ResourceOnHit = 1.0f;

	EnhancedShot = Shot;
	EnhancedShot.Hit.Damage = 36.0f;
	EnhancedShot.Hit.PostureDamage = 40.0f;
	EnhancedShot.Radius = 180.0f;
	EnhancedShot.VisualLength = 260.0f;
	EnhancedShot.ResourceOnHit = 0.0f;
}

FText UAbilityZartAnomaly_AF::GetFailureHint() const
{
	return NSLOCTEXT("Afterform", "ZartNoAnomalyCharges", "No anomaly charges");
}

void UAbilityZartAnomaly_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AZartCharacter_AF* Zart = Cast<AZartCharacter_AF>(GetELCharacter());
	if (!Zart || Zart->GetAnomalyCharges() <= 0 || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	FaceAimDirection();
	bool bEnhanced = false;
	if (ActorInfo->IsNetAuthority())
	{
		bEnhanced = Zart->TakeEnhancedAnomaly();
		Zart->SpendAnomalyCharge();
	}
	else
	{
		bEnhanced = Zart->GetAnomalyCharges() > 0 && Zart->IsEnhanceHeld();
	}
	FireShot(bEnhanced ? EnhancedShot : Shot);
	PlayReleaseCosmetic(0.3f);
	UAbilityTask_WaitDelay* RecoveryTask = UAbilityTask_WaitDelay::WaitDelay(this, RecoveryTime);
	RecoveryTask->OnFinish.AddDynamic(this, &UAbilityZartAnomaly_AF::OnRecovered);
	RecoveryTask->ReadyForActivation();
}

void UAbilityZartAnomaly_AF::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

UAbilityZartGuard_AF::UAbilityZartGuard_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartGuard", "Guard");
	HudIcon = TEXT("Shield");
}

UAbilityZartEnhance_AF::UAbilityZartEnhance_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartEnhance", "Enhance");
	ActivationBlockedTags.Reset();
}

void UAbilityZartEnhance_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AZartCharacter_AF* Zart = Cast<AZartCharacter_AF>(GetELCharacter());
	if (!Zart || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	Zart->SetEnhanceHeld(true);
	UAbilityTask_WaitInputRelease* ReleaseTask = UAbilityTask_WaitInputRelease::WaitInputRelease(this, false);
	ReleaseTask->OnRelease.AddDynamic(this, &UAbilityZartEnhance_AF::OnReleased);
	ReleaseTask->ReadyForActivation();
}

void UAbilityZartEnhance_AF::OnReleased(float TimeHeld)
{
	if (AZartCharacter_AF* Zart = Cast<AZartCharacter_AF>(GetELCharacter()))
	{
		Zart->SetEnhanceHeld(false);
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
