#include "Heroes/Lancer/LancerSkills_AF.h"

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Characters/CharacterBase_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Components/CapsuleComponent.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "GameFramework/RootMotionSource.h"
#include "World/FlyingModel_AF.h"
#include "World/LancerLine_AF.h"

namespace LancerSkillHelpers_AF
{
	/**
	 * Hostile living characters on a straight path: from Start along Direction for Length cm, Width cm to each side (their
	 * body counts), at most 6 m above or below. Nearest along the path first, at most MaxTargets.
	 */
	static TArray<AActor*> FindAlongPath(const ACharacterBase_AF* Self, const FVector& Start, const FVector& Direction, float Length, float Width, int32 MaxTargets)
	{
		TArray<TPair<float, AActor*>> Found;
		const FVector Along = Direction.GetSafeNormal2D();
		for (TActorIterator<ACharacterBase_AF> It(Self->GetWorld()); It; ++It)
		{
			ACharacterBase_AF* Other = *It;
			if (!Other->IsAlive() || !Self->IsHostileTo(Other))
			{
				continue;
			}
			// How far along the path and how far to its side (both on the ground plane).
			const FVector Offset = Other->GetActorLocation() - Start;
			const FVector Flat(Offset.X, Offset.Y, 0.0f);
			const float Distance = FVector::DotProduct(Flat, Along);
			const float Side = FMath::Abs(FVector::CrossProduct(Along, Flat).Z);
			const float Radius = Other->GetSimpleCollisionRadius();
			if (Distance >= -Radius && Distance <= Length + Radius && Side <= Width + Radius && FMath::Abs(Offset.Z) <= 600.0f)
			{
				Found.Emplace(Distance, Other);
			}
		}
		Found.Sort([](const TPair<float, AActor*>& A, const TPair<float, AActor*>& B) { return A.Key < B.Key; });
		TArray<AActor*> Result;
		for (const TPair<float, AActor*>& Entry : Found)
		{
			if (Result.Num() >= MaxTargets)
			{
				break;
			}
			Result.Add(Entry.Value);
		}
		return Result;
	}

	/** A voxel model of Lancer's (Utilities/ImportVoxelModels.py puts them under Art/Characters/Lancer), or null. */
	static UStaticMesh* LoadLancerModel(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Afterform/Art/Characters/Lancer/%s.%s"), Name, Name));
	}
}

// ------------------------------------------------------------------------------------------------
// Q - Ash Lunge
// ------------------------------------------------------------------------------------------------

UAbilityLancerLunge_AF::UAbilityLancerLunge_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "LancerLunge", "Thrust Through Ash");
	HudIcon = TEXT("Lunge");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateAttacking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateBlocking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackLight);

	Hit.Damage = 18.0f;
	Hit.PostureDamage = 16.0f;
	Hit.DamageType = GameplayTags_AF::DamageTypeWeapon;

	CooldownDuration = 7.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillQ;
}

void UAbilityLancerLunge_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Lancer = GetELCharacter();
	if (!Lancer || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Through every enemy on the way (its description): for the rush the body does not collide with other characters.
	// Without this a body met head-on stopped the rush after a few meters (2026-11-11).
	Lancer->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);

	// Straight where the player looks: the rush does not turn (GDD 18.8: longer, but turns worse).
	Lancer->FaceActionDirection();
	bFinished = false;
	LungeStart = Lancer->GetActorLocation();
	LungeDirection = Lancer->GetActorForwardVector().GetSafeNormal2D();
	UAbilityTask_ApplyRootMotionConstantForce* RushTask = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, TEXT("AshLunge"), LungeDirection, LungeDistance / LungeTime, LungeTime,
		false, nullptr, ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, 300.0f, false);
	RushTask->OnFinish.AddDynamic(this, &UAbilityLancerLunge_AF::OnLungeFinished);
	RushTask->ReadyForActivation();
	PlayMotionEverywhere(VoxelClips_AF::SkillLunge, LungeTime + 0.3f);

	UAbilityTask_WaitDelay* StrikeTask = UAbilityTask_WaitDelay::WaitDelay(this, LungeTime * 0.5f);
	StrikeTask->OnFinish.AddDynamic(this, &UAbilityLancerLunge_AF::OnStrikePath);
	StrikeTask->ReadyForActivation();

	// Safety net in case the movement is interrupted without finishing.
	UAbilityTask_WaitDelay* SafetyTask = UAbilityTask_WaitDelay::WaitDelay(this, LungeTime + 0.15f);
	SafetyTask->OnFinish.AddDynamic(this, &UAbilityLancerLunge_AF::OnLungeFinished);
	SafetyTask->ReadyForActivation();
}

