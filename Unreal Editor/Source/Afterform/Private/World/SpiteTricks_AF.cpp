#include "World/SpiteTricks_AF.h"

#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/CharacterBase_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameplayTags_AF.h"
#include "Core/Types_AF.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "World/ImpactBurst_AF.h"
#include "World/LancerLine_AF.h"

namespace SpiteHelpers_AF
{
	/** Living hostile characters of Spite within Radius (2D, at most 6 m above or below) of Location. */
	static TArray<ACharacterBase_AF*> EnemiesAround(const ACharacterBase_AF* Spite, const FVector& Location, float Radius)
	{
		TArray<ACharacterBase_AF*> Found;
		if (!Spite)
		{
			return Found;
		}
		for (TActorIterator<ACharacterBase_AF> It(Spite->GetWorld()); It; ++It)
		{
			ACharacterBase_AF* Other = *It;
			const FVector Offset = Other->GetActorLocation() - Location;
			if (Other->IsAlive() && Spite->IsHostileTo(Other) && Offset.Size2D() <= Radius + Other->GetSimpleCollisionRadius() && FMath::Abs(Offset.Z) <= 600.0f)
			{
				Found.Add(Other);
			}
		}
		return Found;
	}

	/** The Afterform ability system of an actor, or null. */
	static UAbilitySystemComponent_AF* AbilitySystemOf(AActor* Actor)
	{
		return Cast<UAbilitySystemComponent_AF>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Actor));
	}

	/** A model of Spite's (Utilities/ImportVoxelModels.py puts them under Art/Characters/Spite), or null. */
	static UStaticMesh* LoadSpiteModel(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Afterform/Art/Characters/Spite/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

// ------------------------------------------------------------------------------------------------
// Rules
// ------------------------------------------------------------------------------------------------

int32 SpiteRules_AF::RandomTrick()
{
	return FMath::RandRange(0, TrickCount - 1);
}

FLinearColor SpiteRules_AF::TrickColor(int32 Trick)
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

void SpiteRules_AF::ChaosBurst(ACharacterBase_AF* Spite, const FVector& Location, float Radius, float Strength, int32 Trick)
{
	if (!Spite || !Spite->HasAuthority())
	{
		return;
	}
	for (ACharacterBase_AF* Target : SpiteHelpers_AF::EnemiesAround(Spite, Location, Radius))
	{
		UAbilitySystemComponent_AF* TargetSystem = Target->GetELAbilitySystem();
		UStatusEffectsComponent_AF* Status = Target->GetStatusEffects();
		switch (Trick)
		{
		case Pop:
			// A pop: a little damage and the blast throws everyone out of it.
			ALancerLine_AF::DealHeroDamage(Spite, Target, 8.0f * Strength, 14.0f * Strength);
			UAbilitySystemComponent_AF::ApplyKnockback(Target, (Target->GetActorLocation() - Location).GetSafeNormal2D(), EImpactWeight_AF::Heavy, Spite);
			break;
		case Smoke:
			ALancerLine_AF::DealHeroDamage(Spite, Target, 2.0f * Strength, 4.0f * Strength);
			if (TargetSystem)
			{
				TargetSystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateSlowed), 3.0f * Strength, true);
			}
			break;
		default:
		{
			// A shard, a spark, a sour joke: a negative effect builds up.
			const EStatusEffect_AF Effect = Trick == Shard ? EStatusEffect_AF::Bleeding : Trick == Spark ? EStatusEffect_AF::Shock : EStatusEffect_AF::Weakening;
			ALancerLine_AF::DealHeroDamage(Spite, Target, 4.0f * Strength, 6.0f * Strength);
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
	if (ASpiteBurst_AF* Burst = Spite->GetWorld()->SpawnActorDeferred<ASpiteBurst_AF>(ASpiteBurst_AF::StaticClass(), Transform, Spite))
	{
		Burst->Color = TrickColor(Trick);
		Burst->Size = Radius;
		Burst->FinishSpawning(Transform);
	}
}

void SpiteRules_AF::NotifyFooled(AActor* Spite, bool bSilhouette)
{
	if (UAbilitySystemComponent* AbilitySystem = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Spite))
	{
		FGameplayEventData Payload;
		Payload.EventTag = GameplayTags_AF::EventDecoyFooled;
		Payload.Instigator = Spite;
		Payload.EventMagnitude = bSilhouette ? 1.0f : 0.0f;
		AbilitySystem->HandleGameplayEvent(GameplayTags_AF::EventDecoyFooled, &Payload);
	}
}

bool SpiteRules_AF::IsJoking(const AActor* Spite)
{
	const UAbilitySystemComponent* AbilitySystem = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(const_cast<AActor*>(Spite));
	return AbilitySystem && AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateAwakeningFinalJoke);
}

