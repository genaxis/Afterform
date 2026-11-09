#include "AbilitySystem/Abilities/AbilityRanged_AF.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitInputRelease.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "World/Projectile_AF.h"

namespace RangedHelpers_AF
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
	static bool IsAimStop(const ACharacterBase_AF& Shooter, const AActor* HitActor)
	{
		if (!HitActor || HitActor->IsA<AProjectile_AF>())
		{
			return false;
		}

		if (const ACharacterBase_AF* Other = Cast<ACharacterBase_AF>(HitActor))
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

bool UAbilityRangedBase_AF::GetAimViewPoint(FVector& OutLocation, FRotator& OutRotation) const
{
	const ACharacterBase_AF* Character = GetELCharacter();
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

void UAbilityRangedBase_AF::ComputeShot(float Range, FVector& OutMuzzle, FVector& OutDirection) const
{
	const ACharacterBase_AF* Character = GetELCharacter();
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

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(AimShot_AF), false, Character);
	TArray<FHitResult> Hits;
	World->LineTraceMultiByObjectType(Hits, TraceStart, TraceEnd, RangedHelpers_AF::MakeAimObjectParams(), QueryParams);
	Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Distance < B.Distance; });

	FVector AimPoint = TraceEnd;
	for (const FHitResult& Hit : Hits)
	{
		if (RangedHelpers_AF::IsAimStop(*Character, Hit.GetActor()))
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

ACharacterBase_AF* UAbilityRangedBase_AF::FindAimedTarget(float Range, float Radius) const
{
	const ACharacterBase_AF* Character = GetELCharacter();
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

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(AimTarget_AF), false, Character);
	TArray<FHitResult> Hits;
	World->SweepMultiByObjectType(Hits, TraceStart, TraceEnd, FQuat::Identity, RangedHelpers_AF::MakeAimObjectParams(), FCollisionShape::MakeSphere(Radius), QueryParams);
	Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Distance < B.Distance; });

	for (const FHitResult& Hit : Hits)
	{
		AActor* HitActor = Hit.GetActor();
		if (!RangedHelpers_AF::IsAimStop(*Character, HitActor))
		{
			continue;
		}

		// The first real stop decides: an enemy is the target, a wall hides everything behind it.
		return Cast<ACharacterBase_AF>(HitActor);
	}
	return nullptr;
}

void UAbilityRangedBase_AF::FaceAimDirection() const
{
	ACharacterBase_AF* Character = GetELCharacter();
	FVector ViewLocation;
	FRotator ViewRotation;
	if (Character && GetAimViewPoint(ViewLocation, ViewRotation))
	{
		Character->SetActorRotation(FRotator(0.0f, ViewRotation.Yaw, 0.0f));
	}
}

AProjectile_AF* UAbilityRangedBase_AF::FireShot(const FShotParameters_AF& Shot, float WeakPointResourceBonus) const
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

AProjectile_AF* UAbilityRangedBase_AF::FireShotAlong(const FShotParameters_AF& Shot, const FVector& Muzzle, const FVector& Direction, float WeakPointResourceBonus, USceneComponent* HomingTarget) const
{
	ACharacterBase_AF* Character = GetELCharacter();
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	if (!Character || !AbilitySystem || !CurrentActorInfo || !CurrentActorInfo->IsNetAuthority())
	{
		return nullptr;
	}

	// Prepare the damage now; the projectile applies it when it touches an enemy.
	FGameplayEffectContextHandle Context = MakeEffectContext(CurrentSpecHandle, CurrentActorInfo);
	Context.AddOrigin(Muzzle);
	FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(UDamageEffect_AF::StaticClass(), GetAbilityLevel(), Context);
	if (!Spec.IsValid())
	{
		return nullptr;
	}
	Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataDamage, Shot.Hit.Damage);
	Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataPosture, Shot.Hit.PostureDamage);
	Spec.Data->AddDynamicAssetTag(Shot.Hit.DamageType.IsValid() ? Shot.Hit.DamageType : GameplayTags_AF::DamageTypeProjectile);

	FProjectileSettings_AF Settings;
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
	const AHeroCharacter_AF* Hero = Cast<AHeroCharacter_AF>(Character);
	if (const UHeroData_AF* HeroData = Hero ? Hero->GetHeroData() : nullptr)
	{
		Settings.VisualModel = HeroData->ProjectileModel;
		Settings.VisualModelRotation = FRotator(0.0f, 90.0f, 0.0f);
	}

	// Point-blank (2026-11-09, found by the hero audit): a long barrel puts the muzzle past an enemy who stands close, and a
	// shot born inside a body never touches it. When a body stands between the chest and the muzzle, the shot leaves the chest.
	FVector Start = Muzzle;
	const FVector Chest(Character->GetActorLocation().X, Character->GetActorLocation().Y, Muzzle.Z);
	const FVector Near = Chest + Direction.GetSafeNormal2D() * (Character->GetSimpleCollisionRadius() + 30.0f);
	FCollisionQueryParams CloseParams(SCENE_QUERY_STAT(PointBlank_AF), false, Character);
	TArray<FHitResult> CloseHits;
	Character->GetWorld()->SweepMultiByObjectType(CloseHits, Near, Muzzle, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(FMath::Max(Shot.Radius, 20.0f)), CloseParams);
	for (const FHitResult& Hit : CloseHits)
	{
		if (const ACharacterBase_AF* Other = Cast<ACharacterBase_AF>(Hit.GetActor()); Other && Other != Character && Other->IsAlive())
		{
			Start = Near;
			break;
		}
	}
	const FTransform SpawnTransform(Direction.Rotation(), Start);
	AProjectile_AF* Projectile = Character->GetWorld()->SpawnActorDeferred<AProjectile_AF>(AProjectile_AF::StaticClass(), SpawnTransform, Character, Character, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Projectile)
	{
		Projectile->Configure(Character, Spec, Settings);
		Projectile->SetHomingTarget(HomingTarget, Shot.Speed * 4.0f);
		Projectile->FinishSpawning(SpawnTransform);
	}
	return Projectile;
}

