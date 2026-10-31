#include "Heroes/Rice/ELRiceSkills.h"

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterBase.h"
#include "Characters/ELVoxelAnimator.h"
#include "Core/ELGameplayTags.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "Heroes/Rice/ELRiceAbilities.h"

// ------------------------------------------------------------------------------------------------
// Q - Sessil: Reactive Shift
// ------------------------------------------------------------------------------------------------

UELAbilityRiceJetShift::UELAbilityRiceJetShift()
{
	DisplayName = NSLOCTEXT("Afterform", "RiceJetShift", "Reactive Shift");
	HudIcon = TEXT("Jet");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);

	CooldownDuration = 6.0f;
	CooldownTag = ELGameplayTags::CooldownSkillQ;
}

void UELAbilityRiceJetShift::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Rice = GetELCharacter();
	if (!Rice || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	bFinished = false;

	// Where Rice moves (or where he looks without input); the dash is level, in the air too.
	Rice->FaceActionDirection();
	const FVector Direction = Rice->GetActorForwardVector().GetSafeNormal2D();
	UAbilityTask_ApplyRootMotionConstantForce* ShiftTask = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, TEXT("JetShift"), Direction, ShiftDistance / ShiftTime, ShiftTime,
		false, nullptr, ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, 400.0f, false);
	ShiftTask->OnFinish.AddDynamic(this, &UELAbilityRiceJetShift::OnShiftFinished);
	ShiftTask->ReadyForActivation();
	PlayMotionEverywhere(ELVoxelClips::SkillJet, ShiftTime + 0.2f);

	// Safety net in case the movement is interrupted without finishing.
	UAbilityTask_WaitDelay* SafetyTask = UAbilityTask_WaitDelay::WaitDelay(this, ShiftTime + 0.15f);
	SafetyTask->OnFinish.AddDynamic(this, &UELAbilityRiceJetShift::OnShiftFinished);
	SafetyTask->ReadyForActivation();
}

void UELAbilityRiceJetShift::OnShiftFinished()
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;

	// Ended in the air: Sessil holds Rice up (during Amber Rain it holds him longer).
	const AELCharacterBase* Rice = GetELCharacter();
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	if (Rice && AbilitySystem && CurrentActorInfo && CurrentActorInfo->IsNetAuthority() && Rice->GetCharacterMovement()->IsFalling())
	{
		float Seconds = HoverSeconds;
		if (AbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateAwakeningAmberRain))
		{
			float Left = 0.0f;
			for (const float Remaining : AbilitySystem->GetActiveEffectsTimeRemaining(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(ELGameplayTags::StateHovering))))
			{
				Left = FMath::Max(Left, Remaining);
			}
			Seconds = FMath::Max(Left + RainExtension, HoverSeconds);
		}
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateHovering), Seconds, true);
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// X - Cross Volley
// ------------------------------------------------------------------------------------------------

UELAbilityRiceCrossfire::UELAbilityRiceCrossfire()
{
	DisplayName = NSLOCTEXT("Afterform", "RiceCrossfire", "Cross Volley");
	HudIcon = TEXT("Crossfire");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateOverheated);
	MuzzleOffset = FVector(150.0f, 0.0f, 130.0f);

	Bullet.Hit.Damage = 8.0f;
	Bullet.Hit.PostureDamage = 6.0f;
	Bullet.Hit.DamageType = ELGameplayTags::DamageTypeProjectile;
	Bullet.Speed = 16000.0f;
	Bullet.Range = 4500.0f;
	Bullet.Radius = 26.0f;
	Bullet.VisualLength = 120.0f;
	Bullet.Color = FLinearColor(1.0f, 0.7f, 0.25f);

	CooldownDuration = 9.0f;
	CooldownTag = ELGameplayTags::CooldownSkillX;
}

void UELAbilityRiceCrossfire::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();
	PlayMotionEverywhere(ELVoxelClips::SkillFan, 0.45f);

	if (ActorInfo->IsNetAuthority())
	{
		// The fan opens to both sides of the crosshair (it keeps the crosshair's slope, so it reaches enemies below).
		FVector Muzzle;
		FVector Direction;
		ComputeShot(Bullet.Range, Muzzle, Direction);
		for (int32 Index = 0; Index < BulletCount; ++Index)
		{
			const float Fraction = BulletCount > 1 ? static_cast<float>(Index) / (BulletCount - 1) : 0.5f;
			const float Yaw = (Fraction - 0.5f) * FanDegrees;
			FireShotAlong(Bullet, Muzzle, Direction.RotateAngleAxis(Yaw, FVector::UpVector));
		}
		ELRiceRules::AddHeat(GetELAbilitySystem(), GetAvatarActorFromActorInfo(), FanHeat);
	}

	UAbilityTask_WaitDelay* FanTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.35f);
	FanTask->OnFinish.AddDynamic(this, &UELAbilityRiceCrossfire::OnFanFinished);
	FanTask->ReadyForActivation();
}