void SpiteRules_AF::DetonateAll(AActor* Spite, float Strength)
{
	if (!Spite)
	{
		return;
	}
	TArray<ASpiteDecoy_AF*> Decoys;
	for (TActorIterator<ASpiteDecoy_AF> It(Spite->GetWorld()); It; ++It)
	{
		if (It->GetSpite() == Spite)
		{
			Decoys.Add(*It);
		}
	}
	for (ASpiteDecoy_AF* Decoy : Decoys)
	{
		Decoy->Detonate(Strength);
	}
	TArray<ASpiteSpring_AF*> Springs;
	for (TActorIterator<ASpiteSpring_AF> It(Spite->GetWorld()); It; ++It)
	{
		if (It->Spite.Get() == Spite)
		{
			Springs.Add(*It);
		}
	}
	for (ASpiteSpring_AF* Spring : Springs)
	{
		Spring->Spring(Strength);
	}
}

// ------------------------------------------------------------------------------------------------
// Burst (cosmetic)
// ------------------------------------------------------------------------------------------------

ASpiteBurst_AF::ASpiteBurst_AF()
{
	bReplicates = true;
	SetReplicatingMovement(false);
	InitialLifeSpan = 1.0f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ASpiteBurst_AF::BeginPlay()
{
	Super::BeginPlay();
	// Each machine throws its own sparks: more and faster for a bigger burst.
	const int32 Count = FMath::Clamp(FMath::RoundToInt(Size / 18.0f), 10, 40);
	AImpactBurst_AF::Spawn(GetWorld(), GetActorLocation() + FVector(0.0f, 0.0f, 80.0f), FVector::UpVector, Color, Count, 34.0f, Size * 2.2f);
}

void ASpiteBurst_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ASpiteBurst_AF, Color, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ASpiteBurst_AF, Size, COND_InitialOnly);
}

// ------------------------------------------------------------------------------------------------
// Decoy
// ------------------------------------------------------------------------------------------------

ASpiteDecoy_AF::ASpiteDecoy_AF()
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

ASpiteDecoy_AF* ASpiteDecoy_AF::SpawnDecoy(ACharacterBase_AF* Spite, const FVector& Location, float Yaw, ESpiteDecoyKind_AF Kind)
{
	if (!Spite || !Spite->HasAuthority())
	{
		return nullptr;
	}
	const FTransform Transform(FRotator(0.0f, Yaw, 0.0f), Location);
	ASpiteDecoy_AF* Decoy = Spite->GetWorld()->SpawnActorDeferred<ASpiteDecoy_AF>(ASpiteDecoy_AF::StaticClass(), Transform, Spite);
	if (Decoy)
	{
		Decoy->Source = Spite;
		Decoy->Kind = Kind;
		Decoy->FinishSpawning(Transform);
	}
	return Decoy;
}


/** A copy of a static-mesh body (2026-11-08) under Parent, placed as the source body sits on its actor, tinted. */
static UStaticMeshComponent* CopyStaticBody_AF(AActor* Owner, USceneComponent* Parent, const AActor* SourceActor, const UStaticMeshComponent* SourceStatic,
	float Scale, const FLinearColor& Tint, float TintAmount)
{
	UStaticMeshComponent* Copy = NewObject<UStaticMeshComponent>(Owner);
	Copy->SetStaticMesh(SourceStatic->GetStaticMesh());
	Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Copy->SetCanEverAffectNavigation(false);
	Copy->SetCastShadow(false);
	Copy->SetupAttachment(Parent);
	Copy->RegisterComponent();
	FTransform Relative = SourceStatic->GetComponentTransform().GetRelativeTransform(SourceActor->GetActorTransform());
	Relative.SetScale3D(Relative.GetScale3D() * Scale);
	Copy->SetRelativeTransform(Relative);
	if (UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(SourceStatic->GetMaterial(0), Copy))
	{
		Material->SetVectorParameterValue(TEXT("TintColor"), Tint);
		Material->SetScalarParameterValue(TEXT("TintAmount"), TintAmount);
		for (int32 Slot = 0; Slot < Copy->GetNumMaterials(); ++Slot)
		{
			Copy->SetMaterial(Slot, Material);
		}
	}
	return Copy;
}

