#include "Heroes/Umas/UmasSkills_AF.h"

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/World.h"
#include "GameFramework/RootMotionSource.h"
#include "Heroes/Spite/SpiteAbilities_AF.h"
#include "Heroes/Umas/UmasCharacter_AF.h"
#include "World/UmasGear_AF.h"

// ------------------------------------------------------------------------------------------------
// Q - Relocate Cover
// ------------------------------------------------------------------------------------------------

UAbilityUmasRelocate_AF::UAbilityUmasRelocate_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "UmasRelocate", "Relocate Cover");
	HudIcon = TEXT("Slide");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAim);

	CooldownDuration = 8.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillQ;
}

void UAbilityUmasRelocate_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Umas = GetELCharacter();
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
		if (AUmasCharacter_AF* Sniper = Cast<AUmasCharacter_AF>(Umas); Sniper && Sniper->ConsumeLongRelocate())
		{
			Distance = LongSlideDistance;
		}
		if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateUnseen), UnseenSeconds, true);
		}
	}

	Umas->FaceActionDirection();
	const FVector Direction = Umas->GetActorForwardVector().GetSafeNormal2D();
	UAbilityTask_ApplyRootMotionConstantForce* SlideTask = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, TEXT("RelocateCover"), Direction, Distance / SlideTime, SlideTime,
		false, nullptr, ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, 300.0f, false);
	SlideTask->OnFinish.AddDynamic(this, &UAbilityUmasRelocate_AF::OnSlideFinished);
	SlideTask->ReadyForActivation();
	PlayMotionEverywhere(VoxelClips_AF::SkillSlide, SlideTime + 0.25f);

	// Safety net in case the movement is interrupted without finishing.
	UAbilityTask_WaitDelay* SafetyTask = UAbilityTask_WaitDelay::WaitDelay(this, SlideTime + 0.15f);
	SafetyTask->OnFinish.AddDynamic(this, &UAbilityUmasRelocate_AF::OnSlideFinished);
	SafetyTask->ReadyForActivation();
}

void UAbilityUmasRelocate_AF::OnSlideFinished()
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

UAbilityUmasKit_AF::UAbilityUmasKit_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "UmasKit", "Gibson");
	HudIcon = TEXT("Kit");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);

	CooldownDuration = 22.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillX;
}

void UAbilityUmasKit_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Umas = GetELCharacter();
	if (!Umas || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	PlayMotionEverywhere(VoxelClips_AF::SkillDeploy, 0.9f);
	if (ActorInfo->IsNetAuthority())
	{
		// One kit at a time; a new one replaces the old.
		if (AUmasKit_AF* Old = AUmasKit_AF::FindKitOf(Umas))
		{
			Old->Destroy();
		}
		const FVector Feet = Umas->GetActorLocation() - FVector(0.0f, 0.0f, Umas->GetSimpleCollisionHalfHeight());
		const FTransform Transform(FRotator(0.0f, Umas->GetActorRotation().Yaw, 0.0f), Feet);
		if (AUmasKit_AF* Kit = GetWorld()->SpawnActorDeferred<AUmasKit_AF>(AUmasKit_AF::StaticClass(), Transform, Umas))
		{
			Kit->Umas = Umas;
			Kit->FinishSpawning(Transform);
		}
	}
	UAbilityTask_WaitDelay* SetTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.5f);
	SetTask->OnFinish.AddDynamic(this, &UAbilityUmasKit_AF::OnSet);
	SetTask->ReadyForActivation();
}

void UAbilityUmasKit_AF::OnSet()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// C - Exima: Lens of Death
// ------------------------------------------------------------------------------------------------

UAbilityUmasDrone_AF::UAbilityUmasDrone_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "UmasDrone", "Exima");
	HudIcon = TEXT("Drone");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	MuzzleOffset = FVector(-80.0f, 0.0f, 300.0f);

	CooldownDuration = 16.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillC;
}

void UAbilityUmasDrone_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Umas = GetELCharacter();
	if (!Umas || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();
	PlayMotionEverywhere(VoxelClips_AF::SkillDrone, 0.9f);
	if (ActorInfo->IsNetAuthority())
	{
		// From his back to over the spot under the crosshair.
		FVector Muzzle;
		FVector Direction;
		ComputeShot(FlyRange, Muzzle, Direction);
		const FVector Spot = SpiteThrow_AF::FindLandingPoint(GetWorld(), Umas, Muzzle, Direction, FlyRange);
		const FTransform Transform(FRotator::ZeroRotator, Muzzle);
		if (AUmasDrone_AF* Drone = GetWorld()->SpawnActorDeferred<AUmasDrone_AF>(AUmasDrone_AF::StaticClass(), Transform, Umas))
		{
			Drone->Umas = Umas;
			Drone->HoverPoint = Spot + FVector(0.0f, 0.0f, HoverHeight);
			Drone->FinishSpawning(Transform);
		}
	}
	UAbilityTask_WaitDelay* PoseTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.5f);
	PoseTask->OnFinish.AddDynamic(this, &UAbilityUmasDrone_AF::OnFinished);
	PoseTask->ReadyForActivation();
}

void UAbilityUmasDrone_AF::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Z - One Line
// ------------------------------------------------------------------------------------------------

UAbilityUmasOneLine_AF::UAbilityUmasOneLine_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "UmasOneLine", "One Line");
	HudIcon = TEXT("OneLine");
	Duration = 8.0f;
	AwakenedTag = GameplayTags_AF::StateAwakeningOneLine;
}
