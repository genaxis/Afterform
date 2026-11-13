#include "Characters/HeroCharacter_AF.h"

#include "World/ImpactBurst_AF.h"
#include "Heroes/HeroDodges_AF.h"
#include "Input/PadInput_AF.h"
#include "AbilitySystem/Abilities/AbilityMovement_AF.h"
#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Camera/CameraComponent.h"
#include "Characters/CameraArm_AF.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "GameFramework/PlayerState.h"
#include "World/AbyssPortal_AF.h"
#include "World/PingMarker_AF.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameMode_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/PlayerState_AF.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Heroes/Hans/HansAbilities_AF.h"
#include "Heroes/Hans/HansSkills_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Core/PlayerController_AF.h"
#include "Input/InputConfig_AF.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace HeroVisuals_AF
{
	/** Weapon rest pose: held low on the right side, pointing forward and down. */
	static const FRotator WeaponRestRotation(-35.0f, 55.0f, 0.0f);
}

namespace CameraLook_AF
{
	/** Field of view of the camera (owner, 2026-11-09: the player sets it; Settings - Graphics). */
	static TAutoConsoleVariable<float> CVarFieldOfView(TEXT("Afterform.Camera.FOV"), 90.0f,
		TEXT("Horizontal field of view of the hero's camera, degrees (70-110)."));

	/** The colored outline of objects (post process M_Outline): 1 on, 0 off. */
	static TAutoConsoleVariable<int32> CVarOutline(TEXT("Afterform.Outline"), 1,
		TEXT("Outline of objects in a darker shade of their own color (1 on, 0 off)."));

	/** Dithering of things that stand between the camera and the hero: 1 on, 0 off. */
	static TAutoConsoleVariable<int32> CVarDither(TEXT("Afterform.Camera.Dither"), 1,
		TEXT("Dither away walls and pillars between the camera and the hero (1 on, 0 off)."));

	/** Radius of the see-through circle around the hero (cm) and how fast it comes and goes (1/s). */
	static constexpr float DitherRadius = 230.0f;
	static constexpr float DitherSpeed = 8.0f;

	/** The material parameter collection the world's materials read, and the outline material (Utilities/CameraLook.py). */
	static const TCHAR* CollectionPath = TEXT("/Game/Afterform/Materials/MPC_Camera.MPC_Camera");
	static const TCHAR* OutlinePath = TEXT("/Game/Afterform/Materials/M_Outline.M_Outline");
}

