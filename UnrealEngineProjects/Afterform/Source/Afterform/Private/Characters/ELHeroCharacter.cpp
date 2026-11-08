#include "Characters/ELHeroCharacter.h"

#include "World/ELImpactBurst.h"
#include "Heroes/ELHeroDodges.h"
#include "Input/ELPadInput.h"
#include "AbilitySystem/Abilities/ELAbilityMovement.h"
#include "AbilitySystem/Attributes/ELHealthSet.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Camera/CameraComponent.h"
#include "Characters/ELCharacterData.h"
#include "Characters/ELVoxelAnimator.h"
#include "GameFramework/PlayerState.h"
#include "World/ELPingMarker.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/ELGameMode.h"
#include "Core/ELGameplayTags.h"
#include "Core/ELPlayerState.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Heroes/Hans/ELHansAbilities.h"
#include "Heroes/Hans/ELHansSkills.h"
#include "AbilitySystem/Effects/ELGameplayEffects.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELStatusEffectsComponent.h"
#include "Core/ELPlayerController.h"
#include "Input/ELInputConfig.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace ELHeroVisuals
{
	/** Weapon rest pose: held low on the right side, pointing forward and down. */
	static const FRotator WeaponRestRotation(-35.0f, 55.0f, 0.0f);
}

AELHeroCharacter::AELHeroCharacter()
{
	Team = EELTeam::Heroes;
	BodyColor = FLinearColor(0.32f, 0.4f, 0.48f);
	DefaultHeroName = NSLOCTEXT("Afterform", "HansName", "Hans");
	DefaultResourceName = NSLOCTEXT("Afterform", "HansResource", "Resolve");

	// Movement of heroes (2026-11-02, the owner: "gravity is low, the control limps"): heavier and snappier than enemies.
	// A jump rises about 4.3 m in 0.42 s instead of 5.9 m in 0.63 s; the air obeys the stick; turns are quick.
	UCharacterMovementComponent* HeroMovement = GetCharacterMovement();
	HeroMovement->GravityScale = 5.0f;
	HeroMovement->JumpZVelocity = 2050.0f;
	HeroMovement->AirControl = 0.85f;
	HeroMovement->BrakingDecelerationFalling = 0.0f;
	HeroMovement->MaxAcceleration = 8192.0f;
	HeroMovement->BrakingDecelerationWalking = 8192.0f;
	HeroMovement->RotationRate = FRotator(0.0f, 1440.0f, 0.0f);

	// Hans's starting values (HERO_001 in the old data table).
	DefaultAttributes.MaxHealth = 120.0f;
	DefaultAttributes.MaxPosture = 100.0f;
	DefaultAttributes.MaxResource = 100.0f;
	DefaultAttributes.StartResource = 0.0f;
	DefaultAttributes.BlockReduction = 0.8f;
	DefaultAttributes.MoveSpeed = 1680.0f;

	// A broken guard is punished, but heroes recover faster than enemies.
	OpenDuration = 0.8f;
	PostureBreakStunDuration = 0.8f;
	PostureRegenDelay = 1.5f;
	PostureRegenPerSecond = 35.0f;

	// Shared movement + Hans's kit. Works without any asset; HeroData ability sets are added on top.
	auto AddDefault = [this](TSubclassOf<UELGameplayAbility> AbilityClass, const FGameplayTag& InputTag)
	{
		FELAbilitySetAbility Entry;
		Entry.Ability = AbilityClass;
		Entry.InputTag = InputTag;
		DefaultAbilities.Add(Entry);
	};
	AddDefault(UELAbilityJump::StaticClass(), ELGameplayTags::InputTagJump);
	AddDefault(UELAbilityMantle::StaticClass(), ELGameplayTags::InputTagJump);
	AddDefault(UELAbilityHansDodge::StaticClass(), ELGameplayTags::InputTagAbilityOne);
	AddDefault(UELAbilityHansNeskCombo::StaticClass(), ELGameplayTags::InputTagAttackPrimary);
	AddDefault(UELAbilityHansHeavyStrike::StaticClass(), ELGameplayTags::InputTagAttackHeavy);
	AddDefault(UELAbilityHansGuard::StaticClass(), ELGameplayTags::InputTagAttackSecondary);
	AddDefault(UELAbilityHansResolve::StaticClass(), FGameplayTag());
	// Active abilities (Q, X, C) and the Awakening (Z): GDD 14.2, prototype kit of GDD 18.2.
	AddDefault(UELAbilityHansAnvilStrike::StaticClass(), ELGameplayTags::InputTagAbilityTwo);
	AddDefault(UELAbilityHansBridgeStance::StaticClass(), ELGameplayTags::InputTagAbilityThree);
	AddDefault(UELAbilityHansSunder::StaticClass(), ELGameplayTags::InputTagSpecial);
	AddDefault(UELAbilityHansGraceOfTheFall::StaticClass(), ELGameplayTags::InputTagUltimate);

	// Camera behind the right shoulder.
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 1440.0f;
	CameraBoom->SocketOffset = FVector(0.0f, 165.0f, 225.0f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 14.0f;
	// Walls and pillars pull the camera in smoothly; a thicker probe (the world is x3) keeps it out of thin geometry.
	CameraBoom->bDoCollisionTest = true;
	CameraBoom->ProbeSize = 36.0f;
	// Allies' bodies never pull the camera in (enemies ignore it too: AELEnemyCharacter).
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Placeholder greatsword: a long thin block rotating around a pivot at the right hand.
	WeaponPivot = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponPivot"));
	WeaponPivot->SetupAttachment(RootComponent);
	WeaponPivot->SetRelativeLocation(FVector(30.0f, 114.0f, 45.0f));
	WeaponPivot->SetRelativeRotation(ELHeroVisuals::WeaponRestRotation);

	WeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponMesh"));
	WeaponMesh->SetupAttachment(WeaponPivot);
	WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponMesh->SetRelativeLocation(FVector(255.0f, 0.0f, 0.0f));
	WeaponMesh->SetRelativeScale3D(FVector(4.8f, 0.36f, 0.18f));
	WeaponMesh->SetCanEverAffectNavigation(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		WeaponMesh->SetStaticMesh(CubeMesh.Object);
	}

	// Voxel model: stands on the bottom of the capsule; the T-pose model faces +Y, so it is turned to face the actor's forward.
	VoxelBody = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("VoxelBody"));
	VoxelBody->SetupAttachment(GetCapsuleComponent());
	VoxelBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VoxelBody->SetCanEverAffectNavigation(false);
	VoxelBody->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	VoxelBody->SetVisibility(false);

	VoxelAnimator = CreateDefaultSubobject<UELVoxelAnimator>(TEXT("VoxelAnimator"));
}