void UAbilityRangedBase_AF::PlayReleaseCosmetic(float Duration) const
{
	ACharacterBase_AF* Character = GetELCharacter();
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

UAbilityQuickShot_AF::UAbilityQuickShot_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "AbilityQuickShot", "Shot");
	HudIcon = TEXT("Arrow");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilityAttackLight));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);

	Shot.Hit.Damage = 9.0f;
	Shot.Hit.PostureDamage = 5.0f;
	Shot.Hit.DamageType = GameplayTags_AF::DamageTypeProjectile;
}

void UAbilityQuickShot_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	FaceAimDirection();

	// The arrow flies on release: if the button stays down, the charged shot takes over instead.
	UAbilityTask_WaitInputRelease* ReleaseTask = UAbilityTask_WaitInputRelease::WaitInputRelease(this, true);
	ReleaseTask->OnRelease.AddDynamic(this, &UAbilityQuickShot_AF::OnReleased);
	ReleaseTask->ReadyForActivation();
}

void UAbilityQuickShot_AF::OnReleased(float TimeHeld)
{
	FaceAimDirection();
	FireShot(Shot);
	PlayReleaseCosmetic(0.2f);

	UAbilityTask_WaitDelay* RecoveryTask = UAbilityTask_WaitDelay::WaitDelay(this, RecoveryTime);
	RecoveryTask->OnFinish.AddDynamic(this, &UAbilityQuickShot_AF::OnRecovered);
	RecoveryTask->ReadyForActivation();
}

void UAbilityQuickShot_AF::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Charged shot
// ------------------------------------------------------------------------------------------------

UAbilityChargedShot_AF::UAbilityChargedShot_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "AbilityChargedShot", "Charged Shot");
	HudIcon = TEXT("BowDraw");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilityAttackHeavy));
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateAttacking);
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateDrawing);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);

	// Holding the attack button turns the pending quick shot into the charged one.
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackLight);

	MinShot.Hit.Damage = 14.0f;
	MinShot.Hit.PostureDamage = 10.0f;
	MinShot.Hit.DamageType = GameplayTags_AF::DamageTypeHeavy;
	MinShot.Speed = 19500.0f;
	MinShot.Radius = 27.0f;
	MinShot.Range = 21000.0f;
	MinShot.VisualLength = 330.0f;

	FullHit.Damage = 32.0f;
	FullHit.PostureDamage = 30.0f;
	FullHit.DamageType = GameplayTags_AF::DamageTypeHeavy;

	CooldownDuration = 0.3f;
	CooldownTag = GameplayTags_AF::CooldownHeavy;
}

void UAbilityChargedShot_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	DrawStartTime = GetWorld()->GetTimeSeconds();
	FaceAimDirection();

	UAbilityTask_WaitInputRelease* ReleaseTask = UAbilityTask_WaitInputRelease::WaitInputRelease(this, true);
	ReleaseTask->OnRelease.AddDynamic(this, &UAbilityChargedShot_AF::OnReleased);
	ReleaseTask->ReadyForActivation();
}