AHeroCharacter_AF::AHeroCharacter_AF()
{
	Team = ETeam_AF::Heroes;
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
	auto AddDefault = [this](TSubclassOf<UGameplayAbility_AF> AbilityClass, const FGameplayTag& InputTag)
	{
		FAbilitySetAbility_AF Entry;
		Entry.Ability = AbilityClass;
		Entry.InputTag = InputTag;
		DefaultAbilities.Add(Entry);
	};
	AddDefault(UAbilityJump_AF::StaticClass(), GameplayTags_AF::InputTagJump);
	AddDefault(UAbilityMantle_AF::StaticClass(), GameplayTags_AF::InputTagJump);
	AddDefault(UAbilityHansDodge_AF::StaticClass(), GameplayTags_AF::InputTagAbilityOne);
	AddDefault(UAbilityHansNeskCombo_AF::StaticClass(), GameplayTags_AF::InputTagAttackPrimary);
	AddDefault(UAbilityHansHeavyStrike_AF::StaticClass(), GameplayTags_AF::InputTagAttackHeavy);
	AddDefault(UAbilityHansGuard_AF::StaticClass(), GameplayTags_AF::InputTagAttackSecondary);
	AddDefault(UAbilityHansResolve_AF::StaticClass(), FGameplayTag());
	// Active abilities (Q, X, C) and the Awakening (Z): GDD 14.2, prototype kit of GDD 18.2.
	AddDefault(UAbilityHansAnvilStrike_AF::StaticClass(), GameplayTags_AF::InputTagAbilityTwo);
	AddDefault(UAbilityHansBridgeStance_AF::StaticClass(), GameplayTags_AF::InputTagAbilityThree);
	AddDefault(UAbilityHansSunder_AF::StaticClass(), GameplayTags_AF::InputTagSpecial);
	AddDefault(UAbilityHansGraceOfTheFall_AF::StaticClass(), GameplayTags_AF::InputTagUltimate);

	// Camera behind the right shoulder, a little closer since 2026-11-09 (owner: the camera nearer to the hero). The arm is our
	// own (UCameraArm_AF): soft follow, its own clock through hit stops, only the still world pulls it in, thin things are dithered.
	CameraBoom = CreateDefaultSubobject<UCameraArm_AF>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 1250.0f;
	CameraBoom->SocketOffset = FVector(0.0f, 150.0f, 210.0f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->bDoCollisionTest = true;
	CameraBoom->ProbeSize = 36.0f;
	// Allies' bodies never pull the camera in (enemies ignore it too: AEnemyCharacter_AF).
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Placeholder greatsword: a long thin block rotating around a pivot at the right hand.
	WeaponPivot = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponPivot"));
	WeaponPivot->SetupAttachment(RootComponent);
	WeaponPivot->SetRelativeLocation(FVector(30.0f, 114.0f, 45.0f));
	WeaponPivot->SetRelativeRotation(HeroVisuals_AF::WeaponRestRotation);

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

	VoxelAnimator = CreateDefaultSubobject<UVoxelAnimator_AF>(TEXT("VoxelAnimator"));
}

void AHeroCharacter_AF::SetupVoxelModel()
{
	// The skeletal body moves (rigid parts on bones); the Static Mesh alone is shown only when no skeletal body exists.
	if (UStaticMesh* StaticModel = HeroData && !HeroData->BodyModel ? HeroData->StaticBody.Get() : nullptr)
	{
		const float ModelHeight = StaticModel->GetBounds().BoxExtent.Z * 2.0f;
		const float HalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
		if (ModelHeight * 0.5f > HalfHeight * 1.05f)
		{
			const float Ratio = ModelHeight * 0.5f / HalfHeight;
			GetCapsuleComponent()->SetCapsuleSize(FMath::Min(GetCapsuleComponent()->GetUnscaledCapsuleRadius() * Ratio, 170.0f), ModelHeight * 0.5f);
			AddActorWorldOffset(FVector(0.0f, 0.0f, ModelHeight * 0.5f - HalfHeight));
		}
		VoxelBody->SetRelativeLocation(FVector(0.0f, 0.0f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
		BodyBaseLocation = VoxelBody->GetRelativeLocation();
		VoxelBody->SetVisibility(false);
		if (UStaticMeshComponent* Shown = VoxelAnimator->SetupStatic(VoxelBody, StaticModel, HeroData->PoseStyle, HeroData->Weapons))
		{
			// One tint for every part: the same dynamic material on every slot.
			VoxelMaterial = Shown->CreateDynamicMaterialInstance(0);
			for (int32 Slot = 1; Slot < Shown->GetNumMaterials(); ++Slot)
			{
				Shown->SetMaterial(Slot, VoxelMaterial);
			}
		}
		BodyMesh->SetVisibility(false);
		FacingMesh->SetVisibility(false);
		WeaponMesh->SetVisibility(false);
		RefreshBodyColor();
		return;
	}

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

bool AHeroCharacter_AF::HasVoxelModel() const
{
	return VoxelAnimator && VoxelAnimator->HasModel();
}

FText AHeroCharacter_AF::GetResourceName() const
{
	return HeroData ? HeroData->ResourceName : DefaultResourceName;
}

FLinearColor AHeroCharacter_AF::GetResourceColor() const
{
	return HeroData ? HeroData->ResourceColor : DefaultResourceColor;
}

FText AHeroCharacter_AF::GetDisplayName() const
{
	return HeroData ? HeroData->DisplayName : DefaultHeroName;
}

float AHeroCharacter_AF::GetResource() const
{
	return ResourceSet ? ResourceSet->GetResource() : 0.0f;
}

bool AHeroCharacter_AF::IsRunningUnderSignal() const
{
	// Walking (N), guarding and aiming are slow enough; a jog, a sprint or a dash are "movement" for the red light.
	return HasGameplayTag(GameplayTags_AF::StateSprinting) || HasGameplayTag(GameplayTags_AF::StateDodging)
		|| GetVelocity().Size2D() > GetBaseMoveSpeed() * 0.65f;
}

float AHeroCharacter_AF::GetUltimateCharge() const
{
	return ResourceSet ? ResourceSet->GetUltimateCharge() : 0.0f;
}

float AHeroCharacter_AF::GetMaxUltimateCharge() const
{
	return ResourceSet ? ResourceSet->GetMaxUltimateCharge() : 0.0f;
}

float AHeroCharacter_AF::GetMaxResource() const
{
	return ResourceSet ? ResourceSet->GetMaxResource() : 0.0f;
}

bool AHeroCharacter_AF::IsInSoulForm() const
{
	return HasGameplayTag(GameplayTags_AF::StateSoul);
}

void AHeroCharacter_AF::ReviveAt(const FVector& Location, float HealthFraction)
{
	if (!HasAuthority() || !AbilitySystem || !HealthSet)
	{
		return;
	}

	AbilitySystem->SetLooseGameplayTagCount(GameplayTags_AF::StateDead, 0, EGameplayTagReplicationState::TagOnly);
	AbilitySystem->SetLooseGameplayTagCount(GameplayTags_AF::StateSoul, 0, EGameplayTagReplicationState::TagOnly);
	AbilitySystem->ClearAbilityInput();

	HealthSet->ResetOutOfHealthFlag();
	const float MaxHealth = HealthSet->GetMaxHealth();
	AbilitySystem->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), FMath::Max(1.0f, MaxHealth * HealthFraction));
	AbilitySystem->SetNumericAttributeBase(UHealthSet_AF::GetPostureAttribute(), HealthSet->GetMaxPosture());

	const FVector SafeLocation = Location + FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	TeleportTo(SafeLocation, GetActorRotation(), false, true);
	GetCharacterMovement()->StopMovementImmediately();
}

void AHeroCharacter_AF::EnterSoulForm()
{
	if (!HasAuthority() || !AbilitySystem)
	{
		return;
	}

	AbilitySystem->SetLooseGameplayTagCount(GameplayTags_AF::StateDead, 0, EGameplayTagReplicationState::TagOnly);
	AbilitySystem->AddLooseGameplayTag(GameplayTags_AF::StateSoul, 1, EGameplayTagReplicationState::TagOnly);
}

float AHeroCharacter_AF::GetShield() const
{
	return HealthSet ? HealthSet->GetShield() : 0.0f;
}

void AHeroCharacter_AF::AddShield(float Amount, float Seconds, float MaxShield)
{
	if (!HasAuthority() || !AbilitySystem || Amount <= 0.0f)
	{
		return;
	}
	AbilitySystem->SetNumericAttributeBase(UHealthSet_AF::GetShieldAttribute(), FMath::Min(GetShield() + Amount, MaxShield));
	AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateShielded), Seconds, true);
}

void AHeroCharacter_AF::TakeAshenShield()
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastAshenShieldTime >= 2.0f)
	{
		LastAshenShieldTime = Now;
		AddShield(6.0f, 6.0f, 30.0f);
	}
}

UVoxelAnimator_AF* AHeroCharacter_AF::GetVoxelAnimator() const
{
	return HasVoxelModel() ? VoxelAnimator.Get() : nullptr;
}

