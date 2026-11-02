#include "Heroes/Gwil/ELGwilSkills.h"

#include "GameFramework/CharacterMovementComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELVoxelAnimator.h"
#include "Core/ELGameplayTags.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "World/ELSnareTrap.h"

namespace ELGwilSkillStyle
{
	/** Gwil's Focus aquamarine: the color of Dexo's living arrows. */
	static const FLinearColor DexoColor(0.25f, 1.0f, 0.75f);
}

// ------------------------------------------------------------------------------------------------
// Q - Ebb
// ------------------------------------------------------------------------------------------------

UELAbilityGwilEbbLeap::UELAbilityGwilEbbLeap()
{
	DisplayName = NSLOCTEXT("Afterform", "GwilEbbLeap", "Ebb");
	HudIcon = TEXT("Ebb");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);

	Shot.Hit.Damage = 8.0f;
	Shot.Hit.PostureDamage = 6.0f;
	Shot.Hit.DamageType = ELGameplayTags::DamageTypeProjectile;
	Shot.SlowSeconds = 3.0f;

	CooldownDuration = 8.0f;
	CooldownTag = ELGameplayTags::CooldownSkillQ;
}

void UELAbilityGwilEbbLeap::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Character = GetELCharacter();
	if (!Character || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Face the crosshair, then leap away from it like the tide pulling back. The look comes from the controller itself: the
	// camera's picture of it can be a frame old, and a frame old is a wrong direction at this speed.
	FaceAimDirection();
	if (const AController* Controller = Character->GetController())
	{
		Character->SetActorRotation(FRotator(0.0f, Controller->GetControlRotation().Yaw, 0.0f));
	}
	// Heroes fall faster since 2026-11-02 (gravity x5 instead of x3): the flight is shorter, so it goes faster to cover the same ground.
	Character->LaunchCharacter(-Character->GetActorForwardVector().GetSafeNormal2D() * LeapSpeed * Character->GetCharacterMovement()->GravityScale / 3.0f + FVector(0.0f, 0.0f, LeapUpSpeed), true, true);
	// Knees tucked in the air, the string released at ~28% of the motion (the shot leaves at 0.12 s).
	PlayMotionEverywhere(ELVoxelClips::SkillEbb, 0.47f);

	UAbilityTask_WaitDelay* ShootTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.12f);
	ShootTask->OnFinish.AddDynamic(this, &UELAbilityGwilEbbLeap::OnShoot);
	ShootTask->ReadyForActivation();
}

void UELAbilityGwilEbbLeap::OnShoot()
{
	FaceAimDirection();
	FireShot(Shot);
	PlayReleaseCosmetic(0.25f);

	UAbilityTask_WaitDelay* LandTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.35f);
	LandTask->OnFinish.AddDynamic(this, &UELAbilityGwilEbbLeap::OnLanded);
	LandTask->ReadyForActivation();
}

void UELAbilityGwilEbbLeap::OnLanded()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// X - Dexo Volley
// ------------------------------------------------------------------------------------------------

UELAbilityGwilDexoVolley::UELAbilityGwilDexoVolley()
{
	DisplayName = NSLOCTEXT("Afterform", "GwilDexoVolley", "Dexo Volley");
	HudIcon = TEXT("Dexo");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	// The server knows the marks and spawns the arrows; the volley does not stop Gwil from shooting meanwhile.
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

	Arrow.Hit.Damage = 4.0f;
	Arrow.Hit.PostureDamage = 2.0f;
	Arrow.Hit.DamageType = ELGameplayTags::DamageTypeProjectile;
	Arrow.Speed = 9000.0f;
	Arrow.Radius = 20.0f;
	Arrow.Range = 9000.0f;
	Arrow.VisualLength = 200.0f;
	Arrow.Color = ELGwilSkillStyle::DexoColor;

	ResourceCost = 30.0f;
	CooldownDuration = 12.0f;
	CooldownTag = ELGameplayTags::CooldownSkillX;
}

void UELAbilityGwilDexoVolley::ChooseTargets()
{
	Targets.Reset();
	const AELCharacterBase* Gwil = GetELCharacter();
	if (!Gwil)
	{
		return;
	}

	// Marked enemies in range, closest first.
	TArray<AELCharacterBase*> Marked;
	for (TActorIterator<AELCharacterBase> It(Gwil->GetWorld()); It; ++It)
	{
		if (It->IsAlive() && Gwil->IsHostileTo(*It) && It->HasGameplayTag(ELGameplayTags::StateMarked)
			&& FVector::Dist(It->GetActorLocation(), Gwil->GetActorLocation()) <= VolleyRange)
		{
			Marked.Add(*It);
		}
	}
	const FVector Origin = Gwil->GetActorLocation();
	Marked.Sort([Origin](const AELCharacterBase& A, const AELCharacterBase& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), Origin) < FVector::DistSquared(B.GetActorLocation(), Origin);
	});
	for (AELCharacterBase* Enemy : Marked)
	{
		Targets.Add(Enemy);
	}
	if (Targets.Num() > 0)
	{
		return;
	}

	// No mark: the enemy under the crosshair, or the nearest one in front - and Dexo marks it.
	AELCharacterBase* Chosen = FindAimedTarget(VolleyRange, 200.0f);
	if (!Chosen)
	{
		const TArray<AActor*> InFront = FindTargetsInFront(VolleyRange * 0.5f, VolleyRange * 0.5f, 1);
		Chosen = InFront.Num() > 0 ? Cast<AELCharacterBase>(InFront[0]) : nullptr;
	}
	if (Chosen)
	{
		Targets.Add(Chosen);
		if (UELAbilitySystemComponent* TargetAbilitySystem = Chosen->GetELAbilitySystem())
		{
			TargetAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateMarked), MarkSeconds, true);
		}
	}
}

