#include "AbilitySystem/Abilities/ELAbilityMovement.h"

#include "AbilitySystemComponent.h"
#include "Core/ELPlayerState.h"

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionMoveToForce.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Characters/ELCharacterBase.h"
#include "Characters/ELStatusEffectsComponent.h"
#include "Core/ELGameplayTags.h"
#include "GameFramework/CharacterMovementComponent.h"

UELAbilityJump::UELAbilityJump()
{
	DisplayName = NSLOCTEXT("Afterform", "AbilityJump", "Jump");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilityJump));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateAttacking);
}

bool UELAbilityJump::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const AELCharacterBase* Character = ActorInfo ? Cast<AELCharacterBase>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (!Character || !Character->CanJump() || !Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	// An obstacle to climb takes the jump button (UELAbilityMantle).
	FELMantleTarget Unused;
	return !Character->FindMantleTarget(UELAbilityMantle::MaxClimbHeight, Unused);
}

UELAbilityMantle::UELAbilityMantle()
{
	DisplayName = NSLOCTEXT("Afterform", "AbilityMantle", "Climb");
	ActivationOwnedTags.AddTag(ELGameplayTags::StateMantling);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateMantling);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityBlock);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAim);
}

bool UELAbilityMantle::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const AELCharacterBase* Character = ActorInfo ? Cast<AELCharacterBase>(ActorInfo->AvatarActor.Get()) : nullptr;
	FELMantleTarget Unused;
	return Character && Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags)
		&& Character->FindMantleTarget(MaxClimbHeight, Unused);
}

void UELAbilityMantle::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Character = Cast<AELCharacterBase>(ActorInfo->AvatarActor.Get());
	if (!Character || !Character->FindMantleTarget(MaxClimbHeight, Target) || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Face the obstacle, then rise (flying, so gravity does not fight the climb).
	// The ability switches the movement mode itself: the root motion tasks must not, because each task restores
	// the mode it saw at its start when it ends - the second task would bring "flying" back after the climb,
	// and a flying hero moves at the slow fly speed instead of jogging (bug 2026-10-28).
	Character->FaceLocation(Target.Destination);
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	UAbilityTask_ApplyRootMotionMoveToForce* UpTask = UAbilityTask_ApplyRootMotionMoveToForce::ApplyRootMotionMoveToForce(
		this, TEXT("MantleUp"), Target.Apex, ClimbDuration * 0.55f, false, MOVE_Flying, false, nullptr,
		ERootMotionFinishVelocityMode::SetVelocity, FVector::ZeroVector, 0.0f);
	UpTask->OnTimedOutAndDestinationReached.AddDynamic(this, &UELAbilityMantle::OnReachedApex);
	UpTask->OnTimedOut.AddDynamic(this, &UELAbilityMantle::OnReachedApex);
	UpTask->ReadyForActivation();
}

void UELAbilityMantle::OnReachedApex()
{
	if (!IsActive())
	{
		return;
	}
	UAbilityTask_ApplyRootMotionMoveToForce* OverTask = UAbilityTask_ApplyRootMotionMoveToForce::ApplyRootMotionMoveToForce(
		this, TEXT("MantleOver"), Target.Destination, ClimbDuration * 0.45f, false, MOVE_Flying, false, nullptr,
		ERootMotionFinishVelocityMode::SetVelocity, FVector::ZeroVector, 0.0f);
	OverTask->OnTimedOutAndDestinationReached.AddDynamic(this, &UELAbilityMantle::OnClimbFinished);
	OverTask->OnTimedOut.AddDynamic(this, &UELAbilityMantle::OnClimbFinished);
	OverTask->ReadyForActivation();
}

void UELAbilityMantle::OnClimbFinished()
{
	if (IsActive())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
}

void UELAbilityMantle::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// End the tasks first, then put the hero back on the feet (falling lets the movement find the floor at once).
	ACharacter* Character = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
	if (Character && Character->GetCharacterMovement()->MovementMode == MOVE_Flying)
	{
		Character->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	}
}

void UELAbilityJump::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (ACharacter* Character = Cast<ACharacter>(ActorInfo->AvatarActor.Get()))
	{
		Character->Jump();
	}
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

