#include "AbilitySystem/Abilities/ELAbilityMovement.h"

#include "AbilitySystemComponent.h"
#include "Core/ELPlayerState.h"

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionJumpForce.h"
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionMoveToForce.h"
#include "Characters/ELEnemyCharacter.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Characters/ELCharacterBase.h"
#include "Characters/ELHeroCharacter.h"
#include "Characters/ELStatusEffectsComponent.h"
#include "Curves/CurveFloat.h"
#include "GameFramework/Controller.h"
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
	if (!Character || !Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	// An obstacle to climb takes the jump button (UELAbilityMantle).
	FELMantleTarget Unused;
	if (Character->FindMantleTarget(UELAbilityMantle::MaxClimbHeight, Unused))
	{
		return false;
	}

	// A dash or a slide always jumps out; in the air a hero has one second jump, paid with stamina.
	const AELHeroCharacter* Hero = Cast<AELHeroCharacter>(Character);
	if (Hero && (Hero->HasGameplayTag(ELGameplayTags::StateDashing) || Hero->HasGameplayTag(ELGameplayTags::StateSliding)))
	{
		return true;
	}
	if (Hero && Character->GetCharacterMovement()->IsFalling())
	{
		return Hero->CanAirJump();
	}
	return Character->CanJump();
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

	ACharacter* Character = Cast<ACharacter>(ActorInfo->AvatarActor.Get());
	AELHeroCharacter* Hero = Cast<AELHeroCharacter>(Character);
	const bool bDashing = Hero && Hero->HasGameplayTag(ELGameplayTags::StateDashing);
	const bool bSliding = Hero && Hero->HasGameplayTag(ELGameplayTags::StateSliding);
	const bool bInAir = Character && Character->GetCharacterMovement()->IsFalling();
	if (!Hero || (!bDashing && !bSliding && !bInAir))
	{
		if (Character)
		{
			Character->Jump();
		}
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	// The boost is a short push of root motion (predicted like the dodge); after it the hero flies on with its speed.
	FVector Flat = Character->GetVelocity().GetSafeNormal2D();
	float Speed = Character->GetVelocity().Size2D();
	float Lift = Character->GetCharacterMovement()->JumpZVelocity;
	if (bDashing)
	{
		// Dash jump: long and flat, faster than the dash itself.
		Flat = Flat.IsNearlyZero() ? Character->GetActorForwardVector().GetSafeNormal2D() : Flat;
		Speed = DashJumpSpeed;
		Lift = DashJumpLift;
	}
	else if (bSliding)
	{
		// Slide jump: the slide's speed goes on in the air.
		Speed = FMath::Max(Speed, Hero->GetBaseMoveSpeed());
	}
	else
	{
		// Second jump: it turns toward where the player steers now, keeping the speed, and costs one stamina.
		const FVector Steer = Character->GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D();
		Flat = Steer.IsNearlyZero() ? Flat : Steer;
		Speed = FMath::Max(Speed, Hero->GetBaseMoveSpeed() * 0.6f);
		Lift = AirJumpSpeed;
		Hero->SpendAirJump();
	}
	if (bDashing || bSliding)
	{
		FGameplayTagContainer Moves;
		Moves.AddTag(ELGameplayTags::AbilityDash);
		Moves.AddTag(ELGameplayTags::AbilitySlide);
		Hero->GetAbilitySystemComponent()->CancelAbilities(&Moves, nullptr, this);
	}

	const FVector Velocity = Flat * Speed + FVector(0.0f, 0.0f, Lift);
	UAbilityTask_ApplyRootMotionConstantForce* BoostTask = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, TEXT("JumpBoost"), Velocity.GetSafeNormal(), Velocity.Size(), 0.08f,
		false, nullptr, ERootMotionFinishVelocityMode::MaintainLastRootMotionVelocity, FVector::ZeroVector, 0.0f, false);
	BoostTask->OnFinish.AddDynamic(this, &UELAbilityJump::OnBoostFinished);
	BoostTask->ReadyForActivation();
}

void UELAbilityJump::OnBoostFinished()
{
	if (IsActive())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Dash and slide (movement of 2026-11-02)
// ---------------------------------------------------------------------------------------------------------------------

UELAbilityDash::UELAbilityDash()
{
	DisplayName = NSLOCTEXT("Afterform", "AbilityDash", "Dash");
	HudIcon = TEXT("Dodge");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilityDash));
	ActivationOwnedTags.AddTag(ELGameplayTags::StateDashing);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateMantling);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDashing);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackLight);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityBlock);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilitySlide);
	CooldownDuration = 0.25f;
	CooldownTag = ELGameplayTags::CooldownDash;
}

bool UELAbilityDash::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const AELHeroCharacter* Hero = ActorInfo ? Cast<AELHeroCharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	return Hero && Hero->GetStamina() >= 1.0f && Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