void AELHeroCharacter::SetupVoxelModel()
{
	USkeletalMesh* Model = HeroData ? HeroData->BodyModel.Get() : nullptr;
	if (!Model)
	{
		VoxelBody->SetVisibility(false);
		return;
	}

	// A hero taller than the standard capsule (Gark, Lancer are ~7.6 m) gets a capsule that fits: hits, the camera and
	// climbing follow what the player sees. The capsule grows from its center, so the hero is lifted to keep its feet.
	const float ModelHeight = Model->GetBounds().BoxExtent.Z * 2.0f;
	const float HalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	if (ModelHeight * 0.5f > HalfHeight * 1.05f)
	{
		const float Ratio = ModelHeight * 0.5f / HalfHeight;
		GetCapsuleComponent()->SetCapsuleSize(FMath::Min(GetCapsuleComponent()->GetUnscaledCapsuleRadius() * Ratio, 170.0f), ModelHeight * 0.5f);
		AddActorWorldOffset(FVector(0.0f, 0.0f, ModelHeight * 0.5f - HalfHeight));
	}
	VoxelBody->SetRelativeLocation(FVector(0.0f, 0.0f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
	BodyBaseLocation = VoxelBody->GetRelativeLocation();
	VoxelAnimator->Setup(VoxelBody, Model, HeroData->PoseStyle, HeroData->Weapons, HeroData->Animations, GetBaseMoveSpeed());
	VoxelBody->SetVisibility(true);
	VoxelMaterial = VoxelBody->CreateDynamicMaterialInstance(0);

	// The placeholder body and weapon are no longer needed.
	BodyMesh->SetVisibility(false);
	FacingMesh->SetVisibility(false);
	WeaponMesh->SetVisibility(false);
	RefreshBodyColor();
}

bool AELHeroCharacter::HasVoxelModel() const
{
	return VoxelAnimator && VoxelAnimator->HasModel();
}

FText AELHeroCharacter::GetResourceName() const
{
	return HeroData ? HeroData->ResourceName : DefaultResourceName;
}

FLinearColor AELHeroCharacter::GetResourceColor() const
{
	return HeroData ? HeroData->ResourceColor : DefaultResourceColor;
}

FText AELHeroCharacter::GetDisplayName() const
{
	return HeroData ? HeroData->DisplayName : DefaultHeroName;
}

float AELHeroCharacter::GetResource() const
{
	return ResourceSet ? ResourceSet->GetResource() : 0.0f;
}

bool AELHeroCharacter::IsRunningUnderSignal() const
{
	// Walking (N), guarding and aiming are slow enough; a jog, a sprint or a dash are "movement" for the red light.
	return HasGameplayTag(ELGameplayTags::StateSprinting) || HasGameplayTag(ELGameplayTags::StateDodging)
		|| GetVelocity().Size2D() > GetBaseMoveSpeed() * 0.65f;
}

float AELHeroCharacter::GetUltimateCharge() const
{
	return ResourceSet ? ResourceSet->GetUltimateCharge() : 0.0f;
}

float AELHeroCharacter::GetMaxUltimateCharge() const
{
	return ResourceSet ? ResourceSet->GetMaxUltimateCharge() : 0.0f;
}

float AELHeroCharacter::GetMaxResource() const
{
	return ResourceSet ? ResourceSet->GetMaxResource() : 0.0f;
}

bool AELHeroCharacter::IsInSoulForm() const
{
	return HasGameplayTag(ELGameplayTags::StateSoul);
}

void AELHeroCharacter::ReviveAt(const FVector& Location, float HealthFraction)
{
	if (!HasAuthority() || !AbilitySystem || !HealthSet)
	{
		return;
	}

	AbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateDead, 0, EGameplayTagReplicationState::TagOnly);
	AbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateSoul, 0, EGameplayTagReplicationState::TagOnly);
	AbilitySystem->ClearAbilityInput();

	HealthSet->ResetOutOfHealthFlag();
	const float MaxHealth = HealthSet->GetMaxHealth();
	AbilitySystem->SetNumericAttributeBase(UELHealthSet::GetHealthAttribute(), FMath::Max(1.0f, MaxHealth * HealthFraction));
	AbilitySystem->SetNumericAttributeBase(UELHealthSet::GetPostureAttribute(), HealthSet->GetMaxPosture());

	const FVector SafeLocation = Location + FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	TeleportTo(SafeLocation, GetActorRotation(), false, true);
	GetCharacterMovement()->StopMovementImmediately();
}

void AELHeroCharacter::EnterSoulForm()
{
	if (!HasAuthority() || !AbilitySystem)
	{
		return;
	}

	AbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateDead, 0, EGameplayTagReplicationState::TagOnly);
	AbilitySystem->AddLooseGameplayTag(ELGameplayTags::StateSoul, 1, EGameplayTagReplicationState::TagOnly);
}

float AELHeroCharacter::GetShield() const
{
	return HealthSet ? HealthSet->GetShield() : 0.0f;
}

void AELHeroCharacter::AddShield(float Amount, float Seconds, float MaxShield)
{
	if (!HasAuthority() || !AbilitySystem || Amount <= 0.0f)
	{
		return;
	}
	AbilitySystem->SetNumericAttributeBase(UELHealthSet::GetShieldAttribute(), FMath::Min(GetShield() + Amount, MaxShield));
	AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateShielded), Seconds, true);
}

void AELHeroCharacter::TakeAshenShield()
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastAshenShieldTime >= 2.0f)
	{
		LastAshenShieldTime = Now;
		AddShield(6.0f, 6.0f, 30.0f);
	}
}

UELVoxelAnimator* AELHeroCharacter::GetVoxelAnimator() const
{
	return HasVoxelModel() ? VoxelAnimator.Get() : nullptr;
}

void AELHeroCharacter::PlayWeaponSwing(float Duration, float ArcDegrees, bool bHeavy)
{
	// The trail of the blade: pale bits along the arc of the swing (gold for a heavy one), gone in a moment.
	if (UWorld* World = GetWorld(); World && World->GetNetMode() != NM_DedicatedServer && ArcDegrees > 1.0f)
	{
		const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
		const int32 Bits = bHeavy ? 9 : 6;
		for (int32 Bit = 0; Bit < Bits; ++Bit)
		{
			const float Yaw = -ArcDegrees * 0.5f + ArcDegrees * Bit / FMath::Max(Bits - 1, 1);
			const FVector Along = Forward.RotateAngleAxis(Yaw, FVector::UpVector);
			AELImpactBurst::Spawn(World, GetActorLocation() + Along * 480.0f + FVector(0.0f, 0.0f, 60.0f + Bit * (bHeavy ? -25.0f : 0.0f)), Along,
				bHeavy ? FLinearColor(1.0f, 0.8f, 0.4f) : FLinearColor(0.85f, 0.9f, 1.0f), 1, bHeavy ? 55.0f : 40.0f, 200.0f);
		}
	}
	if (HasVoxelModel())
	{
		VoxelAnimator->PlaySwing(Duration, ArcDegrees, bHeavy);
		return;
	}

	SwingDuration = FMath::Max(Duration, 0.05f);
	SwingElapsed = 0.0f;
	SwingArc = ArcDegrees;
	bSwingHeavy = bHeavy;
}

int32 AELHeroCharacter::GetOverloadSlot(const FGameplayTag& InputTag)
{
	const FGameplayTag Slots[OverloadSlotCount] = {
		ELGameplayTags::InputTagAttackPrimary, ELGameplayTags::InputTagAttackHeavy, ELGameplayTags::InputTagAttackSecondary,
		ELGameplayTags::InputTagAttackMelee, ELGameplayTags::InputTagAbilityOne, ELGameplayTags::InputTagAbilityTwo,
		ELGameplayTags::InputTagAbilityThree, ELGameplayTags::InputTagSpecial, ELGameplayTags::InputTagUltimate };
	for (int32 Slot = 0; Slot < OverloadSlotCount; ++Slot)
	{
		if (InputTag.IsValid() && InputTag == Slots[Slot])
		{
			return Slot;
		}
	}
	return INDEX_NONE;
}

const TCHAR* AELHeroCharacter::GetOverloadSlotKey(int32 Slot)
{
	static const TCHAR* Keys[OverloadSlotCount] = { TEXT("LMB"), TEXT("HOLD"), TEXT("RMB"), TEXT("V"), TEXT("E"), TEXT("Q"), TEXT("X"), TEXT("C"), TEXT("Z") };
	return Slot >= 0 && Slot < OverloadSlotCount ? Keys[Slot] : TEXT("");
}