UELAbilityDodge::UELAbilityDodge()
{
	DisplayName = NSLOCTEXT("Afterform", "AbilityDodge", "Dodge");
	HudIcon = TEXT("Dodge");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilityDodge));
	ActivationOwnedTags.AddTag(ELGameplayTags::StateDodging);

	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackLight);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackHeavy);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityBlock);

	CooldownDuration = 0.75f;
	CooldownTag = ELGameplayTags::CooldownDodge;
}

void UELAbilityDodge::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacter* Character = Cast<ACharacter>(ActorInfo->AvatarActor.Get());
	if (!Character || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// A roll smothers flames: Burning drops a tier (GDD 14.13), but Burning II+ first flares up once.
	if (const AELCharacterBase* ELCharacter = Cast<AELCharacterBase>(Character))
	{
		if (ELCharacter->HasAuthority() && ELCharacter->GetStatusEffects())
		{
			ELCharacter->GetStatusEffects()->NotifyDodge();
		}
	}

	// Dodge where the player is steering; without input step backwards, away from the threat in front.
	FVector Direction = Character->GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		Direction = -Character->GetActorForwardVector().GetSafeNormal2D();
	}

	// Distortion (GDD 15.3: dash malfunctions): the dodge veers off course - always to the right first, so the client's
	// prediction and the server agree. Never into a pit (GDD 14.12): without ground where the veered dodge ends it veers
	// left instead, and without ground there either it keeps the chosen direction.
	if (const AELCharacterBase* ELCharacter = Cast<AELCharacterBase>(Character))
	{
		const float Veer = UELStatusEffectsComponent::GetDodgeVeer(ELCharacter->GetAbilitySystemComponent());
		if (Veer > 0.0f)
		{
			Direction = VeerDirection(Character, Direction, Veer);
		}
	}

	UAbilityTask_ApplyRootMotionConstantForce* DashTask = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, TEXT("Dodge"), Direction, DodgeDistance / DodgeDuration, DodgeDuration,
		false, nullptr, ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, 200.0f, false);
	DashTask->OnFinish.AddDynamic(this, &UELAbilityDodge::OnDodgeFinished);
	DashTask->ReadyForActivation();

	// Safety net in case the movement task is interrupted without finishing.
	UAbilityTask_WaitDelay* SafetyTask = UAbilityTask_WaitDelay::WaitDelay(this, DodgeDuration + 0.1f);
	SafetyTask->OnFinish.AddDynamic(this, &UELAbilityDodge::OnDodgeFinished);
	SafetyTask->ReadyForActivation();
}

FVector UELAbilityDodge::VeerDirection(const ACharacter* Character, const FVector& Direction, float Degrees) const
{
	UWorld* World = Character ? Character->GetWorld() : nullptr;
	if (!World)
	{
		return Direction;
	}

	// Only level geometry counts as ground (like the hook's edge search), looked for under the end of the dodge.
	const FVector Feet = Character->GetActorLocation() - FVector(0.0f, 0.0f, Character->GetSimpleCollisionHalfHeight());
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ELDodgeVeer), false, Character);
	auto HasGroundAlong = [&](const FVector& Along)
	{
		const FVector End = Feet + Along * DodgeDistance;
		FHitResult Hit;
		return World->LineTraceSingleByObjectType(Hit, End + FVector(0.0f, 0.0f, 300.0f), End - FVector(0.0f, 0.0f, 900.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Query);
	};

	for (const float Sign : { 1.0f, -1.0f })
	{
		const FVector Veered = Direction.RotateAngleAxis(Degrees * Sign, FVector::UpVector);
		if (HasGroundAlong(Veered))
		{
			return Veered;
		}
	}
	return Direction;
}

void UELAbilityDodge::OnDodgeFinished()
{
	OnDodgeDone();

	// The Interworld Boots: the first dodge on a map gives its cooldown back.
	const UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponentFromActorInfo();
	AELPlayerState* Player = ELArtifacts::FindOwner(AbilitySystem);
	if (Player && Player->HasAuthority() && CooldownTag.IsValid() && Player->TakeFreeDodge())
	{
		GetAbilitySystemComponentFromActorInfo()->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(CooldownTag));
	}

	if (IsActive())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
}
