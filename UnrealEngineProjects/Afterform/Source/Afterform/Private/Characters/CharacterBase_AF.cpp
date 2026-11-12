#include "Characters/CharacterBase_AF.h"
#include "HAL/IConsoleManager.h"

#include "AbilitySystem/Attributes/CombatSet_AF.h"
#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Core/PlayerController_AF.h"
#include "World/ImpactBurst_AF.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace CharacterVisuals_AF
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
	static FLinearColor GetStatusColor(EStatusEffect_AF Effect)
	{
		switch (Effect)
		{
		case EStatusEffect_AF::Burning:
			return FLinearColor(FColor(0xFF, 0x8A, 0x24));
		case EStatusEffect_AF::Poison:
			return FLinearColor(FColor(0xB8, 0xE6, 0x35));
		case EStatusEffect_AF::Weakening:
			return FLinearColor(FColor(0x8E, 0x6E, 0xD8));
		case EStatusEffect_AF::Bleeding:
			return FLinearColor(FColor(0x9B, 0x1D, 0x2A));
		case EStatusEffect_AF::Shock:
			return FLinearColor(FColor(0xFF, 0xE1, 0x4D));
		case EStatusEffect_AF::Distortion:
			return FLinearColor(FColor(0xC1, 0x3B, 0xFF));
		default:
			return FLinearColor::White;
		}
	}
}

