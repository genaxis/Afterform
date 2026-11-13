#include "Heroes/Spite/SpiteSkills_AF.h"

#include "GameFramework/CharacterMovementComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/CharacterBase_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/World.h"
#include "Heroes/Spite/SpiteAbilities_AF.h"
#include "World/SpiteTricks_AF.h"

// ------------------------------------------------------------------------------------------------
// Q - Jack-in-the-Box
// ------------------------------------------------------------------------------------------------

UAbilitySpiteSpring_AF::UAbilitySpiteSpring_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "SpiteSpring", "Jack-in-the-Box");
	HudIcon = TEXT("Spring");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackLight);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackHeavy);

	CooldownDuration = 9.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillQ;
}

void UAbilitySpiteSpring_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Spite = GetELCharacter();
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
		if (ASpiteSpring_AF* Box = GetWorld()->SpawnActorDeferred<ASpiteSpring_AF>(ASpiteSpring_AF::StaticClass(), Transform, Spite))
		{
			Box->Spite = Spite;
			Box->FinishSpawning(Transform);
		}
	}
	// Thrown back (away from where he looks) and up.
	const FVector Back = -Spite->GetActorForwardVector().GetSafeNormal2D();
	// Heroes fall faster since 2026-11-02 (gravity x5 instead of x3): the flight is shorter, so it goes faster to cover the same ground.
	Spite->LaunchCharacter(Back * BackSpeed * Spite->GetCharacterMovement()->GravityScale / 3.0f + FVector(0.0f, 0.0f, UpSpeed), true, true);
	PlayMotionEverywhere(VoxelClips_AF::SkillSpring, 0.9f);

	UAbilityTask_WaitDelay* SprungTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.3f);
	SprungTask->OnFinish.AddDynamic(this, &UAbilitySpiteSpring_AF::OnSprung);
	SprungTask->ReadyForActivation();
}

void UAbilitySpiteSpring_AF::OnSprung()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// X - Wrong Gift
// ------------------------------------------------------------------------------------------------

UAbilitySpiteGift_AF::UAbilitySpiteGift_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "SpiteGift", "Wrong Gift");
	HudIcon = TEXT("Gift");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	MuzzleOffset = FVector(60.0f, 80.0f, 150.0f);

	CooldownDuration = 12.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillX;
}

void UAbilitySpiteGift_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Spite = GetELCharacter();
	if (!Spite || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();
	FVector Muzzle;
	FVector Direction;
	ComputeShot(TossRange, Muzzle, Direction);
	Landing = SpiteThrow_AF::FindLandingPoint(GetWorld(), Spite, Muzzle, Direction, TossRange);
	PlayMotionEverywhere(VoxelClips_AF::SkillGift, 0.8f);

	UAbilityTask_WaitDelay* LandTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.35f);
	LandTask->OnFinish.AddDynamic(this, &UAbilitySpiteGift_AF::OnLanded);
	LandTask->ReadyForActivation();
}

void UAbilitySpiteGift_AF::OnLanded()
{
	ACharacterBase_AF* Spite = GetELCharacter();
	if (Spite && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		// The doll stands on the ground facing Spite, so it seems to look back at him.
		const float Yaw = (Spite->GetActorLocation() - Landing).Rotation().Yaw;
		ASpiteDecoy_AF::SpawnDecoy(Spite, Landing + FVector(0.0f, 0.0f, Spite->GetSimpleCollisionHalfHeight()), Yaw, ESpiteDecoyKind_AF::Puppet);
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// C - Target Error
// ------------------------------------------------------------------------------------------------

UAbilitySpiteTargetError_AF::UAbilitySpiteTargetError_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "SpiteTargetError", "Target Error");
	HudIcon = TEXT("TargetError");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);

	CooldownDuration = 14.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillC;
}

FText UAbilitySpiteTargetError_AF::GetFailureHint() const
{
	return NSLOCTEXT("Afterform", "SpiteTargetErrorNone", "No enemy under the crosshair");
}

void UAbilitySpiteTargetError_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// No victim (or a boss): nothing happens and nothing is spent.
	AEnemyCharacter_AF* Victim = Cast<AEnemyCharacter_AF>(FindAimedTarget(SignRange, 150.0f));
	if (!Victim || Victim->IsBoss() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();
	PlayMotionEverywhere(VoxelClips_AF::SkillTarget, 0.8f);
	if (ActorInfo->IsNetAuthority())
	{
		if (UAbilitySystemComponent_AF* VictimSystem = Victim->GetELAbilitySystem())
		{
			VictimSystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateTargetError), SignSeconds, true);
		}
	}
	UAbilityTask_WaitDelay* PoseTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.5f);
	PoseTask->OnFinish.AddDynamic(this, &UAbilitySpiteTargetError_AF::OnFinished);
	PoseTask->ReadyForActivation();
}

void UAbilitySpiteTargetError_AF::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Z - Final Joke
// ------------------------------------------------------------------------------------------------

UAbilitySpiteFinalJoke_AF::UAbilitySpiteFinalJoke_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "SpiteFinalJoke", "Final Joke");
	HudIcon = TEXT("FinalJoke");
	Duration = 10.0f;
	AwakenedTag = GameplayTags_AF::StateAwakeningFinalJoke;
}

void UAbilitySpiteFinalJoke_AF::OnAwaken()
{
	// The punchline: every decoy and spring bursts at once, half again as strong.
	SpiteRules_AF::DetonateAll(GetAvatarActorFromActorInfo(), 1.5f);
}