void AELHeroCharacter::OnAbilityActivated(UGameplayAbility* Ability)
{
	// What the hero just did (the Borrowed Executioner copies the hero who acted last).
	if (Ability)
	{
		const FGameplayTagContainer& AbilityTags = Ability->GetAssetTags();
		EELCopyKind Kind = EELCopyKind::None;
		if (AbilityTags.HasTag(ELGameplayTags::AbilityDash) || AbilityTags.HasTag(ELGameplayTags::AbilitySlide) || AbilityTags.HasTag(ELGameplayTags::AbilityDodge))
		{
			Kind = EELCopyKind::Dash;
		}
		else if (AbilityTags.HasTag(ELGameplayTags::AbilityBlock))
		{
			Kind = EELCopyKind::Guard;
		}
		else if (AbilityTags.HasTag(ELGameplayTags::AbilityAttackLight) || AbilityTags.HasTag(ELGameplayTags::AbilityAttackHeavy) || AbilityTags.HasTag(ELGameplayTags::AbilitySkill))
		{
			Kind = HasGameplayTag(ELGameplayTags::StateAiming) || AbilityTags.HasTag(ELGameplayTags::AbilityAim) ? EELCopyKind::Shot : EELCopyKind::Strike;
		}
		if (Kind != EELCopyKind::None)
		{
			LastActionKind = Kind;
			LastActionTime = GetWorld()->GetTimeSeconds();
		}
	}

	const AELEnemyCharacter* Domain = AELEnemyCharacter::FindAmberDomain(this);
	if (!Ability || !AbilitySystem || !Domain || !HasGameplayTag(ELGameplayTags::StateAmberDomain))
	{
		return;
	}

	// An Awakening in the domain breaks the Amber Chain (Aspect of Lumar's cascade, GDD 15.9: choose when to use it).
	if (Ability->GetAssetTags().HasTag(ELGameplayTags::AbilityAwakening))
	{
		const_cast<AELEnemyCharacter*>(Domain)->NotifyAwakeningInDomain(this);
		return;
	}

	const FGameplayAbilitySpec* Spec = AbilitySystem->FindAbilitySpecFromHandle(Ability->GetCurrentAbilitySpecHandle());
	int32 Slot = INDEX_NONE;
	if (Spec)
	{
		for (const FGameplayTag& Tag : Spec->GetDynamicSpecSourceTags())
		{
			Slot = Slot == INDEX_NONE ? GetOverloadSlot(Tag) : Slot;
		}
	}
	if (Slot == INDEX_NONE)
	{
		return;
	}

	// What every key loads per use: quick strikes little, dashes and abilities a lot (the ultimate never overloads).
	static const float Load[OverloadSlotCount] = { 10.0f, 25.0f, 12.0f, 15.0f, 30.0f, 35.0f, 35.0f, 35.0f, 0.0f };
	SlotOverload.SetNumZeroed(OverloadSlotCount);
	SlotLock.SetNumZeroed(OverloadSlotCount);
	SlotIdle.SetNumZeroed(OverloadSlotCount);
	SlotIdle[Slot] = 0.0f;
	SlotOverload[Slot] = FMath::Min(SlotOverload[Slot] + Load[Slot] * Domain->GetOverloadScale(), 100.0f);
	if (SlotOverload[Slot] >= 100.0f)
	{
		ShortOut(Slot);
	}
}

void AELHeroCharacter::ShortOut(int32 Slot)
{
	// The key shorts out: amber lightning through the hero, and the key is locked for a few seconds.
	SlotLock[Slot] = OverloadLockSeconds;
	SlotOverload[Slot] = OverloadAfterShortOut;
	FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(UELDamageEffect::StaticClass(), 1.0f, AbilitySystem->MakeEffectContext());
	if (Spec.IsValid())
	{
		Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataDamage, OverloadBacklashDamage);
		Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataPosture, 0.0f);
		// It runs through the hero from inside: no dodge or guard avoids it (dealt like the damage of an effect).
		Spec.Data->AddDynamicAssetTag(ELGameplayTags::DamageTypeStatus);
		AbilitySystem->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
	}
	if (StatusEffects)
	{
		StatusEffects->AddBuildup(EELStatusEffect::Shock, OverloadBacklashShock);
	}
	if (AELPlayerController* PlayerController = Cast<AELPlayerController>(GetController()))
	{
		PlayerController->ClientShowMessage(FText::FromString(FString::Printf(TEXT("Overload: %s shorts out"), GetOverloadSlotKey(Slot))), 1.5f);
	}
}

void AELHeroCharacter::UpdateOverload(float DeltaSeconds)
{
	if (SlotOverload.Num() < OverloadSlotCount)
	{
		SlotOverload.SetNumZeroed(OverloadSlotCount);
		SlotLock.SetNumZeroed(OverloadSlotCount);
		SlotIdle.SetNumZeroed(OverloadSlotCount);
	}
	for (int32 Slot = 0; Slot < OverloadSlotCount; ++Slot)
	{
		SlotIdle[Slot] += DeltaSeconds;
		SlotLock[Slot] = FMath::Max(SlotLock[Slot] - DeltaSeconds, 0.0f);
		if (SlotOverload[Slot] > 0.0f && SlotIdle[Slot] >= OverloadRestDelay)
		{
			SlotOverload[Slot] = FMath::Max(SlotOverload[Slot] - OverloadFadePerSecond * DeltaSeconds, 0.0f);
		}
	}

	// Network Drain (Lumar's second phase): the domain drinks the personal resource - spend it or lose it.
	const AELEnemyCharacter* Domain = HasGameplayTag(ELGameplayTags::StateAmberDomain) ? AELEnemyCharacter::FindAmberDomain(this) : nullptr;
	const float Drain = Domain ? Domain->GetResourceDrain() * DeltaSeconds : 0.0f;
	if (Drain > 0.0f && AbilitySystem && GetResource() > 0.0f)
	{
		AbilitySystem->SetNumericAttributeBase(UELResourceSet::GetResourceAttribute(), FMath::Max(GetResource() - Drain, 0.0f));
	}
}

void AELHeroCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AbilitySystem)
	{
		AbilitySystem->AbilityActivatedCallbacks.RemoveAll(this);
	}
	Super::EndPlay(EndPlayReason);
}

const UELAbilityDodge* AELHeroCharacter::GetOwnDodge() const
{
	for (const FELAbilitySetAbility& Entry : DefaultAbilities)
	{
		if (Entry.InputTag == ELGameplayTags::InputTagAbilityOne && Entry.Ability && Entry.Ability->IsChildOf(UELAbilityDodge::StaticClass()))
		{
			return GetDefault<UELAbilityDodge>(Entry.Ability.Get());
		}
	}
	return nullptr;
}

