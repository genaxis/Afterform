#include "Heroes/Umas/UmasAbilities_AF.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Core/GameplayTags_AF.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Heroes/Umas/UmasCharacter_AF.h"
#include "World/UmasGear_AF.h"

namespace UmasAbilityHelpers_AF
{
	/** Umas's Breath now. */
	static float GetBreath(const UAbilitySystemComponent* AbilitySystem)
	{
		bool bFound = false;
		const float Breath = AbilitySystem ? AbilitySystem->GetGameplayAttributeValue(UResourceSet_AF::GetResourceAttribute(), bFound) : 0.0f;
		return bFound ? Breath : 0.0f;
	}
}

// ------------------------------------------------------------------------------------------------
// Lefo
// ------------------------------------------------------------------------------------------------

UAbilityUmasShot_AF::UAbilityUmasShot_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "UmasShot", "Lefo");
	HudIcon = TEXT("Rifle");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilityAttackLight));

	// The barrel is long: the shot leaves it far ahead of the body. The arc 0 kick is the rifle's recoil.
	MuzzleOffset = FVector(300.0f, 40.0f, 160.0f);
	KickArc = 0.0f;
	Interval = 0.9f;
	Shot.Hit.Damage = 22.0f;
	Shot.Hit.PostureDamage = 14.0f;
	Shot.Hit.DamageType = GameplayTags_AF::DamageTypeProjectile;
	Shot.Speed = 32000.0f;
	Shot.Radius = 26.0f;
	Shot.Range = 20000.0f;
	Shot.VisualLength = 500.0f;
	Shot.Color = FLinearColor(0.85f, 0.95f, 1.0f);
}

void UAbilityUmasShot_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// Decided before the shot spends anything, so the recoil knows it too.
	bPrecision = OwnerHasTag(GameplayTags_AF::StateAiming) && UmasAbilityHelpers_AF::GetBreath(GetELAbilitySystem()) >= PrecisionBreath;
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
}

void UAbilityUmasShot_AF::ModifyShot(FShotParameters_AF& InOutShot)
{
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	AUmasCharacter_AF* Umas = Cast<AUmasCharacter_AF>(GetAvatarActorFromActorInfo());
	if (!AbilitySystem || !Umas)
	{
		return;
	}
	float Scale = 1.0f;
	if (!OwnerHasTag(GameplayTags_AF::StateAiming))
	{
		Scale *= 0.5f;
	}
	if (Umas->ConsumeFirstBreath())
	{
		Scale *= 1.3f;
	}
	if (OwnerHasTag(GameplayTags_AF::StatePositioned))
	{
		Scale *= 1.3f;
	}
	const bool bOneLine = OwnerHasTag(GameplayTags_AF::StateAwakeningOneLine);
	if (bOneLine)
	{
		InOutShot.MaxTargets = 4;
	}
	if (bPrecision)
	{
		// All the held Breath goes into the shot: 50 Breath = x2, 100 = x3. In One Line it costs half.
		const float Breath = UmasAbilityHelpers_AF::GetBreath(AbilitySystem);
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
	AbilitySystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(GameplayTags_AF::StateUnseen));
}

float UAbilityUmasShot_AF::GetInterval() const
{
	return OwnerHasTag(GameplayTags_AF::StatePositioned) ? Interval * 0.8f : Interval;
}

UAbilityUmasAim_AF::UAbilityUmasAim_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "UmasAim", "Scope");
	// Umas does not mark by looking; Exima does that.
	MarkAimTime = 1000.0f;
}

UAbilityUmasButt_AF::UAbilityUmasButt_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "UmasButt", "Rifle Butt");
	HudIcon = TEXT("RifleButt");
}

// ------------------------------------------------------------------------------------------------
// Breath
// ------------------------------------------------------------------------------------------------

UAbilityUmasBreath_AF::UAbilityUmasBreath_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "UmasBreath", "Breath");
	ActivationPolicy = EAbilityActivationPolicy_AF::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// A passive keeps working whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UAbilityUmasBreath_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilityTask_WaitGameplayEvent* HitTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, GameplayTags_AF::EventHitConfirmed, nullptr, false, true);
	HitTask->EventReceived.AddDynamic(this, &UAbilityUmasBreath_AF::OnHitConfirmed);
	HitTask->ReadyForActivation();
	OnStep();
}

void UAbilityUmasBreath_AF::OnStep()
{
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	AUmasCharacter_AF* Umas = Cast<AUmasCharacter_AF>(GetAvatarActorFromActorInfo());
	if (AbilitySystem && Umas)
	{
		// Settled by the kit: the tag is renewed while he stays near it.
		const AUmasKit_AF* Kit = AUmasKit_AF::FindKitOf(Umas);
		const bool bByKit = Kit && FVector::Dist2D(Kit->GetActorLocation(), Umas->GetActorLocation()) <= AUmasKit_AF::KitRadius;
		if (bByKit)
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StatePositioned), StepSeconds * 3.0f, true);
		}

		const bool bMoved = Umas->GetVelocity().Size2D() > 40.0f || Umas->GetCharacterMovement()->IsFalling();
		Umas->NoteStillness(StepSeconds, bMoved);
		if (bMoved)
		{
			if (!OwnerHasTag(GameplayTags_AF::StateAwakeningOneLine))
			{
				AbilitySystem->ChangeResource(-LossPerSecond * StepSeconds);
			}
		}
		else if (Umas->GetStillTime() >= 0.5f)
		{
			const float Rate = (OwnerHasTag(GameplayTags_AF::StateAiming) ? 2.0f : 1.0f) * (bByKit ? 2.0f : 1.0f);
			AbilitySystem->ChangeResource(GainPerSecond * Rate * StepSeconds);
		}
	}
	UAbilityTask_WaitDelay* StepTask = UAbilityTask_WaitDelay::WaitDelay(this, StepSeconds);
	StepTask->OnFinish.AddDynamic(this, &UAbilityUmasBreath_AF::OnStep);
	StepTask->ReadyForActivation();
}

void UAbilityUmasBreath_AF::OnHitConfirmed(FGameplayEventData Payload)
{
	// Final Exhale: a precision shot that kills gives half its Breath back.
	const ACharacterBase_AF* Target = Cast<ACharacterBase_AF>(Payload.Target.Get());
	AUmasCharacter_AF* Umas = Cast<AUmasCharacter_AF>(GetAvatarActorFromActorInfo());
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	if (Target && Umas && AbilitySystem && !Target->IsAlive())
	{
		AbilitySystem->ChangeResource(Umas->ConsumeFinalExhale());
	}
}
