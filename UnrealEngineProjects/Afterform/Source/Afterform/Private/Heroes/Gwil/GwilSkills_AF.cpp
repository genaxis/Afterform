#include "Heroes/Gwil/GwilSkills_AF.h"

#include "GameFramework/CharacterMovementComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "World/SnareTrap_AF.h"

namespace GwilSkillStyle_AF
{
	/** Gwil's Focus aquamarine: the color of Dexo's living arrows. */
	static const FLinearColor DexoColor(0.25f, 1.0f, 0.75f);
}

// ------------------------------------------------------------------------------------------------
// Q - Ebb
// ------------------------------------------------------------------------------------------------

UAbilityGwilEbbLeap_AF::UAbilityGwilEbbLeap_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "GwilEbbLeap", "Ebb");
	HudIcon = TEXT("Ebb");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);

	Shot.Hit.Damage = 8.0f;
	Shot.Hit.PostureDamage = 6.0f;
	Shot.Hit.DamageType = GameplayTags_AF::DamageTypeProjectile;
	Shot.SlowSeconds = 3.0f;

	CooldownDuration = 8.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillQ;
}

void UAbilityGwilEbbLeap_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Character = GetELCharacter();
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
	PlayMotionEverywhere(VoxelClips_AF::SkillEbb, 0.47f);

	UAbilityTask_WaitDelay* ShootTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.12f);
	ShootTask->OnFinish.AddDynamic(this, &UAbilityGwilEbbLeap_AF::OnShoot);
	ShootTask->ReadyForActivation();
}

void UAbilityGwilEbbLeap_AF::OnShoot()
{
	FaceAimDirection();
	FireShot(Shot);
	PlayReleaseCosmetic(0.25f);

	UAbilityTask_WaitDelay* LandTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.35f);
	LandTask->OnFinish.AddDynamic(this, &UAbilityGwilEbbLeap_AF::OnLanded);
	LandTask->ReadyForActivation();
}

void UAbilityGwilEbbLeap_AF::OnLanded()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// X - Dexo Volley
// ------------------------------------------------------------------------------------------------

UAbilityGwilDexoVolley_AF::UAbilityGwilDexoVolley_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "GwilDexoVolley", "Dexo Volley");
	HudIcon = TEXT("Dexo");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	// The server knows the marks and spawns the arrows; the volley does not stop Gwil from shooting meanwhile.
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

	Arrow.Hit.Damage = 4.0f;
	Arrow.Hit.PostureDamage = 2.0f;
	Arrow.Hit.DamageType = GameplayTags_AF::DamageTypeProjectile;
	Arrow.Speed = 9000.0f;
	Arrow.Radius = 20.0f;
	Arrow.Range = 9000.0f;
	Arrow.VisualLength = 200.0f;
	Arrow.Color = GwilSkillStyle_AF::DexoColor;

	ResourceCost = 30.0f;
	CooldownDuration = 12.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillX;
}

void UAbilityGwilDexoVolley_AF::ChooseTargets()
{
	Targets.Reset();
	const ACharacterBase_AF* Gwil = GetELCharacter();
	if (!Gwil)
	{
		return;
	}

	// Marked enemies in range, closest first.
	TArray<ACharacterBase_AF*> Marked;
	for (TActorIterator<ACharacterBase_AF> It(Gwil->GetWorld()); It; ++It)
	{
		if (It->IsAlive() && Gwil->IsHostileTo(*It) && It->HasGameplayTag(GameplayTags_AF::StateMarked)
			&& FVector::Dist(It->GetActorLocation(), Gwil->GetActorLocation()) <= VolleyRange)
		{
			Marked.Add(*It);
		}
	}
	const FVector Origin = Gwil->GetActorLocation();
	Marked.Sort([Origin](const ACharacterBase_AF& A, const ACharacterBase_AF& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), Origin) < FVector::DistSquared(B.GetActorLocation(), Origin);
	});
	for (ACharacterBase_AF* Enemy : Marked)
	{
		Targets.Add(Enemy);
	}
	if (Targets.Num() > 0)
	{
		return;
	}

	// No mark: the enemy under the crosshair, or the nearest one in front - and Dexo marks it.
	ACharacterBase_AF* Chosen = FindAimedTarget(VolleyRange, 200.0f);
	if (!Chosen)
	{
		const TArray<AActor*> InFront = FindTargetsInFront(VolleyRange * 0.5f, VolleyRange * 0.5f, 1);
		Chosen = InFront.Num() > 0 ? Cast<ACharacterBase_AF>(InFront[0]) : nullptr;
	}
	if (Chosen)
	{
		Targets.Add(Chosen);
		if (UAbilitySystemComponent_AF* TargetAbilitySystem = Chosen->GetELAbilitySystem())
		{
			TargetAbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateMarked), MarkSeconds, true);
		}
	}
}