void AELHeroCharacter::UpdateBodyPose(float DeltaSeconds)
{
	if (!VoxelBody || !HasVoxelModel())
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bDodging = HasGameplayTag(ELGameplayTags::StateDodging);
	if (bDodging && DodgeStartTime < 0.0f)
	{
		DodgeStartTime = Now;
	}
	else if (!bDodging)
	{
		DodgeStartTime = -1.0f;
	}
	const UELAbilityDodge* Dodge = GetOwnDodge();
	const EELDodgeStyle Style = Dodge ? Dodge->GetDodgeStyle() : EELDodgeStyle::Roll;
	const float Progress = bDodging && Dodge ? FMath::Clamp((Now - DodgeStartTime) / FMath::Max(Dodge->GetDodgeDuration(), 0.05f), 0.0f, 1.0f) : 0.0f;

	// A whole turn of the body during a dodge (around the middle of the capsule), or a lean (around the feet).
	FQuat Turn = FQuat::Identity;
	float WantedLean = 0.0f;
	bool bBodyGone = false;
	if (HasGameplayTag(ELGameplayTags::StateSliding))
	{
		// The slide: low and leaning back, the feet ahead.
		WantedLean = -38.0f;
	}
	else if (bDodging)
	{
		const float Ease = FMath::InterpEaseInOut(0.0f, 1.0f, Progress, 2.0f);
		switch (Style)
		{
		case EELDodgeStyle::Roll:
			Turn = FQuat(FVector::RightVector, FMath::DegreesToRadians(360.0f * Ease));
			break;
		case EELDodgeStyle::Flip:
			Turn = FQuat(FVector::RightVector, FMath::DegreesToRadians(-360.0f * Ease));
			break;
		case EELDodgeStyle::BarrelRoll:
			Turn = FQuat(FVector::ForwardVector, FMath::DegreesToRadians(360.0f * Ease));
			break;
		case EELDodgeStyle::Spin:
			Turn = FQuat(FVector::UpVector, FMath::DegreesToRadians(360.0f * Ease));
			break;
		case EELDodgeStyle::Vanish:
			bBodyGone = Progress > 0.05f && Progress < 0.85f;
			break;
		case EELDodgeStyle::Blink:
			bBodyGone = Progress < 0.6f;
			break;
		case EELDodgeStyle::Jet:
			WantedLean = 30.0f;
			break;
		case EELDodgeStyle::Vault:
			WantedLean = 25.0f - 50.0f * Progress;
			break;
		default:
			WantedLean = 18.0f;
			break;
		}
	}
	BodyLean = FMath::FInterpTo(BodyLean, WantedLean, DeltaSeconds, 14.0f);
	VoxelBody->SetHiddenInGame(bBodyGone);

	// The lean turns around the feet (BodyBaseLocation), a dodge's turn around the middle of the capsule (the origin).
	static const FQuat ModelFacing = FRotator(0.0f, -90.0f, 0.0f).Quaternion();
	const FQuat Lean(FVector::RightVector, FMath::DegreesToRadians(BodyLean));
	const FVector LeanedFeet = BodyBaseLocation;
	const FQuat Whole = Turn * Lean;
	VoxelBody->SetRelativeLocationAndRotation(Turn.RotateVector(LeanedFeet), Whole * ModelFacing);
}

void AELHeroCharacter::UpdateMovementFx(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	const float HalfHeight = GetSimpleCollisionHalfHeight();
	const FVector Feet = GetActorLocation() - FVector(0.0f, 0.0f, HalfHeight - 20.0f);
	const FVector Middle = GetActorLocation();
	const FVector Back = -GetVelocity().GetSafeNormal2D();
	static const FLinearColor Dust(0.42f, 0.38f, 0.48f);
	static const FLinearColor Soul(0.42f, 0.95f, 0.9f);
	const bool bDodging = HasGameplayTag(ELGameplayTags::StateDodging);
	const bool bDashing = HasGameplayTag(ELGameplayTags::StateDashing);
	const bool bBursting = bDodging || bDashing;
	const UELAbilityDodge* Dodge = GetOwnDodge();
	const EELDodgeStyle Style = Dodge ? Dodge->GetDodgeStyle() : EELDodgeStyle::Roll;

	// The start of a dodge or a dash: its own puff.
	if (bBursting && !bWasBursting)
	{
		if (bDodging && (Style == EELDodgeStyle::Blink || Style == EELDodgeStyle::Vanish))
		{
			AELImpactBurst::Spawn(World, Middle, FVector::UpVector, Style == EELDodgeStyle::Blink ? Soul : FLinearColor(0.3f, 0.26f, 0.34f), 22, 70.0f, 900.0f);
		}
		else if (bDodging && Style == EELDodgeStyle::Jet)
		{
			AELImpactBurst::Spawn(World, Middle + Back * 150.0f, Back, FLinearColor(1.0f, 0.55f, 0.15f), 18, 55.0f, 1600.0f);
		}
		else
		{
			AELImpactBurst::Spawn(World, Feet, Back + FVector(0.0f, 0.0f, 0.4f), Dust, 12, 55.0f, 700.0f);
		}
	}
	// The end of a blink or a vanish: the hero shows again in a second puff.
	if (!bBursting && bWasBursting && (Style == EELDodgeStyle::Blink || Style == EELDodgeStyle::Vanish))
	{
		AELImpactBurst::Spawn(World, Middle, FVector::UpVector, Style == EELDodgeStyle::Blink ? Soul : FLinearColor(0.3f, 0.26f, 0.34f), 16, 60.0f, 700.0f);
	}
	bWasBursting = bBursting;

	// Trails: light bits behind a dash or a moving dodge, dust under a slide and under a run at full speed.
	const bool bSliding = HasGameplayTag(ELGameplayTags::StateSliding);
	const bool bTrail = (bBursting && Style != EELDodgeStyle::Blink && Style != EELDodgeStyle::Vanish) || bSliding;
	const bool bRunDust = RunMomentum > 0.95f && GetCharacterMovement()->IsMovingOnGround();
	const float Interval = bTrail ? 0.04f : 0.22f;
	if ((bTrail || bRunDust) && Now - LastTrailTime >= Interval)
	{
		LastTrailTime = Now;
		if (bSliding || bRunDust)
		{
			AELImpactBurst::Spawn(World, Feet, Back + FVector(0.0f, 0.0f, 0.6f), Dust, bSliding ? 5 : 3, 40.0f, 500.0f);
		}
		else
		{
			const FLinearColor Trail = Style == EELDodgeStyle::Jet ? FLinearColor(1.0f, 0.6f, 0.2f) : FLinearColor(0.75f, 0.85f, 1.0f);
			AELImpactBurst::Spawn(World, Middle, Back, Trail, 4, 35.0f, 250.0f);
		}
	}

	// The second jump: a sudden rise in the air leaves a ring of light under the feet.
	const float Vertical = GetVelocity().Z;
	if (GetCharacterMovement()->IsFalling() && Vertical - LastVerticalSpeed > 1200.0f)
	{
		AELImpactBurst::Spawn(World, Feet, FVector::DownVector, Soul, 14, 45.0f, 900.0f);
	}
	LastVerticalSpeed = Vertical;
}

bool AELHeroCharacter::SpendStamina(float Amount)
{
	if (Stamina < Amount)
	{
		return false;
	}
	Stamina -= Amount;
	return true;
}

void AELHeroCharacter::SpendAirJump()
{
	if (SpendStamina(1.0f))
	{
		bAirJumpUsed = true;
	}
}

void AELHeroCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	bAirJumpUsed = false;

	// A hard landing throws up a ring of dust (cosmetic, every machine that moves the hero).
	if (GetWorld() && GetWorld()->GetNetMode() != NM_DedicatedServer && LastVerticalSpeed < -1800.0f)
	{
		AELImpactBurst::Spawn(GetWorld(), Hit.ImpactPoint + FVector(0.0f, 0.0f, 20.0f), FVector::UpVector, FLinearColor(0.42f, 0.38f, 0.48f), 16, 50.0f, 800.0f);
	}
}