void UAbilityLancerLunge_AF::OnStrikePath()
{
	const ACharacterBase_AF* Lancer = GetELCharacter();
	if (!Lancer || !CurrentActorInfo || !CurrentActorInfo->IsNetAuthority())
	{
		return;
	}
	// The whole path, a little beyond its end: the spear reaches ahead of the body.
	for (AActor* Target : LancerSkillHelpers_AF::FindAlongPath(Lancer, LungeStart, LungeDirection, LungeDistance + 300.0f, PathWidth, MaxTargets))
	{
		ApplyHitToTarget(Target, Hit);
	}
}

void UAbilityLancerLunge_AF::OnLungeFinished()
{
	if (!bFinished)
	{
		bFinished = true;
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
}

void UAbilityLancerLunge_AF::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// The body is solid again.
	if (ACharacterBase_AF* Lancer = GetELCharacter())
	{
		Lancer->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

// ------------------------------------------------------------------------------------------------
// X - Hold the Line
// ------------------------------------------------------------------------------------------------

UAbilityLancerHoldLine_AF::UAbilityLancerHoldLine_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "LancerHoldLine", "Hold the Line");
	HudIcon = TEXT("HoldLine");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);

	ResourceCost = 20.0f;
	CooldownDuration = 14.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillX;
}

void UAbilityLancerHoldLine_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Lancer = GetELCharacter();
	if (!Lancer || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	Lancer->FaceActionDirection();
	PlayMotionEverywhere(VoxelClips_AF::SkillPlant, PlantTime, true);

	if (ActorInfo->IsNetAuthority())
	{
		// The line runs across Lancer's front, LineDistance ahead, centered on him; it starts at its left end.
		const FVector Forward = Lancer->GetActorForwardVector().GetSafeNormal2D();
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
		const FVector Feet = Lancer->GetActorLocation() - FVector(0.0f, 0.0f, Lancer->GetSimpleCollisionHalfHeight());
		const FVector LeftEnd = Feet + Forward * LineDistance - Right * LineLength * 0.5f;
		const FTransform Transform(Right.Rotation(), LeftEnd);
		if (ALancerLine_AF* Line = Lancer->GetWorld()->SpawnActorDeferred<ALancerLine_AF>(ALancerLine_AF::StaticClass(), Transform, Lancer, Lancer))
		{
			Line->Mode = ELancerLineMode_AF::Barrier;
			Line->Length = LineLength;
			Line->Width = 70.0f;
			Line->Duration = LineSeconds;
			Line->FinishSpawning(Transform);
		}
	}

	UAbilityTask_WaitDelay* PlantTask = UAbilityTask_WaitDelay::WaitDelay(this, PlantTime);
	PlantTask->OnFinish.AddDynamic(this, &UAbilityLancerHoldLine_AF::OnPlanted);
	PlantTask->ReadyForActivation();
}

void UAbilityLancerHoldLine_AF::OnPlanted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// C - Thrown Raito
// ------------------------------------------------------------------------------------------------

UAbilityLancerThrow_AF::UAbilityLancerThrow_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "LancerThrow", "Thrown Raito");
	HudIcon = TEXT("ThrowSpear");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateAttacking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateBlocking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackLight);
	MuzzleOffset = FVector(120.0f, -60.0f, 220.0f);

	Hit.Damage = 24.0f;
	Hit.PostureDamage = 20.0f;
	Hit.DamageType = GameplayTags_AF::DamageTypeProjectile;

	ResourceCost = 30.0f;
	CooldownDuration = 12.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillC;
}

void UAbilityLancerThrow_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Lancer = GetELCharacter();
	if (!Lancer || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();
	PullDistance = 0.0f;
	// The arm goes back and the spear leaves the hand at ~45% of the motion.
	PlayMotionEverywhere(VoxelClips_AF::SkillThrow, ReleaseTime / 0.45f);

	UAbilityTask_WaitDelay* ReleaseTask = UAbilityTask_WaitDelay::WaitDelay(this, ReleaseTime);
	ReleaseTask->OnFinish.AddDynamic(this, &UAbilityLancerThrow_AF::OnRelease);
	ReleaseTask->ReadyForActivation();
}

