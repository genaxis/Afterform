#include "Heroes/Lancer/LancerAbilities_AF.h"

#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/World.h"
#include "World/LancerLine_AF.h"

void LancerRules_AF::LeaveTrail(const UGameplayAbility_AF& Ability, AActor* Lancer, const FMeleeStep_AF& Step)
{
	const ACharacterBase_AF* Character = Cast<ACharacterBase_AF>(Lancer);
	const FGameplayAbilityActorInfo* ActorInfo = Ability.GetCurrentActorInfo();
	if (!Character || !ActorInfo || !ActorInfo->IsNetAuthority() || !Character->HasGameplayTag(GameplayTags_AF::StateAwakeningSkyPierce))
	{
		return;
	}
	// A trail along the thrust, on the ground, from the hero's feet to the tip.
	const FVector Feet = Character->GetActorLocation() - FVector(0.0f, 0.0f, Character->GetSimpleCollisionHalfHeight());
	const FTransform Transform(FRotator(0.0f, Character->GetActorRotation().Yaw, 0.0f), Feet);
	if (ALancerLine_AF* Trail = Character->GetWorld()->SpawnActorDeferred<ALancerLine_AF>(ALancerLine_AF::StaticClass(), Transform, Lancer, Cast<APawn>(Lancer)))
	{
		Trail->Mode = ELancerLineMode_AF::Trail;
		Trail->Length = Step.Range;
		Trail->Width = 70.0f;
		Trail->Duration = 1.6f;
		Trail->FinishSpawning(Transform);
	}
}

UAbilityLancerThrusts_AF::UAbilityLancerThrusts_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "LancerThrusts", "Raito");
	HudIcon = TEXT("Spear");

	Steps.Reset();

	// Raito reaches 9.5 m but only in a narrow line: two quick thrusts, a third that goes through.
	FMeleeStep_AF First;
	First.Hit.Damage = 11.0f;
	First.Hit.PostureDamage = 6.0f;
	First.Hit.DamageType = GameplayTags_AF::DamageTypeWeapon;
	First.Range = 950.0f;
	First.Radius = 200.0f;
	First.HitArc = 36.0f;
	First.ActiveTime = 0.0f;
	First.MaxTargets = 2;
	First.WindupTime = 0.18f;
	First.RecoveryTime = 0.26f;
	First.SwingArc = 20.0f;
	Steps.Add(First);

	FMeleeStep_AF Second = First;
	Second.Hit.Damage = 12.0f;
	Second.Hit.PostureDamage = 7.0f;
	Second.SwingArc = -20.0f;
	Steps.Add(Second);

	FMeleeStep_AF Third = First;
	Third.Hit.Damage = 18.0f;
	Third.Hit.PostureDamage = 14.0f;
	Third.HitArc = 44.0f;
	Third.MaxTargets = 3;
	Third.WindupTime = 0.3f;
	Third.RecoveryTime = 0.45f;
	Third.SwingArc = 30.0f;
	Steps.Add(Third);
}

void UAbilityLancerThrusts_AF::OnStrikeImpact(const FMeleeStep_AF& Step)
{
	LancerRules_AF::LeaveTrail(*this, GetAvatarActorFromActorInfo(), Step);
}

UAbilityLancerPierce_AF::UAbilityLancerPierce_AF()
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

void UAbilityLancerPierce_AF::OnStrikeImpact(const FMeleeStep_AF& Step)
{
	LancerRules_AF::LeaveTrail(*this, GetAvatarActorFromActorInfo(), Step);
}

UAbilityLancerBrace_AF::UAbilityLancerBrace_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "LancerBrace", "Brace");
	HudIcon = TEXT("Shield");
	PerfectBlockWindow = 0.22f;
	PerfectBlockCounterPosture = 30.0f;
}

UAbilityLancerImpulse_AF::UAbilityLancerImpulse_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "LancerImpulse", "Impulse");
	ActivationPolicy = EAbilityActivationPolicy_AF::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// A passive keeps listening whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UAbilityLancerImpulse_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilityTask_WaitGameplayEvent* HitTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, GameplayTags_AF::EventHitConfirmed, nullptr, false, true);
	HitTask->EventReceived.AddDynamic(this, &UAbilityLancerImpulse_AF::OnHitConfirmed);
	HitTask->ReadyForActivation();

	UAbilityTask_WaitGameplayEvent* BlockTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, GameplayTags_AF::EventPerfectBlock, nullptr, false, true);
	BlockTask->EventReceived.AddDynamic(this, &UAbilityLancerImpulse_AF::OnPerfectBlock);
	BlockTask->ReadyForActivation();
}

void UAbilityLancerImpulse_AF::OnHitConfirmed(FGameplayEventData Payload)
{
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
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

void UAbilityLancerImpulse_AF::OnPerfectBlock(FGameplayEventData Payload)
{
	if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
	{
		AbilitySystem->ChangeResource(PerPerfectBlock);
	}
}
