#include "AbilitySystem/Abilities/ELAbilityRanged.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitInputRelease.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "AbilitySystem/Effects/ELGameplayEffects.h"
#include "Characters/ELCharacterBase.h"
#include "Characters/ELCharacterData.h"
#include "Characters/ELHeroCharacter.h"
#include "Core/ELGameplayTags.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "World/ELProjectile.h"

namespace ELRangedHelpers
{
	/** Object types an aim check can hit: world geometry and characters. */
	static FCollisionObjectQueryParams MakeAimObjectParams()
	{
		FCollisionObjectQueryParams ObjectParams;
		ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
		ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);
		ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
		return ObjectParams;
	}

	/**
	 * Decides what an aim check hit along its line: returns false for things the aim passes through
	 * (allies, the dead, flying projectiles), true for a valid stop (an enemy or a wall).
	 */
	static bool IsAimStop(const AELCharacterBase& Shooter, const AActor* HitActor)
	{
		if (!HitActor || HitActor->IsA<AELProjectile>())
		{
			return false;
		}

		if (const AELCharacterBase* Other = Cast<AELCharacterBase>(HitActor))
		{
			return Shooter.IsHostileTo(Other) && Other->IsAlive();
		}
		return true;
	}

	/** Color of a focused arrow: Gwil's Focus aquamarine. */
	static const FLinearColor FocusedColor(0.25f, 1.0f, 0.75f);
}

// ------------------------------------------------------------------------------------------------
// Ranged base
// ------------------------------------------------------------------------------------------------

bool UELAbilityRangedBase::GetAimViewPoint(FVector& OutLocation, FRotator& OutRotation) const
{
	const AELCharacterBase* Character = GetELCharacter();
	if (!Character)
	{
		return false;
	}

	// For a player this is the camera; on the server it is the camera position the client last reported.
	if (const AController* Controller = Character->GetController())
	{
		Controller->GetPlayerViewPoint(OutLocation, OutRotation);
		return true;
	}

	Character->GetActorEyesViewPoint(OutLocation, OutRotation);
	return true;
}

void UELAbilityRangedBase::ComputeShot(float Range, FVector& OutMuzzle, FVector& OutDirection) const
{
	const AELCharacterBase* Character = GetELCharacter();
	UWorld* World = Character ? Character->GetWorld() : nullptr;
	FVector ViewLocation;
	FRotator ViewRotation;
	if (!World || !GetAimViewPoint(ViewLocation, ViewRotation))
	{
		OutMuzzle = Character ? Character->GetActorLocation() : FVector::ZeroVector;
		OutDirection = Character ? Character->GetActorForwardVector() : FVector::ForwardVector;
		return;
	}

	const FVector ViewDirection = ViewRotation.Vector();
	OutMuzzle = Character->GetActorTransform().TransformPosition(MuzzleOffset);

	// Start the aim check level with the hero, so nothing between the camera and the hero is "aimed at".
	const float SkipDistance = FMath::Max(FVector::DotProduct(Character->GetActorLocation() - ViewLocation, ViewDirection), 0.0f);
	const FVector TraceStart = ViewLocation + ViewDirection * SkipDistance;
	const FVector TraceEnd = TraceStart + ViewDirection * Range;

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ELAimShot), false, Character);
	TArray<FHitResult> Hits;
	World->LineTraceMultiByObjectType(Hits, TraceStart, TraceEnd, ELRangedHelpers::MakeAimObjectParams(), QueryParams);
	Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Distance < B.Distance; });

	FVector AimPoint = TraceEnd;
	for (const FHitResult& Hit : Hits)
	{
		if (ELRangedHelpers::IsAimStop(*Character, Hit.GetActor()))
		{
			AimPoint = Hit.ImpactPoint;
			break;
		}
	}

	// The arrow leaves the bow and flies to the point under the crosshair.
	OutDirection = (AimPoint - OutMuzzle).GetSafeNormal();
	if (FVector::DotProduct(OutDirection, ViewDirection) < 0.5f)
	{
		// The point is beside or behind the bow (enemy hugging the hero): shoot along the camera instead.
		OutDirection = ViewDirection;
	}
}