void UELAbilityRiceCrossfire::OnFanFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// C - Amber Burst
// ------------------------------------------------------------------------------------------------

UELAbilityRiceAmberBurst::UELAbilityRiceAmberBurst()
{
	DisplayName = NSLOCTEXT("Afterform", "RiceAmberBurst", "Amber Burst");
	HudIcon = TEXT("AmberBurst");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationOwnedTags.AddTag(ELGameplayTags::StateAttacking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateOverheated);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackLight);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackHeavy);
	MuzzleOffset = FVector(150.0f, 0.0f, 130.0f);

	// The cost is the check "at least 20 Heat"; the burst then empties all of it.
	ResourceCost = 20.0f;
	CooldownDuration = 12.0f;
	CooldownTag = ELGameplayTags::CooldownSkillC;
}

FText UELAbilityRiceAmberBurst::GetFailureHint() const
{
	return NSLOCTEXT("Afterform", "RiceAmberBurstCold", "Pistols too cold (20 Heat)");
}

void UELAbilityRiceAmberBurst::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// The Heat at the press decides how hard the burst hits (read before the cost is taken).
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	const float Heat = ELRiceRules::GetHeat(AbilitySystem);
	if (!AbilitySystem || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();
	PlayMotionEverywhere(ELVoxelClips::SkillBurst, ShotCount * ShotInterval + 0.3f);

	BurstShot = FELShotParameters();
	BurstShot.Hit.Damage = FMath::Lerp(ColdDamage, HotDamage, FMath::Clamp(Heat / 100.0f, 0.0f, 1.0f));
	BurstShot.Hit.PostureDamage = BurstShot.Hit.Damage * 0.6f;
	BurstShot.Hit.DamageType = ELGameplayTags::DamageTypeProjectile;
	BurstShot.Speed = 20000.0f;
	BurstShot.Range = BurstRange;
	BurstShot.Radius = 28.0f;
	BurstShot.VisualLength = 200.0f;
	BurstShot.Color = FLinearColor(1.0f, 0.55f, 0.1f);
	BurstTarget = FindAimedTarget(BurstRange, 200.0f);
	ShotsLeft = ShotCount;

	// All the Heat goes into the burst.
	if (ActorInfo->IsNetAuthority())
	{
		AbilitySystem->ChangeResource(-ELRiceRules::GetHeat(AbilitySystem));
	}
	OnBurstShot();
}

void UELAbilityRiceAmberBurst::OnBurstShot()
{
	if (ShotsLeft <= 0)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
		return;
	}
	--ShotsLeft;
	if (CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		// Toward the enemy under the crosshair (the shots follow it), or along the crosshair.
		FVector Muzzle;
		FVector Direction;
		ComputeShot(BurstRange, Muzzle, Direction);
		AActor* Target = BurstTarget.Get();
		if (Target)
		{
			Direction = (Target->GetActorLocation() - Muzzle).GetSafeNormal();
		}
		FireShotAlong(BurstShot, Muzzle, Direction, 0.0f, Target ? Target->GetRootComponent() : nullptr);
	}
	PlaySwingEverywhere(ShotInterval * 1.6f, (ShotsLeft % 2) ? 20.0f : -20.0f, false);

	UAbilityTask_WaitDelay* NextTask = UAbilityTask_WaitDelay::WaitDelay(this, ShotInterval);
	NextTask->OnFinish.AddDynamic(this, &UELAbilityRiceAmberBurst::OnBurstShot);
	NextTask->ReadyForActivation();
}

// ------------------------------------------------------------------------------------------------
// Z - Amber Rain
// ------------------------------------------------------------------------------------------------

UELAbilityRiceAmberRain::UELAbilityRiceAmberRain()
{
	DisplayName = NSLOCTEXT("Afterform", "RiceAmberRain", "Amber Rain");
	HudIcon = TEXT("AmberRain");
	Duration = 8.0f;
	AwakenedTag = ELGameplayTags::StateAwakeningAmberRain;
}

void UELAbilityRiceAmberRain::OnAwaken()
{
	// Sessil lifts Rice and holds him for the whole Awakening.
	if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
	{
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateHovering), Duration, true);
		AbilitySystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(ELGameplayTags::StateOverheated));
	}
	if (AELCharacterBase* Rice = GetELCharacter())
	{
		Rice->LaunchCharacter(FVector(0.0f, 0.0f, LiftSpeed), false, true);
	}
}
