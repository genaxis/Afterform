#include "Heroes/Lancer/ELLancerAbilities.h"

#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterBase.h"
#include "Core/ELGameplayTags.h"
#include "Engine/World.h"
#include "World/ELLancerLine.h"

void ELLancerRules::LeaveTrail(const UELGameplayAbility& Ability, AActor* Lancer, const FELMeleeStep& Step)
{
	const AELCharacterBase* Character = Cast<AELCharacterBase>(Lancer);
	const FGameplayAbilityActorInfo* ActorInfo = Ability.GetCurrentActorInfo();
	if (!Character || !ActorInfo || !ActorInfo->IsNetAuthority() || !Character->HasGameplayTag(ELGameplayTags::StateAwakeningSkyPierce))
	{
		return;
	}
	// A trail along the thrust, on the ground, from the hero's feet to the tip.
	const FVector Feet = Character->GetActorLocation() - FVector(0.0f, 0.0f, Character->GetSimpleCollisionHalfHeight());
	const FTransform Transform(FRotator(0.0f, Character->GetActorRotation().Yaw, 0.0f), Feet);
	if (AELLancerLine* Trail = Character->GetWorld()->SpawnActorDeferred<AELLancerLine>(AELLancerLine::StaticClass(), Transform, Lancer, Cast<APawn>(Lancer)))
	{
		Trail->Mode = EELLancerLineMode::Trail;
		Trail->Length = Step.Range;
		Trail->Width = 70.0f;
		Trail->Duration = 1.6f;
		Trail->FinishSpawning(Transform);
	}
}

UELAbilityLancerThrusts::UELAbilityLancerThrusts()
{
	DisplayName = NSLOCTEXT("Afterform", "LancerThrusts", "Raito");
	HudIcon = TEXT("Spear");

	Steps.Reset();

	// Raito reaches 9.5 m but only in a narrow line: two quick thrusts, a third that goes through.
	FELMeleeStep First;
	First.Hit.Damage = 11.0f;
	First.Hit.PostureDamage = 6.0f;
	First.Hit.DamageType = ELGameplayTags::DamageTypeWeapon;
	First.Range = 950.0f;
	First.Radius = 200.0f;
	First.HitArc = 36.0f;
	First.ActiveTime = 0.0f;
	First.MaxTargets = 2;
	First.WindupTime = 0.18f;
	First.RecoveryTime = 0.26f;
	First.SwingArc = 20.0f;
	Steps.Add(First);

	FELMeleeStep Second = First;
	Second.Hit.Damage = 12.0f;
	Second.Hit.PostureDamage = 7.0f;
	Second.SwingArc = -20.0f;
	Steps.Add(Second);

	FELMeleeStep Third = First;
	Third.Hit.Damage = 18.0f;
	Third.Hit.PostureDamage = 14.0f;
	Third.HitArc = 44.0f;
	Third.MaxTargets = 3;
	Third.WindupTime = 0.3f;
	Third.RecoveryTime = 0.45f;
	Third.SwingArc = 30.0f;
	Steps.Add(Third);
}

void UELAbilityLancerThrusts::OnStrikeImpact(const FELMeleeStep& Step)
{
	ELLancerRules::LeaveTrail(*this, GetAvatarActorFromActorInfo(), Step);
}

UELAbilityLancerPierce::UELAbilityLancerPierce()
{
	DisplayName = NSLOCTEXT("Afterform", "LancerPierce", "Piercing Thrust");
	HudIcon = TEXT("SpearHeavy");
	Strike.Hit.Damage = 30.0f;
	Strike.Hit.PostureDamage = 40.0f;
	Strike.Range = 1100.0f;
	Strike.HitArc = 30.0f;
	Strike.MaxTargets = 3;
	Strike.WindupTime = 0.5f;
	Strike.RecoveryTime = 0.55f;
	EmpowerResourceCost = 0.0f;
}

void UELAbilityLancerPierce::OnStrikeImpact(const FELMeleeStep& Step)
{
	ELLancerRules::LeaveTrail(*this, GetAvatarActorFromActorInfo(), Step);
}

UELAbilityLancerBrace::UELAbilityLancerBrace()
{
	DisplayName = NSLOCTEXT("Afterform", "LancerBrace", "Brace");
	HudIcon = TEXT("Shield");
	PerfectBlockWindow = 0.22f;
	PerfectBlockCounterPosture = 30.0f;
}

UELAbilityLancerImpulse::UELAbilityLancerImpulse()
{
	DisplayName = NSLOCTEXT("Afterform", "LancerImpulse", "Impulse");
	ActivationPolicy = EELAbilityActivationPolicy::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// A passive keeps listening whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UELAbilityLancerImpulse::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilityTask_WaitGameplayEvent* HitTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ELGameplayTags::EventHitConfirmed, nullptr, false, true);
	HitTask->EventReceived.AddDynamic(this, &UELAbilityLancerImpulse::OnHitConfirmed);
	HitTask->ReadyForActivation();

	UAbilityTask_WaitGameplayEvent* BlockTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ELGameplayTags::EventPerfectBlock, nullptr, false, true);
	BlockTask->EventReceived.AddDynamic(this, &UELAbilityLancerImpulse::OnPerfectBlock);
	BlockTask->ReadyForActivation();
}

void UELAbilityLancerImpulse::OnHitConfirmed(FGameplayEventData Payload)
{
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	const AActor* Lancer = GetAvatarActorFromActorInfo();
	const AActor* Target = Payload.Target.Get();
	// A blocked or evaded hit did not land: no reward.
	if (!AbilitySystem || !Lancer || !Target || Payload.EventMagnitude <= 0.0f)
	{
		return;
	}
	// Distance from Lancer to the enemy's body: the tip of the spear is far from the hand.
	const float Gap = FVector::Dist2D(Lancer->GetActorLocation(), Target->GetActorLocation()) - Target->GetSimpleCollisionRadius();
	AbilitySystem->ChangeResource(Gap >= TipDistance ? PerTipHit : PerCloseHit);
}

void UELAbilityLancerImpulse::OnPerfectBlock(FGameplayEventData Payload)
{
	if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
	{
		AbilitySystem->ChangeResource(PerPerfectBlock);
	}
}
