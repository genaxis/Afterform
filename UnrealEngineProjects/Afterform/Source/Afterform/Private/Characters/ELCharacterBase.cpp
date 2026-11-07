#include "Characters/ELCharacterBase.h"

#include "AbilitySystem/Attributes/ELCombatSet.h"
#include "AbilitySystem/Attributes/ELHealthSet.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "AbilitySystem/Effects/ELGameplayEffects.h"
#include "Characters/ELHeroCharacter.h"
#include "Characters/ELStatusEffectsComponent.h"
#include "Characters/ELVoxelAnimator.h"
#include "Core/ELPlayerController.h"
#include "World/ELImpactBurst.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/ELGameplayTags.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace ELCharacterVisuals
{
	/** Engine material with a "Color" vector parameter, used for every placeholder mesh. */
	static const TCHAR* BasicMaterialPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");

	/** Name of the color parameter inside BasicShapeMaterial. */
	static const FName ColorParameter(TEXT("Color"));

	/** Seconds between checks of the status glow. */
	static constexpr float StatusOverlayInterval = 0.25f;

	/** Glow strength for each tier; a player's own body gets less (GDD 5.9: less dense on the player). */
	static constexpr float StatusOverlayPerTier = 0.25f;
	static constexpr float StatusOverlayPlayerScale = 0.6f;

	/** Glow color of an effect, the colors of ArtData, sheet TELEGRAPHS. */
	static FLinearColor GetStatusColor(EELStatusEffect Effect)
	{
		switch (Effect)
		{
		case EELStatusEffect::Burning:
			return FLinearColor(FColor(0xFF, 0x8A, 0x24));
		case EELStatusEffect::Poison:
			return FLinearColor(FColor(0xB8, 0xE6, 0x35));
		case EELStatusEffect::Weakening:
			return FLinearColor(FColor(0x8E, 0x6E, 0xD8));
		case EELStatusEffect::Bleeding:
			return FLinearColor(FColor(0x9B, 0x1D, 0x2A));
		case EELStatusEffect::Shock:
			return FLinearColor(FColor(0xFF, 0xE1, 0x4D));
		case EELStatusEffect::Distortion:
			return FLinearColor(FColor(0xC1, 0x3B, 0xFF));
		default:
			return FLinearColor::White;
		}
	}
}