void ASpiteDecoy_AF::BeginPlay()
{
	Super::BeginPlay();

	// What each kind does: the silhouette breaks at the first blow, the doll takes three and bursts, a mini doll is brief.
	switch (Kind)
	{
	case ESpiteDecoyKind_AF::Puppet: Lifetime = 6.0f; LureRadius = 1200.0f; HitsLeft = 3; break;
	case ESpiteDecoyKind_AF::Mini: Lifetime = 2.0f; LureRadius = 700.0f; HitsLeft = 1; break;
	default: Lifetime = 1.5f; LureRadius = 1200.0f; HitsLeft = 1; break;
	}

	// The body of Spite as it stands now; the doll is smaller and golden, the silhouette violet.
	const UPoseableMeshComponent* SourceBody = Source ? Cast<UPoseableMeshComponent>(Source->GetBodyMeshForEffects()) : nullptr;
	if (const UStaticMeshComponent* SourceStatic = Source ? Cast<UStaticMeshComponent>(Source->GetBodyMeshForEffects()) : nullptr)
	{
		const bool bDoll = Kind != ESpiteDecoyKind_AF::Silhouette;
		const float Scale = Kind == ESpiteDecoyKind_AF::Silhouette ? 1.0f : (Kind == ESpiteDecoyKind_AF::Puppet ? 0.6f : 0.4f);
		CopyStaticBody_AF(this, Body, Source, SourceStatic, Scale, bDoll ? FLinearColor(1.0f, 0.75f, 0.2f) : FLinearColor(0.65f, 0.3f, 1.0f), bDoll ? 0.45f : 0.6f);
	}
	else if (SourceBody && SourceBody->GetSkinnedAsset())
	{
		const float Scale = Kind == ESpiteDecoyKind_AF::Silhouette ? 1.0f : (Kind == ESpiteDecoyKind_AF::Puppet ? 0.6f : 0.4f);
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
			const bool bDoll = Kind != ESpiteDecoyKind_AF::Silhouette;
			Material->SetVectorParameterValue(TEXT("TintColor"), bDoll ? FLinearColor(1.0f, 0.75f, 0.2f) : FLinearColor(0.65f, 0.3f, 1.0f));
			Material->SetScalarParameterValue(TEXT("TintAmount"), bDoll ? 0.45f : 0.6f);
		}
	}
	else if (HasAuthority())
	{
		Destroy();
	}
}