TArray<FELAbilitySetAbility> AELHeroCharacter::GetSharedAbilities() const
{
	// Every hero moves the same way (movement of 2026-11-02): kits never replace these.
	FELAbilitySetAbility Dash;
	Dash.Ability = UELAbilityDash::StaticClass();
	Dash.InputTag = ELGameplayTags::InputTagDash;
	FELAbilitySetAbility Slide;
	Slide.Ability = UELAbilitySlide::StaticClass();
	Slide.InputTag = ELGameplayTags::InputTagSlide;
	return { Dash, Slide };
}

void AELHeroCharacter::UpdateHeavyGravity()
{
	const bool bWanted = HasGameplayTag(ELGameplayTags::StateHeavyGravity);
	if (bWanted == bHeavyGravityApplied)
	{
		return;
	}
	// Multiplied in and divided out again, so it stacks fairly with anything else that touches gravity (Rice's hover).
	bHeavyGravityApplied = bWanted;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->GravityScale *= bWanted ? HeavyGravityScale : 1.0f / HeavyGravityScale;
	Movement->JumpZVelocity *= bWanted ? HeavyGravityJump : 1.0f / HeavyGravityJump;
}

void AELHeroCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Stamina refills by itself, one charge every StaminaRefillSeconds (the same on the owner and on the server).
	Stamina = FMath::Min(Stamina + DeltaSeconds / StaminaRefillSeconds, MaxStamina);
	UpdateHeavyGravity();
	UpdateBodyPose(DeltaSeconds);
	UpdateMovementFx(DeltaSeconds);

	if (HasAuthority())
	{
		UpdateOverload(DeltaSeconds);

		// A shield lasts as long as its tag, and the tag as long as there is a shield left.
		if (AbilitySystem && HealthSet)
		{
			const bool bShielded = HasGameplayTag(ELGameplayTags::StateShielded);
			if (HealthSet->GetShield() > 0.0f && !bShielded)
			{
				AbilitySystem->SetNumericAttributeBase(UELHealthSet::GetShieldAttribute(), 0.0f);
			}
			else if (HealthSet->GetShield() <= 0.0f && bShielded)
			{
				AbilitySystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(ELGameplayTags::StateShielded));
			}
		}
	}

	// Cosmetic swing: light strikes sweep sideways, heavy strikes come down from above.
	if (SwingDuration > 0.0f)
	{
		SwingElapsed += DeltaSeconds;
		const float Alpha = FMath::Clamp(SwingElapsed / SwingDuration, 0.0f, 1.0f);
		const float Eased = FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, 2.0f);

		FRotator SwingRotation;
		if (bSwingHeavy)
		{
			SwingRotation = FRotator(FMath::Lerp(75.0f, -25.0f, Eased), 0.0f, 0.0f);
		}
		else
		{
			SwingRotation = FRotator(-5.0f, FMath::Lerp(SwingArc * 0.5f, -SwingArc * 0.5f, Eased), 0.0f);
		}
		WeaponPivot->SetRelativeRotation(SwingRotation);

		if (Alpha >= 1.0f)
		{
			SwingDuration = 0.0f;
			WeaponPivot->SetRelativeRotation(ELHeroVisuals::WeaponRestRotation);
		}
	}

	UpdateMovementStance(DeltaSeconds);
	// The camera runs on world time: freeze frames slow the hero, not its camera.
	UpdateCameraShake(GetWorld()->GetDeltaSeconds());

	if (HasAuthority())
	{
		SafeLocationTimer += DeltaSeconds;
		if (SafeLocationTimer >= 0.5f)
		{
			SafeLocationTimer = 0.0f;
			UpdateSafeLocation();
		}
	}
}

void AELHeroCharacter::BeginPlay()
{
	Super::BeginPlay();
	DefaultArmLength = CameraBoom->TargetArmLength;
	DefaultFieldOfView = FollowCamera->FieldOfView;
	DefaultSocketOffset = CameraBoom->SocketOffset;
	SetupVoxelModel();
}

namespace ELCameraShake
{
	/** GDD 21.18 / 21.24 "reduced camera shake": 0 = off, 1 = full. */
	static TAutoConsoleVariable<float> CVarCameraShake(TEXT("Afterform.CameraShake"), 1.0f,
		TEXT("Strength of the camera kick on hits (0 = off, 1 = full; GDD: reduced camera shake)."));

	/** At full trauma: the camera moves up to this far (cm) and turns up to this much (degrees). */
	static constexpr float MaxOffset = 40.0f;
	static constexpr float MaxAngle = 1.6f;

	/** Trauma lost per second, and how fast the shake wobbles. */
	static constexpr float Decay = 2.4f;
	static constexpr float Frequency = 24.0f;
}

void AELHeroCharacter::AddCameraTrauma(float Amount)
{
	CameraTrauma = FMath::Clamp(CameraTrauma + Amount * FMath::Max(ELCameraShake::CVarCameraShake.GetValueOnGameThread(), 0.0f), 0.0f, 1.0f);
}

void AELHeroCharacter::UpdateCameraShake(float DeltaSeconds)
{
	if (!FollowCamera || !IsLocallyControlled())
	{
		return;
	}
	if (CameraTrauma <= 0.0f)
	{
		if (!FollowCamera->GetRelativeLocation().IsNearlyZero())
		{
			FollowCamera->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		}
		return;
	}
	// Trauma squared feels natural: small hits barely move the camera, big ones jolt it; smooth noise, not jitter.
	CameraTrauma = FMath::Max(CameraTrauma - ELCameraShake::Decay * DeltaSeconds, 0.0f);
	const float Shake = CameraTrauma * CameraTrauma;
	const float Time = GetWorld()->GetTimeSeconds() * ELCameraShake::Frequency;
	const FVector Offset(0.0f, FMath::PerlinNoise1D(Time) * ELCameraShake::MaxOffset * Shake, FMath::PerlinNoise1D(Time + 37.0f) * ELCameraShake::MaxOffset * Shake);
	const FRotator Turn(FMath::PerlinNoise1D(Time + 71.0f) * ELCameraShake::MaxAngle * Shake, FMath::PerlinNoise1D(Time + 113.0f) * ELCameraShake::MaxAngle * Shake,
		FMath::PerlinNoise1D(Time + 157.0f) * ELCameraShake::MaxAngle * Shake);
	FollowCamera->SetRelativeLocationAndRotation(Offset, Turn);
}

UMeshComponent* AELHeroCharacter::GetBodyMeshForEffects() const
{
	return VoxelBody && VoxelBody->IsVisible() ? static_cast<UMeshComponent*>(VoxelBody) : Super::GetBodyMeshForEffects();
}

bool AELHeroCharacter::IsSprinting() const
{
	const bool bStrafing = HasGameplayTag(ELGameplayTags::StateAiming) || HasGameplayTag(ELGameplayTags::StateDrawing) || HasGameplayTag(ELGameplayTags::StateBlocking);
	// There is no run key any more (2026-11-02): a run that has built up is the sprint.
	return RunMomentum > 0.7f && !bWalkMode && !bStrafing && IsAlive() && GetVelocity().SizeSquared2D() > FMath::Square(100.0f);
}

