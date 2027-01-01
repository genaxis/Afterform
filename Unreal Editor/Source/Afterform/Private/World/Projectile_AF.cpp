#include "World/Projectile_AF.h"

#include "Characters/HeroCharacter_AF.h"
#include "AbilitySystem/Abilities/AbilityEnemyAttack_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Components/SphereComponent.h"
#include "Core/GameplayTags_AF.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AProjectile_AF::AProjectile_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(true);

	CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphere"));
	RootComponent = CollisionSphere;
	CollisionSphere->InitSphereRadius(75.0f);
	CollisionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CollisionSphere->SetCollisionObjectType(ECC_WorldDynamic);
	CollisionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	CollisionSphere->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	CollisionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	CollisionSphere->SetGenerateOverlapEvents(true);

	VisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualMesh"));
	VisualMesh->SetupAttachment(CollisionSphere);
	VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VisualMesh->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (SphereMesh.Succeeded())
	{
		VisualMesh->SetStaticMesh(SphereMesh.Object);
	}
	if (BasicMaterial.Succeeded())
	{
		VisualMesh->SetMaterial(0, BasicMaterial.Object);
	}

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->ProjectileGravityScale = 0.0f;
	Movement->bRotationFollowsVelocity = true;
	Movement->InitialSpeed = 4200.0f;
	Movement->MaxSpeed = 4200.0f;

	// The server sets the real lifetime from the range in Configure; clients follow the server.
	InitialLifeSpan = 6.0f;
}

void AProjectile_AF::Configure(ACharacterBase_AF* InShooter, const FGameplayEffectSpecHandle& InDamageSpec, const FProjectileSettings_AF& InSettings)
{
	Shooter = InShooter;
	DamageSpec = InDamageSpec;
	Settings = InSettings;
	Movement->InitialSpeed = Settings.Speed;
	Movement->MaxSpeed = Settings.Speed;
	InitialLifeSpan = Settings.ReturnAfterSeconds > 0.0f ? Settings.ReturnAfterSeconds + Settings.Range / FMath::Max(Settings.Speed, 1.0f) + 3.0f
		: Settings.Range / FMath::Max(Settings.Speed, 1.0f);
	if (InShooter)
	{
		CollisionSphere->IgnoreActorWhenMoving(InShooter, true);
	}
}

void AProjectile_AF::SetHomingTarget(USceneComponent* Target, float Acceleration)
{
	if (!Target)
	{
		return;
	}
	Movement->bIsHomingProjectile = true;
	Movement->HomingTargetComponent = Target;
	Movement->HomingAccelerationMagnitude = Acceleration;
}

void AProjectile_AF::BeginPlay()
{
	Super::BeginPlay();

	CollisionSphere->SetSphereRadius(Settings.Radius);

	if (Settings.VisualModel)
	{
		// A real voxel model (Gwil's arrow) keeps its own size and colors.
		VisualMesh->SetStaticMesh(Settings.VisualModel);
		VisualMesh->SetRelativeScale3D(FVector::OneVector);
		VisualMesh->SetRelativeRotation(Settings.VisualModelRotation);
	}
	else if (UMaterialInterface* Material = VisualMesh->GetMaterial(0))
	{
		// Arrows are long thin streaks, enemy shots are balls. The sphere mesh is 100 cm wide.
		const float Width = Settings.Radius * 2.0f / 100.0f;
		const float Length = Settings.VisualLength > 0.0f ? Settings.VisualLength / 100.0f : Width;
		VisualMesh->SetRelativeScale3D(FVector(Length, Width, Width));

		UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Material, this);
		Dynamic->SetVectorParameterValue(TEXT("Color"), Settings.Color);
		VisualMesh->SetMaterial(0, Dynamic);
	}

	if (HasAuthority())
	{
		CollisionSphere->OnComponentBeginOverlap.AddDynamic(this, &AProjectile_AF::OnSphereOverlap);
		CollisionSphere->OnComponentHit.AddDynamic(this, &AProjectile_AF::OnSphereHit);
		// Glitch Archer: somewhere between a quarter and a half of the way the shot jerks aside once.
		if (Settings.GlitchTurn > 0.0f)
		{
			const float Flight = Settings.Range / FMath::Max(Settings.Speed, 1.0f);
			GetWorldTimerManager().SetTimer(GlitchTimer, this, &AProjectile_AF::Glitch, Flight * FMath::FRandRange(0.25f, 0.5f), false);
		}
		if (Settings.ReturnAfterSeconds > 0.0f)
		{
			GetWorldTimerManager().SetTimer(ReturnTimer, this, &AProjectile_AF::BeginReturn, Settings.ReturnAfterSeconds, false);
		}
	}
}

void AProjectile_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority() || !bReturning || !Shooter.IsValid())
	{
		return;
	}
	if (FVector::DistSquared(GetActorLocation(), Shooter->GetActorLocation()) <= FMath::Square(Shooter->GetSimpleCollisionRadius() + Settings.Radius + 80.0f))
	{
		FinishReturn();
	}
}