AELCharacterBase::AELCharacterBase()
{
	PrimaryActorTick.bCanEverTick = true;

	// The world is three times human scale (GDD 5.6): the engine's 150 m of network relevancy would hide enemies, allies and
	// the goal from a guest while the host still sees them (owner's co-op test, 2026-11-07). 450 m keeps the same feel.
	SetNetCullDistanceSquared(FMath::Square(45000.0f));

	GetCapsuleComponent()->InitCapsuleSize(126.0f, 288.0f);

	StatusEffects = CreateDefaultSubobject<UELStatusEffectsComponent>(TEXT("StatusEffects"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(ELCharacterVisuals::BasicMaterialPath);

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(GetCapsuleComponent());
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BodyMesh->SetRelativeScale3D(FVector(2.4f, 2.4f, 5.8f));
	BodyMesh->SetCanEverAffectNavigation(false);

	FacingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FacingMesh"));
	FacingMesh->SetupAttachment(GetCapsuleComponent());
	FacingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FacingMesh->SetRelativeLocation(FVector(126.0f, 0.0f, 165.0f));
	FacingMesh->SetRelativeScale3D(FVector(0.9f, 0.9f, 0.6f));
	FacingMesh->SetCanEverAffectNavigation(false);

	if (CylinderMesh.Succeeded())
	{
		BodyMesh->SetStaticMesh(CylinderMesh.Object);
	}
	if (CubeMesh.Succeeded())
	{
		FacingMesh->SetStaticMesh(CubeMesh.Object);
	}
	if (BasicMaterial.Succeeded())
	{
		BodyMesh->SetMaterial(0, BasicMaterial.Object);
		FacingMesh->SetMaterial(0, BasicMaterial.Object);
	}

	// The skeletal mesh slot stays empty until real models exist.
	GetMesh()->SetVisibility(false);

	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.0f, 720.0f, 0.0f);
	Movement->JumpZVelocity = 1860.0f;
	Movement->AirControl = 0.35f;
	Movement->MaxWalkSpeed = 1800.0f;
	Movement->BrakingDecelerationWalking = 6144.0f;

	// Afterform's world is built at 1 voxel = 10 cm (GDD 5.6): heroes are about 5.8 m tall.
	// Distances are three times "human" ones, so acceleration, gravity, steps and network smoothing scale too;
	// times stay the same, so a jump or a stop feels as quick as at human size.
	Movement->MaxAcceleration = 6144.0f;
	Movement->GravityScale = 3.0f;
	Movement->MaxStepHeight = 135.0f;
	Movement->NetworkMaxSmoothUpdateDistance = 768.0f;
	Movement->NetworkNoSmoothUpdateDistance = 1152.0f;
}

UAbilitySystemComponent* AELCharacterBase::GetAbilitySystemComponent() const
{
	return AbilitySystem;
}

bool AELCharacterBase::IsHostileTo(const AActor* Other) const
{
	const AELCharacterBase* OtherCharacter = Cast<AELCharacterBase>(Other);
	return OtherCharacter && OtherCharacter != this
		&& Team != EELTeam::Neutral && OtherCharacter->Team != EELTeam::Neutral
		&& OtherCharacter->Team != Team;
}

bool AELCharacterBase::IsAlive() const
{
	return HealthSet && HealthSet->GetHealth() > 0.0f
		&& !HasGameplayTag(ELGameplayTags::StateDead)
		&& !HasGameplayTag(ELGameplayTags::StateSoul);
}

bool AELCharacterBase::HasGameplayTag(FGameplayTag Tag) const
{
	return AbilitySystem && Tag.IsValid() && AbilitySystem->HasMatchingGameplayTag(Tag);
}

float AELCharacterBase::GetHealth() const
{
	return HealthSet ? HealthSet->GetHealth() : 0.0f;
}

float AELCharacterBase::GetMaxHealth() const
{
	return HealthSet ? HealthSet->GetMaxHealth() : 0.0f;
}

float AELCharacterBase::GetPosture() const
{
	return HealthSet ? HealthSet->GetPosture() : 0.0f;
}

float AELCharacterBase::GetMaxPosture() const
{
	return HealthSet ? HealthSet->GetMaxPosture() : 0.0f;
}

FText AELCharacterBase::GetDisplayName() const
{
	return FText::FromString(GetName());
}

void AELCharacterBase::FaceActionDirection()
{
	FVector Direction = GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D();
	if (Direction.IsNearlyZero() && Controller)
	{
		Direction = FRotator(0.0f, Controller->GetControlRotation().Yaw, 0.0f).Vector();
	}

	if (!Direction.IsNearlyZero())
	{
		SetActorRotation(Direction.Rotation());
	}
}

void AELCharacterBase::FaceLocation(const FVector& WorldLocation)
{
	const FVector Direction = (WorldLocation - GetActorLocation()).GetSafeNormal2D();
	if (!Direction.IsNearlyZero())
	{
		SetActorRotation(Direction.Rotation());
	}
}

bool AELCharacterBase::FindMantleTarget(float MaxHeight, FELMantleTarget& OutTarget) const
{
	UWorld* World = GetWorld();
	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!World || !Movement)
	{
		return false;
	}

	const float Radius = GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Location = GetActorLocation();
	const FVector Feet = Location - FVector(0.0f, 0.0f, HalfHeight);

	// Climb where the player steers; standing still, where the character faces.
	FVector Forward = Movement->GetCurrentAcceleration().GetSafeNormal2D();
	if (Forward.IsNearlyZero())
	{
		Forward = GetActorForwardVector().GetSafeNormal2D();
	}

	FCollisionObjectQueryParams World3D;
	World3D.AddObjectTypesToQuery(ECC_WorldStatic);
	World3D.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ELMantle), false, this);

	// 1. A wall right in front, at knee or chest height.
	const float Reach = Radius + 180.0f;
	FHitResult Wall;
	bool bWall = false;
	for (const float Height : { Movement->MaxStepHeight + 20.0f, HalfHeight * 1.2f })
	{
		const FVector Start = Feet + FVector(0.0f, 0.0f, Height);
		if (World->SweepSingleByObjectType(Wall, Start, Start + Forward * Reach, FQuat::Identity, World3D, FCollisionShape::MakeSphere(20.0f), Params)
			&& !Wall.bStartPenetrating && FVector::DotProduct(-Wall.ImpactNormal.GetSafeNormal2D(), Forward) > 0.5f)
		{
			bWall = true;
			break;
		}
	}
	if (!bWall)
	{
		return false;
	}

	// 2. Its top: trace down just behind the face of the wall.
	const FVector WallPoint = Wall.ImpactPoint;
	FHitResult Top;
	const FVector TopStart(WallPoint.X + Forward.X * 30.0f, WallPoint.Y + Forward.Y * 30.0f, Feet.Z + MaxHeight + 30.0f);
	const FVector TopEnd(TopStart.X, TopStart.Y, Feet.Z + Movement->MaxStepHeight);
	if (!World->LineTraceSingleByObjectType(Top, TopStart, TopEnd, World3D, Params) || Top.bStartPenetrating || Top.ImpactNormal.Z < 0.7f)
	{
		return false;
	}
	const float TopHeight = Top.ImpactPoint.Z - Feet.Z;
	if (TopHeight <= Movement->MaxStepHeight || TopHeight > MaxHeight)
	{
		return false;
	}

	auto Fits = [&](const FVector& Center)
	{
		return !World->OverlapBlockingTestByChannel(Center, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius - 5.0f, HalfHeight - 5.0f), Params);
	};

	// 3. Room to stand on top: climb onto it. The top must also be deep enough to stand on
	//    (something under the landing spot at the same height), otherwise it is a fence.
	const FVector OnTop = Top.ImpactPoint + Forward * (Radius * 0.8f) + FVector(0.0f, 0.0f, HalfHeight + 5.0f);
	FHitResult Footing;
	const bool bFooting = World->LineTraceSingleByObjectType(Footing, OnTop, OnTop - FVector(0.0f, 0.0f, HalfHeight + 40.0f), World3D, Params)
		&& FMath::Abs(Footing.ImpactPoint.Z - Top.ImpactPoint.Z) < 40.0f;
	if (bFooting && Fits(OnTop))
	{
		OutTarget.Apex = FVector(Location.X, Location.Y, OnTop.Z + 20.0f);
		OutTarget.Destination = OnTop;
		OutTarget.Height = TopHeight;
		OutTarget.bVault = false;
		return true;
	}

	// 4. Too thin to stand on (a fence): go over it and land behind.
	const FVector Behind = WallPoint + Forward * (Radius * 2.0f + 160.0f);
	FHitResult FarFace;
	const FVector FarStart(Behind.X, Behind.Y, Top.ImpactPoint.Z - 15.0f);
	const FVector FarEnd(WallPoint.X, WallPoint.Y, FarStart.Z);
	if (!World->LineTraceSingleByObjectType(FarFace, FarStart, FarEnd, World3D, Params) || FarFace.bStartPenetrating)
	{
		return false;
	}
	const FVector LandColumn = FarFace.ImpactPoint + Forward * (Radius + 40.0f);
	FHitResult Ground;
	if (!World->LineTraceSingleByObjectType(Ground, FVector(LandColumn.X, LandColumn.Y, Top.ImpactPoint.Z + 50.0f), FVector(LandColumn.X, LandColumn.Y, Feet.Z - 400.0f), World3D, Params))
	{
		return false;
	}
	const FVector Landing = Ground.ImpactPoint + FVector(0.0f, 0.0f, HalfHeight + 5.0f);
	const FVector OverTop = (WallPoint + FarFace.ImpactPoint) * 0.5f;
	const FVector Apex(OverTop.X - Forward.X * Radius * 0.5f, OverTop.Y - Forward.Y * Radius * 0.5f, Top.ImpactPoint.Z + HalfHeight + 20.0f);
	if (!Fits(Landing) || !Fits(Apex))
	{
		return false;
	}
	OutTarget.Apex = Apex;
	OutTarget.Destination = Landing;
	OutTarget.Height = TopHeight;
	OutTarget.bVault = true;
	return true;
}