AELCharacterBase* UELAbilityRangedBase::FindAimedTarget(float Range, float Radius) const
{
	const AELCharacterBase* Character = GetELCharacter();
	UWorld* World = Character ? Character->GetWorld() : nullptr;
	FVector ViewLocation;
	FRotator ViewRotation;
	if (!World || !GetAimViewPoint(ViewLocation, ViewRotation))
	{
		return nullptr;
	}

	const FVector ViewDirection = ViewRotation.Vector();
	const float SkipDistance = FMath::Max(FVector::DotProduct(Character->GetActorLocation() - ViewLocation, ViewDirection), 0.0f);
	const FVector TraceStart = ViewLocation + ViewDirection * SkipDistance;
	const FVector TraceEnd = TraceStart + ViewDirection * Range;

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ELAimTarget), false, Character);
	TArray<FHitResult> Hits;
	World->SweepMultiByObjectType(Hits, TraceStart, TraceEnd, FQuat::Identity, ELRangedHelpers::MakeAimObjectParams(), FCollisionShape::MakeSphere(Radius), QueryParams);
	Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Distance < B.Distance; });

	for (const FHitResult& Hit : Hits)
	{
		AActor* HitActor = Hit.GetActor();
		if (!ELRangedHelpers::IsAimStop(*Character, HitActor))
		{
			continue;
		}

		// The first real stop decides: an enemy is the target, a wall hides everything behind it.
		return Cast<AELCharacterBase>(HitActor);
	}
	return nullptr;
}

void UELAbilityRangedBase::FaceAimDirection() const
{
	AELCharacterBase* Character = GetELCharacter();
	FVector ViewLocation;
	FRotator ViewRotation;
	if (Character && GetAimViewPoint(ViewLocation, ViewRotation))
	{
		Character->SetActorRotation(FRotator(0.0f, ViewRotation.Yaw, 0.0f));
	}
}

AELProjectile* UELAbilityRangedBase::FireShot(const FELShotParameters& Shot, float WeakPointResourceBonus) const
{
	if (!GetELCharacter() || !CurrentActorInfo || !CurrentActorInfo->IsNetAuthority())
	{
		return nullptr;
	}
	FVector Muzzle;
	FVector Direction;
	ComputeShot(Shot.Range, Muzzle, Direction);
	return FireShotAlong(Shot, Muzzle, Direction, WeakPointResourceBonus);
}

AELProjectile* UELAbilityRangedBase::FireShotAlong(const FELShotParameters& Shot, const FVector& Muzzle, const FVector& Direction, float WeakPointResourceBonus, USceneComponent* HomingTarget) const
{
	AELCharacterBase* Character = GetELCharacter();
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	if (!Character || !AbilitySystem || !CurrentActorInfo || !CurrentActorInfo->IsNetAuthority())
	{
		return nullptr;
	}

	// Prepare the damage now; the projectile applies it when it touches an enemy.
	FGameplayEffectContextHandle Context = MakeEffectContext(CurrentSpecHandle, CurrentActorInfo);
	Context.AddOrigin(Muzzle);
	FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(UELDamageEffect::StaticClass(), GetAbilityLevel(), Context);
	if (!Spec.IsValid())
	{
		return nullptr;
	}
	Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataDamage, Shot.Hit.Damage);
	Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataPosture, Shot.Hit.PostureDamage);
	Spec.Data->AddDynamicAssetTag(Shot.Hit.DamageType.IsValid() ? Shot.Hit.DamageType : ELGameplayTags::DamageTypeProjectile);

	FELProjectileSettings Settings;
	Settings.Speed = Shot.Speed;
	Settings.Radius = Shot.Radius;
	Settings.Range = Shot.Range;
	Settings.MaxTargets = Shot.MaxTargets;
	Settings.bCanHitWeakPoints = true;
	Settings.WeakPointResourceBonus = WeakPointResourceBonus;
	Settings.Color = Shot.Color;
	Settings.VisualLength = Shot.VisualLength;
	Settings.SlowSeconds = Shot.SlowSeconds;
	Settings.MarkSeconds = Shot.MarkSeconds;

	// Heroes with a voxel arrow model shoot it instead of a glowing streak. The model's tip is its -Y side.
	const AELHeroCharacter* Hero = Cast<AELHeroCharacter>(Character);
	if (const UELHeroData* HeroData = Hero ? Hero->GetHeroData() : nullptr)
	{
		Settings.VisualModel = HeroData->ProjectileModel;
		Settings.VisualModelRotation = FRotator(0.0f, 90.0f, 0.0f);
	}

	const FTransform SpawnTransform(Direction.Rotation(), Muzzle);
	AELProjectile* Projectile = Character->GetWorld()->SpawnActorDeferred<AELProjectile>(AELProjectile::StaticClass(), SpawnTransform, Character, Character, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Projectile)
	{
		Projectile->Configure(Character, Spec, Settings);
		Projectile->SetHomingTarget(HomingTarget, Shot.Speed * 4.0f);
		Projectile->FinishSpawning(SpawnTransform);
	}
	return Projectile;
}

