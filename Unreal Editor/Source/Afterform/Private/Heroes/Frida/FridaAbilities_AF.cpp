#include "Heroes/Frida/FridaAbilities_AF.h"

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
#include "World/FridaGear_AF.h"

// ------------------------------------------------------------------------------------------------
// Oriss
// ------------------------------------------------------------------------------------------------

UAbilityFridaOriss_AF::UAbilityFridaOriss_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "FridaOriss", "Oriss");
	HudIcon = TEXT("Oriss");

	WaveHit.Damage = 6.0f;
	WaveHit.PostureDamage = 0.0f;
	WaveHit.DamageType = GameplayTags_AF::DamageTypeWeapon;

	Steps.Reset();
	FMeleeStep_AF First;
	First.Hit.Damage = 10.0f;
	First.Hit.PostureDamage = 8.0f;
	First.Hit.DamageType = GameplayTags_AF::DamageTypeWeapon;
	First.Range = 750.0f;
	First.Radius = 240.0f;
	First.HitArc = 120.0f;
	First.ActiveTime = 0.08f;
	First.MaxTargets = 3;
	First.WindupTime = 0.22f;
	First.RecoveryTime = 0.3f;
	First.SwingArc = 90.0f;
	Steps.Add(First);

	FMeleeStep_AF Second = First;
	Second.Hit.Damage = 11.0f;
	Second.SwingArc = -90.0f;
	Steps.Add(Second);

	FMeleeStep_AF Third = First;
	Third.Hit.Damage = 16.0f;
	Third.Hit.PostureDamage = 14.0f;
	Third.WindupTime = 0.3f;
	Third.RecoveryTime = 0.45f;
	Third.SwingArc = 160.0f;
	Steps.Add(Third);
}

void UAbilityFridaOriss_AF::OnStrikeImpact(const FMeleeStep_AF& Step)
{
	ACharacterBase_AF* Frida = GetELCharacter();
	if (!Frida || !CurrentActorInfo || !CurrentActorInfo->IsNetAuthority() || GetCurrentStep() != 2)
	{
		return;
	}
	const FVector Start = Frida->GetActorLocation();
	const FVector Direction = Frida->GetActorForwardVector().GetSafeNormal2D();
	StrikeAlongLine(Start, Direction, WaveLength, WaveWidth, 5, WaveHit);

	// The wave lies on the heroes it passes as well.
	for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It; ++It)
	{
		const FVector ToHero = It->GetActorLocation() - Start;
		const float Along = FVector::DotProduct(ToHero, Direction);
		const float Side = (ToHero - Direction * Along).Size2D();
		UStatusEffectsComponent_AF* Status = It->GetStatusEffects();
		if (Status && It->IsAlive() && Along >= -200.0f && Along <= WaveLength && Side <= WaveWidth + It->GetSimpleCollisionRadius())
		{
			Status->ReduceAllBuildup(WaveCleansing);
		}
	}
	AFridaPulse_AF::Play(Frida, Start + Direction * WaveLength * 0.5f, WaveLength * 0.5f);
}

// ------------------------------------------------------------------------------------------------
// Ashen Mark
// ------------------------------------------------------------------------------------------------

UAbilityFridaMark_AF::UAbilityFridaMark_AF()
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
	CooldownTag = GameplayTags_AF::CooldownHeavy;
}

void UAbilityFridaMark_AF::OnStrikeImpact(const FMeleeStep_AF& Step)
{
	if (!CurrentActorInfo || !CurrentActorInfo->IsNetAuthority())
	{
		return;
	}
	for (AActor* Target : FindTargetsInArc(Step.Range, Step.HitArc, 0.0f, Step.HeightReach, Step.MaxTargets))
	{
		if (UAbilitySystemComponent_AF* TargetSystem = Cast<UAbilitySystemComponent_AF>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target)))
		{
			TargetSystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateAshenMark), MarkSeconds, true);
		}
	}
}

UAbilityFridaGuard_AF::UAbilityFridaGuard_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "FridaGuard", "Vela");
	HudIcon = TEXT("PrayerVeil");
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateVeilGuard);
}

// ------------------------------------------------------------------------------------------------
// Lamp Step
// ------------------------------------------------------------------------------------------------

UAbilityFridaDodge_AF::UAbilityFridaDodge_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "FridaDodge", "Lamp Step");
	DodgeStyle = EDodgeStyle_AF::Glide;
	DodgeDistance = 1900.0f;
	DodgeDuration = 0.5f;
	DodgeHeight = 220.0f;
	CooldownDuration = 5.0f;
}

void UAbilityFridaDodge_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Frida = GetELCharacter();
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
	AFridaCircle_AF::Lay(Frida, Feet + Direction * DodgeDistance * 0.5f, TrailRadius, TrailSeconds, false);
}

// ------------------------------------------------------------------------------------------------
// Grace
// ------------------------------------------------------------------------------------------------

UAbilityFridaGrace_AF::UAbilityFridaGrace_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "FridaGrace", "Grace");
	ActivationPolicy = EAbilityActivationPolicy_AF::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// A passive keeps listening whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UAbilityFridaGrace_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Hits = 0;
	UAbilityTask_WaitGameplayEvent* HitTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, GameplayTags_AF::EventHitConfirmed, nullptr, false, true);
	HitTask->EventReceived.AddDynamic(this, &UAbilityFridaGrace_AF::OnHitConfirmed);
	HitTask->ReadyForActivation();
}

void UAbilityFridaGrace_AF::OnHitConfirmed(FGameplayEventData Payload)
{
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	if (AbilitySystem && Payload.EventMagnitude > 0.0f && ++Hits >= HitsPerCharge)
	{
		Hits = 0;
		AbilitySystem->ChangeResource(1.0f);
	}
}
