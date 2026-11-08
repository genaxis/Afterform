#include "Heroes/Rice/RiceSkills_AF.h"

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Core/GameplayTags_AF.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "Heroes/Rice/RiceAbilities_AF.h"

// ------------------------------------------------------------------------------------------------
// Q - Sessil: Reactive Shift
// ------------------------------------------------------------------------------------------------

UAbilityRiceJetShift_AF::UAbilityRiceJetShift_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "RiceJetShift", "Reactive Shift");
	HudIcon = TEXT("Jet");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);

	CooldownDuration = 6.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillQ;
}

void UAbilityRiceJetShift_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Rice = GetELCharacter();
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
	ShiftTask->OnFinish.AddDynamic(this, &UAbilityRiceJetShift_AF::OnShiftFinished);
	ShiftTask->ReadyForActivation();
	PlayMotionEverywhere(VoxelClips_AF::SkillJet, ShiftTime + 0.2f);

	// Safety net in case the movement is interrupted without finishing.
	UAbilityTask_WaitDelay* SafetyTask = UAbilityTask_WaitDelay::WaitDelay(this, ShiftTime + 0.15f);
	SafetyTask->OnFinish.AddDynamic(this, &UAbilityRiceJetShift_AF::OnShiftFinished);
	SafetyTask->ReadyForActivation();
}

void UAbilityRiceJetShift_AF::OnShiftFinished()
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;

	// Ended in the air: Sessil holds Rice up (during Amber Rain it holds him longer).
	const ACharacterBase_AF* Rice = GetELCharacter();
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	if (Rice && AbilitySystem && CurrentActorInfo && CurrentActorInfo->IsNetAuthority() && Rice->GetCharacterMovement()->IsFalling())
	{
		float Seconds = HoverSeconds;
		if (AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateAwakeningAmberRain))
		{
			float Left = 0.0f;
			for (const float Remaining : AbilitySystem->GetActiveEffectsTimeRemaining(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(GameplayTags_AF::StateHovering))))
			{
				Left = FMath::Max(Left, Remaining);
			}
			Seconds = FMath::Max(Left + RainExtension, HoverSeconds);
		}
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateHovering), Seconds, true);
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// X - Cross Volley
// ------------------------------------------------------------------------------------------------

UAbilityRiceCrossfire_AF::UAbilityRiceCrossfire_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "RiceCrossfire", "Cross Volley");
	HudIcon = TEXT("Crossfire");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateOverheated);
	MuzzleOffset = FVector(150.0f, 0.0f, 130.0f);

	Bullet.Hit.Damage = 8.0f;
	Bullet.Hit.PostureDamage = 6.0f;
	Bullet.Hit.DamageType = GameplayTags_AF::DamageTypeProjectile;
	Bullet.Speed = 16000.0f;
	Bullet.Range = 4500.0f;
	Bullet.Radius = 26.0f;
	Bullet.VisualLength = 120.0f;
	Bullet.Color = FLinearColor(1.0f, 0.7f, 0.25f);

	CooldownDuration = 9.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillX;
}

void UAbilityRiceCrossfire_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();
	PlayMotionEverywhere(VoxelClips_AF::SkillFan, 0.45f);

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
		RiceRules_AF::AddHeat(GetELAbilitySystem(), GetAvatarActorFromActorInfo(), FanHeat);
	}

	UAbilityTask_WaitDelay* FanTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.35f);
	FanTask->OnFinish.AddDynamic(this, &UAbilityRiceCrossfire_AF::OnFanFinished);
	FanTask->ReadyForActivation();
}

void UAbilityRiceCrossfire_AF::OnFanFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// C - Amber Burst
// ------------------------------------------------------------------------------------------------

UAbilityRiceAmberBurst_AF::UAbilityRiceAmberBurst_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "RiceAmberBurst", "Amber Burst");
	HudIcon = TEXT("AmberBurst");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateAttacking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateOverheated);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackLight);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackHeavy);
	MuzzleOffset = FVector(150.0f, 0.0f, 130.0f);

	// The cost is the check "at least 20 Heat"; the burst then empties all of it.
	ResourceCost = 20.0f;
	CooldownDuration = 12.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillC;
}

FText UAbilityRiceAmberBurst_AF::GetFailureHint() const
{
	return NSLOCTEXT("Afterform", "RiceAmberBurstCold", "Pistols too cold (20 Heat)");
}

void UAbilityRiceAmberBurst_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// The Heat at the press decides how hard the burst hits (read before the cost is taken).
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	const float Heat = RiceRules_AF::GetHeat(AbilitySystem);
	if (!AbilitySystem || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();
	PlayMotionEverywhere(VoxelClips_AF::SkillBurst, ShotCount * ShotInterval + 0.3f);

	BurstShot = FShotParameters_AF();
	BurstShot.Hit.Damage = FMath::Lerp(ColdDamage, HotDamage, FMath::Clamp(Heat / 100.0f, 0.0f, 1.0f));
	BurstShot.Hit.PostureDamage = BurstShot.Hit.Damage * 0.6f;
	BurstShot.Hit.DamageType = GameplayTags_AF::DamageTypeProjectile;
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
		AbilitySystem->ChangeResource(-RiceRules_AF::GetHeat(AbilitySystem));
	}
	OnBurstShot();
}

void UAbilityRiceAmberBurst_AF::OnBurstShot()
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
	NextTask->OnFinish.AddDynamic(this, &UAbilityRiceAmberBurst_AF::OnBurstShot);
	NextTask->ReadyForActivation();
}

// ------------------------------------------------------------------------------------------------
// Z - Amber Rain
// ------------------------------------------------------------------------------------------------

UAbilityRiceAmberRain_AF::UAbilityRiceAmberRain_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "RiceAmberRain", "Amber Rain");
	HudIcon = TEXT("AmberRain");
	Duration = 8.0f;
	AwakenedTag = GameplayTags_AF::StateAwakeningAmberRain;
}

void UAbilityRiceAmberRain_AF::OnAwaken()
{
	// Sessil lifts Rice and holds him for the whole Awakening.
	if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
	{
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateHovering), Duration, true);
		AbilitySystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(GameplayTags_AF::StateOverheated));
	}
	if (ACharacterBase_AF* Rice = GetELCharacter())
	{
		Rice->LaunchCharacter(FVector(0.0f, 0.0f, LiftSpeed), false, true);
	}
}