void AHeroCharacter_AF::PlayWeaponSwing(float Duration, float ArcDegrees, bool bHeavy)
{
	// The trail of the blade follows the real weapon (UVoxelAnimator_AF::UpdateTrail, 2026-11-09), for heroes and enemies alike.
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

int32 AHeroCharacter_AF::GetOverloadSlot(const FGameplayTag& InputTag)
{
	const FGameplayTag Slots[OverloadSlotCount] = {
		GameplayTags_AF::InputTagAttackPrimary, GameplayTags_AF::InputTagAttackHeavy, GameplayTags_AF::InputTagAttackSecondary,
		GameplayTags_AF::InputTagAttackMelee, GameplayTags_AF::InputTagAbilityOne, GameplayTags_AF::InputTagAbilityTwo,
		GameplayTags_AF::InputTagAbilityThree, GameplayTags_AF::InputTagSpecial, GameplayTags_AF::InputTagUltimate };
	for (int32 Slot = 0; Slot < OverloadSlotCount; ++Slot)
	{
		if (InputTag.IsValid() && InputTag == Slots[Slot])
		{
			return Slot;
		}
	}
	return INDEX_NONE;
}

const TCHAR* AHeroCharacter_AF::GetOverloadSlotKey(int32 Slot)
{
	static const TCHAR* Keys[OverloadSlotCount] = { TEXT("LMB"), TEXT("HOLD"), TEXT("RMB"), TEXT("V"), TEXT("E"), TEXT("Q"), TEXT("X"), TEXT("C"), TEXT("Z") };
	return Slot >= 0 && Slot < OverloadSlotCount ? Keys[Slot] : TEXT("");
}

void AHeroCharacter_AF::OnAbilityActivated(UGameplayAbility* Ability)
{
	// What the hero just did (the Borrowed Executioner copies the hero who acted last).
	if (Ability)
	{
		const FGameplayTagContainer& AbilityTags = Ability->GetAssetTags();
		ECopyKind_AF Kind = ECopyKind_AF::None;
		if (AbilityTags.HasTag(GameplayTags_AF::AbilityDash) || AbilityTags.HasTag(GameplayTags_AF::AbilitySlide) || AbilityTags.HasTag(GameplayTags_AF::AbilityDodge))
		{
			Kind = ECopyKind_AF::Dash;
		}
		else if (AbilityTags.HasTag(GameplayTags_AF::AbilityBlock))
		{
			Kind = ECopyKind_AF::Guard;
		}
		else if (AbilityTags.HasTag(GameplayTags_AF::AbilityAttackLight) || AbilityTags.HasTag(GameplayTags_AF::AbilityAttackHeavy) || AbilityTags.HasTag(GameplayTags_AF::AbilitySkill))
		{
			Kind = HasGameplayTag(GameplayTags_AF::StateAiming) || AbilityTags.HasTag(GameplayTags_AF::AbilityAim) ? ECopyKind_AF::Shot : ECopyKind_AF::Strike;
		}
		if (Kind != ECopyKind_AF::None)
		{
			LastActionKind = Kind;
			LastActionTime = GetWorld()->GetTimeSeconds();
		}
	}

	const AEnemyCharacter_AF* Domain = AEnemyCharacter_AF::FindAmberDomain(this);
	if (!Ability || !AbilitySystem || !Domain || !HasGameplayTag(GameplayTags_AF::StateAmberDomain))
	{
		return;
	}

	// An Awakening in the domain breaks the Amber Chain (Aspect of Lumar's cascade, GDD 15.9: choose when to use it).
	if (Ability->GetAssetTags().HasTag(GameplayTags_AF::AbilityAwakening))
	{
		const_cast<AEnemyCharacter_AF*>(Domain)->NotifyAwakeningInDomain(this);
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

void AHeroCharacter_AF::ShortOut(int32 Slot)
{
	// The key shorts out: amber lightning through the hero, and the key is locked for a few seconds.
	SlotLock[Slot] = OverloadLockSeconds;
	SlotOverload[Slot] = OverloadAfterShortOut;
	FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(UDamageEffect_AF::StaticClass(), 1.0f, AbilitySystem->MakeEffectContext());
	if (Spec.IsValid())
	{
		Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataDamage, OverloadBacklashDamage);
		Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataPosture, 0.0f);
		// It runs through the hero from inside: no dodge or guard avoids it (dealt like the damage of an effect).
		Spec.Data->AddDynamicAssetTag(GameplayTags_AF::DamageTypeStatus);
		AbilitySystem->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
	}
	if (StatusEffects)
	{
		StatusEffects->AddBuildup(EStatusEffect_AF::Shock, OverloadBacklashShock);
	}
	if (APlayerController_AF* PlayerController = Cast<APlayerController_AF>(GetController()))
	{
		PlayerController->ClientShowMessage(FText::FromString(FString::Printf(TEXT("Overload: %s shorts out"), GetOverloadSlotKey(Slot))), 1.5f);
	}
}

void AHeroCharacter_AF::UpdateOverload(float DeltaSeconds)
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
	const AEnemyCharacter_AF* Domain = HasGameplayTag(GameplayTags_AF::StateAmberDomain) ? AEnemyCharacter_AF::FindAmberDomain(this) : nullptr;
	const float Drain = Domain ? Domain->GetResourceDrain() * DeltaSeconds : 0.0f;
	if (Drain > 0.0f && AbilitySystem && GetResource() > 0.0f)
	{
		AbilitySystem->SetNumericAttributeBase(UResourceSet_AF::GetResourceAttribute(), FMath::Max(GetResource() - Drain, 0.0f));
	}
}

void AHeroCharacter_AF::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AbilitySystem)
	{
		AbilitySystem->AbilityActivatedCallbacks.RemoveAll(this);
	}
	Super::EndPlay(EndPlayReason);
}

const UAbilityDodge_AF* AHeroCharacter_AF::GetOwnDodge() const
{
	for (const FAbilitySetAbility_AF& Entry : DefaultAbilities)
	{
		if (Entry.InputTag == GameplayTags_AF::InputTagAbilityOne && Entry.Ability && Entry.Ability->IsChildOf(UAbilityDodge_AF::StaticClass()))
		{
			return GetDefault<UAbilityDodge_AF>(Entry.Ability.Get());
		}
	}
	return nullptr;
}