void ASpiteDecoy_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Elapsed += DeltaSeconds;
	// The silhouette shimmers.
	if (Kind == ESpiteDecoyKind_AF::Silhouette)
	{
		Body->SetVisibility(FMath::Fmod(Elapsed * 8.0f, 1.0f) < 0.8f, true);
	}
	if (HasAuthority() && !bDone && Elapsed >= Lifetime)
	{
		// The doll bursts when its time is up; the others just fade.
		if (Kind == ESpiteDecoyKind_AF::Puppet)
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

ASpiteDecoy_AF* ASpiteDecoy_AF::FindLureFor(const AEnemyCharacter_AF* Enemy)
{
	if (!Enemy || Enemy->IsBoss() || Enemy->IsDecoy())
	{
		return nullptr;
	}
	ASpiteDecoy_AF* Best = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	for (TActorIterator<ASpiteDecoy_AF> It(Enemy->GetWorld()); It; ++It)
	{
		ASpiteDecoy_AF* Decoy = *It;
		// Only the doll is convincing enough for an elite.
		if (Decoy->bDone || (Enemy->IsElite() && Decoy->Kind != ESpiteDecoyKind_AF::Puppet))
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

void ASpiteDecoy_AF::NoteAttacked(AEnemyCharacter_AF* By)
{
	if (!HasAuthority() || bDone)
	{
		return;
	}
	// Every enemy that falls for it gives Spite a Trick once.
	if (By && !Fooled.Contains(By))
	{
		Fooled.Add(By);
		SpiteRules_AF::NotifyFooled(Source, Kind == ESpiteDecoyKind_AF::Silhouette);
	}
	if (--HitsLeft <= 0)
	{
		// Final Joke: even the silhouette bursts; the doll always does (Wrong Gift).
		if (Kind == ESpiteDecoyKind_AF::Puppet || SpiteRules_AF::IsJoking(Source))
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

void ASpiteDecoy_AF::Detonate(float Strength)
{
	if (!HasAuthority() || bDone)
	{
		return;
	}
	bDone = true;
	SpiteRules_AF::ChaosBurst(Source, GetActorLocation(), 420.0f, Strength, SpiteRules_AF::RandomTrick());
	Destroy();
}

void ASpiteDecoy_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ASpiteDecoy_AF, Source, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ASpiteDecoy_AF, Kind, COND_InitialOnly);
}

// ------------------------------------------------------------------------------------------------
// Grenade
// ------------------------------------------------------------------------------------------------

ASpiteGrenade_AF::ASpiteGrenade_AF()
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

void ASpiteGrenade_AF::Configure(ACharacterBase_AF* InSpite, const FVector& Velocity, float InDamage, float InRadius, int32 InBonusTrick)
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

void ASpiteGrenade_AF::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Kumo = SpiteHelpers_AF::LoadSpiteModel(TEXT("SM_Kumo")))
	{
		Mesh->SetStaticMesh(Kumo);
	}
	if (HasAuthority())
	{
		Movement->OnProjectileBounce.AddDynamic(this, &ASpiteGrenade_AF::OnBounce);
		Collision->OnComponentBeginOverlap.AddDynamic(this, &ASpiteGrenade_AF::OnTouch);
	}
}

void ASpiteGrenade_AF::Tick(float DeltaSeconds)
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

void ASpiteGrenade_AF::OnBounce(const FHitResult& ImpactResult, const FVector& ImpactVelocity)
{
	// One bounce, then the second touch sets it off.
	if (++Bounces >= 2)
	{
		Explode();
	}
}

void ASpiteGrenade_AF::OnTouch(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	const ACharacterBase_AF* Other = Cast<ACharacterBase_AF>(OtherActor);
	if (Other && Spite.IsValid() && Spite->IsHostileTo(Other) && Other->IsAlive())
	{
		Explode();
	}
}

void ASpiteGrenade_AF::Explode()
{
	if (bExploded || !HasAuthority())
	{
		return;
	}
	bExploded = true;
	ACharacterBase_AF* Thrower = Spite.Get();
	if (Thrower)
	{
		// The blast and its disorientation: everyone in it is hurt and slowed for a moment.
		for (ACharacterBase_AF* Target : SpiteHelpers_AF::EnemiesAround(Thrower, GetActorLocation(), Radius))
		{
			ALancerLine_AF::DealHeroDamage(Thrower, Target, Damage, Damage * 1.2f);
			if (UAbilitySystemComponent_AF* TargetSystem = Target->GetELAbilitySystem())
			{
				TargetSystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateSlowed), 2.5f, true);
			}
		}
		if (BonusTrick >= 0)
		{
			SpiteRules_AF::ChaosBurst(Thrower, GetActorLocation(), Radius, 1.0f, BonusTrick);
		}
		else
		{
			const FTransform Transform(FRotator::ZeroRotator, GetActorLocation());
			if (ASpiteBurst_AF* Burst = GetWorld()->SpawnActorDeferred<ASpiteBurst_AF>(ASpiteBurst_AF::StaticClass(), Transform, Thrower))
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

ASpiteSpring_AF::ASpiteSpring_AF()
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

void ASpiteSpring_AF::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInterface* Material = BoxMesh->GetMaterial(0))
	{
		UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Material, this);
		Dynamic->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.55f, 0.15f, 0.5f));
		BoxMesh->SetMaterial(0, Dynamic);
	}
}

void ASpiteSpring_AF::Tick(float DeltaSeconds)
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
	if (Age >= ArmTime && !SpiteHelpers_AF::EnemiesAround(Spite.Get(), GetActorLocation(), Reach).IsEmpty())
	{
		Spring(1.0f);
	}
}

void ASpiteSpring_AF::Spring(float Strength)
{
	ACharacterBase_AF* Setter = Spite.Get();
	if (!HasAuthority() || bSprung || !Setter)
	{
		return;
	}
	bSprung = true;
	bool bCaught = false;
	for (ACharacterBase_AF* Target : SpiteHelpers_AF::EnemiesAround(Setter, GetActorLocation(), Reach * 1.6f))
	{
		// Thrown up and stunned; a boss only flinches.
		const AEnemyCharacter_AF* Enemy = Cast<AEnemyCharacter_AF>(Target);
		ALancerLine_AF::DealHeroDamage(Setter, Target, 10.0f * Strength, 25.0f * Strength);
		if (!Enemy || !Enemy->IsBoss())
		{
			Target->LaunchCharacter(FVector(0.0f, 0.0f, 1500.0f), false, true);
			if (UAbilitySystemComponent_AF* TargetSystem = Target->GetELAbilitySystem())
			{
				TargetSystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateStunned), 1.5f, true);
			}
		}
		bCaught = true;
	}
	if (bCaught)
	{
		SpiteRules_AF::NotifyFooled(Setter, false);
	}
	const FTransform Transform(FRotator::ZeroRotator, GetActorLocation());
	if (ASpiteBurst_AF* Burst = GetWorld()->SpawnActorDeferred<ASpiteBurst_AF>(ASpiteBurst_AF::StaticClass(), Transform, Setter))
	{
		Burst->Color = FLinearColor(0.85f, 0.35f, 0.8f);
		Burst->Size = Reach * 1.6f;
		Burst->FinishSpawning(Transform);
	}
	Destroy();
}