void UELAbilityRangedBase::PlayReleaseCosmetic(float Duration) const
{
	AELCharacterBase* Character = GetELCharacter();
	if (!Character)
	{
		return;
	}

	if (Character->IsLocallyControlled())
	{
		Character->PlayWeaponSwing(Duration, 0.0f, false);
	}
	if (CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		Character->MulticastPlayWeaponSwing(Duration, 0.0f, false);
	}
}

// ------------------------------------------------------------------------------------------------
// Quick shot
// ------------------------------------------------------------------------------------------------

UELAbilityQuickShot::UELAbilityQuickShot()
{
	DisplayName = NSLOCTEXT("Afterform", "AbilityQuickShot", "Shot");
	HudIcon = TEXT("Arrow");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilityAttackLight));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);

	Shot.Hit.Damage = 9.0f;
	Shot.Hit.PostureDamage = 5.0f;
	Shot.Hit.DamageType = ELGameplayTags::DamageTypeProjectile;
}

void UELAbilityQuickShot::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	FaceAimDirection();

	// The arrow flies on release: if the button stays down, the charged shot takes over instead.
	UAbilityTask_WaitInputRelease* ReleaseTask = UAbilityTask_WaitInputRelease::WaitInputRelease(this, true);
	ReleaseTask->OnRelease.AddDynamic(this, &UELAbilityQuickShot::OnReleased);
	ReleaseTask->ReadyForActivation();
}

void UELAbilityQuickShot::OnReleased(float TimeHeld)
{
	FaceAimDirection();
	FireShot(Shot);
	PlayReleaseCosmetic(0.2f);

	UAbilityTask_WaitDelay* RecoveryTask = UAbilityTask_WaitDelay::WaitDelay(this, RecoveryTime);
	RecoveryTask->OnFinish.AddDynamic(this, &UELAbilityQuickShot::OnRecovered);
	RecoveryTask->ReadyForActivation();
}

void UELAbilityQuickShot::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Charged shot
// ------------------------------------------------------------------------------------------------

UELAbilityChargedShot::UELAbilityChargedShot()
{
	DisplayName = NSLOCTEXT("Afterform", "AbilityChargedShot", "Charged Shot");
	HudIcon = TEXT("BowDraw");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilityAttackHeavy));
	ActivationOwnedTags.AddTag(ELGameplayTags::StateAttacking);
	ActivationOwnedTags.AddTag(ELGameplayTags::StateDrawing);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);

	// Holding the attack button turns the pending quick shot into the charged one.
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackLight);

	MinShot.Hit.Damage = 14.0f;
	MinShot.Hit.PostureDamage = 10.0f;
	MinShot.Hit.DamageType = ELGameplayTags::DamageTypeHeavy;
	MinShot.Speed = 19500.0f;
	MinShot.Radius = 27.0f;
	MinShot.Range = 21000.0f;
	MinShot.VisualLength = 330.0f;

	FullHit.Damage = 32.0f;
	FullHit.PostureDamage = 30.0f;
	FullHit.DamageType = ELGameplayTags::DamageTypeHeavy;

	CooldownDuration = 0.3f;
	CooldownTag = ELGameplayTags::CooldownHeavy;
}

void UELAbilityChargedShot::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	DrawStartTime = GetWorld()->GetTimeSeconds();
	FaceAimDirection();

	UAbilityTask_WaitInputRelease* ReleaseTask = UAbilityTask_WaitInputRelease::WaitInputRelease(this, true);
	ReleaseTask->OnRelease.AddDynamic(this, &UELAbilityChargedShot::OnReleased);
	ReleaseTask->ReadyForActivation();
}

float UELAbilityChargedShot::GetChargeFraction() const
{
	if (!IsActive() || DrawStartTime < 0.0f || !GetWorld())
	{
		return 0.0f;
	}
	return FMath::Clamp((GetWorld()->GetTimeSeconds() - DrawStartTime) / GetEffectiveDrawTime(), 0.0f, 1.0f);
}

float UELAbilityChargedShot::GetEffectiveDrawTime() const
{
	// Constellation Kasken (Gwil's Awakening): the bow draws 30% faster.
	return FullDrawTime * (OwnerHasTag(ELGameplayTags::StateAwakeningConstellation) ? 0.7f : 1.0f);
}