void AELCharacterBase::SetBodyColor(const FLinearColor& NewColor)
{
	BodyColor = NewColor;
	RefreshBodyColor();
}

void AELCharacterBase::MulticastPlayWeaponSwing_Implementation(float Duration, float ArcDegrees, bool bHeavy)
{
	// The locally controlled character already played the swing when its ability started.
	if (!IsLocallyControlled())
	{
		PlayWeaponSwing(Duration, ArcDegrees, bHeavy);
	}
}

void AELCharacterBase::PlayMotion(FName Clip, float Duration, bool bHoldLastFrame)
{
	if (UELVoxelAnimator* Animator = GetVoxelAnimator())
	{
		Animator->PlayMotion(Clip, Duration, bHoldLastFrame);
	}
}

void AELCharacterBase::MulticastPlayMotion_Implementation(FName Clip, float Duration, bool bHoldLastFrame, bool bOwnerPlayedIt)
{
	// The owner already played it when its ability started (unless the ability runs only on the server).
	if (!(IsLocallyControlled() && bOwnerPlayedIt))
	{
		PlayMotion(Clip, Duration, bHoldLastFrame);
	}
}

void AELCharacterBase::PlayHitReaction(EELImpactWeight Weight)
{
	// A flinch for light, medium and blocked hits; heavy and crushing ones make the body stagger back a step.
	if (UELVoxelAnimator* Animator = GetVoxelAnimator(); Animator && Weight != EELImpactWeight::None)
	{
		Animator->PlayHitReaction(Weight >= EELImpactWeight::Heavy);
	}
}

namespace ELImpactFeel
{
	/** Freeze frames by weight (None, Blocked, Light, Medium, Heavy, Crushing), seconds. */
	static constexpr float HitStop[] = { 0.0f, 0.05f, 0.045f, 0.07f, 0.11f, 0.15f };