void AELHeroCharacter::UpdateMovementStance(float DeltaSeconds)
{
	const bool bAiming = HasGameplayTag(ELGameplayTags::StateAiming);
	const bool bDrawing = HasGameplayTag(ELGameplayTags::StateDrawing);
	const bool bGuarding = HasGameplayTag(ELGameplayTags::StateBlocking);

	// Strafing toward the crosshair while aiming, drawing or guarding.
	// Callisto's Shield Pivot: right after a block he keeps facing the enemy through his dodge.
	const bool bWantsStrafe = (bAiming || bDrawing || bGuarding || HasGameplayTag(ELGameplayTags::StateShieldPivot)) && IsAlive();
	if (bWantsStrafe != bInStrafeStance)
	{
		bInStrafeStance = bWantsStrafe;
		GetCharacterMovement()->bOrientRotationToMovement = !bInStrafeStance;
		bUseControllerRotationYaw = bInStrafeStance;
	}

	// Pace: a jog by default, walk mode slower, sprint faster; stances slow the hero down.
	float Multiplier = bWalkMode ? WalkSpeedMultiplier : 1.0f;
	if (bGuarding)
	{
		Multiplier = FMath::Min(Multiplier, GuardSpeedMultiplier);
	}
	else if (bAiming || bDrawing)
	{
		Multiplier = FMath::Min(Multiplier, AimMoveSpeedMultiplier);
	}

	// The run builds up (the Deadlock way, 2026-11-02): a hero starts a little slower than the jog and, running on in one
	// direction, speeds up to a sprint; stopping or a stance lose it quickly, a sharp turn loses half of it. A run kept in the
	// air (a jump, a dash) is not lost. Both machines see the same velocity, so they agree on the pace.
	const FVector RunDirection = GetVelocity().GetSafeNormal2D();
	const bool bStance = bWalkMode || bGuarding || bAiming || bDrawing;
	const bool bMoving = GetVelocity().Size2D() >= GetBaseMoveSpeed() * 0.6f;
	const bool bTurned = !LastRunDirection.IsNearlyZero() && !RunDirection.IsNearlyZero()
		&& FVector::DotProduct(RunDirection, LastRunDirection) < FMath::Cos(FMath::DegreesToRadians(500.0f * DeltaSeconds + 3.0f));
	if (bStance || !bMoving)
	{
		RunMomentum = FMath::Max(RunMomentum - DeltaSeconds / 0.3f, 0.0f);
	}
	else if (bTurned)
	{
		RunMomentum *= 0.5f;
	}
	else if (GetCharacterMovement()->IsMovingOnGround())
	{
		RunMomentum = FMath::Min(RunMomentum + DeltaSeconds / MomentumBuildSeconds, 1.0f);
	}
	LastRunDirection = RunDirection;
	if (!bStance)
	{
		Multiplier *= FMath::Lerp(MomentumStartScale, MomentumTopScale, RunMomentum);
	}
	// Held by an Index Hand: the legs drag.
	// Entropy Engine: the rule of acceleration. River of Captured Faces: a Face Thief took some speed.
	if (HasGameplayTag(ELGameplayTags::StateHaste))
	{
		Multiplier *= 1.3f;
	}
	if (HasGameplayTag(ELGameplayTags::StateRobbed))
	{
		Multiplier *= 0.8f;
	}
	if (HasGameplayTag(ELGameplayTags::StateHeld))
	{
		Multiplier *= 0.55f;
	}
	// The green signal of the Mother Traffic Core: a high-speed window.
	if (HasGameplayTag(ELGameplayTags::StateGreenWave))
	{
		Multiplier *= GreenWaveSpeedMultiplier;
	}
	// Spite's Wrong Exit: an enemy fell for his false silhouette, he slips away faster.
	if (HasGameplayTag(ELGameplayTags::StateQuickened) || HasGameplayTag(ELGameplayTags::StateOrderAssault) || HasGameplayTag(ELGameplayTags::StateSafePassage))
	{
		Multiplier *= QuickenedSpeedMultiplier;
	}
	GetCharacterMovement()->MaxWalkSpeed = GetBaseMoveSpeed() * Multiplier;

	UpdateCameraFraming(DeltaSeconds);
}

const AELEnemyCharacter* AELHeroCharacter::FindFramedBoss() const
{
	// The closest living boss whose arena (aggro range) holds the hero - the same one the boss bar shows.
	const AELEnemyCharacter* Best = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	for (TActorIterator<AELEnemyCharacter> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::Dist2D(It->GetActorLocation(), GetActorLocation());
		if (It->IsBoss() && !It->IsDecoy() && It->IsAlive() && Distance <= It->GetAggroRange() * 1.1f && Distance < BestDistance)
		{
			Best = *It;
			BestDistance = Distance;
		}
	}
	return Best;
}

void AELHeroCharacter::UpdateCameraFraming(float DeltaSeconds)
{
	// Only the player looking through this camera needs it.
	if (!IsLocallyControlled() || DefaultArmLength <= 0.0f)
	{
		return;
	}
	const bool bAiming = HasGameplayTag(ELGameplayTags::StateAiming);

	// GDD 4.2: a boss must fit in the frame - in its arena the camera pulls back and rises (a Guardian is bigger still).
	// The framing comes slowly so the player does not feel the camera jump; aiming always wins.
	const AELEnemyCharacter* Boss = FindFramedBoss();
	const float WantedScale = !Boss ? 1.0f : Boss->IsGuardian() ? GuardianArmScale : BossArmScale;
	FramingScale = FMath::FInterpTo(FramingScale, WantedScale, DeltaSeconds, FramingSpeed);
	const float FramingAlpha = FMath::Clamp((FramingScale - 1.0f) / FMath::Max(BossArmScale - 1.0f, 0.01f), 0.0f, 1.0f);
	const float TargetArm = bAiming ? AimArmLength : DefaultArmLength * FramingScale;
	CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, TargetArm, DeltaSeconds, AimCameraSpeed);
	CameraBoom->SocketOffset = DefaultSocketOffset + FVector(0.0f, 0.0f, bAiming ? 0.0f : BossCameraLift * FramingAlpha);

	// The field of view: narrow when aiming, a little wider while sprinting, a short widening when an Awakening starts.
	const bool bAwakened = GetELAbilitySystem() && GetELAbilitySystem()->IsAwakened();
	if (bAwakened && !bWasAwakened)
	{
		AwakeningPulseTime = GetWorld()->GetTimeSeconds();
	}
	bWasAwakened = bAwakened;
	const float SincePulse = GetWorld()->GetTimeSeconds() - AwakeningPulseTime;
	const float Pulse = SincePulse < 0.8f ? FMath::Sin(SincePulse / 0.8f * PI) : 0.0f;
	const float TargetFieldOfView = bAiming ? AimFieldOfView : DefaultFieldOfView + (IsSprinting() ? SprintFieldOfView : 0.0f) + AwakeningFieldOfView * Pulse;
	FollowCamera->SetFieldOfView(FMath::FInterpTo(FollowCamera->FieldOfView, TargetFieldOfView, DeltaSeconds, Pulse > 0.0f ? 20.0f : AimCameraSpeed * 0.5f));
}

bool AELHeroCharacter::IsEnemyNearby(float Distance) const
{
	const FVector Location = GetActorLocation();
	for (TActorIterator<AELCharacterBase> It(GetWorld()); It; ++It)
	{
		const AELCharacterBase* Other = *It;
		if (Other && IsHostileTo(Other) && Other->IsAlive() && FVector::Dist2D(Other->GetActorLocation(), Location) < Distance)
		{
			return true;
		}
	}
	return false;
}

float AELHeroCharacter::GetBaseMoveSpeed() const
{
	return HeroData ? HeroData->Attributes.MoveSpeed : DefaultAttributes.MoveSpeed;
}

