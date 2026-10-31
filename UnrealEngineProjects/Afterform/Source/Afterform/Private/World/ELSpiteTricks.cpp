#include "World/ELSpiteTricks.h"

#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/ELCharacterBase.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELStatusEffectsComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/ELGameplayTags.h"
#include "Core/ELTypes.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "World/ELImpactBurst.h"
#include "World/ELLancerLine.h"

namespace ELSpiteHelpers
{
	/** Living hostile characters of Spite within Radius (2D, at most 6 m above or below) of Location. */
	static TArray<AELCharacterBase*> EnemiesAround(const AELCharacterBase* Spite, const FVector& Location, float Radius)
	{
		TArray<AELCharacterBase*> Found;
		if (!Spite)
		{
			return Found;
		}
		for (TActorIterator<AELCharacterBase> It(Spite->GetWorld()); It; ++It)
		{
			AELCharacterBase* Other = *It;
			const FVector Offset = Other->GetActorLocation() - Location;
			if (Other->IsAlive() && Spite->IsHostileTo(Other) && Offset.Size2D() <= Radius + Other->GetSimpleCollisionRadius() && FMath::Abs(Offset.Z) <= 600.0f)
			{
				Found.Add(Other);
			}
		}
		return Found;
	}

	/** The Afterform ability system of an actor, or null. */
	static UELAbilitySystemComponent* AbilitySystemOf(AActor* Actor)
	{
		return Cast<UELAbilitySystemComponent>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Actor));
	}

	/** A model of Spite's (Tools/ImportVoxelModels.py puts them under Art/Characters/Spite), or null. */
	static UStaticMesh* LoadSpiteModel(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Afterform/Art/Characters/Spite/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

// ------------------------------------------------------------------------------------------------
// Rules
// ------------------------------------------------------------------------------------------------

int32 ELSpiteRules::RandomTrick()
{
	return FMath::RandRange(0, TrickCount - 1);
}

FLinearColor ELSpiteRules::TrickColor(int32 Trick)
{
	switch (Trick)
	{
	case Pop: return FLinearColor(1.0f, 0.85f, 0.3f);
	case Smoke: return FLinearColor(0.75f, 0.72f, 0.8f);
	case Shard: return FLinearColor(0.9f, 0.15f, 0.2f);
	case Spark: return FLinearColor(1.0f, 0.95f, 0.45f);
	default: return FLinearColor(0.7f, 0.35f, 0.95f);
	}
}

void ELSpiteRules::ChaosBurst(AELCharacterBase* Spite, const FVector& Location, float Radius, float Strength, int32 Trick)
{
	if (!Spite || !Spite->HasAuthority())
	{
		return;
	}
	for (AELCharacterBase* Target : ELSpiteHelpers::EnemiesAround(Spite, Location, Radius))
	{
		UELAbilitySystemComponent* TargetSystem = Target->GetELAbilitySystem();
		UELStatusEffectsComponent* Status = Target->GetStatusEffects();
		switch (Trick)
		{
		case Pop:
			// A pop: a little damage and the blast throws everyone out of it.
			AELLancerLine::DealHeroDamage(Spite, Target, 8.0f * Strength, 14.0f * Strength);
			UELAbilitySystemComponent::ApplyKnockback(Target, (Target->GetActorLocation() - Location).GetSafeNormal2D(), EELImpactWeight::Heavy, Spite);
			break;
		case Smoke:
			AELLancerLine::DealHeroDamage(Spite, Target, 2.0f * Strength, 4.0f * Strength);
			if (TargetSystem)
			{
				TargetSystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateSlowed), 3.0f * Strength, true);
			}
			break;
		default:
		{
			// A shard, a spark, a sour joke: a negative effect builds up.
			const EELStatusEffect Effect = Trick == Shard ? EELStatusEffect::Bleeding : Trick == Spark ? EELStatusEffect::Shock : EELStatusEffect::Weakening;
			AELLancerLine::DealHeroDamage(Spite, Target, 4.0f * Strength, 6.0f * Strength);
			if (Status)
			{
				Status->AddBuildup(Effect, 110.0f * Strength, Spite);
			}
			break;
		}
		}
	}

	// The sparks every machine sees.
	const FTransform Transform(FRotator::ZeroRotator, Location);
	if (AELSpiteBurst* Burst = Spite->GetWorld()->SpawnActorDeferred<AELSpiteBurst>(AELSpiteBurst::StaticClass(), Transform, Spite))
	{
		Burst->Color = TrickColor(Trick);
		Burst->Size = Radius;
		Burst->FinishSpawning(Transform);
	}
}