void AHeroCharacter_AF::UpdateBodyPose(float DeltaSeconds)
{
	if (!VoxelBody || !HasVoxelModel())
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bDodging = HasGameplayTag(GameplayTags_AF::StateDodging);
	if (bDodging && DodgeStartTime < 0.0f)
	{
		DodgeStartTime = Now;
	}
	else if (!bDodging)
	{
		DodgeStartTime = -1.0f;
	}
	const UAbilityDodge_AF* Dodge = GetOwnDodge();
	const EDodgeStyle_AF Style = Dodge ? Dodge->GetDodgeStyle() : EDodgeStyle_AF::Roll;
	const float Progress = bDodging && Dodge ? FMath::Clamp((Now - DodgeStartTime) / FMath::Max(Dodge->GetDodgeDuration(), 0.05f), 0.0f, 1.0f) : 0.0f;

	// A whole turn of the body during a dodge (around the middle of the capsule), or a lean (around the feet).
	FQuat Turn = FQuat::Identity;
	float WantedLean = 0.0f;
	bool bBodyGone = false;
	if (HasGameplayTag(GameplayTags_AF::StateSliding))
	{
		// The slide: low and leaning back, the feet ahead.
		WantedLean = -38.0f;
	}
	else if (bDodging)
	{
		const float Ease = FMath::InterpEaseInOut(0.0f, 1.0f, Progress, 2.0f);
		switch (Style)
		{
		case EDodgeStyle_AF::Roll:
			Turn = FQuat(FVector::RightVector, FMath::DegreesToRadians(360.0f * Ease));
			break;
		case EDodgeStyle_AF::Flip:
			Turn = FQuat(FVector::RightVector, FMath::DegreesToRadians(-360.0f * Ease));
			break;
		case EDodgeStyle_AF::BarrelRoll:
			Turn = FQuat(FVector::ForwardVector, FMath::DegreesToRadians(360.0f * Ease));
			break;
		case EDodgeStyle_AF::Spin:
			Turn = FQuat(FVector::UpVector, FMath::DegreesToRadians(360.0f * Ease));
			break;
		case EDodgeStyle_AF::Vanish:
			bBodyGone = Progress > 0.05f && Progress < 0.85f;
			break;
		case EDodgeStyle_AF::Blink:
			bBodyGone = Progress < 0.6f;
			break;
		case EDodgeStyle_AF::Jet:
			WantedLean = 30.0f;
			break;
		case EDodgeStyle_AF::Vault:
			WantedLean = 25.0f - 50.0f * Progress;
			break;
		default:
			WantedLean = 18.0f;
			break;
		}
	}
	BodyLean = FMath::FInterpTo(BodyLean, WantedLean, DeltaSeconds, 14.0f);
	VoxelBody->SetHiddenInGame(bBodyGone, true);
	// A long fall: the whole body lies flat on the wind, belly down, the head where the hero looks (VoxelAnimator gives how far).
	if (!bDodging && VoxelAnimator && VoxelAnimator->GetFreeFallWeight() > 0.0f)
	{
		const float Flat = FMath::InterpEaseInOut(0.0f, 1.0f, VoxelAnimator->GetFreeFallWeight(), 2.0f);
		Turn = FQuat(FVector::RightVector, FMath::DegreesToRadians(78.0f * Flat));
	}

	// The lean turns around the feet (BodyBaseLocation), a dodge's turn around the middle of the capsule (the origin).
	static const FQuat ModelFacing = FRotator(0.0f, -90.0f, 0.0f).Quaternion();
	const FQuat Lean(FVector::RightVector, FMath::DegreesToRadians(BodyLean));
	const FVector LeanedFeet = BodyBaseLocation;
	const FQuat Whole = Turn * Lean;
	// The model turns at its own speed: a blow struck behind the hero swings the body round, it does not flip it in a frame.
	const FQuat Lag(FVector::UpVector, FMath::DegreesToRadians(UpdateModelTurn(DeltaSeconds)));
	VoxelBody->SetRelativeLocationAndRotation(Lag.RotateVector(Turn.RotateVector(LeanedFeet)), Lag * Whole * ModelFacing);
}

void AHeroCharacter_AF::UpdateMovementFx(float DeltaSeconds)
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
	const bool bDodging = HasGameplayTag(GameplayTags_AF::StateDodging);
	const bool bDashing = HasGameplayTag(GameplayTags_AF::StateDashing);
	const bool bBursting = bDodging || bDashing;
	const UAbilityDodge_AF* Dodge = GetOwnDodge();
	const EDodgeStyle_AF Style = Dodge ? Dodge->GetDodgeStyle() : EDodgeStyle_AF::Roll;

	// The start of a dodge or a dash: its own puff.
	if (bBursting && !bWasBursting)
	{
		if (bDodging && (Style == EDodgeStyle_AF::Blink || Style == EDodgeStyle_AF::Vanish))
		{
			AImpactBurst_AF::Spawn(World, Middle, FVector::UpVector, Style == EDodgeStyle_AF::Blink ? Soul : FLinearColor(0.3f, 0.26f, 0.34f), 22, 70.0f, 900.0f);
		}
		else if (bDodging && Style == EDodgeStyle_AF::Jet)
		{
			AImpactBurst_AF::Spawn(World, Middle + Back * 150.0f, Back, FLinearColor(1.0f, 0.55f, 0.15f), 18, 55.0f, 1600.0f);
		}
		else
		{
			AImpactBurst_AF::Spawn(World, Feet, Back + FVector(0.0f, 0.0f, 0.4f), Dust, 12, 55.0f, 700.0f);
		}
	}
	// The end of a blink or a vanish: the hero shows again in a second puff.
	if (!bBursting && bWasBursting && (Style == EDodgeStyle_AF::Blink || Style == EDodgeStyle_AF::Vanish))
	{
		AImpactBurst_AF::Spawn(World, Middle, FVector::UpVector, Style == EDodgeStyle_AF::Blink ? Soul : FLinearColor(0.3f, 0.26f, 0.34f), 16, 60.0f, 700.0f);
	}
	bWasBursting = bBursting;

	// Trails: light bits behind a dash or a moving dodge, dust under a slide and under a run at full speed.
	const bool bSliding = HasGameplayTag(GameplayTags_AF::StateSliding);
	const bool bTrail = (bBursting && Style != EDodgeStyle_AF::Blink && Style != EDodgeStyle_AF::Vanish) || bSliding;
	const bool bRunDust = RunMomentum > 0.95f && GetCharacterMovement()->IsMovingOnGround();
	const float Interval = bTrail ? 0.04f : 0.22f;
	if ((bTrail || bRunDust) && Now - LastTrailTime >= Interval)
	{
		LastTrailTime = Now;
		if (bSliding || bRunDust)
		{
			AImpactBurst_AF::Spawn(World, Feet, Back + FVector(0.0f, 0.0f, 0.6f), Dust, bSliding ? 5 : 3, 40.0f, 500.0f);
		}
		else
		{
			const FLinearColor Trail = Style == EDodgeStyle_AF::Jet ? FLinearColor(1.0f, 0.6f, 0.2f) : FLinearColor(0.75f, 0.85f, 1.0f);
			AImpactBurst_AF::Spawn(World, Middle, Back, Trail, 4, 35.0f, 250.0f);
		}
	}

	// The second jump: a sudden rise in the air leaves a ring of light under the feet.
	const float Vertical = GetVelocity().Z;
	if (GetCharacterMovement()->IsFalling() && Vertical - LastVerticalSpeed > 1200.0f)
	{
		AImpactBurst_AF::Spawn(World, Feet, FVector::DownVector, Soul, 14, 45.0f, 900.0f);
	}
	LastVerticalSpeed = Vertical;
}

bool AHeroCharacter_AF::SpendStamina(float Amount)
{
	if (Stamina < Amount)
	{
		return false;
	}
	Stamina -= Amount;
	return true;
}

void AHeroCharacter_AF::SpendAirJump()
{
	if (SpendStamina(1.0f))
	{
		bAirJumpUsed = true;
	}
}

