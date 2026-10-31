#include "Heroes/Umas/ELUmasSkills.h"

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterBase.h"
#include "Characters/ELVoxelAnimator.h"
#include "Core/ELGameplayTags.h"
#include "Engine/World.h"
#include "GameFramework/RootMotionSource.h"
#include "Heroes/Spite/ELSpiteAbilities.h"
#include "Heroes/Umas/ELUmasCharacter.h"
#include "World/ELUmasGear.h"

// ------------------------------------------------------------------------------------------------
// Q - Relocate Cover
// ------------------------------------------------------------------------------------------------

UELAbilityUmasRelocate::UELAbilityUmasRelocate()
{
	DisplayName = NSLOCTEXT("Afterform", "UmasRelocate", "Relocate Cover");
	HudIcon = TEXT("Slide");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAim);

	CooldownDuration = 8.0f;
	CooldownTag = ELGameplayTags::CooldownSkillQ;
}

void UELAbilityUmasRelocate::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Umas = GetELCharacter();
	if (!Umas || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	bFinished = false;

	// The server knows about the precision shot; a client's slide is corrected by it.
	float Distance = SlideDistance;
	if (ActorInfo->IsNetAuthority())
	{
		if (AELUmasCharacter* Sniper = Cast<AELUmasCharacter>(Umas); Sniper && Sniper->ConsumeLongRelocate())
		{
			Distance = LongSlideDistance;
		}
		if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateUnseen), UnseenSeconds, true);
		}
	}

	Umas->FaceActionDirection();
	const FVector Direction = Umas->GetActorForwardVector().GetSafeNormal2D();
	UAbilityTask_ApplyRootMotionConstantForce* SlideTask = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, TEXT("RelocateCover"), Direction, Distance / SlideTime, SlideTime,
		false, nullptr, ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, 300.0f, false);
	SlideTask->OnFinish.AddDynamic(this, &UELAbilityUmasRelocate::OnSlideFinished);
	SlideTask->ReadyForActivation();
	PlayMotionEverywhere(ELVoxelClips::SkillSlide, SlideTime + 0.25f);

	// Safety net in case the movement is interrupted without finishing.
	UAbilityTask_WaitDelay* SafetyTask = UAbilityTask_WaitDelay::WaitDelay(this, SlideTime + 0.15f);
	SafetyTask->OnFinish.AddDynamic(this, &UELAbilityUmasRelocate::OnSlideFinished);
	SafetyTask->ReadyForActivation();
}

void UELAbilityUmasRelocate::OnSlideFinished()
{
	if (!bFinished)
	{
		bFinished = true;
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
}

// ------------------------------------------------------------------------------------------------
// X - Gibson: Positioning Kit
// ------------------------------------------------------------------------------------------------

UELAbilityUmasKit::UELAbilityUmasKit()
{
	DisplayName = NSLOCTEXT("Afterform", "UmasKit", "Gibson");
	HudIcon = TEXT("Kit");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);

	CooldownDuration = 22.0f;
	CooldownTag = ELGameplayTags::CooldownSkillX;
}

void UELAbilityUmasKit::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Umas = GetELCharacter();
	if (!Umas || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	PlayMotionEverywhere(ELVoxelClips::SkillDeploy, 0.9f);
	if (ActorInfo->IsNetAuthority())
	{
		// One kit at a time; a new one replaces the old.
		if (AELUmasKit* Old = AELUmasKit::FindKitOf(Umas))
		{
			Old->Destroy();
		}
		const FVector Feet = Umas->GetActorLocation() - FVector(0.0f, 0.0f, Umas->GetSimpleCollisionHalfHeight());
		const FTransform Transform(FRotator(0.0f, Umas->GetActorRotation().Yaw, 0.0f), Feet);
		if (AELUmasKit* Kit = GetWorld()->SpawnActorDeferred<AELUmasKit>(AELUmasKit::StaticClass(), Transform, Umas))
		{
			Kit->Umas = Umas;
			Kit->FinishSpawning(Transform);
		}
	}
	UAbilityTask_WaitDelay* SetTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.5f);
	SetTask->OnFinish.AddDynamic(this, &UELAbilityUmasKit::OnSet);
	SetTask->ReadyForActivation();
}

void UELAbilityUmasKit::OnSet()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// C - Exima: Lens of Death
// ------------------------------------------------------------------------------------------------

UELAbilityUmasDrone::UELAbilityUmasDrone()
{
	DisplayName = NSLOCTEXT("Afterform", "UmasDrone", "Exima");
	HudIcon = TEXT("Drone");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	MuzzleOffset = FVector(-80.0f, 0.0f, 300.0f);

	CooldownDuration = 16.0f;
	CooldownTag = ELGameplayTags::CooldownSkillC;
}

void UELAbilityUmasDrone::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Umas = GetELCharacter();
	if (!Umas || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();
	PlayMotionEverywhere(ELVoxelClips::SkillDrone, 0.9f);
	if (ActorInfo->IsNetAuthority())
	{
		// From his back to over the spot under the crosshair.
		FVector Muzzle;
		FVector Direction;
		ComputeShot(FlyRange, Muzzle, Direction);
		const FVector Spot = ELSpiteThrow::FindLandingPoint(GetWorld(), Umas, Muzzle, Direction, FlyRange);
		const FTransform Transform(FRotator::ZeroRotator, Muzzle);
		if (AELUmasDrone* Drone = GetWorld()->SpawnActorDeferred<AELUmasDrone>(AELUmasDrone::StaticClass(), Transform, Umas))
		{
			Drone->Umas = Umas;
			Drone->HoverPoint = Spot + FVector(0.0f, 0.0f, HoverHeight);
			Drone->FinishSpawning(Transform);
		}
	}
	UAbilityTask_WaitDelay* PoseTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.5f);
	PoseTask->OnFinish.AddDynamic(this, &UELAbilityUmasDrone::OnFinished);
	PoseTask->ReadyForActivation();
}

void UELAbilityUmasDrone::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Z - One Line
// ------------------------------------------------------------------------------------------------

UELAbilityUmasOneLine::UELAbilityUmasOneLine()
{
	DisplayName = NSLOCTEXT("Afterform", "UmasOneLine", "One Line");
	HudIcon = TEXT("OneLine");
	Duration = 8.0f;
	AwakenedTag = ELGameplayTags::StateAwakeningOneLine;
}