ACharacterBase_AF::ACharacterBase_AF()
{
	PrimaryActorTick.bCanEverTick = true;

	// The world is three times human scale (GDD 5.6): the engine's 150 m of network relevancy would hide enemies, allies and
	// the goal from a guest while the host still sees them (owner's co-op test, 2026-11-07). 450 m keeps the same feel.
	SetNetCullDistanceSquared(FMath::Square(45000.0f));

	GetCapsuleComponent()->InitCapsuleSize(126.0f, 288.0f);

	StatusEffects = CreateDefaultSubobject<UStatusEffectsComponent_AF>(TEXT("StatusEffects"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(CharacterVisuals_AF::BasicMaterialPath);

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

UAbilitySystemComponent* ACharacterBase_AF::GetAbilitySystemComponent() const
{
	return AbilitySystem;
}

bool ACharacterBase_AF::IsHostileTo(const AActor* Other) const
{
	const ACharacterBase_AF* OtherCharacter = Cast<ACharacterBase_AF>(Other);
	return OtherCharacter && OtherCharacter != this
		&& Team != ETeam_AF::Neutral && OtherCharacter->Team != ETeam_AF::Neutral
		&& OtherCharacter->Team != Team;
}

bool ACharacterBase_AF::IsAlive() const
{
	return HealthSet && HealthSet->GetHealth() > 0.0f
		&& !HasGameplayTag(GameplayTags_AF::StateDead)
		&& !HasGameplayTag(GameplayTags_AF::StateSoul);
}

bool ACharacterBase_AF::HasGameplayTag(FGameplayTag Tag) const
{
	return AbilitySystem && Tag.IsValid() && AbilitySystem->HasMatchingGameplayTag(Tag);
}

float ACharacterBase_AF::GetHealth() const
{
	return HealthSet ? HealthSet->GetHealth() : 0.0f;
}

float ACharacterBase_AF::GetMaxHealth() const
{
	return HealthSet ? HealthSet->GetMaxHealth() : 0.0f;
}

float ACharacterBase_AF::GetPosture() const
{
	return HealthSet ? HealthSet->GetPosture() : 0.0f;
}

float ACharacterBase_AF::GetMaxPosture() const
{
	return HealthSet ? HealthSet->GetMaxPosture() : 0.0f;
}

FText ACharacterBase_AF::GetDisplayName() const
{
	return FText::FromString(GetName());
}

void ACharacterBase_AF::FaceActionDirection()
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

float ACharacterBase_AF::UpdateModelTurn(float DeltaSeconds)
{
	const float Yaw = GetActorRotation().Yaw;
	if (!bSeenYaw)
	{
		bSeenYaw = true;
		LastSeenYaw = Yaw;
	}
	// The character turned by Step this frame; the model stays where it was, then turns toward the character at its own speed.
	// An ordinary turn is slower than that speed, so the model keeps up and nothing changes.
	const float Step = FMath::FindDeltaAngleDegrees(LastSeenYaw, Yaw);
	LastSeenYaw = Yaw;
	ModelTurnLag = FRotator::NormalizeAxis(ModelTurnLag - Step);
	const float Catch = ModelTurnSpeed * DeltaSeconds;
	ModelTurnLag = FMath::Abs(ModelTurnLag) <= Catch ? 0.0f : ModelTurnLag - FMath::Sign(ModelTurnLag) * Catch;
	return ModelTurnLag;
}

void ACharacterBase_AF::FaceLocation(const FVector& WorldLocation)
{
	const FVector Direction = (WorldLocation - GetActorLocation()).GetSafeNormal2D();
	if (!Direction.IsNearlyZero())
	{
		SetActorRotation(Direction.Rotation());
	}
}

bool ACharacterBase_AF::FindMantleTarget(float MaxHeight, FMantleTarget_AF& OutTarget) const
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
	FCollisionQueryParams Params(SCENE_QUERY_STAT(Mantle_AF), false, this);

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

void ACharacterBase_AF::SetBodyColor(const FLinearColor& NewColor)
{
	BodyColor = NewColor;
	RefreshBodyColor();
}

void ACharacterBase_AF::MulticastPlayWeaponSwing_Implementation(float Duration, float ArcDegrees, bool bHeavy)
{
	// The locally controlled character already played the swing when its ability started.
	if (!IsLocallyControlled())
	{
		PlayWeaponSwing(Duration, ArcDegrees, bHeavy);
	}
}

void ACharacterBase_AF::PlayMotion(FName Clip, float Duration, bool bHoldLastFrame)
{
	if (UVoxelAnimator_AF* Animator = GetVoxelAnimator())
	{
		Animator->PlayMotion(Clip, Duration, bHoldLastFrame);
	}
}

void ACharacterBase_AF::MulticastPlayMotion_Implementation(FName Clip, float Duration, bool bHoldLastFrame, bool bOwnerPlayedIt)
{
	// The owner already played it when its ability started (unless the ability runs only on the server).
	if (!(IsLocallyControlled() && bOwnerPlayedIt))
	{
		PlayMotion(Clip, Duration, bHoldLastFrame);
	}
}

void ACharacterBase_AF::PlayHitReaction(EImpactWeight_AF Weight)
{
	// A flinch for light, medium and blocked hits; heavy and crushing ones make the body stagger back a step.
	if (UVoxelAnimator_AF* Animator = GetVoxelAnimator(); Animator && Weight != EImpactWeight_AF::None)
	{
		Animator->PlayHitReaction(Weight >= EImpactWeight_AF::Heavy);
	}
}

namespace ImpactFeel_AF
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

float ACharacterBase_AF::GetHitStopSeconds(EImpactWeight_AF Weight)
{
	return ImpactFeel_AF::HitStop[FMath::Clamp(static_cast<int32>(Weight), 0, 5)];
}

void ACharacterBase_AF::MulticastHitImpact_Implementation(FVector_NetQuantize Point, FVector_NetQuantizeNormal Direction, EImpactWeight_AF Weight, bool bWeakPoint, ACharacterBase_AF* Attacker)
{
	PlayHitImpact(Point, Direction, Weight, bWeakPoint, Attacker);
}

void ACharacterBase_AF::PlayHitImpact(const FVector& Point, const FVector& Direction, EImpactWeight_AF Weight, bool bWeakPoint, ACharacterBase_AF* Attacker)
{
	if (Weight == EImpactWeight_AF::None)
	{
		return;
	}
	const int32 Index = FMath::Clamp(static_cast<int32>(Weight), 0, 5);
	const bool bHeroHurt = Team == ETeam_AF::Heroes && Weight != EImpactWeight_AF::Blocked;

	// The body answers the blow (a flinch or a stagger), then freeze frames: the target, and a melee attacker with it
	// (the blow "bites"); a shooter keeps moving.
	PlayHitReaction(Weight);
	BeginHitStop(ImpactFeel_AF::HitStop[Index]);
	if (Attacker && Attacker != this && FVector::Dist(Attacker->GetActorLocation(), GetActorLocation()) <= ImpactFeel_AF::MeleeDistance)
	{
		Attacker->BeginHitStop(ImpactFeel_AF::HitStop[Index]);
	}

	// The body flashes: white when an enemy is hit, aquamarine on a weak point, red when a hero is hurt; a block does not.
	if (Weight != EImpactWeight_AF::Blocked)
	{
		if (UMeshComponent* Body = GetBodyMeshForEffects())
		{
			const FLinearColor Flash = bHeroHurt ? FLinearColor(1.0f, 0.15f, 0.1f) : bWeakPoint ? FLinearColor(0.3f, 1.0f, 0.8f) : FLinearColor(1.0f, 1.0f, 1.0f);
			Body->SetVectorParameterValueOnMaterials(TEXT("TintColor"), FVector(Flash.R, Flash.G, Flash.B));
			Body->SetScalarParameterValueOnMaterials(TEXT("TintAmount"), ImpactFeel_AF::FlashAmount);
			LastHitFlashTime = GetWorld()->GetTimeSeconds();
			GetWorldTimerManager().SetTimer(HitFlashTimer, this, &ACharacterBase_AF::EndHitFlash, ImpactFeel_AF::FlashTime, false);
		}
	}

	// Voxel sparks along the blow: hot orange-white from weapons, aquamarine from a weak point, steel blue from a block,
	// dark red from a hurt hero.
	const FLinearColor SparkColor = Weight == EImpactWeight_AF::Blocked ? FLinearColor(0.6f, 0.75f, 1.0f)
		: bHeroHurt ? FLinearColor(0.75f, 0.06f, 0.05f) : bWeakPoint ? FLinearColor(0.3f, 1.0f, 0.8f) : FLinearColor(1.0f, 0.62f, 0.25f);
	AImpactBurst_AF::Spawn(GetWorld(), Point, Direction, SparkColor, ImpactFeel_AF::SparkCount[Index], ImpactFeel_AF::SparkSize[Index], ImpactFeel_AF::SparkSpeed[Index]);

	// The camera of the local player who struck or was struck kicks.
	const APlayerController* LocalController = GetWorld()->GetFirstPlayerController();
	AHeroCharacter_AF* LocalHero = LocalController ? Cast<AHeroCharacter_AF>(LocalController->GetPawn()) : nullptr;
	if (LocalHero && LocalHero->IsLocallyControlled())
	{
		if (LocalHero == this)
		{
			LocalHero->AddCameraTrauma(ImpactFeel_AF::VictimKick[Index]);
		}
		else if (LocalHero == Attacker)
		{
			LocalHero->AddCameraTrauma(ImpactFeel_AF::AttackerKick[Index]);
		}
	}
}

/** The short freeze of a blow can be turned off (Settings - Gameplay, owner 2026-11-09). */
static TAutoConsoleVariable<int32> CVarHitStop_AF(TEXT("Afterform.HitStop"), 1, TEXT("The short freeze of a blow (hit stop): 1 on, 0 off."));

void ACharacterBase_AF::BeginHitStop(float Seconds)
{
	if (Seconds <= 0.0f || !GetWorld() || CVarHitStop_AF.GetValueOnGameThread() == 0)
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
	GetWorldTimerManager().SetTimer(HitStopTimer, this, &ACharacterBase_AF::EndHitStop, Seconds, false);
}

void ACharacterBase_AF::EndHitStop()
{
	CustomTimeDilation = 1.0f;
}

void ACharacterBase_AF::EndHitFlash()
{
	if (UMeshComponent* Body = GetBodyMeshForEffects())
	{
		Body->SetScalarParameterValueOnMaterials(TEXT("TintAmount"), 0.0f);
	}
	// States that tint the body (Open, death, a false silhouette) come back.
	RefreshBodyColor();
}

UMeshComponent* ACharacterBase_AF::GetBodyMeshForEffects() const
{
	return BodyMesh;
}

void ACharacterBase_AF::BeginPlay()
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

void ACharacterBase_AF::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HealthSet)
	{
		HealthSet->OnOutOfHealth.Remove(OutOfHealthHandle);
		HealthSet->OnPostureBroken.Remove(PostureBrokenHandle);
		HealthSet->OnDamageTaken.Remove(DamageTakenHandle);
	}

	if (AbilitySystem)
	{
		AbilitySystem->RegisterGameplayTagEvent(GameplayTags_AF::StateDead).Remove(DeadTagHandle);
		AbilitySystem->RegisterGameplayTagEvent(GameplayTags_AF::StateOpen).Remove(OpenTagHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void ACharacterBase_AF::InitializeAbilitySystem(UAbilitySystemComponent_AF* InAbilitySystem, AActor* OwnerActor)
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

	HealthSet = AbilitySystem->GetSet<UHealthSet_AF>();
	CombatSet = AbilitySystem->GetSet<UCombatSet_AF>();
	ResourceSet = AbilitySystem->GetSet<UResourceSet_AF>();

	if (HealthSet)
	{
		OutOfHealthHandle = HealthSet->OnOutOfHealth.AddUObject(this, &ACharacterBase_AF::HandleOutOfHealth);
		PostureBrokenHandle = HealthSet->OnPostureBroken.AddUObject(this, &ACharacterBase_AF::HandlePostureBroken);
		DamageTakenHandle = HealthSet->OnDamageTaken.AddUObject(this, &ACharacterBase_AF::HandleDamageTaken);
		LastPostureValue = HealthSet->GetPosture();
	}

	DeadTagHandle = AbilitySystem->RegisterGameplayTagEvent(GameplayTags_AF::StateDead, EGameplayTagEventType::NewOrRemoved).AddUObject(this, &ACharacterBase_AF::OnDeadTagChanged);
	OpenTagHandle = AbilitySystem->RegisterGameplayTagEvent(GameplayTags_AF::StateOpen, EGameplayTagEventType::NewOrRemoved).AddUObject(this, &ACharacterBase_AF::OnOpenTagChanged);
	RefreshBodyColor();
}

void ACharacterBase_AF::ApplyAttributeDefaults(const FAttributeDefaults_AF& Defaults)
{
	if (!AbilitySystem || !HasAuthority())
	{
		return;
	}

	// Maximums first, then current values, so clamping never cuts the starting values.
	AbilitySystem->SetNumericAttributeBase(UHealthSet_AF::GetMaxHealthAttribute(), Defaults.MaxHealth);
	AbilitySystem->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Defaults.MaxHealth);
	AbilitySystem->SetNumericAttributeBase(UHealthSet_AF::GetMaxPostureAttribute(), Defaults.MaxPosture);
	AbilitySystem->SetNumericAttributeBase(UHealthSet_AF::GetPostureAttribute(), Defaults.MaxPosture);

	if (CombatSet)
	{
		AbilitySystem->SetNumericAttributeBase(UCombatSet_AF::GetAttackPowerAttribute(), Defaults.AttackPower);
		AbilitySystem->SetNumericAttributeBase(UCombatSet_AF::GetPosturePowerAttribute(), Defaults.PosturePower);
		AbilitySystem->SetNumericAttributeBase(UCombatSet_AF::GetDamageReductionAttribute(), Defaults.DamageReduction);
		AbilitySystem->SetNumericAttributeBase(UCombatSet_AF::GetBlockReductionAttribute(), Defaults.BlockReduction);
	}

	if (ResourceSet)
	{
		AbilitySystem->SetNumericAttributeBase(UResourceSet_AF::GetMaxResourceAttribute(), Defaults.MaxResource);
		AbilitySystem->SetNumericAttributeBase(UResourceSet_AF::GetResourceAttribute(), FMath::Min(Defaults.StartResource, Defaults.MaxResource));
		AbilitySystem->SetNumericAttributeBase(UResourceSet_AF::GetUltimateChargeAttribute(), 0.0f);
	}

	GetCharacterMovement()->MaxWalkSpeed = Defaults.MoveSpeed;
	LastPostureValue = Defaults.MaxPosture;
}

void ACharacterBase_AF::GrantAbilities(const TArray<UAbilitySet_AF*>& AbilitySets, FAbilitySetGrantedHandles_AF* OutGrantedHandles)
{
	if (!AbilitySystem || !HasAuthority())
	{
		return;
	}

	for (const UAbilitySet_AF* Set : AbilitySets)
	{
		if (Set)
		{
			Set->GiveToAbilitySystem(AbilitySystem, OutGrantedHandles, this);
		}
	}

	TArray<FAbilitySetAbility_AF> Abilities = DefaultAbilities;
	Abilities.Append(GetSharedAbilities());
	for (const FAbilitySetAbility_AF& Entry : Abilities)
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

void ACharacterBase_AF::HandleOutOfHealth(AActor* DamageInstigator, AActor* DamageCauser, const FGameplayEffectSpec* DamageSpec, float DamageMagnitude)
{
	if (!AbilitySystem || !HasAuthority())
	{
		return;
	}

	FGameplayTagContainer AbilitiesToCancel;
	AbilitiesToCancel.AddTag(GameplayTags_AF::AbilityAttackLight);
	AbilitiesToCancel.AddTag(GameplayTags_AF::AbilityAttackHeavy);
	AbilitiesToCancel.AddTag(GameplayTags_AF::AbilitySkill);
	AbilitiesToCancel.AddTag(GameplayTags_AF::AbilityBlock);
	AbilitiesToCancel.AddTag(GameplayTags_AF::AbilityDodge);
	AbilitiesToCancel.AddTag(GameplayTags_AF::AbilityEnemyAttack);
	AbilitySystem->CancelAbilities(&AbilitiesToCancel);

	// TagOnly replication: every client sees the character as dead.
	AbilitySystem->AddLooseGameplayTag(GameplayTags_AF::StateDead, 1, EGameplayTagReplicationState::TagOnly);

	FGameplayEventData Payload;
	Payload.EventTag = GameplayTags_AF::EventDeath;
	Payload.Instigator = DamageInstigator;
	Payload.Target = this;
	AbilitySystem->HandleGameplayEvent(GameplayTags_AF::EventDeath, &Payload);
}

void ACharacterBase_AF::HandlePostureBroken(AActor* DamageInstigator, AActor* DamageCauser, const FGameplayEffectSpec* DamageSpec, float DamageMagnitude)
{
	if (!AbilitySystem || !HasAuthority() || !IsAlive())
	{
		return;
	}

	// Interrupt whatever the character was doing (GDD 14.8: the Open state interrupts attacks).
	FGameplayTagContainer AbilitiesToCancel;
	AbilitiesToCancel.AddTag(GameplayTags_AF::AbilityAttackLight);
	AbilitiesToCancel.AddTag(GameplayTags_AF::AbilityAttackHeavy);
	AbilitiesToCancel.AddTag(GameplayTags_AF::AbilitySkill);
	AbilitiesToCancel.AddTag(GameplayTags_AF::AbilityBlock);
	AbilitiesToCancel.AddTag(GameplayTags_AF::AbilityEnemyAttack);
	// Okin's Stand First: he stays Open, but nothing interrupts him.
	const bool bStandsFirst = AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateStandFirst);
	if (!bStandsFirst)
	{
		AbilitySystem->CancelAbilities(&AbilitiesToCancel);
	}

	AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateOpen), OpenDuration);
	if (!bStandsFirst)
	{
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateStunned), PostureBreakStunDuration);
	}

	// Posture comes back in full when the Open window closes.
	FTimerHandle RestoreHandle;
	TWeakObjectPtr<ACharacterBase_AF> WeakThis(this);
	GetWorldTimerManager().SetTimer(RestoreHandle, [WeakThis]()
	{
		ACharacterBase_AF* Character = WeakThis.Get();
		if (Character && Character->AbilitySystem && Character->HealthSet && Character->IsAlive())
		{
			Character->AbilitySystem->SetNumericAttributeBase(UHealthSet_AF::GetPostureAttribute(), Character->HealthSet->GetMaxPosture());
			Character->LastPostureValue = Character->HealthSet->GetMaxPosture();
		}
	}, FMath::Max(OpenDuration, 0.01f), false);

	FGameplayEventData Payload;
	Payload.EventTag = GameplayTags_AF::EventPostureBroken;
	Payload.Instigator = DamageInstigator;
	Payload.Target = this;
	AbilitySystem->HandleGameplayEvent(GameplayTags_AF::EventPostureBroken, &Payload);
}