void ELSpiteRules::NotifyFooled(AActor* Spite, bool bSilhouette)
{
	if (UAbilitySystemComponent* AbilitySystem = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Spite))
	{
		FGameplayEventData Payload;
		Payload.EventTag = ELGameplayTags::EventDecoyFooled;
		Payload.Instigator = Spite;
		Payload.EventMagnitude = bSilhouette ? 1.0f : 0.0f;
		AbilitySystem->HandleGameplayEvent(ELGameplayTags::EventDecoyFooled, &Payload);
	}
}

bool ELSpiteRules::IsJoking(const AActor* Spite)
{
	const UAbilitySystemComponent* AbilitySystem = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(const_cast<AActor*>(Spite));
	return AbilitySystem && AbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateAwakeningFinalJoke);
}

void ELSpiteRules::DetonateAll(AActor* Spite, float Strength)
{
	if (!Spite)
	{
		return;
	}
	TArray<AELSpiteDecoy*> Decoys;
	for (TActorIterator<AELSpiteDecoy> It(Spite->GetWorld()); It; ++It)
	{
		if (It->GetSpite() == Spite)
		{
			Decoys.Add(*It);
		}
	}
	for (AELSpiteDecoy* Decoy : Decoys)
	{
		Decoy->Detonate(Strength);
	}
	TArray<AELSpiteSpring*> Springs;
	for (TActorIterator<AELSpiteSpring> It(Spite->GetWorld()); It; ++It)
	{
		if (It->Spite.Get() == Spite)
		{
			Springs.Add(*It);
		}
	}
	for (AELSpiteSpring* Spring : Springs)
	{
		Spring->Spring(Strength);
	}
}

// ------------------------------------------------------------------------------------------------
// Burst (cosmetic)
// ------------------------------------------------------------------------------------------------

AELSpiteBurst::AELSpiteBurst()
{
	bReplicates = true;
	SetReplicatingMovement(false);
	InitialLifeSpan = 1.0f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AELSpiteBurst::BeginPlay()
{
	Super::BeginPlay();
	// Each machine throws its own sparks: more and faster for a bigger burst.
	const int32 Count = FMath::Clamp(FMath::RoundToInt(Size / 18.0f), 10, 40);
	AELImpactBurst::Spawn(GetWorld(), GetActorLocation() + FVector(0.0f, 0.0f, 80.0f), FVector::UpVector, Color, Count, 34.0f, Size * 2.2f);
}

void AELSpiteBurst::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AELSpiteBurst, Color, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AELSpiteBurst, Size, COND_InitialOnly);
}

// ------------------------------------------------------------------------------------------------
// Decoy
// ------------------------------------------------------------------------------------------------

AELSpiteDecoy::AELSpiteDecoy()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Body = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCanEverAffectNavigation(false);
}

AELSpiteDecoy* AELSpiteDecoy::SpawnDecoy(AELCharacterBase* Spite, const FVector& Location, float Yaw, EELSpiteDecoyKind Kind)
{
	if (!Spite || !Spite->HasAuthority())
	{
		return nullptr;
	}
	const FTransform Transform(FRotator(0.0f, Yaw, 0.0f), Location);
	AELSpiteDecoy* Decoy = Spite->GetWorld()->SpawnActorDeferred<AELSpiteDecoy>(AELSpiteDecoy::StaticClass(), Transform, Spite);
	if (Decoy)
	{
		Decoy->Source = Spite;
		Decoy->Kind = Kind;
		Decoy->FinishSpawning(Transform);
	}
	return Decoy;
}

