#include "Heroes/Zart/ZartAbilities_AF.h"

#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/CharacterBase_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "World/StatusZone_AF.h"
#include "World/ZartGear_AF.h"

// ------------------------------------------------------------------------------------------------
// Nori
// ------------------------------------------------------------------------------------------------

UAbilityZartNori_AF::UAbilityZartNori_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartNori", "Nori");
	HudIcon = TEXT("Nori");

	Steps.Reset();
	FMeleeStep_AF First;
	First.Hit.Damage = 11.0f;
	First.Hit.PostureDamage = 9.0f;
	First.Hit.DamageType = GameplayTags_AF::DamageTypeWeapon;
	First.Range = 780.0f;
	First.Radius = 220.0f;
	First.HitArc = 50.0f;
	First.ActiveTime = 0.0f;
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

void UAbilityZartNori_AF::OnStrikeImpact(const FMeleeStep_AF& Step)
{
	if (!CurrentActorInfo || !CurrentActorInfo->IsNetAuthority() || GetCurrentStep() != 2)
	{
		return;
	}
	for (AActor* Target : FindTargetsInArc(Step.Range, Step.HitArc, 0.0f, Step.HeightReach, Step.MaxTargets))
	{
		if (UAbilitySystemComponent_AF* TargetSystem = Cast<UAbilitySystemComponent_AF>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target)))
		{
			TargetSystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateStabilized), StabilizeSeconds, true);
		}
	}
}

// ------------------------------------------------------------------------------------------------
// Slam
// ------------------------------------------------------------------------------------------------

UAbilityZartSlam_AF::UAbilityZartSlam_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartSlam", "Slam");
	HudIcon = TEXT("NoriSlam");
	Strike.Hit.Damage = 18.0f;
	Strike.Hit.PostureDamage = 40.0f;
	Strike.Range = 600.0f;
	Strike.HitArc = 360.0f;
	Strike.MaxTargets = 6;
	Strike.WindupTime = 0.5f;
	Strike.RecoveryTime = 0.5f;
	EmpowerResourceCost = 0.0f;
	CooldownDuration = 10.0f;
	CooldownTag = GameplayTags_AF::CooldownHeavy;
}

void UAbilityZartSlam_AF::OnStrikeImpact(const FMeleeStep_AF& Step)
{
	const ACharacterBase_AF* Zart = GetELCharacter();
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	if (!Zart || !AbilitySystem || !CurrentActorInfo || !CurrentActorInfo->IsNetAuthority())
	{
		return;
	}
	static const EStatusEffect_AF Effects[] = { EStatusEffect_AF::Burning, EStatusEffect_AF::Poison, EStatusEffect_AF::Weakening,
		EStatusEffect_AF::Bleeding, EStatusEffect_AF::Shock, EStatusEffect_AF::Distortion };

	int32 Cleansed = 0;
	for (TActorIterator<AHeroCharacter_AF> It(Zart->GetWorld()); It; ++It)
	{
		UStatusEffectsComponent_AF* Status = It->GetStatusEffects();
		if (!Status || !It->IsAlive() || FVector::Dist2D(It->GetActorLocation(), Zart->GetActorLocation()) > CleanseRadius)
		{
			continue;
		}
		for (const EStatusEffect_AF Effect : Effects)
		{
			if (Status->GetEffectTier(Effect) > 0)
			{
				Status->ClearEffect(Effect);
				++Cleansed;
			}
		}
	}
	if (Cleansed > 0)
	{
		AbilitySystem->ChangeResource(static_cast<float>(Cleansed));
	}
}

UAbilityZartGuard_AF::UAbilityZartGuard_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartGuard", "Guard");
	HudIcon = TEXT("Shield");
}

// ------------------------------------------------------------------------------------------------
// Dodge
// ------------------------------------------------------------------------------------------------

UAbilityZartDodge_AF::UAbilityZartDodge_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartDodge", "Step Between Errors");
	DodgeStyle = EDodgeStyle_AF::Blink;
	DodgeDistance = 1400.0f;
	DodgeDuration = 0.18f;
	CooldownDuration = 4.5f;
}

void UAbilityZartDodge_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	const ACharacterBase_AF* Zart = GetELCharacter();
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	if (!Zart || !IsActive() || !ActorInfo->IsNetAuthority())
	{
		return;
	}

	// Where the dodge goes (the same rule as the dodge itself): does it cross the edge of a seal or of a hazard zone?
	FVector Direction = Zart->GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		Direction = -Zart->GetActorForwardVector().GetSafeNormal2D();
	}
	const FVector Start = Zart->GetActorLocation() - FVector(0.0f, 0.0f, Zart->GetSimpleCollisionHalfHeight());
	const FVector End = Start + Direction * DodgeDistance;
	bool bCrosses = AZartSeal_AF::IsInsideSeal(GetWorld(), Start) != AZartSeal_AF::IsInsideSeal(GetWorld(), End);
	for (TActorIterator<AStatusZone_AF> It(GetWorld()); It && !bCrosses; ++It)
	{
		bCrosses = !It->bDrains && It->IsInside(Start) != It->IsInside(End);
	}
	if (bCrosses)
	{
		if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateErrorStep), ShieldSeconds, true);
		}
	}
}

// ------------------------------------------------------------------------------------------------
// Stability
// ------------------------------------------------------------------------------------------------

UAbilityZartStability_AF::UAbilityZartStability_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartStability", "Stability");
	ActivationPolicy = EAbilityActivationPolicy_AF::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// A passive keeps listening whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UAbilityZartStability_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Hits = 0;
	UAbilityTask_WaitGameplayEvent* HitTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, GameplayTags_AF::EventHitConfirmed, nullptr, false, true);
	HitTask->EventReceived.AddDynamic(this, &UAbilityZartStability_AF::OnHitConfirmed);
	HitTask->ReadyForActivation();
}

void UAbilityZartStability_AF::OnHitConfirmed(FGameplayEventData Payload)
{
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	if (AbilitySystem && Payload.EventMagnitude > 0.0f && ++Hits >= HitsPerCharge)
	{
		Hits = 0;
		AbilitySystem->ChangeResource(1.0f);
	}
}
