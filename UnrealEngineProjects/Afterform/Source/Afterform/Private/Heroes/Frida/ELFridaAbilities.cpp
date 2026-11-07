#include "Heroes/Frida/ELFridaAbilities.h"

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
#include "World/ELFridaGear.h"

// ------------------------------------------------------------------------------------------------
// Oriss
// ------------------------------------------------------------------------------------------------

UELAbilityFridaOriss::UELAbilityFridaOriss()
{
	DisplayName = NSLOCTEXT("Afterform", "FridaOriss", "Oriss");
	HudIcon = TEXT("Oriss");

	WaveHit.Damage = 6.0f;
	WaveHit.PostureDamage = 0.0f;
	WaveHit.DamageType = ELGameplayTags::DamageTypeWeapon;

	Steps.Reset();
	FELMeleeStep First;
	First.Hit.Damage = 10.0f;
	First.Hit.PostureDamage = 8.0f;
	First.Hit.DamageType = ELGameplayTags::DamageTypeWeapon;
	First.Range = 750.0f;
	First.Radius = 240.0f;
	First.HitArc = 120.0f;
	First.ActiveTime = 0.08f;
	First.MaxTargets = 3;
	First.WindupTime = 0.22f;
	First.RecoveryTime = 0.3f;
	First.SwingArc = 90.0f;
	Steps.Add(First);

	FELMeleeStep Second = First;
	Second.Hit.Damage = 11.0f;
	Second.SwingArc = -90.0f;
	Steps.Add(Second);

	FELMeleeStep Third = First;
	Third.Hit.Damage = 16.0f;
	Third.Hit.PostureDamage = 14.0f;
	Third.WindupTime = 0.3f;
	Third.RecoveryTime = 0.45f;
	Third.SwingArc = 160.0f;
	Steps.Add(Third);
}

void UELAbilityFridaOriss::OnStrikeImpact(const FELMeleeStep& Step)
{
	AELCharacterBase* Frida = GetELCharacter();
	if (!Frida || !CurrentActorInfo || !CurrentActorInfo->IsNetAuthority() || GetCurrentStep() != 2)
	{
		return;
	}
	const FVector Start = Frida->GetActorLocation();
	const FVector Direction = Frida->GetActorForwardVector().GetSafeNormal2D();
	StrikeAlongLine(Start, Direction, WaveLength, WaveWidth, 5, WaveHit);

	// The wave lies on the heroes it passes as well.
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		const FVector ToHero = It->GetActorLocation() - Start;
		const float Along = FVector::DotProduct(ToHero, Direction);
		const float Side = (ToHero - Direction * Along).Size2D();
		UELStatusEffectsComponent* Status = It->GetStatusEffects();
		if (Status && It->IsAlive() && Along >= -200.0f && Along <= WaveLength && Side <= WaveWidth + It->GetSimpleCollisionRadius())
		{
			Status->ReduceAllBuildup(WaveCleansing);
		}
	}
	AELFridaPulse::Play(Frida, Start + Direction * WaveLength * 0.5f, WaveLength * 0.5f);
}

// ------------------------------------------------------------------------------------------------
// Ashen Mark
// ------------------------------------------------------------------------------------------------

UELAbilityFridaMark::UELAbilityFridaMark()
{
	DisplayName = NSLOCTEXT("Afterform", "FridaMark", "Ashen Mark");
	HudIcon = TEXT("AshenMark");
	Strike.Hit.Damage = 20.0f;
	Strike.Hit.PostureDamage = 25.0f;
	Strike.Range = 750.0f;
	Strike.HitArc = 90.0f;
	Strike.MaxTargets = 1;
	Strike.WindupTime = 0.5f;
	Strike.RecoveryTime = 0.45f;
	EmpowerResourceCost = 0.0f;
	CooldownDuration = 8.0f;
	CooldownTag = ELGameplayTags::CooldownHeavy;
}

void UELAbilityFridaMark::OnStrikeImpact(const FELMeleeStep& Step)
{
	if (!CurrentActorInfo || !CurrentActorInfo->IsNetAuthority())
	{
		return;
	}
	for (AActor* Target : FindTargetsInArc(Step.Range, Step.HitArc, 0.0f, Step.HeightReach, Step.MaxTargets))
	{
		if (UELAbilitySystemComponent* TargetSystem = Cast<UELAbilitySystemComponent>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target)))
		{
			TargetSystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateAshenMark), MarkSeconds, true);
		}
	}
}

UELAbilityFridaGuard::UELAbilityFridaGuard()
{
	DisplayName = NSLOCTEXT("Afterform", "FridaGuard", "Vela");
	HudIcon = TEXT("PrayerVeil");
	ActivationOwnedTags.AddTag(ELGameplayTags::StateVeilGuard);
}

// ------------------------------------------------------------------------------------------------
// Lamp Step
// ------------------------------------------------------------------------------------------------

UELAbilityFridaDodge::UELAbilityFridaDodge()
{
	DisplayName = NSLOCTEXT("Afterform", "FridaDodge", "Lamp Step");
	DodgeStyle = EELDodgeStyle::Glide;
	DodgeDistance = 1900.0f;
	DodgeDuration = 0.5f;
	DodgeHeight = 220.0f;
	CooldownDuration = 5.0f;
}

void UELAbilityFridaDodge::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Frida = GetELCharacter();
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	if (!Frida || !IsActive() || !ActorInfo->IsNetAuthority())
	{
		return;
	}

	// The trail lies along the way of the dodge (the same rule as the dodge itself).
	FVector Direction = Frida->GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		Direction = -Frida->GetActorForwardVector().GetSafeNormal2D();
	}
	const FVector Feet = Frida->GetActorLocation() - FVector(0.0f, 0.0f, Frida->GetSimpleCollisionHalfHeight());
	AELFridaCircle::Lay(Frida, Feet + Direction * DodgeDistance * 0.5f, TrailRadius, TrailSeconds, false);
}

// ------------------------------------------------------------------------------------------------
// Grace
// ------------------------------------------------------------------------------------------------

UELAbilityFridaGrace::UELAbilityFridaGrace()
{
	DisplayName = NSLOCTEXT("Afterform", "FridaGrace", "Grace");
	ActivationPolicy = EELAbilityActivationPolicy::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// A passive keeps listening whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UELAbilityFridaGrace::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Hits = 0;
	UAbilityTask_WaitGameplayEvent* HitTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ELGameplayTags::EventHitConfirmed, nullptr, false, true);
	HitTask->EventReceived.AddDynamic(this, &UELAbilityFridaGrace::OnHitConfirmed);
	HitTask->ReadyForActivation();
}

void UELAbilityFridaGrace::OnHitConfirmed(FGameplayEventData Payload)
{
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	if (AbilitySystem && Payload.EventMagnitude > 0.0f && ++Hits >= HitsPerCharge)
	{
		Hits = 0;
		AbilitySystem->ChangeResource(1.0f);
	}
}