void UELAbilityGwilDexoVolley::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// Nothing to shoot at: the volley does not start and costs nothing.
	ChooseTargets();
	if (Targets.Num() == 0 || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	ArrowsFired = 0;
	// Gwil reaches back to wake the quiver and points at the target (only the arms: he can keep moving).
	PlayMotionEverywhere(ELVoxelClips::SkillDexo, 0.6f);
	OnArrow();
}

void UELAbilityGwilDexoVolley::OnArrow()
{
	const AELCharacterBase* Gwil = GetELCharacter();
	if (!IsActive() || !Gwil)
	{
		return;
	}

	// Next living target in turn; the arrow leaves the quiver on Gwil's back and curves to the weak point.
	AELCharacterBase* Target = nullptr;
	for (int32 Attempt = 0; Attempt < Targets.Num() && !Target; ++Attempt)
	{
		AELCharacterBase* Candidate = Targets[(ArrowsFired + Attempt) % Targets.Num()].Get();
		Target = Candidate && Candidate->IsAlive() ? Candidate : nullptr;
	}
	if (!Target)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
		return;
	}
	const AELEnemyCharacter* Enemy = Cast<AELEnemyCharacter>(Target);
	const FVector Aim = Enemy ? Enemy->GetWeakPointLocation() : Target->GetActorLocation();
	const FVector Muzzle = Gwil->GetActorLocation() + FVector(0.0f, 0.0f, Gwil->GetSimpleCollisionHalfHeight() * 0.9f) - Gwil->GetActorForwardVector() * 60.0f;
	FireShotAlong(Arrow, Muzzle, (Aim - Muzzle).GetSafeNormal(), 0.0f, Enemy ? Enemy->GetWeakPointComponent() : nullptr);
	++ArrowsFired;

	if (ArrowsFired >= ArrowCount)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
		return;
	}
	UAbilityTask_WaitDelay* NextTask = UAbilityTask_WaitDelay::WaitDelay(this, ArrowInterval);
	NextTask->OnFinish.AddDynamic(this, &UELAbilityGwilDexoVolley::OnArrow);
	NextTask->ReadyForActivation();
}

// ------------------------------------------------------------------------------------------------
// C - Coral Snare
// ------------------------------------------------------------------------------------------------

UELAbilityGwilCoralSnare::UELAbilityGwilCoralSnare()
{
	DisplayName = NSLOCTEXT("Afterform", "GwilCoralSnare", "Coral Snare");
	HudIcon = TEXT("Snare");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

	ResourceCost = 15.0f;
	CooldownDuration = 14.0f;
	CooldownTag = ELGameplayTags::CooldownSkillC;
}

void UELAbilityGwilCoralSnare::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Gwil = GetELCharacter();
	if (!Gwil || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// On the ground in front of Gwil (a downward trace finds it; without ground, at the feet).
	FaceAimDirection();
	const FVector Feet = Gwil->GetActorLocation() - FVector(0.0f, 0.0f, Gwil->GetSimpleCollisionHalfHeight());
	FVector Spot = Feet + Gwil->GetActorForwardVector().GetSafeNormal2D() * PlaceDistance;
	FHitResult Hit;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ELSnareGround), false, Gwil);
	if (Gwil->GetWorld()->LineTraceSingleByObjectType(Hit, Spot + FVector(0.0f, 0.0f, 300.0f), Spot - FVector(0.0f, 0.0f, 900.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
	{
		Spot = Hit.ImpactPoint;
	}
	else
	{
		Spot = Feet;
	}

	const FTransform TrapTransform(FRotator(0.0f, Gwil->GetActorRotation().Yaw, 0.0f), Spot + FVector(0.0f, 0.0f, 2.0f));
	if (AELSnareTrap* Trap = Gwil->GetWorld()->SpawnActorDeferred<AELSnareTrap>(AELSnareTrap::StaticClass(), TrapTransform))
	{
		Trap->SetPlacer(Gwil);
		Trap->FinishSpawning(TrapTransform);
	}
	// Down on one knee, the ring set on the ground in front.
	PlayMotionEverywhere(ELVoxelClips::SkillSnare, 0.6f);
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Z - Constellation Kasken
// ------------------------------------------------------------------------------------------------

UELAbilityGwilConstellation::UELAbilityGwilConstellation()
{
	DisplayName = NSLOCTEXT("Afterform", "GwilConstellation", "Constellation Kasken");
	HudIcon = TEXT("Constellation");
	Duration = 12.0f;
	AwakenedTag = ELGameplayTags::StateAwakeningConstellation;
}