	/** Spark cubes, their size (cm) and speed (cm/s) by weight. */
	static constexpr int32 SparkCount[] = { 0, 8, 9, 13, 18, 26 };
	static constexpr float SparkSize[] = { 0.0f, 26.0f, 28.0f, 34.0f, 42.0f, 50.0f };
	static constexpr float SparkSpeed[] = { 0.0f, 900.0f, 1000.0f, 1300.0f, 1700.0f, 2200.0f };

	/** Camera kick of the player who struck and of the player who was struck, by weight. */
	static constexpr float AttackerKick[] = { 0.0f, 0.12f, 0.1f, 0.18f, 0.32f, 0.45f };
	static constexpr float VictimKick[] = { 0.0f, 0.2f, 0.3f, 0.4f, 0.55f, 0.7f };

	/** How long the body flashes, and how strongly. */
	static constexpr float FlashTime = 0.09f;
	static constexpr float FlashAmount = 0.7f;

	/** Farther than this the attacker is a shooter: it does not freeze with its target. */
	static constexpr float MeleeDistance = 1500.0f;
}

float AELCharacterBase::GetHitStopSeconds(EELImpactWeight Weight)
{
	return ELImpactFeel::HitStop[FMath::Clamp(static_cast<int32>(Weight), 0, 5)];
}

void AELCharacterBase::MulticastHitImpact_Implementation(FVector_NetQuantize Point, FVector_NetQuantizeNormal Direction, EELImpactWeight Weight, bool bWeakPoint, AELCharacterBase* Attacker)
{
	PlayHitImpact(Point, Direction, Weight, bWeakPoint, Attacker);
}

void AELCharacterBase::PlayHitImpact(const FVector& Point, const FVector& Direction, EELImpactWeight Weight, bool bWeakPoint, AELCharacterBase* Attacker)
{
	if (Weight == EELImpactWeight::None)
	{
		return;
	}
	const int32 Index = FMath::Clamp(static_cast<int32>(Weight), 0, 5);
	const bool bHeroHurt = Team == EELTeam::Heroes && Weight != EELImpactWeight::Blocked;

	// The body answers the blow (a flinch or a stagger), then freeze frames: the target, and a melee attacker with it
	// (the blow "bites"); a shooter keeps moving.
	PlayHitReaction(Weight);
	BeginHitStop(ELImpactFeel::HitStop[Index]);
	if (Attacker && Attacker != this && FVector::Dist(Attacker->GetActorLocation(), GetActorLocation()) <= ELImpactFeel::MeleeDistance)
	{
		Attacker->BeginHitStop(ELImpactFeel::HitStop[Index]);
	}

	// The body flashes: white when an enemy is hit, aquamarine on a weak point, red when a hero is hurt; a block does not.
	if (Weight != EELImpactWeight::Blocked)
	{
		if (UMeshComponent* Body = GetBodyMeshForEffects())
		{
			const FLinearColor Flash = bHeroHurt ? FLinearColor(1.0f, 0.15f, 0.1f) : bWeakPoint ? FLinearColor(0.3f, 1.0f, 0.8f) : FLinearColor(1.0f, 1.0f, 1.0f);
			Body->SetVectorParameterValueOnMaterials(TEXT("TintColor"), FVector(Flash.R, Flash.G, Flash.B));
			Body->SetScalarParameterValueOnMaterials(TEXT("TintAmount"), ELImpactFeel::FlashAmount);
			LastHitFlashTime = GetWorld()->GetTimeSeconds();
			GetWorldTimerManager().SetTimer(HitFlashTimer, this, &AELCharacterBase::EndHitFlash, ELImpactFeel::FlashTime, false);
		}
	}

	// Voxel sparks along the blow: hot orange-white from weapons, aquamarine from a weak point, steel blue from a block,
	// dark red from a hurt hero.
	const FLinearColor SparkColor = Weight == EELImpactWeight::Blocked ? FLinearColor(0.6f, 0.75f, 1.0f)
		: bHeroHurt ? FLinearColor(0.75f, 0.06f, 0.05f) : bWeakPoint ? FLinearColor(0.3f, 1.0f, 0.8f) : FLinearColor(1.0f, 0.62f, 0.25f);
	AELImpactBurst::Spawn(GetWorld(), Point, Direction, SparkColor, ELImpactFeel::SparkCount[Index], ELImpactFeel::SparkSize[Index], ELImpactFeel::SparkSpeed[Index]);

	// The camera of the local player who struck or was struck kicks.
	const APlayerController* LocalController = GetWorld()->GetFirstPlayerController();
	AELHeroCharacter* LocalHero = LocalController ? Cast<AELHeroCharacter>(LocalController->GetPawn()) : nullptr;
	if (LocalHero && LocalHero->IsLocallyControlled())
	{
		if (LocalHero == this)
		{
			LocalHero->AddCameraTrauma(ELImpactFeel::VictimKick[Index]);
		}
		else if (LocalHero == Attacker)
		{
			LocalHero->AddCameraTrauma(ELImpactFeel::AttackerKick[Index]);
		}
	}
}