TArray<FString> AELHeroCharacter::GetControlsHint() const
{
	return {
		FString(TEXT("WASD|")) + NSLOCTEXT("AfterformControls", "MoveJog", "Move (jog)").ToString(),
		FString(TEXT("Shift|")) + NSLOCTEXT("AfterformControls", "HoldToRun", "Hold to run").ToString(),
		FString(TEXT("N|")) + NSLOCTEXT("AfterformControls", "WalkOnOff", "Walk on / off").ToString(),
		FString(TEXT("Space|")) + NSLOCTEXT("AfterformControls", "JumpClimbABoxOrFence", "Jump, climb a box or fence").ToString(),
		FString(TEXT("LMB|")) + NSLOCTEXT("AfterformControls", "AttackPressAgainToChain", "Attack, press again to chain").ToString(),
		FString(TEXT("Hold LMB|")) + NSLOCTEXT("AfterformControls", "HeavyStrikeSpendsResolve", "Heavy strike (spends Resolve)").ToString(),
		FString(TEXT("RMB|")) + NSLOCTEXT("AfterformControls", "GuardRaiseRightBeforeAHit", "Guard, raise right before a hit").ToString(),
		FString(TEXT("E|")) + NSLOCTEXT("AfterformControls", "Dodge", "Dodge").ToString(),
		FString(TEXT("Q|")) + NSLOCTEXT("AfterformControls", "AnvilStrikeLungeAndOverheadBlow", "Anvil Strike: lunge and overhead blow").ToString(),
		FString(TEXT("X|")) + NSLOCTEXT("AfterformControls", "StandOnTheBridge25Resolve", "Stand on the Bridge (25 Resolve)").ToString(),
		FString(TEXT("C|")) + NSLOCTEXT("AfterformControls", "Sundering3060Resolve", "Sundering (30-60 Resolve)").ToString(),
		FString(TEXT("Z|")) + NSLOCTEXT("AfterformControls", "AwakeningGraceOfTheFall", "Awakening: Grace of the Fall").ToString(),
		FString(TEXT("MMB|")) + NSLOCTEXT("AfterformControls", "PingAPlaceOrAnEnemy", "Ping a place or an enemy").ToString(),
		FString(TEXT("F|")) + NSLOCTEXT("AfterformControls", "InteractRestoreAllySwitchHero", "Interact, restore ally, switch hero").ToString(),
	};
}

void AELHeroCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	InitializeFromPlayerState();
}

void AELHeroCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	InitializeFromPlayerState();
}

void AELHeroCharacter::InitializeFromPlayerState()
{
	AELPlayerState* ELPlayerState = GetPlayerState<AELPlayerState>();
	if (!ELPlayerState || !ELPlayerState->GetELAbilitySystem())
	{
		return;
	}

	if (AbilitySystem && SoulTagHandle.IsValid())
	{
		AbilitySystem->RegisterGameplayTagEvent(ELGameplayTags::StateSoul).Remove(SoulTagHandle);
	}

	InitializeAbilitySystem(ELPlayerState->GetELAbilitySystem(), ELPlayerState);
	if (HasAuthority())
	{
		// The Amber Domain counts every action the hero starts (the ability system outlives a hero switch: rebind).
		AbilitySystem->AbilityActivatedCallbacks.RemoveAll(this);
		AbilitySystem->AbilityActivatedCallbacks.AddUObject(this, &AELHeroCharacter::OnAbilityActivated);
	}
	SoulTagHandle = AbilitySystem->RegisterGameplayTagEvent(ELGameplayTags::StateSoul, EGameplayTagEventType::NewOrRemoved).AddUObject(this, &AELHeroCharacter::OnSoulTagChanged);

	const FELAttributeDefaults& Defaults = HeroData ? HeroData->Attributes : DefaultAttributes;
	if (HeroData)
	{
		BodyColor = HeroData->BodyColor;
	}

	// Movement speed is not an attribute yet: set it on every machine so prediction matches.
	GetCharacterMovement()->MaxWalkSpeed = Defaults.MoveSpeed;

	if (HasAuthority() && !ELPlayerState->AreAbilitiesInitialized())
	{
		ApplyAttributeDefaults(Defaults);

		TArray<UELAbilitySet*> Sets;
		if (HeroData)
		{
			for (const TObjectPtr<UELAbilitySet>& Set : HeroData->AbilitySets)
			{
				Sets.Add(Set.Get());
			}
		}
		GrantAbilities(Sets, &ELPlayerState->GetHeroKitHandles());
		ELPlayerState->MarkAbilitiesInitialized();
	}

	LastSafeLocation = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	RefreshBodyColor();
}

void AELHeroCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	const APlayerController* PlayerController = Cast<APlayerController>(Controller);
	const ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!InputSubsystem)
	{
		return;
	}

	if (!InputConfig)
	{
		InputConfig = UELInputConfig::CreateDefaultConfig(this);
	}

	// Every hero brings its own mapping context. Contexts of previous heroes (after a hero switch) would stay
	// registered and swallow the keys for actions nobody listens to any more, so the old ones are removed first.
	InputSubsystem->ClearAllMappings();
	InputSubsystem->AddMappingContext(InputConfig->MappingContext, 0);
}

void AELHeroCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EnhancedInput)
	{
		return;
	}

	if (!InputConfig)
	{
		InputConfig = UELInputConfig::CreateDefaultConfig(this);
	}

	EnhancedInput->BindAction(InputConfig->MoveAction, ETriggerEvent::Triggered, this, &AELHeroCharacter::InputMove);
	EnhancedInput->BindAction(InputConfig->LookAction, ETriggerEvent::Triggered, this, &AELHeroCharacter::InputLook);
	if (InputConfig->LookPadAction)
	{
		EnhancedInput->BindAction(InputConfig->LookPadAction, ETriggerEvent::Triggered, this, &AELHeroCharacter::InputLookPad);
	}
	EnhancedInput->BindAction(InputConfig->WalkAction, ETriggerEvent::Started, this, &AELHeroCharacter::InputWalkToggle);
	EnhancedInput->BindAction(InputConfig->PingAction, ETriggerEvent::Started, this, &AELHeroCharacter::InputPing);

	for (const FELAbilityInputBinding& Binding : InputConfig->AbilityBindings)
	{
		const ETriggerEvent PressEvent = Binding.bPressOnTriggered ? ETriggerEvent::Triggered : ETriggerEvent::Started;
		EnhancedInput->BindAction(Binding.Action, PressEvent, this, &AELHeroCharacter::InputAbilityPressed, Binding.InputTag);
		UInputAction* ReleaseAction = Binding.ReleaseAction ? Binding.ReleaseAction.Get() : Binding.Action.Get();
		EnhancedInput->BindAction(ReleaseAction, ETriggerEvent::Completed, this, &AELHeroCharacter::InputAbilityReleased, Binding.InputTag);
	}
}

void AELHeroCharacter::InputMove(const FInputActionValue& Value)
{
	if (!Controller || HasGameplayTag(ELGameplayTags::StateStunned) || HasGameplayTag(ELGameplayTags::StateDead))
	{
		return;
	}

	// The left stick has a radial dead zone (a worn stick that never rests at zero must not walk the hero by itself).
	const FVector2D Axis = ELPadInput::ApplyDeadZone(Value.Get<FVector2D>());
	if (Axis.IsNearlyZero())
	{
		return;
	}
	const FRotator YawRotation(0.0f, Controller->GetControlRotation().Yaw, 0.0f);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y), Axis.X);
}

void AELHeroCharacter::InputLook(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(-Axis.Y);
}