void UELAbilityChargedShot::OnReleased(float TimeHeld)
{
	DrawStartTime = -1.0f;
	const float DrawTime = GetEffectiveDrawTime();
	const float Charge = FMath::Clamp(TimeHeld / DrawTime, 0.0f, 1.0f);
	const bool bFullDraw = TimeHeld >= DrawTime;
	const bool bConstellation = OwnerHasTag(ELGameplayTags::StateAwakeningConstellation);

	FaceAimDirection();
	if (CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		FELShotParameters ArrowShot = MinShot;
		ArrowShot.Hit.Damage = FMath::Lerp(MinShot.Hit.Damage, FullHit.Damage, Charge);
		ArrowShot.Hit.PostureDamage = FMath::Lerp(MinShot.Hit.PostureDamage, FullHit.PostureDamage, Charge);

		// A full draw with enough resource becomes a focused, piercing arrow. The server owns the resource.
		UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
		bool bFound = false;
		const float CurrentResource = AbilitySystem ? AbilitySystem->GetGameplayAttributeValue(UELResourceSet::GetResourceAttribute(), bFound) : 0.0f;
		// Under the Constellation the focused arrow costs nothing, and every arrow marks what it hits.
		if (bConstellation)
		{
			ArrowShot.MarkSeconds = ConstellationMarkSeconds;
		}
		if (bFullDraw && bFound && FocusedResourceCost > 0.0f && (bConstellation || CurrentResource >= FocusedResourceCost))
		{
			if (!bConstellation)
			{
				AbilitySystem->ChangeResource(-FocusedResourceCost);
			}
			ArrowShot.MaxTargets = FocusedMaxTargets;
			ArrowShot.Hit.Damage *= FocusedDamageMultiplier;
			ArrowShot.Color = ELRangedHelpers::FocusedColor;
			ArrowShot.VisualLength = 480.0f;
		}

		FireShot(ArrowShot, GetWeakPointResourceBonus(Charge));
	}
	PlayReleaseCosmetic(0.3f);

	UAbilityTask_WaitDelay* RecoveryTask = UAbilityTask_WaitDelay::WaitDelay(this, RecoveryTime);
	RecoveryTask->OnFinish.AddDynamic(this, &UELAbilityChargedShot::OnRecovered);
	RecoveryTask->ReadyForActivation();
}

void UELAbilityChargedShot::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Aim
// ------------------------------------------------------------------------------------------------

UELAbilityAim::UELAbilityAim()
{
	DisplayName = NSLOCTEXT("Afterform", "AbilityAim", "Aim");
	HudIcon = TEXT("Eye");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilityAim));
	ActivationOwnedTags.AddTag(ELGameplayTags::StateAiming);
}

void UELAbilityAim::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UAbilityTask_WaitInputRelease* ReleaseTask = UAbilityTask_WaitInputRelease::WaitInputRelease(this, true);
	ReleaseTask->OnRelease.AddDynamic(this, &UELAbilityAim::OnReleased);
	ReleaseTask->ReadyForActivation();

	// Marks change the world for everybody, so only the server decides them.
	if (ActorInfo->IsNetAuthority())
	{
		ScanTarget.Reset();
		ScanTime = 0.0f;
		ScheduleScan();
	}
}

void UELAbilityAim::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	ScanTarget.Reset();
	ScanTime = 0.0f;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UELAbilityAim::OnReleased(float TimeHeld)
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UELAbilityAim::ScheduleScan()
{
	UAbilityTask_WaitDelay* ScanTask = UAbilityTask_WaitDelay::WaitDelay(this, ScanInterval);
	ScanTask->OnFinish.AddDynamic(this, &UELAbilityAim::OnScan);
	ScanTask->ReadyForActivation();
}

void UELAbilityAim::OnScan()
{
	if (!IsActive())
	{
		return;
	}

	AELCharacterBase* Target = FindAimedTarget(MarkRange, MarkAimRadius);
	if (Target && Target == ScanTarget.Get())
	{
		ScanTime += ScanInterval;
	}
	else
	{
		ScanTarget = Target;
		ScanTime = Target ? ScanInterval : 0.0f;
	}

	// Scouting: a steady look marks the enemy. Already marked enemies are not re-marked (no free resource).
	UELAbilitySystemComponent* TargetAbilitySystem = Target ? Target->GetELAbilitySystem() : nullptr;
	if (TargetAbilitySystem && ScanTime >= MarkAimTime - KINDA_SMALL_NUMBER && !Target->HasGameplayTag(ELGameplayTags::StateMarked))
	{
		TargetAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateMarked), MarkDuration, true);

		if (UELAbilitySystemComponent* OwnAbilitySystem = GetELAbilitySystem())
		{
			FGameplayEventData Payload;
			Payload.EventTag = ELGameplayTags::EventTargetMarked;
			Payload.Instigator = GetAvatarActorFromActorInfo();
			Payload.Target = Target;
			OwnAbilitySystem->HandleGameplayEvent(ELGameplayTags::EventTargetMarked, &Payload);
		}
	}

	ScheduleScan();
}
