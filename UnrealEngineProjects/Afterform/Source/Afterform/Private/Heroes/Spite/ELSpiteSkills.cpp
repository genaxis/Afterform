#include "Heroes/Spite/ELSpiteSkills.h"

#include "GameFramework/CharacterMovementComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/ELCharacterBase.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELVoxelAnimator.h"
#include "Core/ELGameplayTags.h"
#include "Engine/World.h"
#include "Heroes/Spite/ELSpiteAbilities.h"
#include "World/ELSpiteTricks.h"

// ------------------------------------------------------------------------------------------------
// Q - Jack-in-the-Box
// ------------------------------------------------------------------------------------------------

UELAbilitySpiteSpring::UELAbilitySpiteSpring()
{
	DisplayName = NSLOCTEXT("Afterform", "SpiteSpring", "Jack-in-the-Box");
	HudIcon = TEXT("Spring");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackLight);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackHeavy);

	CooldownDuration = 9.0f;
	CooldownTag = ELGameplayTags::CooldownSkillQ;
}

void UELAbilitySpiteSpring::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Spite = GetELCharacter();
	if (!Spite || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	// The box stays on the ground where he stood.
	if (ActorInfo->IsNetAuthority())
	{
		const FVector Feet = Spite->GetActorLocation() - FVector(0.0f, 0.0f, Spite->GetSimpleCollisionHalfHeight());
		const FTransform Transform(FRotator(0.0f, Spite->GetActorRotation().Yaw, 0.0f), Feet);
		if (AELSpiteSpring* Box = GetWorld()->SpawnActorDeferred<AELSpiteSpring>(AELSpiteSpring::StaticClass(), Transform, Spite))
		{
			Box->Spite = Spite;
			Box->FinishSpawning(Transform);
		}
	}
	// Thrown back (away from where he looks) and up.
	const FVector Back = -Spite->GetActorForwardVector().GetSafeNormal2D();
	// Heroes fall faster since 2026-11-02 (gravity x5 instead of x3): the flight is shorter, so it goes faster to cover the same ground.
	Spite->LaunchCharacter(Back * BackSpeed * Spite->GetCharacterMovement()->GravityScale / 3.0f + FVector(0.0f, 0.0f, UpSpeed), true, true);
	PlayMotionEverywhere(ELVoxelClips::SkillSpring, 0.9f);

	UAbilityTask_WaitDelay* SprungTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.3f);
	SprungTask->OnFinish.AddDynamic(this, &UELAbilitySpiteSpring::OnSprung);
	SprungTask->ReadyForActivation();
}

void UELAbilitySpiteSpring::OnSprung()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// X - Wrong Gift
// ------------------------------------------------------------------------------------------------

UELAbilitySpiteGift::UELAbilitySpiteGift()
{
	DisplayName = NSLOCTEXT("Afterform", "SpiteGift", "Wrong Gift");
	HudIcon = TEXT("Gift");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	MuzzleOffset = FVector(60.0f, 80.0f, 150.0f);

	CooldownDuration = 12.0f;
	CooldownTag = ELGameplayTags::CooldownSkillX;
}

void UELAbilitySpiteGift::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Spite = GetELCharacter();
	if (!Spite || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();
	FVector Muzzle;
	FVector Direction;
	ComputeShot(TossRange, Muzzle, Direction);
	Landing = ELSpiteThrow::FindLandingPoint(GetWorld(), Spite, Muzzle, Direction, TossRange);
	PlayMotionEverywhere(ELVoxelClips::SkillGift, 0.8f);

	UAbilityTask_WaitDelay* LandTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.35f);
	LandTask->OnFinish.AddDynamic(this, &UELAbilitySpiteGift::OnLanded);
	LandTask->ReadyForActivation();
}

void UELAbilitySpiteGift::OnLanded()
{
	AELCharacterBase* Spite = GetELCharacter();
	if (Spite && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		// The doll stands on the ground facing Spite, so it seems to look back at him.
		const float Yaw = (Spite->GetActorLocation() - Landing).Rotation().Yaw;
		AELSpiteDecoy::SpawnDecoy(Spite, Landing + FVector(0.0f, 0.0f, Spite->GetSimpleCollisionHalfHeight()), Yaw, EELSpiteDecoyKind::Puppet);
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// C - Target Error
// ------------------------------------------------------------------------------------------------

UELAbilitySpiteTargetError::UELAbilitySpiteTargetError()
{
	DisplayName = NSLOCTEXT("Afterform", "SpiteTargetError", "Target Error");
	HudIcon = TEXT("TargetError");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);

	CooldownDuration = 14.0f;
	CooldownTag = ELGameplayTags::CooldownSkillC;
}

FText UELAbilitySpiteTargetError::GetFailureHint() const
{
	return NSLOCTEXT("Afterform", "SpiteTargetErrorNone", "No enemy under the crosshair");
}

void UELAbilitySpiteTargetError::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// No victim (or a boss): nothing happens and nothing is spent.
	AELEnemyCharacter* Victim = Cast<AELEnemyCharacter>(FindAimedTarget(SignRange, 150.0f));
	if (!Victim || Victim->IsBoss() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();
	PlayMotionEverywhere(ELVoxelClips::SkillTarget, 0.8f);
	if (ActorInfo->IsNetAuthority())
	{
		if (UELAbilitySystemComponent* VictimSystem = Victim->GetELAbilitySystem())
		{
			VictimSystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateTargetError), SignSeconds, true);
		}
	}
	UAbilityTask_WaitDelay* PoseTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.5f);
	PoseTask->OnFinish.AddDynamic(this, &UELAbilitySpiteTargetError::OnFinished);
	PoseTask->ReadyForActivation();
}

void UELAbilitySpiteTargetError::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Z - Final Joke
// ------------------------------------------------------------------------------------------------

UELAbilitySpiteFinalJoke::UELAbilitySpiteFinalJoke()
{
	DisplayName = NSLOCTEXT("Afterform", "SpiteFinalJoke", "Final Joke");
	HudIcon = TEXT("FinalJoke");
	Duration = 10.0f;
	AwakenedTag = ELGameplayTags::StateAwakeningFinalJoke;
}

void UELAbilitySpiteFinalJoke::OnAwaken()
{
	// The punchline: every decoy and spring bursts at once, half again as strong.
	ELSpiteRules::DetonateAll(GetAvatarActorFromActorInfo(), 1.5f);
}