void UELAbilityDash::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELHeroCharacter* Hero = Cast<AELHeroCharacter>(ActorInfo->AvatarActor.Get());
	if (!Hero || !Hero->SpendStamina(1.0f) || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Where the player steers; without input straight ahead of the camera (a dash is for going somewhere, not back).
	FVector Direction = Hero->GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D();
	if (Direction.IsNearlyZero() && Hero->GetController())
	{
		Direction = FRotator(0.0f, Hero->GetController()->GetControlRotation().Yaw, 0.0f).Vector();
	}

	// It ends at a hard sprint, so the run goes on from it; in the air the hero keeps its height while it lasts.
	UAbilityTask_ApplyRootMotionConstantForce* DashTask = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, TEXT("Dash"), Direction, Distance / Duration, Duration,
		false, nullptr, ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, Hero->GetBaseMoveSpeed() * 1.5f, false);
	DashTask->OnFinish.AddDynamic(this, &UELAbilityDash::OnDashFinished);
	DashTask->ReadyForActivation();

	// Safety net in case the movement task is interrupted without finishing.
	UAbilityTask_WaitDelay* SafetyTask = UAbilityTask_WaitDelay::WaitDelay(this, Duration + 0.1f);
	SafetyTask->OnFinish.AddDynamic(this, &UELAbilityDash::OnDashFinished);
	SafetyTask->ReadyForActivation();
}

void UELAbilityDash::OnDashFinished()
{
	if (IsActive())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
}

UELAbilitySlide::UELAbilitySlide()
{
	DisplayName = NSLOCTEXT("Afterform", "AbilitySlide", "Slide");
	HudIcon = TEXT("Roll");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySlide));
	ActivationOwnedTags.AddTag(ELGameplayTags::StateSliding);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateMantling);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDashing);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateAttacking);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityBlock);
	CooldownDuration = Cooldown;
	CooldownTag = ELGameplayTags::CooldownSlide;
}

bool UELAbilitySlide::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	// Only from a run on the ground: a slide spends speed, it does not make it.
	const AELHeroCharacter* Hero = ActorInfo ? Cast<AELHeroCharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	return Hero && Hero->GetCharacterMovement()->IsMovingOnGround() && Hero->GetVelocity().Size2D() >= Hero->GetBaseMoveSpeed() * AELHeroCharacter::MomentumStartScale * 0.75f
		&& Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

void UELAbilitySlide::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELHeroCharacter* Hero = Cast<AELHeroCharacter>(ActorInfo->AvatarActor.Get());
	if (!Hero || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// The speed falls from StartSpeedScale to EndSpeedScale of the run over the slide (a curve made once per slide).
	UCurveFloat* Fade = NewObject<UCurveFloat>(this);
	Fade->FloatCurve.AddKey(0.0f, 1.0f);
	Fade->FloatCurve.AddKey(1.0f, EndSpeedScale / StartSpeedScale);
	const FVector Direction = Hero->GetVelocity().GetSafeNormal2D();
	UAbilityTask_ApplyRootMotionConstantForce* SlideTask = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, TEXT("Slide"), Direction, Hero->GetBaseMoveSpeed() * StartSpeedScale, Duration,
		false, Fade, ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, Hero->GetBaseMoveSpeed(), true);
	SlideTask->OnFinish.AddDynamic(this, &UELAbilitySlide::OnSlideFinished);
	SlideTask->ReadyForActivation();

	UAbilityTask_WaitDelay* SafetyTask = UAbilityTask_WaitDelay::WaitDelay(this, Duration + 0.1f);
	SafetyTask->OnFinish.AddDynamic(this, &UELAbilitySlide::OnSlideFinished);
	SafetyTask->ReadyForActivation();
}