void AHeroCharacter_AF::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	bAirJumpUsed = false;

	// A hard landing throws up a ring of dust (cosmetic, every machine that moves the hero).
	if (GetWorld() && GetWorld()->GetNetMode() != NM_DedicatedServer && LastVerticalSpeed < -1800.0f)
	{
		AImpactBurst_AF::Spawn(GetWorld(), Hit.ImpactPoint + FVector(0.0f, 0.0f, 20.0f), FVector::UpVector, FLinearColor(0.42f, 0.38f, 0.48f), 16, 50.0f, 800.0f);
	}
}

TArray<FAbilitySetAbility_AF> AHeroCharacter_AF::GetSharedAbilities() const
{
	// Every hero moves the same way (movement of 2026-11-02): kits never replace these.
	FAbilitySetAbility_AF Dash;
	Dash.Ability = UAbilityDash_AF::StaticClass();
	Dash.InputTag = GameplayTags_AF::InputTagDash;
	FAbilitySetAbility_AF Slide;
	Slide.Ability = UAbilitySlide_AF::StaticClass();
	Slide.InputTag = GameplayTags_AF::InputTagSlide;
	return { Dash, Slide };
}

void AHeroCharacter_AF::UpdateHeavyGravity()
{
	const bool bWanted = HasGameplayTag(GameplayTags_AF::StateHeavyGravity);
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

void AHeroCharacter_AF::Tick(float DeltaSeconds)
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
			const bool bShielded = HasGameplayTag(GameplayTags_AF::StateShielded);
			if (HealthSet->GetShield() > 0.0f && !bShielded)
			{
				AbilitySystem->SetNumericAttributeBase(UHealthSet_AF::GetShieldAttribute(), 0.0f);
			}
			else if (HealthSet->GetShield() <= 0.0f && bShielded)
			{
				AbilitySystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(GameplayTags_AF::StateShielded));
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
			WeaponPivot->SetRelativeRotation(HeroVisuals_AF::WeaponRestRotation);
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

void AHeroCharacter_AF::BeginPlay()
{
	Super::BeginPlay();
	DefaultArmLength = CameraBoom->TargetArmLength;
	DefaultFieldOfView = FollowCamera->FieldOfView;
	DefaultSocketOffset = CameraBoom->SocketOffset;
	// The look of the player's own view: the outline of objects and the collection the dithering reads.
	CameraCollection = LoadObject<UMaterialParameterCollection>(nullptr, CameraLook_AF::CollectionPath);
	if (UMaterialInterface* Outline = LoadObject<UMaterialInterface>(nullptr, CameraLook_AF::OutlinePath))
	{
		FollowCamera->PostProcessSettings.WeightedBlendables.Array.Add(FWeightedBlendable(CameraLook_AF::CVarOutline.GetValueOnGameThread() != 0 ? 1.0f : 0.0f, Outline));
	}
	SetupVoxelModel();
}

namespace CameraShake_AF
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

void AHeroCharacter_AF::AddCameraTrauma(float Amount)
{
	CameraTrauma = FMath::Clamp(CameraTrauma + Amount * FMath::Max(CameraShake_AF::CVarCameraShake.GetValueOnGameThread(), 0.0f), 0.0f, 1.0f);
}

void AHeroCharacter_AF::UpdateCameraShake(float DeltaSeconds)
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
	CameraTrauma = FMath::Max(CameraTrauma - CameraShake_AF::Decay * DeltaSeconds, 0.0f);
	const float Shake = CameraTrauma * CameraTrauma;
	const float Time = GetWorld()->GetTimeSeconds() * CameraShake_AF::Frequency;
	const FVector Offset(0.0f, FMath::PerlinNoise1D(Time) * CameraShake_AF::MaxOffset * Shake, FMath::PerlinNoise1D(Time + 37.0f) * CameraShake_AF::MaxOffset * Shake);
	const FRotator Turn(FMath::PerlinNoise1D(Time + 71.0f) * CameraShake_AF::MaxAngle * Shake, FMath::PerlinNoise1D(Time + 113.0f) * CameraShake_AF::MaxAngle * Shake,
		FMath::PerlinNoise1D(Time + 157.0f) * CameraShake_AF::MaxAngle * Shake);
	FollowCamera->SetRelativeLocationAndRotation(Offset, Turn);
}

UMeshComponent* AHeroCharacter_AF::GetBodyMeshForEffects() const
{
	if (UStaticMeshComponent* Shown = VoxelAnimator ? VoxelAnimator->GetStaticBody() : nullptr)
	{
		return Shown;
	}
	return VoxelBody && VoxelBody->IsVisible() ? static_cast<UMeshComponent*>(VoxelBody) : Super::GetBodyMeshForEffects();
}

bool AHeroCharacter_AF::IsSprinting() const
{
	const bool bStrafing = HasGameplayTag(GameplayTags_AF::StateAiming) || HasGameplayTag(GameplayTags_AF::StateDrawing) || HasGameplayTag(GameplayTags_AF::StateBlocking);
	// There is no run key any more (2026-11-02): a run that has built up is the sprint.
	return RunMomentum > 0.7f && !bWalkMode && !bStrafing && IsAlive() && GetVelocity().SizeSquared2D() > FMath::Square(100.0f);
}

void AHeroCharacter_AF::UpdateMovementStance(float DeltaSeconds)
{
	const bool bAiming = HasGameplayTag(GameplayTags_AF::StateAiming);
	const bool bDrawing = HasGameplayTag(GameplayTags_AF::StateDrawing);
	const bool bGuarding = HasGameplayTag(GameplayTags_AF::StateBlocking);

	// Strafing toward the crosshair while aiming, drawing or guarding.
	// Callisto's Shield Pivot: right after a block he keeps facing the enemy through his dodge.
	const bool bWantsStrafe = (bAiming || bDrawing || bGuarding || HasGameplayTag(GameplayTags_AF::StateShieldPivot)) && IsAlive();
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

	// The run builds up (2026-11-02): a hero starts a little slower than the jog and, running on in one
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
	if (HasGameplayTag(GameplayTags_AF::StateHaste))
	{
		Multiplier *= 1.3f;
	}
	if (HasGameplayTag(GameplayTags_AF::StateRobbed))
	{
		Multiplier *= 0.8f;
	}
	if (HasGameplayTag(GameplayTags_AF::StateHeld))
	{
		Multiplier *= 0.55f;
	}
	// The green signal of the Mother Traffic Core: a high-speed window.
	if (HasGameplayTag(GameplayTags_AF::StateGreenWave))
	{
		Multiplier *= GreenWaveSpeedMultiplier;
	}
	// Spite's Wrong Exit: an enemy fell for his false silhouette, he slips away faster.
	if (HasGameplayTag(GameplayTags_AF::StateQuickened) || HasGameplayTag(GameplayTags_AF::StateOrderAssault) || HasGameplayTag(GameplayTags_AF::StateSafePassage))
	{
		Multiplier *= QuickenedSpeedMultiplier;
	}
	GetCharacterMovement()->MaxWalkSpeed = GetBaseMoveSpeed() * Multiplier;

	UpdateCameraFraming(DeltaSeconds);
}