void AELCharacterBase::BeginHitStop(float Seconds)
{
	if (Seconds <= 0.0f || !GetWorld())
	{
		return;
	}
	const double EndTime = GetWorld()->GetTimeSeconds() + Seconds;
	if (IsInHitStop() && EndTime <= HitStopEndTime)
	{
		return;
	}
	HitStopEndTime = EndTime;
	CustomTimeDilation = 0.03f;
	GetWorldTimerManager().SetTimer(HitStopTimer, this, &AELCharacterBase::EndHitStop, Seconds, false);
}

void AELCharacterBase::EndHitStop()
{
	CustomTimeDilation = 1.0f;
}

void AELCharacterBase::EndHitFlash()
{
	if (UMeshComponent* Body = GetBodyMeshForEffects())
	{
		Body->SetScalarParameterValueOnMaterials(TEXT("TintAmount"), 0.0f);
	}
	// States that tint the body (Open, death, a false silhouette) come back.
	RefreshBodyColor();
}

UMeshComponent* AELCharacterBase::GetBodyMeshForEffects() const
{
	return BodyMesh;
}

void AELCharacterBase::BeginPlay()
{
	Super::BeginPlay();

	if (UMaterialInterface* Material = BodyMesh->GetMaterial(0))
	{
		BodyMaterial = UMaterialInstanceDynamic::Create(Material, this);
		BodyMesh->SetMaterial(0, BodyMaterial);
		FacingMesh->SetMaterial(0, BodyMaterial);
	}
	RefreshBodyColor();
}

void AELCharacterBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HealthSet)
	{
		HealthSet->OnOutOfHealth.Remove(OutOfHealthHandle);
		HealthSet->OnPostureBroken.Remove(PostureBrokenHandle);
		HealthSet->OnDamageTaken.Remove(DamageTakenHandle);
	}

	if (AbilitySystem)
	{
		AbilitySystem->RegisterGameplayTagEvent(ELGameplayTags::StateDead).Remove(DeadTagHandle);
		AbilitySystem->RegisterGameplayTagEvent(ELGameplayTags::StateOpen).Remove(OpenTagHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void AELCharacterBase::InitializeAbilitySystem(UELAbilitySystemComponent* InAbilitySystem, AActor* OwnerActor)
{
	if (!InAbilitySystem)
	{
		return;
	}

	// Unbind from a previous ability system (possession change).
	if (HealthSet)
	{
		HealthSet->OnOutOfHealth.Remove(OutOfHealthHandle);
		HealthSet->OnPostureBroken.Remove(PostureBrokenHandle);
		HealthSet->OnDamageTaken.Remove(DamageTakenHandle);
	}

	AbilitySystem = InAbilitySystem;
	AbilitySystem->InitAbilityActorInfo(OwnerActor, this);

	HealthSet = AbilitySystem->GetSet<UELHealthSet>();
	CombatSet = AbilitySystem->GetSet<UELCombatSet>();
	ResourceSet = AbilitySystem->GetSet<UELResourceSet>();

	if (HealthSet)
	{
		OutOfHealthHandle = HealthSet->OnOutOfHealth.AddUObject(this, &AELCharacterBase::HandleOutOfHealth);
		PostureBrokenHandle = HealthSet->OnPostureBroken.AddUObject(this, &AELCharacterBase::HandlePostureBroken);
		DamageTakenHandle = HealthSet->OnDamageTaken.AddUObject(this, &AELCharacterBase::HandleDamageTaken);
		LastPostureValue = HealthSet->GetPosture();
	}

	DeadTagHandle = AbilitySystem->RegisterGameplayTagEvent(ELGameplayTags::StateDead, EGameplayTagEventType::NewOrRemoved).AddUObject(this, &AELCharacterBase::OnDeadTagChanged);
	OpenTagHandle = AbilitySystem->RegisterGameplayTagEvent(ELGameplayTags::StateOpen, EGameplayTagEventType::NewOrRemoved).AddUObject(this, &AELCharacterBase::OnOpenTagChanged);
	RefreshBodyColor();
}

void AELCharacterBase::ApplyAttributeDefaults(const FELAttributeDefaults& Defaults)
{
	if (!AbilitySystem || !HasAuthority())
	{
		return;
	}

	// Maximums first, then current values, so clamping never cuts the starting values.
	AbilitySystem->SetNumericAttributeBase(UELHealthSet::GetMaxHealthAttribute(), Defaults.MaxHealth);
	AbilitySystem->SetNumericAttributeBase(UELHealthSet::GetHealthAttribute(), Defaults.MaxHealth);
	AbilitySystem->SetNumericAttributeBase(UELHealthSet::GetMaxPostureAttribute(), Defaults.MaxPosture);
	AbilitySystem->SetNumericAttributeBase(UELHealthSet::GetPostureAttribute(), Defaults.MaxPosture);

	if (CombatSet)
	{
		AbilitySystem->SetNumericAttributeBase(UELCombatSet::GetAttackPowerAttribute(), Defaults.AttackPower);
		AbilitySystem->SetNumericAttributeBase(UELCombatSet::GetPosturePowerAttribute(), Defaults.PosturePower);
		AbilitySystem->SetNumericAttributeBase(UELCombatSet::GetDamageReductionAttribute(), Defaults.DamageReduction);
		AbilitySystem->SetNumericAttributeBase(UELCombatSet::GetBlockReductionAttribute(), Defaults.BlockReduction);
	}

	if (ResourceSet)
	{
		AbilitySystem->SetNumericAttributeBase(UELResourceSet::GetMaxResourceAttribute(), Defaults.MaxResource);
		AbilitySystem->SetNumericAttributeBase(UELResourceSet::GetResourceAttribute(), FMath::Min(Defaults.StartResource, Defaults.MaxResource));
		AbilitySystem->SetNumericAttributeBase(UELResourceSet::GetUltimateChargeAttribute(), 0.0f);
	}

	GetCharacterMovement()->MaxWalkSpeed = Defaults.MoveSpeed;
	LastPostureValue = Defaults.MaxPosture;
}

void AELCharacterBase::GrantAbilities(const TArray<UELAbilitySet*>& AbilitySets, FELAbilitySetGrantedHandles* OutGrantedHandles)
{
	if (!AbilitySystem || !HasAuthority())
	{
		return;
	}

	for (const UELAbilitySet* Set : AbilitySets)
	{
		if (Set)
		{
			Set->GiveToAbilitySystem(AbilitySystem, OutGrantedHandles, this);
		}
	}

	TArray<FELAbilitySetAbility> Abilities = DefaultAbilities;
	Abilities.Append(GetSharedAbilities());
	for (const FELAbilitySetAbility& Entry : Abilities)
	{
		if (!Entry.Ability)
		{
			continue;
		}

		FGameplayAbilitySpec Spec(Entry.Ability, Entry.AbilityLevel, INDEX_NONE, this);
		if (Entry.InputTag.IsValid())
		{
			Spec.GetDynamicSpecSourceTags().AddTag(Entry.InputTag);
		}

		const FGameplayAbilitySpecHandle Handle = AbilitySystem->GiveAbility(Spec);
		if (OutGrantedHandles)
		{
			OutGrantedHandles->AbilitySpecHandles.Add(Handle);
		}
	}
}

void AELCharacterBase::HandleOutOfHealth(AActor* DamageInstigator, AActor* DamageCauser, const FGameplayEffectSpec* DamageSpec, float DamageMagnitude)
{
	if (!AbilitySystem || !HasAuthority())
	{
		return;
	}

	FGameplayTagContainer AbilitiesToCancel;
	AbilitiesToCancel.AddTag(ELGameplayTags::AbilityAttackLight);
	AbilitiesToCancel.AddTag(ELGameplayTags::AbilityAttackHeavy);
	AbilitiesToCancel.AddTag(ELGameplayTags::AbilitySkill);
	AbilitiesToCancel.AddTag(ELGameplayTags::AbilityBlock);
	AbilitiesToCancel.AddTag(ELGameplayTags::AbilityDodge);
	AbilitiesToCancel.AddTag(ELGameplayTags::AbilityEnemyAttack);
	AbilitySystem->CancelAbilities(&AbilitiesToCancel);

	// TagOnly replication: every client sees the character as dead.
	AbilitySystem->AddLooseGameplayTag(ELGameplayTags::StateDead, 1, EGameplayTagReplicationState::TagOnly);

	FGameplayEventData Payload;
	Payload.EventTag = ELGameplayTags::EventDeath;
	Payload.Instigator = DamageInstigator;
	Payload.Target = this;
	AbilitySystem->HandleGameplayEvent(ELGameplayTags::EventDeath, &Payload);
}

void AELCharacterBase::HandlePostureBroken(AActor* DamageInstigator, AActor* DamageCauser, const FGameplayEffectSpec* DamageSpec, float DamageMagnitude)
{
	if (!AbilitySystem || !HasAuthority() || !IsAlive())
	{
		return;
	}

	// Interrupt whatever the character was doing (GDD 14.8: the Open state interrupts attacks).
	FGameplayTagContainer AbilitiesToCancel;
	AbilitiesToCancel.AddTag(ELGameplayTags::AbilityAttackLight);
	AbilitiesToCancel.AddTag(ELGameplayTags::AbilityAttackHeavy);
	AbilitiesToCancel.AddTag(ELGameplayTags::AbilitySkill);
	AbilitiesToCancel.AddTag(ELGameplayTags::AbilityBlock);
	AbilitiesToCancel.AddTag(ELGameplayTags::AbilityEnemyAttack);
	// Okin's Stand First: he stays Open, but nothing interrupts him.
	const bool bStandsFirst = AbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateStandFirst);
	if (!bStandsFirst)
	{
		AbilitySystem->CancelAbilities(&AbilitiesToCancel);
	}

	AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateOpen), OpenDuration);
	if (!bStandsFirst)
	{
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateStunned), PostureBreakStunDuration);
	}

	// Posture comes back in full when the Open window closes.
	FTimerHandle RestoreHandle;
	TWeakObjectPtr<AELCharacterBase> WeakThis(this);
	GetWorldTimerManager().SetTimer(RestoreHandle, [WeakThis]()
	{
		AELCharacterBase* Character = WeakThis.Get();
		if (Character && Character->AbilitySystem && Character->HealthSet && Character->IsAlive())
		{
			Character->AbilitySystem->SetNumericAttributeBase(UELHealthSet::GetPostureAttribute(), Character->HealthSet->GetMaxPosture());
			Character->LastPostureValue = Character->HealthSet->GetMaxPosture();
		}
	}, FMath::Max(OpenDuration, 0.01f), false);

	FGameplayEventData Payload;
	Payload.EventTag = ELGameplayTags::EventPostureBroken;
	Payload.Instigator = DamageInstigator;
	Payload.Target = this;
	AbilitySystem->HandleGameplayEvent(ELGameplayTags::EventPostureBroken, &Payload);
}