void ACharacterBase_AF::HandleFallIntoAbyss(bool bHarmless)
{
	if (!HasAuthority() || !AbilitySystem || !IsAlive())
	{
		return;
	}

	// The fall is one unblockable blow from the abyss itself.
	auto DealFallDamage = [this](float Damage)
	{
		FGameplayEffectContextHandle Context = AbilitySystem->MakeEffectContext();
		FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(UDamageEffect_AF::StaticClass(), 1.0f, Context);
		if (Spec.IsValid())
		{
			Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataDamage, Damage);
			Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataPosture, 0.0f);
			Spec.Data->AddDynamicAssetTag(GameplayTags_AF::DamageTypeUnblockable);
			AbilitySystem->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
		}
	};

	if (Team != ETeam_AF::Heroes)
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
	AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateInvulnerable), FallReturnProtection, true);
	if (APlayerController_AF* PlayerController = Cast<APlayerController_AF>(GetController()))
	{
		PlayerController->ClientShowMessage(NSLOCTEXT("Afterform", "FellIntoAbyss", "You fell into the abyss"), 2.0f);
	}
}

void ACharacterBase_AF::HandleDamageTaken(AActor* DamageInstigator, AActor* DamageCauser, const FGameplayEffectSpec* DamageSpec, float DamageMagnitude)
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
	Payload.EventTag = GameplayTags_AF::EventDamageTaken;
	Payload.Instigator = DamageInstigator;
	Payload.Target = this;
	Payload.EventMagnitude = DamageMagnitude;
	AbilitySystem->HandleGameplayEvent(GameplayTags_AF::EventDamageTaken, &Payload);
}