void AELHeroCharacter::InputLookPad(const FInputActionValue& Value)
{
	const FVector2D Axis = ELPadInput::ApplyDeadZone(Value.Get<FVector2D>());
	const float Length = Axis.Size();
	if (Length <= KINDA_SMALL_NUMBER || !GetWorld())
	{
		return;
	}
	// A curve on the length keeps the direction: small tilts aim finely, a full tilt turns fast.
	const FVector2D Curved = Axis / Length * FMath::Pow(Length, ELPadInput::LookCurve);
	const float Seconds = GetWorld()->GetDeltaSeconds();
	const float Speed = ELPadInput::GetLookSpeed();
	// Straight into the rotation input, in degrees: AddControllerYawInput would multiply by the legacy mouse scale (x2.5),
	// which made a full tilt spin the camera at hundreds of degrees a second. The camera manager still clamps the pitch.
	APlayerController* Player = Cast<APlayerController>(Controller);
	if (Player && !Player->IsLookInputIgnored())
	{
		Player->RotationInput.Yaw += Curved.X * ELPadInput::LookYawSpeed * Speed * Seconds;
		Player->RotationInput.Pitch += (ELPadInput::IsLookInverted() ? -Curved.Y : Curved.Y) * ELPadInput::LookPitchSpeed * Speed * Seconds;
	}
}

void AELHeroCharacter::InputAbilityPressed(FGameplayTag InputTag)
{
	if (InputTag == ELGameplayTags::InputTagInteract)
	{
		ServerSetInteractHeld(true);
	}

	if (AbilitySystem)
	{
		AbilitySystem->AbilityInputTagPressed(InputTag);
	}
}

void AELHeroCharacter::InputAbilityReleased(FGameplayTag InputTag)
{
	if (InputTag == ELGameplayTags::InputTagInteract)
	{
		ServerSetInteractHeld(false);
	}

	if (AbilitySystem)
	{
		AbilitySystem->AbilityInputTagReleased(InputTag);
	}
}

void AELHeroCharacter::ServerSetInteractHeld_Implementation(bool bHeld)
{
	bInteractHeld = bHeld;
}

void AELHeroCharacter::InputSprintPressed()
{
	// Applied locally at once (responsive movement prediction) and on the server.
	bSprintHeld = true;
	ServerSetSprintHeld(true);
}

void AELHeroCharacter::InputSprintReleased()
{
	bSprintHeld = false;
	ServerSetSprintHeld(false);
}

void AELHeroCharacter::InputWalkToggle()
{
	bWalkMode = !bWalkMode;
	ServerSetWalkMode(bWalkMode);
}

void AELHeroCharacter::ServerSetSprintHeld_Implementation(bool bHeld)
{
	bSprintHeld = bHeld;
}

void AELHeroCharacter::ServerSetWalkMode_Implementation(bool bWalk)
{
	bWalkMode = bWalk;
}

void AELHeroCharacter::InputPing()
{
	const APlayerController* PlayerController = Cast<APlayerController>(Controller);
	if (!PlayerController || !IsAlive())
	{
		return;
	}

	// What the crosshair points at: an enemy (danger ping) or a place (go-here ping). Allies and the dead are see-through.
	FVector ViewLocation;
	FRotator ViewRotation;
	PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
	const FVector Start = ViewLocation + ViewRotation.Vector() * FMath::Max(FVector::DotProduct(GetActorLocation() - ViewLocation, ViewRotation.Vector()), 0.0f);
	const FVector End = Start + ViewRotation.Vector() * PingRange;

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ELPing), false, this);
	TArray<FHitResult> Hits;
	GetWorld()->LineTraceMultiByObjectType(Hits, Start, End, ObjectParams, QueryParams);
	Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Distance < B.Distance; });

	for (const FHitResult& Hit : Hits)
	{
		const AELCharacterBase* Other = Cast<AELCharacterBase>(Hit.GetActor());
		if (Other && (!IsHostileTo(Other) || !Other->IsAlive()))
		{
			continue;
		}
		ServerPing(Hit.ImpactPoint, Other ? Hit.GetActor() : nullptr);
		return;
	}
}

void AELHeroCharacter::ServerPing_Implementation(FVector_NetQuantize Location, AActor* Target)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastPingTime < 0.4f || !IsAlive())
	{
		return;
	}
	LastPingTime = Now;

	if (AActor* Previous = CurrentPing.Get())
	{
		Previous->Destroy();
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = GetPlayerState();
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AELPingMarker* Marker = GetWorld()->SpawnActor<AELPingMarker>(AELPingMarker::StaticClass(), Location, FRotator::ZeroRotator, SpawnParameters))
	{
		const APlayerState* ELPlayerState = GetPlayerState();
		Marker->Configure(Cast<AELCharacterBase>(Target), ELPlayerState ? ELPlayerState->GetPlayerName() : FString(), ELPlayerState ? ELPlayerState->GetPlayerId() : 0);
		CurrentPing = Marker;
	}
	MulticastPlayPing();
}

void AELHeroCharacter::MulticastPlayPing_Implementation()
{
	if (VoxelAnimator)
	{
		VoxelAnimator->PlayPing();
	}
}

void AELHeroCharacter::UpdateSafeLocation()
{
	if (!IsAlive() || GetCharacterMovement()->IsFalling() || IsEnemyNearby(SafeLocationEnemyDistance))
	{
		return;
	}

	LastSafeLocation = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

void AELHeroCharacter::HandleOutOfHealth(AActor* DamageInstigator, AActor* DamageCauser, const FGameplayEffectSpec* DamageSpec, float DamageMagnitude)
{
	Super::HandleOutOfHealth(DamageInstigator, DamageCauser, DamageSpec, DamageMagnitude);

	if (AbilitySystem)
	{
		AbilitySystem->ClearAbilityInput();
	}

	if (AELGameMode* GameMode = GetWorld()->GetAuthGameMode<AELGameMode>())
	{
		GameMode->HandleHeroOutOfHealth(this);
	}
}

void AELHeroCharacter::OnSoulTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	const bool bSoul = NewCount > 0;

	// A soul passes through other characters and has no weapon (GDD 4.10: clearly lighter than the body).
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, bSoul ? ECR_Ignore : ECR_Block);
	WeaponMesh->SetVisibility(!bSoul && !HasVoxelModel());
	VoxelAnimator->SetWeaponsVisible(!bSoul);
	RefreshBodyColor();
}

void AELHeroCharacter::RefreshBodyColor()
{
	Super::RefreshBodyColor();

	if (BodyMaterial && IsInSoulForm())
	{
		BodyMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.55f, 0.95f, 1.0f));
	}

	// The voxel model keeps its painted colors and gets a tint for important states (same colors as the placeholder).
	if (VoxelMaterial)
	{
		FLinearColor Tint = FLinearColor::Black;
		float TintAmount = 0.0f;
		if (IsInSoulForm())
		{
			Tint = FLinearColor(0.55f, 0.95f, 1.0f);
			TintAmount = 0.65f;
		}
		else if (HasGameplayTag(ELGameplayTags::StateDead))
		{
			Tint = FLinearColor(0.02f, 0.02f, 0.02f);
			TintAmount = 0.6f;
		}
		else if (HasGameplayTag(ELGameplayTags::StateOpen))
		{
			Tint = FLinearColor(1.0f, 0.85f, 0.3f);
			TintAmount = 0.45f;
		}
		VoxelMaterial->SetVectorParameterValue(TEXT("TintColor"), Tint);
		VoxelMaterial->SetScalarParameterValue(TEXT("TintAmount"), TintAmount);
	}
}

void AELHeroCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AELHeroCharacter, bInteractHeld);
	DOREPLIFETIME(AELHeroCharacter, SlotOverload);
	DOREPLIFETIME(AELHeroCharacter, SlotLock);
	DOREPLIFETIME_CONDITION(AELHeroCharacter, bSprintHeld, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(AELHeroCharacter, bWalkMode, COND_SkipOwner);
}