void AELCharacterBase::HandleFallIntoAbyss(bool bHarmless)
{
	if (!HasAuthority() || !AbilitySystem || !IsAlive())
	{
		return;
	}

	// The fall is one unblockable blow from the abyss itself.
	auto DealFallDamage = [this](float Damage)
	{
		FGameplayEffectContextHandle Context = AbilitySystem->MakeEffectContext();
		FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(UELDamageEffect::StaticClass(), 1.0f, Context);
		if (Spec.IsValid())
		{
			Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataDamage, Damage);
			Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataPosture, 0.0f);
			Spec.Data->AddDynamicAssetTag(ELGameplayTags::DamageTypeUnblockable);
			AbilitySystem->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
		}
	};

	if (Team != EELTeam::Heroes)
	{
		// Enemies have no way back from the abyss.
		DealFallDamage(GetMaxHealth() * 100.0f);
		return;
	}

	// Heroes: a fair fall (GDD 15: no arbitrary deaths) - part of the health, back on the last ground, a moment of safety.
	// In the Interworld a fall costs only the way back (bHarmless: GDD 8.1, the hub is safe).
	if (!bHarmless)
	{
		DealFallDamage(FMath::Min(GetMaxHealth() * FallDamageFraction, FMath::Max(GetHealth() - 1.0f, 0.0f)));
	}
	if (bHasSafeLocation)
	{
		SetActorLocation(LastSafeLocation + FVector(0.0f, 0.0f, 30.0f), false, nullptr, ETeleportType::TeleportPhysics);
	}
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateInvulnerable), FallReturnProtection, true);
	if (AELPlayerController* PlayerController = Cast<AELPlayerController>(GetController()))
	{
		PlayerController->ClientShowMessage(NSLOCTEXT("Afterform", "FellIntoAbyss", "You fell into the abyss"), 2.0f);
	}
}

void AELCharacterBase::HandleDamageTaken(AActor* DamageInstigator, AActor* DamageCauser, const FGameplayEffectSpec* DamageSpec, float DamageMagnitude)
{
	if (!AbilitySystem || !HasAuthority())
	{
		return;
	}

	// Bleeding: a real blow opens the wounds.
	if (StatusEffects)
	{
		StatusEffects->NotifyHitTaken(DamageSpec);
	}

	FGameplayEventData Payload;
	Payload.EventTag = ELGameplayTags::EventDamageTaken;
	Payload.Instigator = DamageInstigator;
	Payload.Target = this;
	Payload.EventMagnitude = DamageMagnitude;
	AbilitySystem->HandleGameplayEvent(ELGameplayTags::EventDamageTaken, &Payload);
}

void AELCharacterBase::OnDeadTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	const bool bDead = NewCount > 0;
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, bDead ? ECR_Ignore : ECR_Block);
	if (bDead)
	{
		GetCharacterMovement()->StopMovementImmediately();
	}
	RefreshBodyColor();
}

void AELCharacterBase::OnOpenTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	RefreshBodyColor();
}