void ACharacterBase_AF::OnDeadTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	const bool bDead = NewCount > 0;
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, bDead ? ECR_Ignore : ECR_Block);
	if (bDead)
	{
		GetCharacterMovement()->StopMovementImmediately();
	}
	RefreshBodyColor();
}

void ACharacterBase_AF::OnOpenTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	RefreshBodyColor();
}

void ACharacterBase_AF::RefreshBodyColor()
{
	if (!BodyMaterial)
	{
		return;
	}

	FLinearColor Color = BodyColor;
	if (HasGameplayTag(GameplayTags_AF::StateDead))
	{
		Color = FLinearColor(0.05f, 0.05f, 0.05f);
	}
	else if (HasGameplayTag(GameplayTags_AF::StateOpen))
	{
		// Open targets glow pale gold: "hit me now" (GDD 14.8).
		Color = FLinearColor::LerpUsingHSV(BodyColor, FLinearColor(1.0f, 0.85f, 0.3f), 0.75f);
	}

	BodyMaterial->SetVectorParameterValue(CharacterVisuals_AF::ColorParameter, Color);
}

void ACharacterBase_AF::AddFracture(int32 Stacks)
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
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateCarapaceCrack), CarapaceCrackDuration, true);
	}
}

void ACharacterBase_AF::UpdateStatusOverlay()
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < NextStatusOverlayTime)
	{
		return;
	}
	NextStatusOverlayTime = Now + CharacterVisuals_AF::StatusOverlayInterval;

	UMeshComponent* Body = GetBodyMeshForEffects();
	if (!Body || !StatusEffects)
	{
		return;
	}

	EStatusEffect_AF Effect = EStatusEffect_AF::None;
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
		UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Afterform/Materials/M_StatusOverlay.M_StatusOverlay"));
		if (!Material)
		{
			return;
		}
		StatusOverlayMaterial = UMaterialInstanceDynamic::Create(Material, this);
	}
	const float Strength = StatusEffects->GetEffectTier(Effect) * CharacterVisuals_AF::StatusOverlayPerTier * (IsPlayerControlled() ? CharacterVisuals_AF::StatusOverlayPlayerScale : 1.0f);
	StatusOverlayMaterial->SetVectorParameterValue(TEXT("Color"), CharacterVisuals_AF::GetStatusColor(Effect));
	StatusOverlayMaterial->SetScalarParameterValue(TEXT("Strength"), Strength);
	if (Body->GetOverlayMaterial() != StatusOverlayMaterial)
	{
		Body->SetOverlayMaterial(StatusOverlayMaterial);
	}
}

void ACharacterBase_AF::Tick(float DeltaSeconds)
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
	const bool bChainWeight = HasGameplayTag(GameplayTags_AF::StateChainWeight);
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
		&& !HasGameplayTag(GameplayTags_AF::StateOpen))
	{
		const float NewPosture = FMath::Min(CurrentPosture + RegenPerSecond * DeltaSeconds, HealthSet->GetMaxPosture());
		AbilitySystem->SetNumericAttributeBase(UHealthSet_AF::GetPostureAttribute(), NewPosture);
	}

	LastPostureValue = HealthSet->GetPosture();
}
