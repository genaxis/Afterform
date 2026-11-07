#include "Heroes/Zart/ELZartAbilities.h"

#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/ELCharacterBase.h"
#include "Characters/ELHeroCharacter.h"
#include "Characters/ELStatusEffectsComponent.h"
#include "Core/ELGameplayTags.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "World/ELStatusZone.h"
#include "World/ELZartGear.h"

// ------------------------------------------------------------------------------------------------
// Nori
// ------------------------------------------------------------------------------------------------

UELAbilityZartNori::UELAbilityZartNori()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartNori", "Nori");
	HudIcon = TEXT("Nori");

	Steps.Reset();
	FELMeleeStep First;
	First.Hit.Damage = 11.0f;
	First.Hit.PostureDamage = 9.0f;
	First.Hit.DamageType = ELGameplayTags::DamageTypeWeapon;
	First.Range = 780.0f;
	First.Radius = 220.0f;
	First.HitArc = 50.0f;
	First.ActiveTime = 0.0f;
	First.MaxTargets = 3;
	First.WindupTime = 0.22f;
	First.RecoveryTime = 0.3f;
	First.SwingArc = 20.0f;
	Steps.Add(First);

	FELMeleeStep Second = First;
	Second.Hit.Damage = 12.0f;
	Second.SwingArc = -20.0f;
	Steps.Add(Second);

	FELMeleeStep Third = First;
	Third.Hit.Damage = 17.0f;
	Third.Hit.PostureDamage = 16.0f;
	Third.HitArc = 70.0f;
	Third.WindupTime = 0.32f;
	Third.RecoveryTime = 0.45f;
	Third.SwingArc = 30.0f;
	Steps.Add(Third);
}

void UELAbilityZartNori::OnStrikeImpact(const FELMeleeStep& Step)
{
	if (!CurrentActorInfo || !CurrentActorInfo->IsNetAuthority() || GetCurrentStep() != 2)
	{
		return;
	}
	for (AActor* Target : FindTargetsInArc(Step.Range, Step.HitArc, 0.0f, Step.HeightReach, Step.MaxTargets))
	{
		if (UELAbilitySystemComponent* TargetSystem = Cast<UELAbilitySystemComponent>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target)))
		{
			TargetSystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateStabilized), StabilizeSeconds, true);
		}
	}
}

// ------------------------------------------------------------------------------------------------
// Slam
// ------------------------------------------------------------------------------------------------

UELAbilityZartSlam::UELAbilityZartSlam()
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
	CooldownTag = ELGameplayTags::CooldownHeavy;
}

void UELAbilityZartSlam::OnStrikeImpact(const FELMeleeStep& Step)
{
	const AELCharacterBase* Zart = GetELCharacter();
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	if (!Zart || !AbilitySystem || !CurrentActorInfo || !CurrentActorInfo->IsNetAuthority())
	{
		return;
	}
	static const EELStatusEffect Effects[] = { EELStatusEffect::Burning, EELStatusEffect::Poison, EELStatusEffect::Weakening,
		EELStatusEffect::Bleeding, EELStatusEffect::Shock, EELStatusEffect::Distortion };

	int32 Cleansed = 0;
	for (TActorIterator<AELHeroCharacter> It(Zart->GetWorld()); It; ++It)
	{
		UELStatusEffectsComponent* Status = It->GetStatusEffects();
		if (!Status || !It->IsAlive() || FVector::Dist2D(It->GetActorLocation(), Zart->GetActorLocation()) > CleanseRadius)
		{
			continue;
		}
		for (const EELStatusEffect Effect : Effects)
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

UELAbilityZartGuard::UELAbilityZartGuard()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartGuard", "Guard");
	HudIcon = TEXT("Shield");
}

// ------------------------------------------------------------------------------------------------
// Dodge
// ------------------------------------------------------------------------------------------------

UELAbilityZartDodge::UELAbilityZartDodge()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartDodge", "Step Between Errors");
	DodgeStyle = EELDodgeStyle::Blink;
	DodgeDistance = 1400.0f;
	DodgeDuration = 0.18f;
	CooldownDuration = 4.5f;
}

void UELAbilityZartDodge::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	const AELCharacterBase* Zart = GetELCharacter();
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
	bool bCrosses = AELZartSeal::IsInsideSeal(GetWorld(), Start) != AELZartSeal::IsInsideSeal(GetWorld(), End);
	for (TActorIterator<AELStatusZone> It(GetWorld()); It && !bCrosses; ++It)
	{
		bCrosses = !It->bDrains && It->IsInside(Start) != It->IsInside(End);
	}
	if (bCrosses)
	{
		if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateErrorStep), ShieldSeconds, true);
		}
	}
}

// ------------------------------------------------------------------------------------------------
// Stability
// ------------------------------------------------------------------------------------------------

UELAbilityZartStability::UELAbilityZartStability()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartStability", "Stability");
	ActivationPolicy = EELAbilityActivationPolicy::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// A passive keeps listening whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UELAbilityZartStability::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Hits = 0;
	UAbilityTask_WaitGameplayEvent* HitTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ELGameplayTags::EventHitConfirmed, nullptr, false, true);
	HitTask->EventReceived.AddDynamic(this, &UELAbilityZartStability::OnHitConfirmed);
	HitTask->ReadyForActivation();
}

void UELAbilityZartStability::OnHitConfirmed(FGameplayEventData Payload)
{
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	if (AbilitySystem && Payload.EventMagnitude > 0.0f && ++Hits >= HitsPerCharge)
	{
		Hits = 0;
		AbilitySystem->ChangeResource(1.0f);
	}
}