void AELCharacterBase::RefreshBodyColor()
{
	if (!BodyMaterial)
	{
		return;
	}

	FLinearColor Color = BodyColor;
	if (HasGameplayTag(ELGameplayTags::StateDead))
	{
		Color = FLinearColor(0.05f, 0.05f, 0.05f);
	}
	else if (HasGameplayTag(ELGameplayTags::StateOpen))
	{
		// Open targets glow pale gold: "hit me now" (GDD 14.8).
		Color = FLinearColor::LerpUsingHSV(BodyColor, FLinearColor(1.0f, 0.85f, 0.3f), 0.75f);
	}

	BodyMaterial->SetVectorParameterValue(ELCharacterVisuals::ColorParameter, Color);
}

void AELCharacterBase::AddFracture(int32 Stacks)
{
	if (!HasAuthority() || !AbilitySystem || !IsAlive() || Stacks <= 0)
	{
		return;
	}

	// Hans's Fracture (GDD 18.2, Weight of the Fallen Blade): at 3 stacks the armor splits - Carapace Crack.
	LastFractureTime = GetWorld()->GetTimeSeconds();
	FractureStacks += Stacks;
	if (FractureStacks >= FractureForCrack)
	{
		FractureStacks = 0;
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateCarapaceCrack), CarapaceCrackDuration, true);
	}
}

void AELCharacterBase::UpdateStatusOverlay()
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < NextStatusOverlayTime)
	{
		return;
	}
	NextStatusOverlayTime = Now + ELCharacterVisuals::StatusOverlayInterval;

	UMeshComponent* Body = GetBodyMeshForEffects();
	if (!Body || !StatusEffects)
	{
		return;
	}

	EELStatusEffect Effect = EELStatusEffect::None;
	if (!IsAlive() || !StatusEffects->FindStrongestEffect(Effect))
	{
		if (Body->GetOverlayMaterial())
		{
			Body->SetOverlayMaterial(nullptr);
		}
		return;
	}

	if (!StatusOverlayMaterial)
	{
		UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Afterform/Materials/M_ELStatusOverlay.M_ELStatusOverlay"));
		if (!Material)
		{
			return;
		}
		StatusOverlayMaterial = UMaterialInstanceDynamic::Create(Material, this);
	}
	const float Strength = StatusEffects->GetEffectTier(Effect) * ELCharacterVisuals::StatusOverlayPerTier * (IsPlayerControlled() ? ELCharacterVisuals::StatusOverlayPlayerScale : 1.0f);
	StatusOverlayMaterial->SetVectorParameterValue(TEXT("Color"), ELCharacterVisuals::GetStatusColor(Effect));
	StatusOverlayMaterial->SetScalarParameterValue(TEXT("Strength"), Strength);
	if (Body->GetOverlayMaterial() != StatusOverlayMaterial)
	{
		Body->SetOverlayMaterial(StatusOverlayMaterial);
	}
}

void AELCharacterBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (GetNetMode() != NM_DedicatedServer)
	{
		UpdateStatusOverlay();
	}

	if (!HasAuthority() || !AbilitySystem || !HealthSet || !IsAlive())
	{
		return;
	}

	// Fracture fades when Hans stops pressing the target.
	if (FractureStacks > 0 && GetWorld()->GetTimeSeconds() - LastFractureTime > FractureFadeTime)
	{
		FractureStacks = 0;
	}

	// The last ground the character stood on: a fall into the abyss brings it back here.
	if (GetCharacterMovement()->IsMovingOnGround())
	{
		LastSafeLocation = GetActorLocation();
		bHasSafeLocation = true;
	}

	// Posture recovery: only after a few calm seconds, never while Open.
	// Under the Weight of the Chain (Aspect of Tarvel) it starts later and goes slower.
	const bool bChainWeight = HasGameplayTag(ELGameplayTags::StateChainWeight);
	const float RegenDelay = bChainWeight ? PostureRegenDelay * ChainWeightDelayScale : PostureRegenDelay;
	const float RegenPerSecond = bChainWeight ? PostureRegenPerSecond * ChainWeightRegenScale : PostureRegenPerSecond;
	const float CurrentPosture = HealthSet->GetPosture();
	const float CurrentTime = GetWorld()->GetTimeSeconds();
	if (LastPostureValue >= 0.0f && CurrentPosture < LastPostureValue - KINDA_SMALL_NUMBER)
	{
		LastPostureDamageTime = CurrentTime;
	}

	if (CurrentPosture < HealthSet->GetMaxPosture()
		&& CurrentTime - LastPostureDamageTime >= RegenDelay
		&& !HasGameplayTag(ELGameplayTags::StateOpen))
	{
		const float NewPosture = FMath::Min(CurrentPosture + RegenPerSecond * DeltaSeconds, HealthSet->GetMaxPosture());
		AbilitySystem->SetNumericAttributeBase(UELHealthSet::GetPostureAttribute(), NewPosture);
	}

	LastPostureValue = HealthSet->GetPosture();
}