const AEnemyCharacter_AF* AHeroCharacter_AF::FindFramedBoss() const
{
	// The closest living boss whose arena (aggro range) holds the hero - the same one the boss bar shows.
	const AEnemyCharacter_AF* Best = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	for (TActorIterator<AEnemyCharacter_AF> It(GetWorld()); It; ++It)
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

void AHeroCharacter_AF::UpdateCameraFraming(float DeltaSeconds)
{
	// Only the player looking through this camera needs it.
	if (!IsLocallyControlled() || DefaultArmLength <= 0.0f)
	{
		return;
	}
	const bool bAiming = HasGameplayTag(GameplayTags_AF::StateAiming);

	// GDD 4.2: a boss must fit in the frame - in its arena the camera pulls back and rises (a Guardian is bigger still).
	// The framing comes slowly so the player does not feel the camera jump; aiming always wins.
	UpdateCameraLook(DeltaSeconds);
	const AEnemyCharacter_AF* Boss = FindFramedBoss();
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
	// The player's own field of view (Settings - Graphics); aiming narrows it by the same share as before.
	const float PlayerFieldOfView = FMath::Clamp(CameraLook_AF::CVarFieldOfView.GetValueOnGameThread(), 70.0f, 110.0f);
	const float TargetFieldOfView = bAiming ? AimFieldOfView * PlayerFieldOfView / 90.0f : PlayerFieldOfView + (IsSprinting() ? SprintFieldOfView : 0.0f) + AwakeningFieldOfView * Pulse;
	FollowCamera->SetFieldOfView(FMath::FInterpTo(FollowCamera->FieldOfView, TargetFieldOfView, DeltaSeconds, Pulse > 0.0f ? 20.0f : AimCameraSpeed * 0.5f));
}

void AHeroCharacter_AF::UpdateCameraLook(float DeltaSeconds)
{
	// The outline follows its setting.
	const float OutlineWeight = CameraLook_AF::CVarOutline.GetValueOnGameThread() != 0 ? 1.0f : 0.0f;
	for (FWeightedBlendable& Blendable : FollowCamera->PostProcessSettings.WeightedBlendables.Array)
	{
		Blendable.Weight = OutlineWeight;
	}

	// The dithering: the materials hide what stands between the camera and the hero's chest (owner, 2026-11-09).
	const UCameraArm_AF* Arm = Cast<UCameraArm_AF>(CameraBoom);
	const bool bBlocked = Arm && Arm->IsViewBlocked() && CameraLook_AF::CVarDither.GetValueOnGameThread() != 0;
	DitherAlpha = FMath::FInterpConstantTo(DitherAlpha, bBlocked ? 1.0f : 0.0f, DeltaSeconds, CameraLook_AF::DitherSpeed);
	if (CameraCollection)
	{
		const FVector Focus = Arm ? Arm->GetFocusPoint() : GetActorLocation();
		UKismetMaterialLibrary::SetVectorParameterValue(this, CameraCollection, TEXT("HeroPosition"), FLinearColor(float(Focus.X), float(Focus.Y), float(Focus.Z), 1.0f));
		UKismetMaterialLibrary::SetScalarParameterValue(this, CameraCollection, TEXT("DitherRadius"), CameraLook_AF::DitherRadius);
		UKismetMaterialLibrary::SetScalarParameterValue(this, CameraCollection, TEXT("DitherOn"), DitherAlpha);
	}
}

bool AHeroCharacter_AF::IsEnemyNearby(float Distance) const
{
	const FVector Location = GetActorLocation();
	for (TActorIterator<ACharacterBase_AF> It(GetWorld()); It; ++It)
	{
		const ACharacterBase_AF* Other = *It;
		if (Other && IsHostileTo(Other) && Other->IsAlive() && FVector::Dist2D(Other->GetActorLocation(), Location) < Distance)
		{
			return true;
		}
	}
	return false;
}

float AHeroCharacter_AF::GetBaseMoveSpeed() const
{
	return HeroData ? HeroData->Attributes.MoveSpeed : DefaultAttributes.MoveSpeed;
}

TArray<FString> AHeroCharacter_AF::GetControlsHint() const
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

void AHeroCharacter_AF::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	InitializeFromPlayerState();
}

void AHeroCharacter_AF::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	InitializeFromPlayerState();
}

void AHeroCharacter_AF::InitializeFromPlayerState()
{
	APlayerState_AF* PlayerState_AF = GetPlayerState<APlayerState_AF>();
	if (!PlayerState_AF || !PlayerState_AF->GetELAbilitySystem())
	{
		return;
	}

	if (AbilitySystem && SoulTagHandle.IsValid())
	{
		AbilitySystem->RegisterGameplayTagEvent(GameplayTags_AF::StateSoul).Remove(SoulTagHandle);
	}

	InitializeAbilitySystem(PlayerState_AF->GetELAbilitySystem(), PlayerState_AF);
	if (HasAuthority())
	{
		// The Amber Domain counts every action the hero starts (the ability system outlives a hero switch: rebind).
		AbilitySystem->AbilityActivatedCallbacks.RemoveAll(this);
		AbilitySystem->AbilityActivatedCallbacks.AddUObject(this, &AHeroCharacter_AF::OnAbilityActivated);
	}
	SoulTagHandle = AbilitySystem->RegisterGameplayTagEvent(GameplayTags_AF::StateSoul, EGameplayTagEventType::NewOrRemoved).AddUObject(this, &AHeroCharacter_AF::OnSoulTagChanged);

	const FAttributeDefaults_AF& Defaults = HeroData ? HeroData->Attributes : DefaultAttributes;
	if (HeroData)
	{
		BodyColor = HeroData->BodyColor;
	}

	// Movement speed is not an attribute yet: set it on every machine so prediction matches.
	GetCharacterMovement()->MaxWalkSpeed = Defaults.MoveSpeed;

	if (HasAuthority() && !PlayerState_AF->AreAbilitiesInitialized())
	{
		ApplyAttributeDefaults(Defaults);

		TArray<UAbilitySet_AF*> Sets;
		if (HeroData)
		{
			for (const TObjectPtr<UAbilitySet_AF>& Set : HeroData->AbilitySets)
			{
				Sets.Add(Set.Get());
			}
		}
		GrantAbilities(Sets, &PlayerState_AF->GetHeroKitHandles());
		PlayerState_AF->MarkAbilitiesInitialized();
	}

	LastSafeLocation = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	RefreshBodyColor();
}