void AELSpiteDecoy::BeginPlay()
{
	Super::BeginPlay();

	// What each kind does: the silhouette breaks at the first blow, the doll takes three and bursts, a mini doll is brief.
	switch (Kind)
	{
	case EELSpiteDecoyKind::Puppet: Lifetime = 6.0f; LureRadius = 1200.0f; HitsLeft = 3; break;
	case EELSpiteDecoyKind::Mini: Lifetime = 2.0f; LureRadius = 700.0f; HitsLeft = 1; break;
	default: Lifetime = 1.5f; LureRadius = 1200.0f; HitsLeft = 1; break;
	}

	// The body of Spite as it stands now; the doll is smaller and golden, the silhouette violet.
	const UPoseableMeshComponent* SourceBody = Source ? Cast<UPoseableMeshComponent>(Source->GetBodyMeshForEffects()) : nullptr;
	if (SourceBody && SourceBody->GetSkinnedAsset())
	{
		const float Scale = Kind == EELSpiteDecoyKind::Silhouette ? 1.0f : (Kind == EELSpiteDecoyKind::Puppet ? 0.6f : 0.4f);
		Body->SetSkinnedAssetAndUpdate(SourceBody->GetSkinnedAsset());
		// The body hangs from its feet under the capsule center: a smaller copy still stands on the ground.
		FTransform Relative = SourceBody->GetRelativeTransform();
		Relative.SetScale3D(Relative.GetScale3D() * Scale);
		Body->SetRelativeTransform(Relative);
		Body->BoneSpaceTransforms = SourceBody->BoneSpaceTransforms;
		Body->MarkRefreshTransformDirty();
		Body->RefreshBoneTransforms();
		for (int32 Index = 0; Index < SourceBody->GetNumMaterials(); ++Index)
		{
			Body->SetMaterial(Index, SourceBody->GetMaterial(Index));
		}
		if (UMaterialInstanceDynamic* Material = Body->CreateDynamicMaterialInstance(0))
		{
			const bool bDoll = Kind != EELSpiteDecoyKind::Silhouette;
			Material->SetVectorParameterValue(TEXT("TintColor"), bDoll ? FLinearColor(1.0f, 0.75f, 0.2f) : FLinearColor(0.65f, 0.3f, 1.0f));
			Material->SetScalarParameterValue(TEXT("TintAmount"), bDoll ? 0.45f : 0.6f);
		}
	}
	else if (HasAuthority())
	{
		Destroy();
	}
}

void AELSpiteDecoy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Elapsed += DeltaSeconds;
	// The silhouette shimmers.
	if (Kind == EELSpiteDecoyKind::Silhouette)
	{
		Body->SetVisibility(FMath::Fmod(Elapsed * 8.0f, 1.0f) < 0.8f);
	}
	if (HasAuthority() && !bDone && Elapsed >= Lifetime)
	{
		// The doll bursts when its time is up; the others just fade.
		if (Kind == EELSpiteDecoyKind::Puppet)
		{
			Detonate(1.0f);
		}
		else
		{
			bDone = true;
			Destroy();
		}
	}
}

AELSpiteDecoy* AELSpiteDecoy::FindLureFor(const AELEnemyCharacter* Enemy)
{
	if (!Enemy || Enemy->IsBoss() || Enemy->IsDecoy())
	{
		return nullptr;
	}
	AELSpiteDecoy* Best = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	for (TActorIterator<AELSpiteDecoy> It(Enemy->GetWorld()); It; ++It)
	{
		AELSpiteDecoy* Decoy = *It;
		// Only the doll is convincing enough for an elite.
		if (Decoy->bDone || (Enemy->IsElite() && Decoy->Kind != EELSpiteDecoyKind::Puppet))
		{
			continue;
		}
		const float Distance = FVector::Dist2D(Decoy->GetActorLocation(), Enemy->GetActorLocation());
		if (Distance <= Decoy->LureRadius && Distance < BestDistance)
		{
			Best = Decoy;
			BestDistance = Distance;
		}
	}
	return Best;
}