void UAbilityLancerThrow_AF::OnRelease()
{
	ACharacterBase_AF* Lancer = GetELCharacter();
	if (!Lancer)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	// Along the crosshair, level; a wall stops the spear.
	ComputeShot(ThrowRange, Muzzle, Direction);
	Direction = Direction.GetSafeNormal2D();
	float Length = ThrowRange;
	FHitResult Wall;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(LancerThrow_AF), false, Lancer);
	if (Lancer->GetWorld()->LineTraceSingleByObjectType(Wall, Muzzle, Muzzle + Direction * ThrowRange, FCollisionObjectQueryParams(ECC_WorldStatic), Query))
	{
		Length = Wall.Distance;
	}

	// Every enemy on the line is pierced; Lancer will follow to the farthest one (both machines find the same line).
	const TArray<AActor*> Pierced = LancerSkillHelpers_AF::FindAlongPath(Lancer, Muzzle, Direction, Length, LineRadius, MaxTargets);
	if (Pierced.Num() > 0)
	{
		const AActor* Last = Pierced.Last();
		PullDistance = FMath::Clamp(FVector::Dist2D(Lancer->GetActorLocation(), Last->GetActorLocation()) - Last->GetSimpleCollisionRadius() - StopShort, 0.0f, ThrowRange);
	}
	if (CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		for (AActor* Target : Pierced)
		{
			ApplyHitToTarget(Target, Hit);
		}
		// Raito in flight (every machine sees it): flat and fast, a slight arc.
		if (UStaticMesh* Spear = LancerSkillHelpers_AF::LoadLancerModel(TEXT("SM_Raito")))
		{
			const FTransform Transform(Direction.Rotation(), Muzzle);
			if (AFlyingModel_AF* Flight = Lancer->GetWorld()->SpawnActorDeferred<AFlyingModel_AF>(AFlyingModel_AF::StaticClass(), Transform, Lancer))
			{
				Flight->Configure(Spear, Muzzle, Muzzle + Direction * Length, FMath::Max(Length / 9000.0f, 0.08f), 60.0f, 1.0f);
				Flight->FinishSpawning(Transform);
			}
		}
	}

	UAbilityTask_WaitDelay* PullTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.12f);
	PullTask->OnFinish.AddDynamic(this, &UAbilityLancerThrow_AF::OnPull);
	PullTask->ReadyForActivation();
}

void UAbilityLancerThrow_AF::OnPull()
{
	if (PullDistance < 50.0f)
	{
		OnFinished();
		return;
	}
	UAbilityTask_ApplyRootMotionConstantForce* PullTask = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, TEXT("RaitoPull"), Direction, PullDistance / PullTime, PullTime,
		false, nullptr, ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, 300.0f, false);
	PullTask->OnFinish.AddDynamic(this, &UAbilityLancerThrow_AF::OnFinished);
	PullTask->ReadyForActivation();
}

void UAbilityLancerThrow_AF::OnFinished()
{
	if (IsActive())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
}

// ------------------------------------------------------------------------------------------------
// Z - Sky Pierce
// ------------------------------------------------------------------------------------------------

UAbilityLancerSkyPierce_AF::UAbilityLancerSkyPierce_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "LancerSkyPierce", "Skyward Pierce");
	HudIcon = TEXT("SkyPierce");
	Duration = 10.0f;
	AwakenedTag = GameplayTags_AF::StateAwakeningSkyPierce;

	DiveHit.Damage = 30.0f;
	DiveHit.PostureDamage = 40.0f;
	DiveHit.DamageType = GameplayTags_AF::DamageTypeHeavy;
}

void UAbilityLancerSkyPierce_AF::OnAwaken()
{
	ACharacterBase_AF* Lancer = GetELCharacter();
	if (!Lancer)
	{
		return;
	}
	// Along where the player looks (yaw only).
	const AController* Controller = Lancer->GetController();
	const FVector Forward = FRotator(0.0f, Controller ? Controller->GetControlRotation().Yaw : Lancer->GetActorRotation().Yaw, 0.0f).Vector();
	const FVector Feet = Lancer->GetActorLocation() - FVector(0.0f, 0.0f, Lancer->GetSimpleCollisionHalfHeight());

	// The dragon comes from high behind Lancer and dives low along the line.
	if (UStaticMesh* Dragon = LancerSkillHelpers_AF::LoadLancerModel(TEXT("SM_LancerDragon")))
	{
		const FVector Start = Feet - Forward * 1500.0f + FVector(0.0f, 0.0f, 1800.0f);
		const FVector End = Feet + Forward * DiveLength + FVector(0.0f, 0.0f, 200.0f);
		const FTransform Transform(Forward.Rotation(), Start);
		if (AFlyingModel_AF* Flight = Lancer->GetWorld()->SpawnActorDeferred<AFlyingModel_AF>(AFlyingModel_AF::StaticClass(), Transform, Lancer))
		{
			Flight->Configure(Dragon, Start, End, 0.9f, -400.0f, 1.0f);
			Flight->FinishSpawning(Transform);
		}
	}
	for (AActor* Target : LancerSkillHelpers_AF::FindAlongPath(Lancer, Lancer->GetActorLocation(), Forward, DiveLength, DiveWidth, 12))
	{
		ApplyHitToTarget(Target, DiveHit);
	}
}