void UAbilityGwilDexoVolley_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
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
	PlayMotionEverywhere(VoxelClips_AF::SkillDexo, 0.6f);
	OnArrow();
}

void UAbilityGwilDexoVolley_AF::OnArrow()
{
	const ACharacterBase_AF* Gwil = GetELCharacter();
	if (!IsActive() || !Gwil)
	{
		return;
	}

	// Next living target in turn; the arrow leaves the quiver on Gwil's back and curves to the weak point.
	ACharacterBase_AF* Target = nullptr;
	for (int32 Attempt = 0; Attempt < Targets.Num() && !Target; ++Attempt)
	{
		ACharacterBase_AF* Candidate = Targets[(ArrowsFired + Attempt) % Targets.Num()].Get();
		Target = Candidate && Candidate->IsAlive() ? Candidate : nullptr;
	}
	if (!Target)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
		return;
	}
	const AEnemyCharacter_AF* Enemy = Cast<AEnemyCharacter_AF>(Target);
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
	NextTask->OnFinish.AddDynamic(this, &UAbilityGwilDexoVolley_AF::OnArrow);
	NextTask->ReadyForActivation();
}

// ------------------------------------------------------------------------------------------------
// C - Coral Snare
// ------------------------------------------------------------------------------------------------

UAbilityGwilCoralSnare_AF::UAbilityGwilCoralSnare_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "GwilCoralSnare", "Coral Snare");
	HudIcon = TEXT("Snare");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

	ResourceCost = 15.0f;
	CooldownDuration = 14.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillC;
}

void UAbilityGwilCoralSnare_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Gwil = GetELCharacter();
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
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(SnareGround_AF), false, Gwil);
	if (Gwil->GetWorld()->LineTraceSingleByObjectType(Hit, Spot + FVector(0.0f, 0.0f, 300.0f), Spot - FVector(0.0f, 0.0f, 900.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
	{
		Spot = Hit.ImpactPoint;
	}
	else
	{
		Spot = Feet;
	}

	const FTransform TrapTransform(FRotator(0.0f, Gwil->GetActorRotation().Yaw, 0.0f), Spot + FVector(0.0f, 0.0f, 2.0f));
	if (ASnareTrap_AF* Trap = Gwil->GetWorld()->SpawnActorDeferred<ASnareTrap_AF>(ASnareTrap_AF::StaticClass(), TrapTransform))
	{
		Trap->SetPlacer(Gwil);
		Trap->FinishSpawning(TrapTransform);
	}
	// Down on one knee, the ring set on the ground in front.
	PlayMotionEverywhere(VoxelClips_AF::SkillSnare, 0.6f);
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Z - Constellation Kasken
// ------------------------------------------------------------------------------------------------

UAbilityGwilConstellation_AF::UAbilityGwilConstellation_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "GwilConstellation", "Constellation Kasken");
	HudIcon = TEXT("Constellation");
	Duration = 12.0f;
	AwakenedTag = GameplayTags_AF::StateAwakeningConstellation;
}