void UELAbilitySlide::OnSlideFinished()
{
	if (IsActive())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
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

	// Every hero escapes in its own way (2026-11-02). Each way is a predicted root motion or a teleport done by the owner and
	// the server alike; the body's flips and turns are drawn by AELHeroCharacter::UpdateBodyPose from State.Dodging.
	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	bRestoreOrient = false;
	FVector Spot;
	switch (DodgeStyle)
	{
	case EELDodgeStyle::Blink:
	case EELDodgeStyle::Vanish:
		if (FindTeleportSpot(Character, Direction, Spot))
		{
			Character->TeleportTo(Spot, FRotator(0.0f, Direction.Rotation().Yaw, 0.0f), false, true);
			Movement->Velocity = Direction * FMath::Min(Movement->Velocity.Size2D(), Movement->MaxWalkSpeed);
			break;
		}
		// No standing place ahead (a pit, a wall): a short dash instead, never a step into the void.
		[[fallthrough]];
	default:
	{
		UAbilityTask_ApplyRootMotionConstantForce* DashTask = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
			this, TEXT("Dodge"), Direction, DodgeDistance / DodgeDuration, DodgeDuration,
			false, nullptr, ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, DodgeStyle == EELDodgeStyle::Jet ? 1200.0f : 200.0f, false);
		DashTask->OnFinish.AddDynamic(this, &UELAbilityDodge::OnDodgeFinished);
		DashTask->ReadyForActivation();
		if (DodgeStyle == EELDodgeStyle::Stride && Character->HasAuthority())
		{
			ShoveAlong(Character, Direction);
		}
		break;
	}
	case EELDodgeStyle::Flip:
	case EELDodgeStyle::Vault:
	case EELDodgeStyle::Glide:
	{
		// A flip always goes back from where the hero looks, and the hero keeps looking ahead while it flies.
		if (DodgeStyle == EELDodgeStyle::Flip && Character->GetController())
		{
			const FRotator Look(0.0f, Character->GetController()->GetControlRotation().Yaw, 0.0f);
			Direction = -Look.Vector();
			Character->SetActorRotation(Look);
			bRestoreOrient = Movement->bOrientRotationToMovement;
			Movement->bOrientRotationToMovement = false;
		}
		UAbilityTask_ApplyRootMotionJumpForce* ArcTask = UAbilityTask_ApplyRootMotionJumpForce::ApplyRootMotionJumpForce(
			this, TEXT("DodgeArc"), Direction.Rotation(), DodgeDistance, FMath::Max(DodgeHeight, 100.0f), DodgeDuration, 0.1f, true,
			ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, 400.0f, nullptr, nullptr);
		ArcTask->OnFinish.AddDynamic(this, &UELAbilityDodge::OnDodgeFinished);
		ArcTask->OnLanded.AddDynamic(this, &UELAbilityDodge::OnDodgeFinished);
		ArcTask->ReadyForActivation();
		break;
	}
	}

	// Safety net in case the movement task is interrupted without finishing; a teleport ends with it.
	UAbilityTask_WaitDelay* SafetyTask = UAbilityTask_WaitDelay::WaitDelay(this, DodgeDuration + 0.1f);
	SafetyTask->OnFinish.AddDynamic(this, &UELAbilityDodge::OnDodgeFinished);
	SafetyTask->ReadyForActivation();
}

bool UELAbilityDodge::FindTeleportSpot(const ACharacter* Character, const FVector& Direction, FVector& OutSpot) const
{
	UWorld* World = Character->GetWorld();
	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	const FVector Start = Character->GetActorLocation();
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ELDodgeBlink), false, Character);
	// Through enemies, not through walls: only the level stops a blink.
	FCollisionObjectQueryParams Level(ECC_WorldStatic);
	Level.AddObjectTypesToQuery(ECC_WorldDynamic);
	for (const float Share : { 1.0f, 0.66f, 0.4f })
	{
		FVector End = Start + Direction * DodgeDistance * Share;
		FHitResult Wall;
		if (World->SweepSingleByObjectType(Wall, Start, End, FQuat::Identity, Level, Shape, Query))
		{
			End = Wall.Location - Direction * 20.0f;
		}
		FHitResult Floor;
		const float Half = Capsule->GetScaledCapsuleHalfHeight();
		if (FVector::Dist2D(End, Start) > 200.0f && World->LineTraceSingleByObjectType(Floor, End + FVector(0.0f, 0.0f, Half), End - FVector(0.0f, 0.0f, Half + 600.0f), Level, Query))
		{
			OutSpot = Floor.Location + FVector(0.0f, 0.0f, Half + 5.0f);
			return true;
		}
	}
	return false;
}

void UELAbilityDodge::ShoveAlong(ACharacter* Character, const FVector& Direction) const
{
	const FVector Start = Character->GetActorLocation();
	for (TActorIterator<AELEnemyCharacter> It(Character->GetWorld()); It; ++It)
	{
		AELEnemyCharacter* Enemy = *It;
		const FVector ToEnemy = Enemy->GetActorLocation() - Start;
		const float Along = FVector::DotProduct(ToEnemy, Direction);
		const float Aside = FVector::CrossProduct(Direction, ToEnemy.GetSafeNormal2D()).Z;
		if (!Enemy->IsAlive() || Enemy->IsBoss() || Along < 0.0f || Along > DodgeDistance || FMath::Abs(FVector::DotProduct(ToEnemy, FVector::CrossProduct(Direction, FVector::UpVector))) > 450.0f)
		{
			continue;
		}
		// Thrown to the side it stands on, a little up: the stride opens a way, it does not hurt.
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Direction) * (Aside >= 0.0f ? -1.0f : 1.0f);
		Enemy->LaunchCharacter(Side * 1800.0f + FVector(0.0f, 0.0f, 500.0f), true, true);
	}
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
	if (!IsActive())
	{
		return;
	}
	if (bRestoreOrient)
	{
		if (ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo()))
		{
			Character->GetCharacterMovement()->bOrientRotationToMovement = true;
		}
		bRestoreOrient = false;
	}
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