void AELSpiteDecoy::NoteAttacked(AELEnemyCharacter* By)
{
	if (!HasAuthority() || bDone)
	{
		return;
	}
	// Every enemy that falls for it gives Spite a Trick once.
	if (By && !Fooled.Contains(By))
	{
		Fooled.Add(By);
		ELSpiteRules::NotifyFooled(Source, Kind == EELSpiteDecoyKind::Silhouette);
	}
	if (--HitsLeft <= 0)
	{
		// Final Joke: even the silhouette bursts; the doll always does (Wrong Gift).
		if (Kind == EELSpiteDecoyKind::Puppet || ELSpiteRules::IsJoking(Source))
		{
			Detonate(1.0f);
		}
		else
		{
			bDone = true;
			Destroy();
		}
	}
}

void AELSpiteDecoy::Detonate(float Strength)
{
	if (!HasAuthority() || bDone)
	{
		return;
	}
	bDone = true;
	ELSpiteRules::ChaosBurst(Source, GetActorLocation(), 420.0f, Strength, ELSpiteRules::RandomTrick());
	Destroy();
}

void AELSpiteDecoy::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AELSpiteDecoy, Source, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AELSpiteDecoy, Kind, COND_InitialOnly);
}

// ------------------------------------------------------------------------------------------------
// Grenade
// ------------------------------------------------------------------------------------------------

AELSpiteGrenade::AELSpiteGrenade()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(true);

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	RootComponent = Collision;
	Collision->InitSphereRadius(30.0f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Collision->SetGenerateOverlapEvents(true);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, -25.0f));

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	// The world is three times larger (GDD 5.6): gravity is three times stronger, like for the characters.
	Movement->ProjectileGravityScale = 3.0f;
	Movement->bShouldBounce = true;
	Movement->Bounciness = 0.45f;
	Movement->Friction = 0.3f;
	Movement->bRotationFollowsVelocity = false;
	Movement->InitialSpeed = 0.0f;
	Movement->MaxSpeed = 0.0f;
}

void AELSpiteGrenade::Configure(AELCharacterBase* InSpite, const FVector& Velocity, float InDamage, float InRadius, int32 InBonusTrick)
{
	Spite = InSpite;
	Movement->Velocity = Velocity;
	Damage = InDamage;
	Radius = InRadius;
	BonusTrick = InBonusTrick;
	if (InSpite)
	{
		Collision->IgnoreActorWhenMoving(InSpite, true);
	}
}

void AELSpiteGrenade::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Kumo = ELSpiteHelpers::LoadSpiteModel(TEXT("SM_ELKumo")))
	{
		Mesh->SetStaticMesh(Kumo);
	}
	if (HasAuthority())
	{
		Movement->OnProjectileBounce.AddDynamic(this, &AELSpiteGrenade::OnBounce);
		Collision->OnComponentBeginOverlap.AddDynamic(this, &AELSpiteGrenade::OnTouch);
	}
}

void AELSpiteGrenade::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	// It tumbles in the air.
	Mesh->AddLocalRotation(FRotator(540.0f * DeltaSeconds, 0.0f, 360.0f * DeltaSeconds));
	// The fuse.
	if (HasAuthority() && Age >= 2.2f)
	{
		Explode();
	}
}

void AELSpiteGrenade::OnBounce(const FHitResult& ImpactResult, const FVector& ImpactVelocity)
{
	// One bounce, then the second touch sets it off.
	if (++Bounces >= 2)
	{
		Explode();
	}
}

void AELSpiteGrenade::OnTouch(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	const AELCharacterBase* Other = Cast<AELCharacterBase>(OtherActor);
	if (Other && Spite.IsValid() && Spite->IsHostileTo(Other) && Other->IsAlive())
	{
		Explode();
	}
}