float UAbilityChargedShot_AF::GetChargeFraction() const
{
	if (!IsActive() || DrawStartTime < 0.0f || !GetWorld())
	{
		return 0.0f;
	}
	return FMath::Clamp((GetWorld()->GetTimeSeconds() - DrawStartTime) / GetEffectiveDrawTime(), 0.0f, 1.0f);
}

float UAbilityChargedShot_AF::GetEffectiveDrawTime() const
{
	// Constellation Kasken (Gwil's Awakening): the bow draws 30% faster.
	return FullDrawTime * (OwnerHasTag(GameplayTags_AF::StateAwakeningConstellation) ? 0.7f : 1.0f);
}

void UAbilityChargedShot_AF::OnReleased(float TimeHeld)
{
	DrawStartTime = -1.0f;
	const float DrawTime = GetEffectiveDrawTime();
	const float Charge = FMath::Clamp(TimeHeld / DrawTime, 0.0f, 1.0f);
	const bool bFullDraw = TimeHeld >= DrawTime;
	const bool bConstellation = OwnerHasTag(GameplayTags_AF::StateAwakeningConstellation);

	FaceAimDirection();
	if (CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		FShotParameters_AF ArrowShot = MinShot;
		ArrowShot.Hit.Damage = FMath::Lerp(MinShot.Hit.Damage, FullHit.Damage, Charge);
		ArrowShot.Hit.PostureDamage = FMath::Lerp(MinShot.Hit.PostureDamage, FullHit.PostureDamage, Charge);

		// A full draw with enough resource becomes a focused, piercing arrow. The server owns the resource.
		UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
		bool bFound = false;
		const float CurrentResource = AbilitySystem ? AbilitySystem->GetGameplayAttributeValue(UResourceSet_AF::GetResourceAttribute(), bFound) : 0.0f;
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
			ArrowShot.Color = RangedHelpers_AF::FocusedColor;
			ArrowShot.VisualLength = 480.0f;
		}

		FireShot(ArrowShot, GetWeakPointResourceBonus(Charge));
	}
	PlayReleaseCosmetic(0.3f);

	UAbilityTask_WaitDelay* RecoveryTask = UAbilityTask_WaitDelay::WaitDelay(this, RecoveryTime);
	RecoveryTask->OnFinish.AddDynamic(this, &UAbilityChargedShot_AF::OnRecovered);
	RecoveryTask->ReadyForActivation();
}

void UAbilityChargedShot_AF::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Aim
// ------------------------------------------------------------------------------------------------

UAbilityAim_AF::UAbilityAim_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "AbilityAim", "Aim");
	HudIcon = TEXT("Eye");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilityAim));
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateAiming);
}

void UAbilityAim_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UAbilityTask_WaitInputRelease* ReleaseTask = UAbilityTask_WaitInputRelease::WaitInputRelease(this, true);
	ReleaseTask->OnRelease.AddDynamic(this, &UAbilityAim_AF::OnReleased);
	ReleaseTask->ReadyForActivation();

	// Marks change the world for everybody, so only the server decides them.
	if (ActorInfo->IsNetAuthority())
	{
		ScanTarget.Reset();
		ScanTime = 0.0f;
		ScheduleScan();
	}
}

void UAbilityAim_AF::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	ScanTarget.Reset();
	ScanTime = 0.0f;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UAbilityAim_AF::OnReleased(float TimeHeld)
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UAbilityAim_AF::ScheduleScan()
{
	UAbilityTask_WaitDelay* ScanTask = UAbilityTask_WaitDelay::WaitDelay(this, ScanInterval);
	ScanTask->OnFinish.AddDynamic(this, &UAbilityAim_AF::OnScan);
	ScanTask->ReadyForActivation();
}

void UAbilityAim_AF::OnScan()
{
	if (!IsActive())
	{
		return;
	}

	ACharacterBase_AF* Target = FindAimedTarget(MarkRange, MarkAimRadius);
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
	UAbilitySystemComponent_AF* TargetAbilitySystem = Target ? Target->GetELAbilitySystem() : nullptr;
	if (TargetAbilitySystem && ScanTime >= MarkAimTime - KINDA_SMALL_NUMBER && !Target->HasGameplayTag(GameplayTags_AF::StateMarked))
	{
		TargetAbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateMarked), MarkDuration, true);

		if (UAbilitySystemComponent_AF* OwnAbilitySystem = GetELAbilitySystem())
		{
			FGameplayEventData Payload;
			Payload.EventTag = GameplayTags_AF::EventTargetMarked;
			Payload.Instigator = GetAvatarActorFromActorInfo();
			Payload.Target = Target;
			OwnAbilitySystem->HandleGameplayEvent(GameplayTags_AF::EventTargetMarked, &Payload);
		}
	}

	ScheduleScan();
}