void AHeroCharacter_AF::NotifyControllerChanged()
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
		InputConfig = UInputConfig_AF::CreateDefaultConfig(this);
	}

	// Every hero brings its own mapping context. Contexts of previous heroes (after a hero switch) would stay
	// registered and swallow the keys for actions nobody listens to any more, so the old ones are removed first.
	InputSubsystem->ClearAllMappings();
	InputSubsystem->AddMappingContext(InputConfig->MappingContext, 0);
}

void AHeroCharacter_AF::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EnhancedInput)
	{
		return;
	}

	if (!InputConfig)
	{
		InputConfig = UInputConfig_AF::CreateDefaultConfig(this);
	}

	EnhancedInput->BindAction(InputConfig->MoveAction, ETriggerEvent::Triggered, this, &AHeroCharacter_AF::InputMove);
	EnhancedInput->BindAction(InputConfig->LookAction, ETriggerEvent::Triggered, this, &AHeroCharacter_AF::InputLook);
	if (InputConfig->LookPadAction)
	{
		EnhancedInput->BindAction(InputConfig->LookPadAction, ETriggerEvent::Triggered, this, &AHeroCharacter_AF::InputLookPad);
	}
	EnhancedInput->BindAction(InputConfig->WalkAction, ETriggerEvent::Started, this, &AHeroCharacter_AF::InputWalkToggle);
	EnhancedInput->BindAction(InputConfig->PingAction, ETriggerEvent::Started, this, &AHeroCharacter_AF::InputPing);

	for (const FAbilityInputBinding_AF& Binding : InputConfig->AbilityBindings)
	{
		const ETriggerEvent PressEvent = Binding.bPressOnTriggered ? ETriggerEvent::Triggered : ETriggerEvent::Started;
		EnhancedInput->BindAction(Binding.Action, PressEvent, this, &AHeroCharacter_AF::InputAbilityPressed, Binding.InputTag);
		UInputAction* ReleaseAction = Binding.ReleaseAction ? Binding.ReleaseAction.Get() : Binding.Action.Get();
		EnhancedInput->BindAction(ReleaseAction, ETriggerEvent::Completed, this, &AHeroCharacter_AF::InputAbilityReleased, Binding.InputTag);
	}
}

void AHeroCharacter_AF::InputMove(const FInputActionValue& Value)
{
	if (!Controller || HasGameplayTag(GameplayTags_AF::StateStunned) || HasGameplayTag(GameplayTags_AF::StateDead))
	{
		return;
	}

	// The left stick has a radial dead zone (a worn stick that never rests at zero must not walk the hero by itself).
	const FVector2D Axis = PadInput_AF::ApplyDeadZone(Value.Get<FVector2D>());
	if (Axis.IsNearlyZero())
	{
		return;
	}
	const FRotator YawRotation(0.0f, Controller->GetControlRotation().Yaw, 0.0f);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y), Axis.X);
}

void AHeroCharacter_AF::InputLook(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(-Axis.Y);
}

void AHeroCharacter_AF::InputLookPad(const FInputActionValue& Value)
{
	const FVector2D Axis = PadInput_AF::ApplyDeadZone(Value.Get<FVector2D>());
	const float Length = Axis.Size();
	if (Length <= KINDA_SMALL_NUMBER || !GetWorld())
	{
		return;
	}
	// A curve on the length keeps the direction: small tilts aim finely, a full tilt turns fast.
	const FVector2D Curved = Axis / Length * FMath::Pow(Length, PadInput_AF::LookCurve);
	const float Seconds = GetWorld()->GetDeltaSeconds();
	const float Speed = PadInput_AF::GetLookSpeed();
	// Straight into the rotation input, in degrees: AddControllerYawInput would multiply by the legacy mouse scale (x2.5),
	// which made a full tilt spin the camera at hundreds of degrees a second. The camera manager still clamps the pitch.
	APlayerController* Player = Cast<APlayerController>(Controller);
	if (Player && !Player->IsLookInputIgnored())
	{
		Player->RotationInput.Yaw += Curved.X * PadInput_AF::LookYawSpeed * Speed * Seconds;
		Player->RotationInput.Pitch += (PadInput_AF::IsLookInverted() ? -Curved.Y : Curved.Y) * PadInput_AF::LookPitchSpeed * Speed * Seconds;
	}
}

void AHeroCharacter_AF::InputAbilityPressed(FGameplayTag InputTag)
{
	if (InputTag == GameplayTags_AF::InputTagInteract)
	{
		ServerSetInteractHeld(true);
	}

	if (AbilitySystem)
	{
		AbilitySystem->AbilityInputTagPressed(InputTag);
	}
}

void AHeroCharacter_AF::InputAbilityReleased(FGameplayTag InputTag)
{
	if (InputTag == GameplayTags_AF::InputTagInteract)
	{
		ServerSetInteractHeld(false);
	}

	if (AbilitySystem)
	{
		AbilitySystem->AbilityInputTagReleased(InputTag);
	}
}

void AHeroCharacter_AF::ServerSetInteractHeld_Implementation(bool bHeld)
{
	bInteractHeld = bHeld;
}

void AHeroCharacter_AF::InputSprintPressed()
{
	// Applied locally at once (responsive movement prediction) and on the server.
	bSprintHeld = true;
	ServerSetSprintHeld(true);
}

void AHeroCharacter_AF::InputSprintReleased()
{
	bSprintHeld = false;
	ServerSetSprintHeld(false);
}

void AHeroCharacter_AF::InputWalkToggle()
{
	bWalkMode = !bWalkMode;
	ServerSetWalkMode(bWalkMode);
}

void AHeroCharacter_AF::ServerSetSprintHeld_Implementation(bool bHeld)
{
	bSprintHeld = bHeld;
}

void AHeroCharacter_AF::ServerSetWalkMode_Implementation(bool bWalk)
{
	bWalkMode = bWalk;
}