void AProjectile_AF::BeginReturn()
{
	if (!HasAuthority() || bReturning || !Shooter.IsValid())
	{
		return;
	}
	bReturning = true;
	CollisionSphere->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Ignore);
	Movement->bIsHomingProjectile = true;
	Movement->HomingTargetComponent = Shooter->GetRootComponent();
	Movement->HomingAccelerationMagnitude = Settings.Speed * Settings.ReturnSpeedScale * 6.0f;
	Movement->Velocity = (Shooter->GetActorLocation() - GetActorLocation()).GetSafeNormal() * Settings.Speed * Settings.ReturnSpeedScale;
	Movement->MaxSpeed = Settings.Speed * Settings.ReturnSpeedScale;
}

void AProjectile_AF::FinishReturn()
{
	if (UAbilitySystemComponent_AF* AbilitySystem = Shooter.IsValid() ? Shooter->GetELAbilitySystem() : nullptr)
	{
		AbilitySystem->Heal(DamageDealt * Settings.ReturnHealingPerDamage);
	}
	Destroy();
}

void AProjectile_AF::Glitch()
{
	const float Turn = Settings.GlitchTurn * (FMath::RandBool() ? 1.0f : -1.0f);
	Movement->Velocity = Movement->Velocity.RotateAngleAxis(Turn, FVector::UpVector);
	SetActorRotation(Movement->Velocity.Rotation());
}

void AProjectile_AF::OnSphereOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	ACharacterBase_AF* Target = Cast<ACharacterBase_AF>(OtherActor);
	ACharacterBase_AF* SourceCharacter = Shooter.Get();
	// Spite's false target sign makes an enemy fair game for its allies' shots too.
	const bool bMislabeled = Target && Target != SourceCharacter && Cast<AEnemyCharacter_AF>(SourceCharacter) && Target->HasGameplayTag(GameplayTags_AF::StateTargetError);
	if (!Target || !SourceCharacter || !(SourceCharacter->IsHostileTo(Target) || bMislabeled) || !Target->IsAlive() || HitActors.Contains(Target))
	{
		return;
	}
	HitActors.Add(Target);

	// Obsidian Refractor (GDD 15.9): a shot into the front of its shield is caught and stored, not dealt - it comes back
	// later from the side. Shots into its flank or back get through.
	if (AEnemyCharacter_AF* Refractor = Cast<AEnemyCharacter_AF>(Target))
	{
		if (Refractor->TryRefract(Movement->Velocity))
		{
			Destroy();
			return;
		}
	}

	UAbilitySystemComponent_AF* SourceAbilitySystem = SourceCharacter->GetELAbilitySystem();
	UAbilitySystemComponent* TargetAbilitySystem = Target->GetAbilitySystemComponent();
	if (SourceAbilitySystem && TargetAbilitySystem && DamageSpec.IsValid())
	{
		// The flight line decides whether the arrow went through the weak point.
		bool bWeakPoint = false;
		const AEnemyCharacter_AF* Enemy = Cast<AEnemyCharacter_AF>(Target);
		if (Settings.bCanHitWeakPoints && Enemy)
		{
			bWeakPoint = Enemy->IsWeakPointHit(GetActorLocation(), Movement->Velocity.GetSafeNormal(), Settings.Radius);
		}

		// Negative effect of the shot (furnace balls set heroes on fire), checked before the hit changes the target's state.
		UAbilityEnemyAttack_AF::ApplyStatusBuildup(SourceCharacter, Target, Settings.StatusEffect, Settings.StatusBuildup);

		const float HealthRemoved = SourceAbilitySystem->ApplyHitSpecToTarget(*DamageSpec.Data.Get(), TargetAbilitySystem, bWeakPoint);
		DamageDealt += HealthRemoved;
		if (HealthRemoved > 0.0f && Settings.ResourceOnHit > 0.0f)
		{
			SourceAbilitySystem->ChangeResource(Settings.ResourceOnHit);
		}
		if (bWeakPoint && HealthRemoved > 0.0f && Settings.WeakPointResourceBonus > 0.0f)
		{
			SourceAbilitySystem->ChangeResource(Settings.WeakPointResourceBonus);
		}

		// Riders of the shot (Gwil's skills): a slow, a mark. A dodged arrow carries nothing.
		UAbilitySystemComponent_AF* TargetElAbilitySystem = Target->GetELAbilitySystem();
		if (TargetElAbilitySystem && !Target->HasGameplayTag(GameplayTags_AF::StateDodging))
		{
			if (Settings.SlowSeconds > 0.0f)
			{
				TargetElAbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateSlowed), Settings.SlowSeconds, true);
			}
			if (Settings.MarkSeconds > 0.0f)
			{
				TargetElAbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateMarked), Settings.MarkSeconds, true);
			}
			if (Settings.MaskSeconds > 0.0f && Cast<AHeroCharacter_AF>(Target))
			{
				TargetElAbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateMasked), Settings.MaskSeconds, true);
			}
		}
	}

	if (HitActors.Num() >= Settings.MaxTargets)
	{
		if (Settings.ReturnAfterSeconds > 0.0f)
		{
			BeginReturn();
		}
		else
		{
			Destroy();
		}
	}
}

void AProjectile_AF::OnSphereHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (Settings.ReturnAfterSeconds > 0.0f)
	{
		BeginReturn();
	}
	else
	{
		Destroy();
	}
}

void AProjectile_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AProjectile_AF, Settings, COND_InitialOnly);
}
