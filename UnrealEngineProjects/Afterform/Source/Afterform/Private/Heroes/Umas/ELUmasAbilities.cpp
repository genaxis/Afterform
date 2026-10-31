#include "Heroes/Umas/ELUmasAbilities.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterBase.h"
#include "Core/ELGameplayTags.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Heroes/Umas/ELUmasCharacter.h"
#include "World/ELUmasGear.h"

namespace ELUmasAbilityHelpers
{
	/** Umas's Breath now. */
	static float GetBreath(const UAbilitySystemComponent* AbilitySystem)
	{
		bool bFound = false;
		const float Breath = AbilitySystem ? AbilitySystem->GetGameplayAttributeValue(UELResourceSet::GetResourceAttribute(), bFound) : 0.0f;
		return bFound ? Breath : 0.0f;
	}
}

// ------------------------------------------------------------------------------------------------
// Lefo
// ------------------------------------------------------------------------------------------------

UELAbilityUmasShot::UELAbilityUmasShot()
{
	DisplayName = NSLOCTEXT("Afterform", "UmasShot", "Lefo");
	HudIcon = TEXT("Rifle");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilityAttackLight));

	// The barrel is long: the shot leaves it far ahead of the body. The arc 0 kick is the rifle's recoil.
	MuzzleOffset = FVector(300.0f, 40.0f, 160.0f);
	KickArc = 0.0f;
	Interval = 0.9f;
	Shot.Hit.Damage = 22.0f;
	Shot.Hit.PostureDamage = 14.0f;
	Shot.Hit.DamageType = ELGameplayTags::DamageTypeProjectile;
	Shot.Speed = 32000.0f;
	Shot.Radius = 26.0f;
	Shot.Range = 20000.0f;
	Shot.VisualLength = 500.0f;
	Shot.Color = FLinearColor(0.85f, 0.95f, 1.0f);
}

void UELAbilityUmasShot::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// Decided before the shot spends anything, so the recoil knows it too.
	bPrecision = OwnerHasTag(ELGameplayTags::StateAiming) && ELUmasAbilityHelpers::GetBreath(GetELAbilitySystem()) >= PrecisionBreath;
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
}

void UELAbilityUmasShot::ModifyShot(FELShotParameters& InOutShot)
{
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	AELUmasCharacter* Umas = Cast<AELUmasCharacter>(GetAvatarActorFromActorInfo());
	if (!AbilitySystem || !Umas)
	{
		return;
	}
	float Scale = 1.0f;
	if (!OwnerHasTag(ELGameplayTags::StateAiming))
	{
		Scale *= 0.5f;
	}
	if (Umas->ConsumeFirstBreath())
	{
		Scale *= 1.3f;
	}
	if (OwnerHasTag(ELGameplayTags::StatePositioned))
	{
		Scale *= 1.3f;
	}
	const bool bOneLine = OwnerHasTag(ELGameplayTags::StateAwakeningOneLine);
	if (bOneLine)
	{
		InOutShot.MaxTargets = 4;
	}
	if (bPrecision)
	{
		// All the held Breath goes into the shot: 50 Breath = x2, 100 = x3. In One Line it costs half.
		const float Breath = ELUmasAbilityHelpers::GetBreath(AbilitySystem);
		const float Spent = bOneLine ? Breath * 0.5f : Breath;
		AbilitySystem->ChangeResource(-Spent);
		Umas->NotePrecisionShot(Spent);
		Scale *= 1.0f + Breath / 50.0f;
		InOutShot.MaxTargets = FMath::Max(InOutShot.MaxTargets, 3);
		InOutShot.Color = FLinearColor::White;
		InOutShot.VisualLength = 900.0f;
	}
	InOutShot.Hit.Damage *= Scale;
	InOutShot.Hit.PostureDamage *= Scale;

	// A shot gives his place away: Low Profile is over.
	AbilitySystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(ELGameplayTags::StateUnseen));
}

float UELAbilityUmasShot::GetInterval() const
{
	return OwnerHasTag(ELGameplayTags::StatePositioned) ? Interval * 0.8f : Interval;
}

UELAbilityUmasAim::UELAbilityUmasAim()
{
	DisplayName = NSLOCTEXT("Afterform", "UmasAim", "Scope");
	// Umas does not mark by looking; Exima does that.
	MarkAimTime = 1000.0f;
}

UELAbilityUmasButt::UELAbilityUmasButt()
{
	DisplayName = NSLOCTEXT("Afterform", "UmasButt", "Rifle Butt");
	HudIcon = TEXT("RifleButt");
}

// ------------------------------------------------------------------------------------------------
// Breath
// ------------------------------------------------------------------------------------------------

UELAbilityUmasBreath::UELAbilityUmasBreath()
{
	DisplayName = NSLOCTEXT("Afterform", "UmasBreath", "Breath");
	ActivationPolicy = EELAbilityActivationPolicy::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// A passive keeps working whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UELAbilityUmasBreath::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilityTask_WaitGameplayEvent* HitTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ELGameplayTags::EventHitConfirmed, nullptr, false, true);
	HitTask->EventReceived.AddDynamic(this, &UELAbilityUmasBreath::OnHitConfirmed);
	HitTask->ReadyForActivation();
	OnStep();
}

void UELAbilityUmasBreath::OnStep()
{
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	AELUmasCharacter* Umas = Cast<AELUmasCharacter>(GetAvatarActorFromActorInfo());
	if (AbilitySystem && Umas)
	{
		// Settled by the kit: the tag is renewed while he stays near it.
		const AELUmasKit* Kit = AELUmasKit::FindKitOf(Umas);
		const bool bByKit = Kit && FVector::Dist2D(Kit->GetActorLocation(), Umas->GetActorLocation()) <= AELUmasKit::KitRadius;
		if (bByKit)
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StatePositioned), StepSeconds * 3.0f, true);
		}

		const bool bMoved = Umas->GetVelocity().Size2D() > 40.0f || Umas->GetCharacterMovement()->IsFalling();
		Umas->NoteStillness(StepSeconds, bMoved);
		if (bMoved)
		{
			if (!OwnerHasTag(ELGameplayTags::StateAwakeningOneLine))
			{
				AbilitySystem->ChangeResource(-LossPerSecond * StepSeconds);
			}
		}
		else if (Umas->GetStillTime() >= 0.5f)
		{
			const float Rate = (OwnerHasTag(ELGameplayTags::StateAiming) ? 2.0f : 1.0f) * (bByKit ? 2.0f : 1.0f);
			AbilitySystem->ChangeResource(GainPerSecond * Rate * StepSeconds);
		}
	}
	UAbilityTask_WaitDelay* StepTask = UAbilityTask_WaitDelay::WaitDelay(this, StepSeconds);
	StepTask->OnFinish.AddDynamic(this, &UELAbilityUmasBreath::OnStep);
	StepTask->ReadyForActivation();
}

void UELAbilityUmasBreath::OnHitConfirmed(FGameplayEventData Payload)
{
	// Final Exhale: a precision shot that kills gives half its Breath back.
	const AELCharacterBase* Target = Cast<AELCharacterBase>(Payload.Target.Get());
	AELUmasCharacter* Umas = Cast<AELUmasCharacter>(GetAvatarActorFromActorInfo());
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	if (Target && Umas && AbilitySystem && !Target->IsAlive())
	{
		AbilitySystem->ChangeResource(Umas->ConsumeFinalExhale());
	}
}