void AELSpiteGrenade::Explode()
{
	if (bExploded || !HasAuthority())
	{
		return;
	}
	bExploded = true;
	AELCharacterBase* Thrower = Spite.Get();
	if (Thrower)
	{
		// The blast and its disorientation: everyone in it is hurt and slowed for a moment.
		for (AELCharacterBase* Target : ELSpiteHelpers::EnemiesAround(Thrower, GetActorLocation(), Radius))
		{
			AELLancerLine::DealHeroDamage(Thrower, Target, Damage, Damage * 1.2f);
			if (UELAbilitySystemComponent* TargetSystem = Target->GetELAbilitySystem())
			{
				TargetSystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateSlowed), 2.5f, true);
			}
		}
		if (BonusTrick >= 0)
		{
			ELSpiteRules::ChaosBurst(Thrower, GetActorLocation(), Radius, 1.0f, BonusTrick);
		}
		else
		{
			const FTransform Transform(FRotator::ZeroRotator, GetActorLocation());
			if (AELSpiteBurst* Burst = GetWorld()->SpawnActorDeferred<AELSpiteBurst>(AELSpiteBurst::StaticClass(), Transform, Thrower))
			{
				Burst->Color = FLinearColor(1.0f, 0.55f, 0.2f);
				Burst->Size = Radius;
				Burst->FinishSpawning(Transform);
			}
		}
	}
	Destroy();
}

// ------------------------------------------------------------------------------------------------
// Spring
// ------------------------------------------------------------------------------------------------

AELSpiteSpring::AELSpiteSpring()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	BoxMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BoxMesh"));
	BoxMesh->SetupAttachment(Root);
	BoxMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BoxMesh->SetCanEverAffectNavigation(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (CubeMesh.Succeeded())
	{
		BoxMesh->SetStaticMesh(CubeMesh.Object);
	}
	if (BasicMaterial.Succeeded())
	{
		BoxMesh->SetMaterial(0, BasicMaterial.Object);
	}
	// A jester's box 1.2 m wide on the ground.
	BoxMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 30.0f));
	BoxMesh->SetRelativeScale3D(FVector(1.2f, 1.2f, 0.6f));
}

void AELSpiteSpring::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInterface* Material = BoxMesh->GetMaterial(0))
	{
		UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Material, this);
		Dynamic->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.55f, 0.15f, 0.5f));
		BoxMesh->SetMaterial(0, Dynamic);
	}
}

void AELSpiteSpring::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	// The lid twitches: something is waiting inside.
	BoxMesh->SetRelativeRotation(FRotator(0.0f, 0.0f, Age > ArmTime ? 3.0f * FMath::Sin(Age * 14.0f) : 0.0f));
	if (!HasAuthority() || bSprung)
	{
		return;
	}
	if (Age >= Lifetime)
	{
		bSprung = true;
		Destroy();
		return;
	}
	if (Age >= ArmTime && !ELSpiteHelpers::EnemiesAround(Spite.Get(), GetActorLocation(), Reach).IsEmpty())
	{
		Spring(1.0f);
	}
}

void AELSpiteSpring::Spring(float Strength)
{
	AELCharacterBase* Setter = Spite.Get();
	if (!HasAuthority() || bSprung || !Setter)
	{
		return;
	}
	bSprung = true;
	bool bCaught = false;
	for (AELCharacterBase* Target : ELSpiteHelpers::EnemiesAround(Setter, GetActorLocation(), Reach * 1.6f))
	{
		// Thrown up and stunned; a boss only flinches.
		const AELEnemyCharacter* Enemy = Cast<AELEnemyCharacter>(Target);
		AELLancerLine::DealHeroDamage(Setter, Target, 10.0f * Strength, 25.0f * Strength);
		if (!Enemy || !Enemy->IsBoss())
		{
			Target->LaunchCharacter(FVector(0.0f, 0.0f, 1500.0f), false, true);
			if (UELAbilitySystemComponent* TargetSystem = Target->GetELAbilitySystem())
			{
				TargetSystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateStunned), 1.5f, true);
			}
		}
		bCaught = true;
	}
	if (bCaught)
	{
		ELSpiteRules::NotifyFooled(Setter, false);
	}
	const FTransform Transform(FRotator::ZeroRotator, GetActorLocation());
	if (AELSpiteBurst* Burst = GetWorld()->SpawnActorDeferred<AELSpiteBurst>(AELSpiteBurst::StaticClass(), Transform, Setter))
	{
		Burst->Color = FLinearColor(0.85f, 0.35f, 0.8f);
		Burst->Size = Reach * 1.6f;
		Burst->FinishSpawning(Transform);
	}
	Destroy();
}