void AHeroCharacter_AF::InputPing()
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
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(Ping_AF), false, this);
	TArray<FHitResult> Hits;
	GetWorld()->LineTraceMultiByObjectType(Hits, Start, End, ObjectParams, QueryParams);
	Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Distance < B.Distance; });

	// A portal of the Abyss under the crosshair (in front of the first wall) takes a mark instead of a ping.
	if (TryMarkPortal(Start, ViewRotation.Vector(), Hits.Num() > 0 ? Hits[0].Distance : PingRange))
	{
		return;
	}

	for (const FHitResult& Hit : Hits)
	{
		const ACharacterBase_AF* Other = Cast<ACharacterBase_AF>(Hit.GetActor());
		if (Other && (!IsHostileTo(Other) || !Other->IsAlive()))
		{
			continue;
		}
		ServerPing(Hit.ImpactPoint, Other ? Hit.GetActor() : nullptr);
		return;
	}
}

void AHeroCharacter_AF::ServerPing_Implementation(FVector_NetQuantize Location, AActor* Target)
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
	if (APingMarker_AF* Marker = GetWorld()->SpawnActor<APingMarker_AF>(APingMarker_AF::StaticClass(), Location, FRotator::ZeroRotator, SpawnParameters))
	{
		const APlayerState* PlayerState_AF = GetPlayerState();
		Marker->Configure(Cast<ACharacterBase_AF>(Target), PlayerState_AF ? PlayerState_AF->GetPlayerName() : FString(), PlayerState_AF ? PlayerState_AF->GetPlayerId() : 0);
		CurrentPing = Marker;
	}
	MulticastPlayPing();
}

bool AHeroCharacter_AF::TryMarkPortal(const FVector& ViewLocation, const FVector& ViewDirection, float WorldHitDistance)
{
	// The portal whose outline the view ray passes through, the nearest one; a wall in front of it hides it.
	AAbyssPortal_AF* Best = nullptr;
	float BestAlong = TNumericLimits<float>::Max();
	for (TActorIterator<AAbyssPortal_AF> It(GetWorld()); It; ++It)
	{
		const FVector Middle = It->GetMiddle();
		const float Along = FVector::DotProduct(Middle - ViewLocation, ViewDirection);
		const float Off = FVector::Dist(ViewLocation + ViewDirection * Along, Middle);
		if (Along > 0.0f && Along < PingRange && Along < WorldHitDistance + It->OutlineRadius && Off < It->OutlineRadius * 1.15f && Along < BestAlong)
		{
			Best = *It;
			BestAlong = Along;
		}
	}
	APlayerController_AF* PlayerController = Cast<APlayerController_AF>(Controller);
	const APlayerState* State = GetPlayerState();
	if (!Best || !PlayerController || !State)
	{
		return false;
	}

	// One key steps the mark: none -> for the team -> only for me -> none.
	const bool bTeam = Best->GetTeamMarks().Contains(State->GetPlayerId());
	const bool bMine = PlayerController->HasPersonalMark(Best);
	if (!bTeam && !bMine)
	{
		ServerMarkPortal(Best, true);
		PlayerController->ShowLocalMessage(NSLOCTEXT("Afterform", "PortalMarkTeam", "Portal marked for the team (press again: only for you)"), 2.5f);
	}
	else if (bTeam)
	{
		ServerMarkPortal(Best, false);
		PlayerController->SetPersonalMark(Best, true);
		PlayerController->ShowLocalMessage(NSLOCTEXT("Afterform", "PortalMarkMine", "Portal marked only for you (press again: remove)"), 2.5f);
	}
	else
	{
		PlayerController->SetPersonalMark(Best, false);
		PlayerController->ShowLocalMessage(NSLOCTEXT("Afterform", "PortalMarkNone", "Portal mark removed"), 2.0f);
	}
	if (VoxelAnimator)
	{
		VoxelAnimator->PlayPing();
	}
	return true;
}

void AHeroCharacter_AF::ServerMarkPortal_Implementation(AAbyssPortal_AF* Portal, bool bMarked)
{
	const APlayerState* State = GetPlayerState();
	if (Portal && State)
	{
		Portal->SetTeamMark(State->GetPlayerId(), bMarked);
	}
}

void AHeroCharacter_AF::MulticastPlayPing_Implementation()
{
	if (VoxelAnimator)
	{
		VoxelAnimator->PlayPing();
	}
}

void AHeroCharacter_AF::UpdateSafeLocation()
{
	if (!IsAlive() || GetCharacterMovement()->IsFalling() || IsEnemyNearby(SafeLocationEnemyDistance))
	{
		return;
	}

	LastSafeLocation = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

void AHeroCharacter_AF::HandleOutOfHealth(AActor* DamageInstigator, AActor* DamageCauser, const FGameplayEffectSpec* DamageSpec, float DamageMagnitude)
{
	Super::HandleOutOfHealth(DamageInstigator, DamageCauser, DamageSpec, DamageMagnitude);

	if (AbilitySystem)
	{
		AbilitySystem->ClearAbilityInput();
	}

	if (AGameMode_AF* GameMode = GetWorld()->GetAuthGameMode<AGameMode_AF>())
	{
		GameMode->HandleHeroOutOfHealth(this);
	}
}

void AHeroCharacter_AF::OnSoulTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	const bool bSoul = NewCount > 0;

	// A soul passes through other characters and has no weapon (GDD 4.10: clearly lighter than the body).
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, bSoul ? ECR_Ignore : ECR_Block);
	WeaponMesh->SetVisibility(!bSoul && !HasVoxelModel());
	VoxelAnimator->SetWeaponsVisible(!bSoul);
	RefreshBodyColor();
}

void AHeroCharacter_AF::RefreshBodyColor()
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
		else if (HasGameplayTag(GameplayTags_AF::StateDead))
		{
			Tint = FLinearColor(0.02f, 0.02f, 0.02f);
			TintAmount = 0.6f;
		}
		else if (HasGameplayTag(GameplayTags_AF::StateOpen))
		{
			Tint = FLinearColor(1.0f, 0.85f, 0.3f);
			TintAmount = 0.45f;
		}
		VoxelMaterial->SetVectorParameterValue(TEXT("TintColor"), Tint);
		VoxelMaterial->SetScalarParameterValue(TEXT("TintAmount"), TintAmount);
	}
}

void AHeroCharacter_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AHeroCharacter_AF, bInteractHeld);
	DOREPLIFETIME(AHeroCharacter_AF, SlotOverload);
	DOREPLIFETIME(AHeroCharacter_AF, SlotLock);
	DOREPLIFETIME_CONDITION(AHeroCharacter_AF, bSprintHeld, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(AHeroCharacter_AF, bWalkMode, COND_SkipOwner);
}
