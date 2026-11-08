#include "Characters/ELEnemyCharacter.h"

#include "AI/ELEnemyAIController.h"
#include "AbilitySystem/Abilities/ELAbilityEnemyAttack.h"
#include "AbilitySystem/Attributes/ELCombatSet.h"
#include "AbilitySystem/Attributes/ELHealthSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterData.h"
#include "Characters/ELHeroCharacter.h"
#include "Characters/ELStatusEffectsComponent.h"
#include "Characters/ELVoxelAnimator.h"
#include "EngineUtils.h"
#include "Core/ELDebugSubsystem.h"
#include "Core/ELPlayerController.h"
#include "World/ELSignalLanes.h"
#include "World/ELTerraceField.h"
#include "World/ELTelegraphActor.h"
#include "World/ELDimensionGoal.h"
#include "World/ELObeliskShard.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "World/ELStatusZone.h"
#include "AbilitySystem/Effects/ELGameplayEffects.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Core/ELGameplayTags.h"
#include "Core/ELRunSubsystem.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace ELWeakPointVisuals
{
	/** Color of a marked weak point: the same aquamarine as Gwil's Focus, never red (red is reserved for enemy danger). */
	static const FLinearColor MarkedColor(0.25f, 1.0f, 0.75f);

	/** Color of a weak point seen only through the local hero's aim. */
	static const FLinearColor SightColor(0.1f, 0.5f, 0.38f);

	/** Minimum dot product between the weak point's outward direction and the direction back to the shooter. */
	static constexpr float FacingDot = -0.25f;
}

UAbilitySystemComponent* AELEnemyCharacter::GetAbilitySystemComponent() const
{
	return EnemyAbilitySystem;
}

AELEnemyCharacter::AELEnemyCharacter()
{
	Team = EELTeam::Enemies;
	BodyColor = FLinearColor(0.55f, 0.12f, 0.1f);

	EnemyAbilitySystem = CreateDefaultSubobject<UELAbilitySystemComponent>(TEXT("AbilitySystem"));
	EnemyAbilitySystem->SetIsReplicated(true);

	// Minimal: only tags and cues go to clients; enough for AI-controlled characters.
	EnemyAbilitySystem->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	EnemyHealthSet = CreateDefaultSubobject<UELHealthSet>(TEXT("HealthSet"));
	EnemyCombatSet = CreateDefaultSubobject<UELCombatSet>(TEXT("CombatSet"));

	AIControllerClass = AELEnemyAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	DefaultAttributes.MaxHealth = 55.0f;
	DefaultAttributes.MaxPosture = 40.0f;
	DefaultAttributes.MoveSpeed = 900.0f;

	FallbackAttack.Hit.Damage = 10.0f;
	FallbackAttack.Hit.PostureDamage = 15.0f;
	FallbackAttack.Hit.DamageType = ELGameplayTags::DamageTypeWeapon;

	FELAbilitySetAbility AttackEntry;
	AttackEntry.Ability = UELAbilityEnemyAttack::StaticClass();
	DefaultAbilities.Add(AttackEntry);

	GetCharacterMovement()->RotationRate = FRotator(0.0f, 400.0f, 0.0f);
	// A walking enemy never steps off a ledge by itself (the AI also turns away from edges, AELEnemyAIController::KeepOnGround);
	// blows, pulls and leaps still throw it over.
	GetCharacterMovement()->bCanWalkOffLedges = false;
	// A big enemy passing between the hero and the camera must not yank the camera into the hero's back (GDD 4.2).
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	// Movement keeps simulating without an AI controller (corpses fall, a charge or a launch still carries the body).
	GetCharacterMovement()->bRunPhysicsWithNoController = true;
	SetNetUpdateFrequency(60.0f);

	WeakPointMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeakPointMesh"));
	WeakPointMesh->SetupAttachment(GetCapsuleComponent());
	WeakPointMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeakPointMesh->SetCastShadow(false);
	WeakPointMesh->SetCanEverAffectNavigation(false);
	WeakPointMesh->SetVisibility(false);
	WeakPointMesh->SetRelativeLocation(FallbackWeakPoint.Offset);

	// Voxel model: stands on the bottom of the capsule; the T-pose model faces +Y, so it is turned to face the actor's forward.
	VoxelBody = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("VoxelBody"));
	VoxelBody->SetupAttachment(GetCapsuleComponent());
	VoxelBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VoxelBody->SetCanEverAffectNavigation(false);
	VoxelBody->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	VoxelBody->SetVisibility(false);
	VoxelAnimator = CreateDefaultSubobject<UELVoxelAnimator>(TEXT("VoxelAnimator"));

	// Landmark of a Guardian: a glowing pillar over the enemy, seen across the whole area. Hidden without a model.
	LandmarkMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LandmarkMesh"));
	LandmarkMesh->SetupAttachment(GetCapsuleComponent());
	LandmarkMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LandmarkMesh->SetCanEverAffectNavigation(false);
	LandmarkMesh->SetCastShadow(false);
	LandmarkMesh->SetVisibility(false);

	// The glow of the Guardian's heart lights its front: a colossus is readable even against the sun.
	HeartLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("HeartLight"));
	HeartLight->SetupAttachment(GetCapsuleComponent());
	HeartLight->SetMobility(EComponentMobility::Movable);
	HeartLight->SetCastShadows(false);
	HeartLight->SetLightColor(FLinearColor(1.0f, 0.86f, 0.6f));
	HeartLight->SetVisibility(false);

	// The signal lamp of the Mother Traffic Core: hidden unless the data has traffic signals.
	SignalLamp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SignalLamp"));
	SignalLamp->SetupAttachment(GetCapsuleComponent());
	SignalLamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SignalLamp->SetCanEverAffectNavigation(false);
	SignalLamp->SetCastShadow(false);
	SignalLamp->SetVisibility(false);
	SignalLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("SignalLight"));
	SignalLight->SetupAttachment(SignalLamp);
	SignalLight->SetMobility(EComponentMobility::Movable);
	SignalLight->SetCastShadows(false);
	SignalLight->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (SphereMesh.Succeeded())
	{
		WeakPointMesh->SetStaticMesh(SphereMesh.Object);
		SignalLamp->SetStaticMesh(SphereMesh.Object);
	}
	if (BasicMaterial.Succeeded())
	{
		WeakPointMesh->SetMaterial(0, BasicMaterial.Object);
		SignalLamp->SetMaterial(0, BasicMaterial.Object);
	}
}

AELEnemyCharacter* AELEnemyCharacter::FindAmberDomain(const AActor* Hero)
{
	if (!Hero || !Hero->GetWorld())
	{
		return nullptr;
	}
	for (TActorIterator<AELEnemyCharacter> It(Hero->GetWorld()); It; ++It)
	{
		if (It->HasAmberDomain() && It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), Hero->GetActorLocation()) <= It->GetAggroRange())
		{
			return *It;
		}
	}
	return nullptr;
}

bool AELEnemyCharacter::HasAmberDomain() const
{
	return EnemyData && EnemyData->bAmberDomain;
}

float AELEnemyCharacter::GetOverloadScale() const
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	return Phase ? Phase->OverloadScale : 1.0f;
}

float AELEnemyCharacter::GetResourceDrain() const
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	return Phase ? Phase->ResourceDrainPerSecond : 0.0f;
}

bool AELEnemyCharacter::HasCascade() const
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	return Phase && Phase->CascadeChargeTime > 0.0f;
}

void AELEnemyCharacter::SetCascadeCharge(float Charge)
{
	if (HasAuthority() && !bCascadeFiring)
	{
		CascadeCharge = FMath::Clamp(Charge, 0.0f, 100.0f);
	}
}

void AELEnemyCharacter::UpdateAmberDomain(float DeltaSeconds)
{
	if (!HasAuthority() || !HasAmberDomain())
	{
		return;
	}

	// The domain: every living hero inside the aggro range lives under the law of the Amber Chain.
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> Inside;
	if (IsAlive())
	{
		for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
		{
			UAbilitySystemComponent* HeroAbilitySystem = It->GetAbilitySystemComponent();
			if (HeroAbilitySystem && It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) <= GetAggroRange())
			{
				Inside.Add(HeroAbilitySystem);
			}
		}
	}
	SyncAuraTag(AmberDomained, Inside, ELGameplayTags::StateAmberDomain);

	// Amber Cascade: the charge rises (while heroes are in the domain); at 100 the warning is shown, then it strikes.
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	if (!IsAlive() || !Phase || Phase->CascadeChargeTime <= 0.0f || bCascadeFiring || Inside.Num() == 0 || HasGameplayTag(ELGameplayTags::StateStunned))
	{
		return;
	}
	CascadeCharge = FMath::Min(CascadeCharge + 100.0f / Phase->CascadeChargeTime * DeltaSeconds, 100.0f);
	if (CascadeCharge >= 100.0f)
	{
		bCascadeFiring = true;
		const FVector Feet = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		const FTransform Transform(FRotator::ZeroRotator, Feet);
		if (AELTelegraphActor* Telegraph = GetWorld()->SpawnActorDeferred<AELTelegraphActor>(AELTelegraphActor::StaticClass(), Transform, this))
		{
			Telegraph->Configure(EELTelegraphShape::Circle, GetAggroRange(), 0.0f, CascadeWarning);
			Telegraph->FinishSpawning(Transform);
			CascadeTelegraph = Telegraph;
		}
		GetWorldTimerManager().SetTimer(CascadeTimer, this, &AELEnemyCharacter::ReleaseCascade, CascadeWarning, false);
		Announce(FText::Format(NSLOCTEXT("Afterform", "CascadeWarning", "{0}: the Amber Cascade - dodge it, or break it with an Awakening!"), GetDisplayName()), 2.0f);
	}
}

void AELEnemyCharacter::ReleaseCascade()
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	if (Phase && IsAlive() && EnemyAbilitySystem)
	{
		for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
		{
			UAbilitySystemComponent* HeroAbilitySystem = It->GetAbilitySystemComponent();
			if (!HeroAbilitySystem || !It->IsAlive() || FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) > GetAggroRange())
			{
				continue;
			}
			// Unblockable: the amber runs through any guard; only a dodge at the right moment slips past it.
			FGameplayEffectContextHandle Context = EnemyAbilitySystem->MakeEffectContext();
			Context.AddOrigin(GetActorLocation());
			FGameplayEffectSpecHandle Spec = EnemyAbilitySystem->MakeOutgoingSpec(UELDamageEffect::StaticClass(), 1.0f, Context);
			if (Spec.IsValid())
			{
				Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataDamage, Phase->CascadeDamage);
				Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataPosture, 20.0f);
				Spec.Data->AddDynamicAssetTag(ELGameplayTags::DamageTypeUnblockable);
				EnemyAbilitySystem->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), HeroAbilitySystem);
			}
		}
	}
	CancelCascade();
}

void AELEnemyCharacter::CancelCascade()
{
	GetWorldTimerManager().ClearTimer(CascadeTimer);
	if (AActor* Telegraph = CascadeTelegraph.Get())
	{
		Telegraph->Destroy();
	}
	CascadeTelegraph.Reset();
	bCascadeFiring = false;
	CascadeCharge = 0.0f;
}

void AELEnemyCharacter::NotifyAwakeningInDomain(AELHeroCharacter* Hero)
{
	if (!HasAuthority() || !IsAlive() || !HasCascade() || !EnemyAbilitySystem)
	{
		return;
	}
	// The Awakening breaks the Amber Chain: the charge is gone and the heart is exposed for a moment.
	CancelCascade();
	FGameplayTagContainer AttackTags(ELGameplayTags::AbilityEnemyAttack);
	EnemyAbilitySystem->CancelAbilities(&AttackTags);
	EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateOpen), AwakeningExposeWindow, true);
	EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateStunned), AwakeningExposeWindow, true);
	EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateMarked), AwakeningExposeWindow, true);
	Announce(FText::Format(NSLOCTEXT("Afterform", "ChainBroken", "{0}'s Awakening breaks the Amber Chain!"), Hero ? Hero->GetDisplayName() : FText::GetEmpty()), 3.0f);
}

void AELEnemyCharacter::HandleDamageTaken(AActor* DamageInstigator, AActor* DamageCauser, const FGameplayEffectSpec* DamageSpec, float DamageMagnitude)
{
	Super::HandleDamageTaken(DamageInstigator, DamageCauser, DamageSpec, DamageMagnitude);
	// Pressure on the heart slows the cascade down (but cannot stop it once it strikes).
	if (HasAuthority() && HasCascade() && !bCascadeFiring)
	{
		CascadeCharge = FMath::Max(CascadeCharge - DamageMagnitude * CascadeChargePerDamage, 0.0f);
	}
}

bool AELEnemyCharacter::IsAttackAllowed(int32 Index) const
{
	const FELEnemyAttack& Attack = GetAttackAt(Index);
	// Obsidian Refractor: the side shot needs caught shots; Mirror Seed: the copy needs an ally to reflect.
	if (Attack.bRefracted && RefractCharges <= 0)
	{
		return false;
	}
	if (Attack.bCopyNearestAlly && !FindMirrorTarget(Attack.TriggerDistance))
	{
		return false;
	}
	// The Borrowed Executioner uses what it copied.
	if (Attack.RequiredCopy != EELCopyKind::None && Attack.RequiredCopy != CopiedKind)
	{
		return false;
	}
	return Attack.RequiredSignal == EELTrafficSignal::None || IsSignalLit(Attack.RequiredSignal);
}

int32 AELEnemyCharacter::GetAnchorEmpowerment() const
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	return Phase && Phase->bAnchorsEmpower ? AnchorsAlive : 0;
}

void AELEnemyCharacter::AddCollectedFace()
{
	if (!HasAuthority() || !IsAlive() || !EnemyAbilitySystem || CollectedFaces >= (EnemyData ? FMath::Max(EnemyData->MaxFaces, 1) : 5))
	{
		return;
	}
	++CollectedFaces;
	// Each face: blows 12% stronger, 4% more armour (at most 60%), back a part of its health.
	EnemyAbilitySystem->SetNumericAttributeBase(UELCombatSet::GetAttackPowerAttribute(), EnemyAbilitySystem->GetNumericAttributeBase(UELCombatSet::GetAttackPowerAttribute()) * 1.12f);
	EnemyAbilitySystem->SetNumericAttributeBase(UELCombatSet::GetDamageReductionAttribute(), FMath::Min(EnemyAbilitySystem->GetNumericAttributeBase(UELCombatSet::GetDamageReductionAttribute()) + 0.04f, 0.6f));
	EnemyAbilitySystem->SetNumericAttributeBase(UELHealthSet::GetHealthAttribute(), FMath::Min(GetHealth() + GetMaxHealth() * 0.15f, GetMaxHealth()));
}

void AELEnemyCharacter::NotifyCollectors(const AELEnemyCharacter* Fallen)
{
	// Faces come only from real fighters: not from anchors, projections or copies.
	if (!Fallen || !Fallen->GetEnemyData() || Fallen->IsDecoy() || Fallen->IsMirrorCopy() || Fallen->GetEnemyData()->StaticModel)
	{
		return;
	}
	for (TActorIterator<AELEnemyCharacter> It(Fallen->GetWorld()); It; ++It)
	{
		AELEnemyCharacter* Collector = *It;
		const UELEnemyData* Data = Collector->GetEnemyData();
		if (Collector != Fallen && Data && Data->CollectRange > 0.0f && Collector->IsAlive() && !Collector->IsDecoy() && Collector->GetTeam() == Fallen->GetTeam()
			&& FVector::Dist2D(Collector->GetActorLocation(), Fallen->GetActorLocation()) <= Data->CollectRange)
		{
			Collector->AddCollectedFace();
		}
	}
}

float AELEnemyCharacter::JudgeDuelHit(AELHeroCharacter* Source)
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	const bool bDuelist = EnemyData && EnemyData->bDuelist && !bDecoy;
	if (!Source || !HasAuthority() || !(bDuelist || (Phase && Phase->bPunishChaos)))
	{
		return 1.0f;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	AELPlayerController* PlayerController = Cast<AELPlayerController>(Source->GetController());
	float Scale = 1.0f;
	if (bDuelist)
	{
		if (!DuelOpponent.IsValid() || !DuelOpponent->IsAlive())
		{
			DuelOpponent = Source;
			if (PlayerController)
			{
				PlayerController->ClientShowMessage(FText::Format(NSLOCTEXT("Afterform", "DuelBegins", "{0} accepts your challenge: a fair duel - only you may strike it"), GetDisplayName()), 3.0f);
			}
		}
		else if (DuelOpponent.Get() != Source)
		{
			// Not your duel: the blow does little and the river makes you bleed for it.
			Scale = 0.3f;
			Source->GetStatusEffects()->AddBuildup(EELStatusEffect::Bleeding, 40.0f, this);
			if (PlayerController && Now - LastDuelMessage > 3.0f)
			{
				LastDuelMessage = Now;
				PlayerController->ClientShowMessage(FText::Format(NSLOCTEXT("Afterform", "DuelNotYours", "Not your duel: {0} answers only its opponent"), GetDisplayName()), 2.5f);
			}
		}
	}
	// Chaotic blows: more than five from one hero within 2 s.
	TArray<float>& Times = RecentHits.FindOrAdd(Source);
	Times.RemoveAll([Now](float Time) { return Now - Time > 2.0f; });
	Times.Add(Now);
	if (Times.Num() > 5)
	{
		Times.Reset();
		Source->GetStatusEffects()->AddBuildup(EELStatusEffect::Bleeding, 60.0f, this);
		if (PlayerController)
		{
			PlayerController->ClientShowMessage(NSLOCTEXT("Afterform", "ChaoticBlows", "Chaotic blows: the duel answers them with Bleeding"), 2.5f);
		}
	}
	return Scale;
}

void AELEnemyCharacter::NoteStolen(UAbilitySystemComponent* Hero, FActiveGameplayEffectHandle Handle)
{
	if (Hero && Handle.IsValid())
	{
		Stolen.Emplace(Hero, Handle);
	}
}

void AELEnemyCharacter::ReleaseStolen()
{
	for (const TPair<TWeakObjectPtr<UAbilitySystemComponent>, FActiveGameplayEffectHandle>& Loot : Stolen)
	{
		if (UAbilitySystemComponent* Hero = Loot.Key.Get())
		{
			Hero->RemoveActiveGameplayEffect(Loot.Value);
		}
	}
	Stolen.Reset();
}

void AELEnemyCharacter::CopyKind(EELCopyKind Kind, const AELHeroCharacter* From)
{
	if (!HasAuthority())
	{
		return;
	}
	CopiedKind = Kind;
	if (Kind == EELCopyKind::Guard && EnemyAbilitySystem)
	{
		EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateCopiedGuard), 5.0f, true);
	}
	Announce(FText::Format(NSLOCTEXT("Afterform", "CopiedAction", "{0} steals your {1}"), GetDisplayName(), ELCopy::GetName(Kind)), 2.5f);
}

void AELEnemyCharacter::UpdateCopy(float DeltaSeconds)
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	if (!HasAuthority() || !IsAlive() || bDecoy || !Phase || !Phase->bCopyHeroes)
	{
		if (HasAuthority() && CopiedKind != EELCopyKind::None && (!Phase || !Phase->bCopyHeroes))
		{
			CopiedKind = EELCopyKind::None;
		}
		return;
	}
	CopyTimer -= DeltaSeconds;
	if (CopyTimer > 0.0f)
	{
		return;
	}
	CopyTimer = Phase->CopyInterval;
	// The hero in range who acted last.
	const AELHeroCharacter* Latest = nullptr;
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) <= GetAggroRange()
			&& It->GetLastActionKind() != EELCopyKind::None && (!Latest || It->GetLastActionTime() > Latest->GetLastActionTime()))
		{
			Latest = *It;
		}
	}
	if (!Latest)
	{
		return;
	}
	EELCopyKind Kind = Latest->GetLastActionKind();
	if (!Phase->bCopyDefense && (Kind == EELCopyKind::Dash || Kind == EELCopyKind::Guard))
	{
		Kind = EELCopyKind::Strike;
	}
	CopyKind(Kind, Latest);
}

void AELEnemyCharacter::OpenForCleanInterval()
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	if (!Phase || !EnemyAbilitySystem)
	{
		return;
	}
	EnemyAbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateInvulnerable, 0, EGameplayTagReplicationState::TagOnly);
	EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateOpen), Phase->ExposeWindow, true);
	GetWorldTimerManager().SetTimer(VerdictTimer, this, &AELEnemyCharacter::CloseVerdict, Phase->ExposeWindow, false);
	Announce(FText::Format(NSLOCTEXT("Afterform", "CleanInterval", "Nobody was accused: {0} is open!"), GetDisplayName()), 3.0f);
}

int32 AELEnemyCharacter::GetShardCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AELObeliskShard>& Shard : Shards)
	{
		Count += Shard.IsValid() ? 1 : 0;
	}
	return Count;
}

void AELEnemyCharacter::ChargeAllShards()
{
	for (const TWeakObjectPtr<AELObeliskShard>& Shard : Shards)
	{
		if (AELObeliskShard* Valid = Shard.Get())
		{
			Valid->FillCharge();
		}
	}
}

void AELEnemyCharacter::SpawnShards(const FELBossPhase& Phase)
{
	DestroyShards();
	if (!HasAuthority() || Phase.ObeliskShards <= 0 || !EnemyAbilitySystem)
	{
		return;
	}
	const FVector Feet = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const float StartAngle = FMath::FRandRange(0.0f, 360.0f);
	for (int32 Index = 0; Index < Phase.ObeliskShards; ++Index)
	{
		const float Angle = FMath::DegreesToRadians(StartAngle + 360.0f * Index / Phase.ObeliskShards);
		const FVector Spot = Feet + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * FMath::Max(Phase.AnchorDistance, 1500.0f);
		const FTransform SpawnTransform(FRotator::ZeroRotator, Spot);
		AELObeliskShard* Shard = GetWorld()->SpawnActorDeferred<AELObeliskShard>(AELObeliskShard::StaticClass(), SpawnTransform, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Shard)
		{
			Shard->SetChargeTime(Phase.ShardChargeTime);
			Shard->FinishSpawning(SpawnTransform);
			Shards.Add(Shard);
		}
	}
	bShardsOpen = false;
	EnemyAbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateInvulnerable, 1, EGameplayTagReplicationState::TagOnly);
	Announce(NSLOCTEXT("Afterform", "ShardsRise", "The shards of the Obelisk rise: hold them all and the Heart will open"), 3.5f);
}

void AELEnemyCharacter::UpdateShards()
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	if (!HasAuthority() || !IsAlive() || bShardsOpen || !Phase || Phase->ObeliskShards <= 0 || Shards.Num() == 0 || !EnemyAbilitySystem)
	{
		return;
	}
	for (const TWeakObjectPtr<AELObeliskShard>& Shard : Shards)
	{
		if (!Shard.IsValid() || !Shard->IsCharged())
		{
			return;
		}
	}
	bShardsOpen = true;
	EnemyAbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateInvulnerable, 0, EGameplayTagReplicationState::TagOnly);
	EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateOpen), Phase->ExposeWindow, true);
	GetWorldTimerManager().SetTimer(ShardTimer, this, &AELEnemyCharacter::ResetShards, Phase->ExposeWindow, false);
	Announce(FText::Format(NSLOCTEXT("Afterform", "ShardsOpen", "The Obelisk answers: {0} is exposed!"), GetDisplayName()), 3.0f);
}

void AELEnemyCharacter::ResetShards()
{
	bShardsOpen = false;
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	for (const TWeakObjectPtr<AELObeliskShard>& Shard : Shards)
	{
		if (AELObeliskShard* Valid = Shard.Get())
		{
			Valid->ResetCharge();
			Valid->SetChargeTime(Phase ? Phase->ShardChargeTime : 6.0f);
		}
	}
	if (IsAlive() && EnemyAbilitySystem && Phase && Phase->ObeliskShards > 0)
	{
		EnemyAbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateInvulnerable, 1, EGameplayTagReplicationState::TagOnly);
	}
}

void AELEnemyCharacter::DestroyShards()
{
	for (const TWeakObjectPtr<AELObeliskShard>& Shard : Shards)
	{
		if (AELObeliskShard* Valid = Shard.Get())
		{
			Valid->Destroy();
		}
	}
	Shards.Reset();
	bShardsOpen = false;
	GetWorldTimerManager().ClearTimer(ShardTimer);
}

void AELEnemyCharacter::ApplyPortalEmpowerment()
{
	const UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	if (!HasAuthority() || !Run || Run->GetDimensionPortalType() != EELPortalType::Elite || !EnemyData || !EnemyData->BodyModel
		|| IsBoss() || bDecoy || bMirrorCopy || !EnemyAbilitySystem)
	{
		return;
	}
	// The enemies of an Elite portal: half again the health, blows 25% stronger (State.Empowered, in the damage).
	const float Health = GetMaxHealth() * 1.5f;
	EnemyAbilitySystem->SetNumericAttributeBase(UELHealthSet::GetMaxHealthAttribute(), Health);
	EnemyAbilitySystem->SetNumericAttributeBase(UELHealthSet::GetHealthAttribute(), Health);
	EnemyAbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateEmpowered, 1, EGameplayTagReplicationState::TagOnly);
}

void AELEnemyCharacter::SetMirrorCopy(float HealthScale, float DamageScale)
{
	bMirrorCopy = true;
	MirrorHealthScale = HealthScale;
	MirrorDamageScale = DamageScale;
}

AELEnemyCharacter* AELEnemyCharacter::FindMirrorTarget(float Range) const
{
	AELEnemyCharacter* Best = nullptr;
	float BestDistance = Range;
	for (TActorIterator<AELEnemyCharacter> It(GetWorld()); It; ++It)
	{
		AELEnemyCharacter* Ally = *It;
		if (Ally == this || !Ally->IsAlive() || Ally->IsActorBeingDestroyed() || Ally->IsDecoy() || Ally->IsMirrorCopy() || Ally->IsBoss()
			|| Ally->IsStationary() || !Ally->GetEnemyData() || Ally->GetEnemyData() == EnemyData || Ally->GetTeam() != GetTeam())
		{
			continue;
		}
		// Another Mirror Seed is not copied (no chains of reflections).
		const bool bSeed = Ally->GetEnemyData()->Attack.bCopyNearestAlly
			|| Ally->GetEnemyData()->ExtraAttacks.ContainsByPredicate([](const FELEnemyAttack& Extra) { return Extra.bCopyNearestAlly; });
		const float Distance = FVector::Dist2D(Ally->GetActorLocation(), GetActorLocation());
		if (!bSeed && Distance <= BestDistance)
		{
			Best = Ally;
			BestDistance = Distance;
		}
	}
	return Best;
}

bool AELEnemyCharacter::TryRefract(const FVector& ShotDirection)
{
	if (!HasAuthority() || !EnemyData || EnemyData->RefractArc <= 0.0f || !IsAlive() || HasGameplayTag(ELGameplayTags::StateOpen)
		|| HasGameplayTag(ELGameplayTags::StateStunned) || RefractCharges >= EnemyData->MaxRefractCharges)
	{
		return false;
	}
	// The shot must come at the shield: from inside the front arc (a shot from the flank or the back gets through).
	const FVector ToShooter = -ShotDirection.GetSafeNormal2D();
	const float FacingDot = FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(), ToShooter);
	if (FacingDot < FMath::Cos(FMath::DegreesToRadians(EnemyData->RefractArc * 0.5f)))
	{
		return false;
	}
	++RefractCharges;
	return true;
}

int32 AELEnemyCharacter::ConsumeRefractCharges()
{
	const int32 Spent = RefractCharges;
	RefractCharges = 0;
	return Spent;
}

void AELEnemyCharacter::UpdateDecoys(float DeltaSeconds)
{
	if (!HasAuthority() || !EnemyData || EnemyData->DecoyInterval <= 0.0f || bDecoy || !IsAlive() || !GetCombatTarget())
	{
		DecoyTimer = 0.0f;
		return;
	}
	DecoyTimer += DeltaSeconds;
	if (DecoyTimer < EnemyData->DecoyInterval || HasGameplayTag(ELGameplayTags::StateAttacking))
	{
		return;
	}
	DecoyTimer = 0.0f;

	// The false silhouette stays where the Walker stood; the Walker itself zigzags on (GDD 15.9: "leaves a false silhouette").
	const FTransform SpawnTransform(GetActorRotation(), GetActorLocation());
	AELEnemyCharacter* Decoy = GetWorld()->SpawnActorDeferred<AELEnemyCharacter>(GetClass(), SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Decoy)
	{
		return;
	}
	Decoy->SetEnemyData(EnemyData);
	Decoy->SetDecoy();
	Decoy->FinishSpawning(SpawnTransform);
	Decoy->SetLifeSpan(EnemyData->DecoyLifetime);
	Decoy->SetCombatTarget(GetCombatTarget());

	Decoys.RemoveAll([](const TWeakObjectPtr<AELEnemyCharacter>& Old) { return !Old.IsValid() || !Old->IsAlive(); });
	Decoys.Add(Decoy);
	while (Decoys.Num() > FMath::Max(EnemyData->MaxDecoys, 1))
	{
		if (AELEnemyCharacter* Oldest = Decoys[0].Get())
		{
			Oldest->Destroy();
		}
		Decoys.RemoveAt(0);
	}
}

void AELEnemyCharacter::UpdateDecoyFlicker()
{
	if (!bDecoy)
	{
		return;
	}
	// A mirage is never steady: the body blinks out for a moment twice a second (the real Walker never does).
	// Projections that look real (Perspective Decomposition) hold still: only their missing shadow gives them away.
	const float Phase = FMath::Fmod(GetWorld()->GetTimeSeconds() * 2.0f + GetUniqueID() * 0.37f, 1.0f);
	const bool bVisible = !IsAlive() || bDecoyLooksReal || Phase > 0.18f;
	if (HasVoxelModel())
	{
		VoxelBody->SetVisibility(bVisible);
	}
	else
	{
		BodyMesh->SetVisibility(bVisible);
	}
}

bool AELEnemyCharacter::DoesPhaseExposeOnSignal() const
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	return Phase && Phase->SignalsAtOnce > 0 && Phase->bSignalExposes;
}

void AELEnemyCharacter::SetupPhaseSignals(const FELBossPhase& Phase)
{
	if (!HasAuthority() || bDecoy)
	{
		return;
	}

	// The terrace field (Architect of False Steps): laid on the ground near the boss once, a new phase changes its mode.
	if (Phase.TerraceMode != EELTerraceMode::None)
	{
		if (!GetTerraceField())
		{
			const FVector Feet = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
			FVector FieldCenter = Feet + Phase.TerraceFieldOffset;
			FHitResult Ground;
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(ELTerraceGround), false, this);
			if (GetWorld()->LineTraceSingleByObjectType(Ground, FieldCenter + FVector(0.0f, 0.0f, 1500.0f), FieldCenter - FVector(0.0f, 0.0f, 3000.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
			{
				FieldCenter.Z = Ground.ImpactPoint.Z;
			}
			FActorSpawnParameters Parameters;
			Parameters.Owner = this;
			TerraceField = GetWorld()->SpawnActor<AELTerraceField>(AELTerraceField::StaticClass(), FTransform(FRotator::ZeroRotator, FieldCenter), Parameters);
		}
		if (AELTerraceField* Field = GetTerraceField())
		{
			Field->Configure(Phase);
		}
		if (Phase.TerraceMode == EELTerraceMode::TruePath && EnemyAbilitySystem)
		{
			// True Path: sealed until a hero reads the stable line to its end.
			EnemyAbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateInvulnerable, 1, EGameplayTagReplicationState::TagOnly);
		}
	}
	else if (AELTerraceField* Field = GetTerraceField())
	{
		Field->Destroy();
		TerraceField = nullptr;
	}

	// Projections (Saint Parallax): the ring of false silhouettes of this phase.
	SetupProjections(Phase);

	// Signal lanes (Conductor): the field lies near the boss, in world axes; a new phase only changes its rules.
	if (Phase.bSignalLanes)
	{
		if (!SignalLanes.IsValid())
		{
			// Laid on the ground under the field's center (the boss may still be dropping from its spawn height).
			const FVector Feet = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
			FVector FieldCenter = Feet + Phase.LaneFieldOffset;
			FHitResult Ground;
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(ELLaneGround), false, this);
			if (GetWorld()->LineTraceSingleByObjectType(Ground, FieldCenter + FVector(0.0f, 0.0f, 1500.0f), FieldCenter - FVector(0.0f, 0.0f, 3000.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
			{
				FieldCenter.Z = Ground.ImpactPoint.Z;
			}
			const FTransform FieldTransform(FRotator::ZeroRotator, FieldCenter);
			SignalLanes = GetWorld()->SpawnActor<AELSignalLanes>(AELSignalLanes::StaticClass(), FieldTransform);
		}
		if (AELSignalLanes* Lanes = SignalLanes.Get())
		{
			Lanes->Configure(Phase);
		}
	}
	else if (AELSignalLanes* Lanes = SignalLanes.Get())
	{
		Lanes->Destroy();
		SignalLanes.Reset();
	}

	// Traffic signals (Mother Traffic Core): a new order starts with the phase.
	GetWorldTimerManager().ClearTimer(SignalExposeTimer);
	ActiveSignals = 0;
	SignalStep = 0;
	LastSignal = EELTrafficSignal::None;
	if (Phase.SignalsAtOnce > 0)
	{
		if (Phase.bSignalExposes && EnemyAbilitySystem)
		{
			// Network Overload: the core is sealed; only a clean signal opens it.
			EnemyAbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateInvulnerable, 1, EGameplayTagReplicationState::TagOnly);
		}
		AdvanceSignal();
	}
}

void AELEnemyCharacter::AdvanceSignal()
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	if (!HasAuthority() || !Phase || Phase->SignalsAtOnce <= 0 || !IsAlive())
	{
		return;
	}

	// Network Overload: judge the signal that ends. Green is clean only if its dash enemies were destroyed.
	if (Phase->bSignalExposes && ActiveSignals != 0)
	{
		if (IsSignalLit(EELTrafficSignal::Green))
		{
			for (const TWeakObjectPtr<AELEnemyCharacter>& Summon : Summons)
			{
				bSignalViolated |= Summon.IsValid() && Summon->IsAlive();
			}
		}
		if (!bSignalViolated)
		{
			ExposeOnSignal();
		}
	}

	// The next signal: in order (Learning the Signals), in pairs (Intersection) or at random, never twice (Overload).
	static const EELTrafficSignal Order[] = { EELTrafficSignal::Red, EELTrafficSignal::Yellow, EELTrafficSignal::Green };
	uint8 Next = 0;
	if (Phase->bSignalExposes)
	{
		EELTrafficSignal Pick = Order[FMath::RandRange(0, 2)];
		while (Pick == LastSignal)
		{
			Pick = Order[FMath::RandRange(0, 2)];
		}
		LastSignal = Pick;
		Next = ELSignalBit(Pick);
	}
	else if (Phase->SignalsAtOnce >= 2)
	{
		Next = ELSignalBit(Order[SignalStep % 3]) | ELSignalBit(Order[(SignalStep + 1) % 3]);
	}
	else
	{
		Next = ELSignalBit(Order[SignalStep % 3]);
	}
	++SignalStep;
	ActiveSignals = Next;
	bSignalViolated = false;
	SignalTimer = Phase->SignalDuration;
	RedPenaltyTimer = 0.0f;

	// Every signal is announced in words too (GDD 14.21: rules are announced, never hidden).
	TArray<FString> Parts;
	if (IsSignalLit(EELTrafficSignal::Red))
	{
		Parts.Add(NSLOCTEXT("Afterform", "SignalRedText", "RED - walk, do not run").ToString());
	}
	if (IsSignalLit(EELTrafficSignal::Yellow))
	{
		Parts.Add(NSLOCTEXT("Afterform", "SignalYellowText", "YELLOW - targeting lines").ToString());
	}
	if (IsSignalLit(EELTrafficSignal::Green))
	{
		Parts.Add(NSLOCTEXT("Afterform", "SignalGreenText", "GREEN - speed and dash enemies").ToString());
	}
	// Only the heroes near the core hear it (the rest of the city is not under its signals).
	const FText Message = FText::FromString(FString::Join(Parts, TEXT("  +  ")));
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		AELPlayerController* PlayerController = Cast<AELPlayerController>(It->Get());
		const APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
		if (Pawn && FVector::Dist2D(Pawn->GetActorLocation(), GetActorLocation()) <= GetAggroRange() * 1.3f)
		{
			PlayerController->ClientShowMessage(Message, 2.5f);
		}
	}
}

void AELEnemyCharacter::UpdateTrafficSignals(float DeltaSeconds)
{
	if (!HasAuthority())
	{
		return;
	}
	if (ActiveSignals == 0 || !IsAlive())
	{
		if (GreenWaved.Num() > 0)
		{
			SyncAuraTag(GreenWaved, TArray<TWeakObjectPtr<UAbilitySystemComponent>>(), ELGameplayTags::StateGreenWave);
		}
		return;
	}

	SignalTimer -= DeltaSeconds;
	if (SignalTimer <= 0.0f)
	{
		AdvanceSignal();
	}

	// Red: movement is dangerous - a hero that runs, sprints or dashes is struck by the signal (twice a second).
	RedPenaltyTimer += DeltaSeconds;
	const bool bPenaltyTick = RedPenaltyTimer >= 0.5f;
	if (bPenaltyTick)
	{
		RedPenaltyTimer = 0.0f;
	}
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> Hasted;
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		AELHeroCharacter* Hero = *It;
		UELAbilitySystemComponent* HeroAbilitySystem = Hero->GetELAbilitySystem();
		if (!HeroAbilitySystem || !Hero->IsAlive() || FVector::Dist2D(Hero->GetActorLocation(), GetActorLocation()) > GetAggroRange())
		{
			continue;
		}
		if (IsSignalLit(EELTrafficSignal::Green))
		{
			Hasted.Add(HeroAbilitySystem);
		}
		if (bPenaltyTick && IsSignalLit(EELTrafficSignal::Red) && Hero->IsRunningUnderSignal() && !Hero->HasGameplayTag(ELGameplayTags::StateInvulnerable))
		{
			FGameplayEffectSpecHandle Spec = HeroAbilitySystem->MakeOutgoingSpec(UELDamageEffect::StaticClass(), 1.0f, HeroAbilitySystem->MakeEffectContext());
			if (Spec.IsValid())
			{
				Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataDamage, RedLightDamage);
				Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataPosture, 0.0f);
				Spec.Data->AddDynamicAssetTag(ELGameplayTags::DamageTypeUnblockable);
				HeroAbilitySystem->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
			}
			if (Hero->GetStatusEffects())
			{
				Hero->GetStatusEffects()->AddBuildup(EELStatusEffect::Shock, RedLightShock, this);
			}
			NotifySignalViolation();
		}
	}
	SyncAuraTag(GreenWaved, Hasted, ELGameplayTags::StateGreenWave);
}

void AELEnemyCharacter::ExposeOnSignal()
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	if (!Phase || !EnemyAbilitySystem)
	{
		return;
	}
	// A clean signal (Network Overload): the core segments open for a while.
	EnemyAbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateInvulnerable, 0, EGameplayTagReplicationState::TagOnly);
	FGameplayTagContainer AttackTags(ELGameplayTags::AbilityEnemyAttack);
	EnemyAbilitySystem->CancelAbilities(&AttackTags);
	EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateOpen), Phase->ExposeWindow, true);
	EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateStunned), Phase->ExposeWindow, true);
	EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateMarked), Phase->ExposeWindow, true);
	GetWorldTimerManager().SetTimer(SignalExposeTimer, this, &AELEnemyCharacter::EndSignalExposure, Phase->ExposeWindow, false);
	Announce(FText::Format(NSLOCTEXT("Afterform", "SignalExposed", "A clean signal: {0}'s core is exposed!"), GetDisplayName()), 3.0f);
}

void AELEnemyCharacter::EndSignalExposure()
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	const bool bTruePath = Phase && Phase->TerraceMode == EELTerraceMode::TruePath;
	if (IsAlive() && (DoesPhaseExposeOnSignal() || bTruePath) && EnemyAbilitySystem)
	{
		EnemyAbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateInvulnerable, 1, EGameplayTagReplicationState::TagOnly);
	}
}

void AELEnemyCharacter::ExposeOnTruePath()
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	if (!HasAuthority() || !Phase || Phase->TerraceMode != EELTerraceMode::TruePath || !EnemyAbilitySystem || !IsAlive()
		|| HasGameplayTag(ELGameplayTags::StateOpen))
	{
		return;
	}
	// True Path (GDD 15.9: vulnerability opens after the player correctly reads the stable line).
	EnemyAbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateInvulnerable, 0, EGameplayTagReplicationState::TagOnly);
	FGameplayTagContainer AttackTags(ELGameplayTags::AbilityEnemyAttack);
	EnemyAbilitySystem->CancelAbilities(&AttackTags);
	EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateOpen), Phase->ExposeWindow, true);
	EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateStunned), Phase->ExposeWindow, true);
	EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateMarked), Phase->ExposeWindow, true);
	GetWorldTimerManager().SetTimer(SignalExposeTimer, this, &AELEnemyCharacter::EndSignalExposure, Phase->ExposeWindow, false);
	Announce(FText::Format(NSLOCTEXT("Afterform", "TruePathExposed", "The true path is read: {0} is exposed!"), GetDisplayName()), 3.0f);
}

void AELEnemyCharacter::SetProjection(float DamageScale, bool bLooksReal)
{
	bDecoy = true;
	DecoyDamageScale = DamageScale;
	bDecoyLooksReal = bLooksReal;
	RefreshBodyColor();
}

TArray<AELEnemyCharacter*> AELEnemyCharacter::GetProjections() const
{
	TArray<AELEnemyCharacter*> Result;
	for (const TWeakObjectPtr<AELEnemyCharacter>& Projection : Projections)
	{
		if (Projection.IsValid() && Projection->IsAlive() && !Projection->IsActorBeingDestroyed())
		{
			Result.Add(Projection.Get());
		}
	}
	return Result;
}

void AELEnemyCharacter::SetupProjections(const FELBossPhase& Phase)
{
	Projections.RemoveAll([](const TWeakObjectPtr<AELEnemyCharacter>& Old) { return !Old.IsValid() || !Old->IsAlive() || Old->IsActorBeingDestroyed(); });
	while (Projections.Num() > Phase.Projections)
	{
		if (AELEnemyCharacter* Extra = Projections.Last().Get())
		{
			Extra->Destroy();
		}
		Projections.Pop();
	}
	for (const TWeakObjectPtr<AELEnemyCharacter>& Projection : Projections)
	{
		Projection->SetProjection(Phase.ProjectionDamageScale, Phase.bProjectionsLookReal);
	}
	GetWorldTimerManager().ClearTimer(ShuffleTimer);
	if (Phase.Projections <= 0)
	{
		return;
	}
	ShuffleProjections();
	if (Phase.ProjectionShuffleInterval > 0.0f)
	{
		GetWorldTimerManager().SetTimer(ShuffleTimer, this, &AELEnemyCharacter::ShuffleProjections, Phase.ProjectionShuffleInterval, true);
	}
}

void AELEnemyCharacter::ShuffleProjections()
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	if (!HasAuthority() || !Phase || Phase->Projections <= 0 || !IsAlive())
	{
		return;
	}
	// Never in the middle of a strike: the warnings must stay where they were shown. Not while the fight is frozen.
	if (HasGameplayTag(ELGameplayTags::StateAttacking) || HasGameplayTag(ELGameplayTags::StateOpen) || UELDebugSubsystem::AreEnemiesFrozen(this))
	{
		return;
	}

	// Broken projections come back: the ring is full again.
	Projections.RemoveAll([](const TWeakObjectPtr<AELEnemyCharacter>& Old) { return !Old.IsValid() || !Old->IsAlive() || Old->IsActorBeingDestroyed(); });
	while (Projections.Num() < Phase->Projections)
	{
		const FTransform SpawnTransform(GetActorRotation(), GetActorLocation() + FVector(0.0f, 0.0f, 200.0f));
		AELEnemyCharacter* Projection = GetWorld()->SpawnActorDeferred<AELEnemyCharacter>(GetClass(), SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Projection)
		{
			break;
		}
		// A projection has no mind of its own: the real boss starts its attacks.
		Projection->AutoPossessAI = EAutoPossessAI::Disabled;
		Projection->SetEnemyData(EnemyData);
		Projection->SetProjection(Phase->ProjectionDamageScale, Phase->bProjectionsLookReal);
		Projection->FinishSpawning(SpawnTransform);
		Projections.Add(Projection);
	}

	// The boss and its projections take the slots of the ring in a new order (the parallax shifts).
	TArray<AELEnemyCharacter*> Bodies = GetProjections();
	const int32 SlotCount = Bodies.Num() + 1;
	const float StartAngle = FMath::FRandRange(0.0f, 360.0f);
	auto SlotSpot = [this, Phase, StartAngle, SlotCount](int32 Index)
	{
		const float Angle = FMath::DegreesToRadians(StartAngle + 360.0f * Index / SlotCount);
		return HomeLocation + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * Phase->ProjectionRingRadius;
	};
	// The real boss always really moves: it takes a random slot well away from where it stands now.
	TArray<int32> FarSlots;
	for (int32 Index = 0; Index < SlotCount; ++Index)
	{
		if (FVector::Dist2D(SlotSpot(Index), GetActorLocation()) > Phase->ProjectionRingRadius * 0.7f)
		{
			FarSlots.Add(Index);
		}
	}
	Bodies.Insert(this, FarSlots.Num() > 0 ? FarSlots[FMath::RandRange(0, FarSlots.Num() - 1)] : FMath::RandRange(0, SlotCount - 1));
	for (int32 Index = 0; Index < Bodies.Num(); ++Index)
	{
		const FVector Spot = SlotSpot(Index);
		AELEnemyCharacter* Body = Bodies[Index];
		const FVector Location = Spot + FVector(0.0f, 0.0f, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 20.0f);
		Body->SetActorLocationAndRotation(Location, (HomeLocation - Spot).Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
		Body->GetCharacterMovement()->StopMovementImmediately();
	}
}

void AELEnemyCharacter::MirrorAttack(int32 AttackIndex)
{
	// Every attack of the real boss is shown again by each projection, from its own place, at the same target.
	for (AELEnemyCharacter* Projection : GetProjections())
	{
		Projection->CurrentPhase = CurrentPhase;
		Projection->SetCombatTarget(GetCombatTarget());
		if (const AActor* Target = GetCombatTarget())
		{
			Projection->FaceLocation(Target->GetActorLocation());
		}
		Projection->TryStartAttack(AttackIndex);
	}
}

void AELEnemyCharacter::UpdateSignalLamp()
{
	if (!SignalLamp || !SignalLamp->IsVisible() || !SignalLampMaterial)
	{
		return;
	}
	// The lit signals take turns every half second; a dead or silent core is dark.
	TArray<FLinearColor> Colors;
	if (IsAlive())
	{
		if (IsSignalLit(EELTrafficSignal::Red))
		{
			Colors.Add(FLinearColor(1.0f, 0.08f, 0.05f));
		}
		if (IsSignalLit(EELTrafficSignal::Yellow))
		{
			Colors.Add(FLinearColor(1.0f, 0.75f, 0.1f));
		}
		if (IsSignalLit(EELTrafficSignal::Green))
		{
			Colors.Add(FLinearColor(0.2f, 1.0f, 0.35f));
		}
	}
	const int32 Turn = Colors.Num() > 0 ? FMath::FloorToInt(GetWorld()->GetTimeSeconds() * 2.0f) % Colors.Num() : 0;
	const FLinearColor Color = Colors.Num() > 0 ? Colors[Turn] : FLinearColor(0.04f, 0.04f, 0.05f);
	SignalLampMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	SignalLight->SetLightColor(Color);
	SignalLight->SetVisibility(Colors.Num() > 0);
}

const FELWeakPoint& AELEnemyCharacter::GetWeakPoint() const
{
	const FELWeakPoint& Usual = EnemyData ? EnemyData->WeakPoint : FallbackWeakPoint;
	// Lens Without a Centre: the pupil wanders between the spots of the phase.
	if (WeakPointSpot > 0)
	{
		const FELBossPhase* Phase = GetPhase(CurrentPhase);
		if (Phase && Phase->WeakPointSpots.IsValidIndex(WeakPointSpot - 1))
		{
			MovedWeakPoint = Usual;
			MovedWeakPoint.Offset = Phase->WeakPointSpots[WeakPointSpot - 1];
			return MovedWeakPoint;
		}
	}
	return Usual;
}

void AELEnemyCharacter::SetWeakPointSpot(uint8 Spot)
{
	WeakPointSpot = Spot;
	OnRepWeakPointSpot();
}

void AELEnemyCharacter::OnRepWeakPointSpot()
{
	if (WeakPointMesh)
	{
		WeakPointMesh->SetRelativeLocation(GetWeakPoint().Offset);
	}
}

void AELEnemyCharacter::UpdateWeakPointSpot(float DeltaSeconds)
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	if (!HasAuthority() || bDecoy || !IsAlive() || !Phase || Phase->WeakPointSpots.Num() == 0)
	{
		return;
	}
	WeakPointTimer -= DeltaSeconds;
	if (WeakPointTimer > 0.0f && WeakPointSpot > 0)
	{
		return;
	}
	WeakPointTimer = Phase->WeakPointShiftInterval;
	// A new spot, never the same one twice in a row.
	const int32 Count = Phase->WeakPointSpots.Num();
	int32 Next = FMath::RandRange(1, Count);
	if (Count > 1 && Next == WeakPointSpot)
	{
		Next = Next % Count + 1;
	}
	SetWeakPointSpot(uint8(Next));
}

uint8 AELEnemyCharacter::GetRulesAt(const UWorld* World, const FVector& Where)
{
	uint8 Rules = 0;
	if (!World)
	{
		return Rules;
	}
	for (TActorIterator<AELEnemyCharacter> It(World); It; ++It)
	{
		if (It->ActiveRules != 0 && It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), Where) <= It->GetAggroRange())
		{
			Rules |= It->ActiveRules;
		}
	}
	// An Unstable portal: one rule holds the whole dimension.
	for (TActorIterator<AELDimensionGoal> It(World); It; ++It)
	{
		Rules |= It->GetDimensionRules();
	}
	return Rules;
}

void AELEnemyCharacter::ForceRules(uint8 Rules)
{
	if (!HasAuthority())
	{
		return;
	}
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	ActiveRules = Rules;
	RuleTimer = Phase ? Phase->RuleInterval : 10.0f;
}

void AELEnemyCharacter::PickRules(const FELBossPhase& Phase)
{
	// A new set never repeats the whole old one, so the change is seen (a pool with None in it can rest between rules).
	const uint8 Previous = ActiveRules;
	for (int32 Try = 0; Try < 6; ++Try)
	{
		uint8 Picked = 0;
		TArray<EELAreaRule> Left = Phase.Rules;
		for (int32 Count = 0; Count < Phase.RulesAtOnce && Left.Num() > 0; ++Count)
		{
			const int32 Index = FMath::RandRange(0, Left.Num() - 1);
			Picked |= ELRules::Bit(Left[Index]);
			Left.RemoveAt(Index);
		}
		ActiveRules = Picked;
		if (Picked != Previous || Phase.Rules.Num() <= Phase.RulesAtOnce)
		{
			break;
		}
	}
	FString Names;
	for (const EELAreaRule Rule : ELRules::All())
	{
		if (ActiveRules & ELRules::Bit(Rule))
		{
			Names += (Names.IsEmpty() ? FString() : FString(TEXT(", "))) + ELRules::GetName(Rule).ToString();
		}
	}
	if (Names.IsEmpty())
	{
		Announce(FText::Format(NSLOCTEXT("Afterform", "RulesSilent", "{0}: the rules fall silent"), GetDisplayName()), 2.5f);
	}
	else
	{
		Announce(FText::Format(NSLOCTEXT("Afterform", "NewRules", "{0} rewrites the rules: {1}"), GetDisplayName(), FText::FromString(Names)), 3.0f);
	}
	// The Law That Never Existed takes a new shape with every new law.
	if (EnemyData && EnemyData->FormModels.Num() > 1)
	{
		FormIndex = uint8((FormIndex + 1) % EnemyData->FormModels.Num());
		ApplyForm();
	}
}

void AELEnemyCharacter::UpdateRules(float DeltaSeconds)
{
	if (!HasAuthority())
	{
		return;
	}
	const FELBossPhase* Phase = IsAlive() && !bDecoy ? GetPhase(CurrentPhase) : nullptr;
	const TArray<TWeakObjectPtr<UAbilitySystemComponent>> Nobody;
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> InRange;
	if (Phase)
	{
		for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
		{
			UAbilitySystemComponent* HeroAbilitySystem = It->GetAbilitySystemComponent();
			if (HeroAbilitySystem && It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) <= GetAggroRange())
			{
				InRange.Add(HeroAbilitySystem);
			}
		}
	}
	// Lens Without a Centre: no markers in its domain.
	SyncAuraTag(LensHeroes, Phase && Phase->bLensDomain ? InRange : Nobody, ELGameplayTags::StateRedacted);

	const bool bRules = Phase && Phase->RulesAtOnce > 0 && Phase->Rules.Num() > 0;
	if (!bRules)
	{
		ActiveRules = 0;
	}
	else if (InRange.Num() > 0)
	{
		// The rules turn only while heroes are near: an empty hall keeps its law.
		RuleTimer -= DeltaSeconds;
		if (RuleTimer <= 0.0f)
		{
			PickRules(*Phase);
			RuleTimer = Phase->RuleInterval;
		}
	}
	SyncAuraTag(GravityHeroes, (ActiveRules & ELRules::Bit(EELAreaRule::Gravity)) ? InRange : Nobody, ELGameplayTags::StateHeavyGravity);
	SyncAuraTag(HasteHeroes, (ActiveRules & ELRules::Bit(EELAreaRule::Haste)) ? InRange : Nobody, ELGameplayTags::StateHaste);
}

void AELEnemyCharacter::OnRepFormIndex()
{
	ApplyForm();
}

void AELEnemyCharacter::ApplyForm()
{
	if (EnemyData && EnemyData->FormModels.IsValidIndex(FormIndex) && EnemyData->FormModels[FormIndex])
	{
		BodyMesh->SetStaticMesh(EnemyData->FormModels[FormIndex]);
	}
}

void AELEnemyCharacter::UpdateRepair(float DeltaSeconds)
{
	if (!HasAuthority())
	{
		return;
	}
	if (!EnemyData || EnemyData->RepairAmount <= 0.0f || !IsAlive() || bDecoy)
	{
		RepairTarget = nullptr;
		return;
	}
	// The pylons repair their partner; the Engineer repairs the most hurt ally in range.
	AELEnemyCharacter* Target = nullptr;
	AELEnemyCharacter* Partner = GetLinkPartner();
	if (Partner)
	{
		Target = Partner->IsAlive() ? Partner : nullptr;
	}
	else
	{
		float Worst = 0.999f;
		for (TActorIterator<AELEnemyCharacter> It(GetWorld()); It; ++It)
		{
			AELEnemyCharacter* Ally = *It;
			if (Ally == this || !Ally->IsAlive() || Ally->IsDecoy() || Ally->GetTeam() != GetTeam() || Ally->GetMaxHealth() <= 0.0f
				|| FVector::Dist2D(Ally->GetActorLocation(), GetActorLocation()) > EnemyData->RepairRange)
			{
				continue;
			}
			const float Share = Ally->GetHealth() / Ally->GetMaxHealth();
			if (Share < Worst)
			{
				Worst = Share;
				Target = Ally;
			}
		}
	}
	RepairTarget = Target;
	if (!Target)
	{
		RepairTimer = EnemyData->RepairInterval;
		return;
	}
	RepairTimer -= DeltaSeconds;
	if (RepairTimer > 0.0f)
	{
		return;
	}
	RepairTimer = EnemyData->RepairInterval;

	// A hero standing in the beam turns the repair into a blow (GDD 15.9: its healing can be turned against it).
	const FVector From = GetActorLocation();
	const FVector To = Target->GetActorLocation();
	AELHeroCharacter* Breaker = nullptr;
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It && !Breaker; ++It)
	{
		if (!It->IsAlive())
		{
			continue;
		}
		const FVector Point = It->GetActorLocation();
		const FVector Span = (To - From) * FVector(1.0f, 1.0f, 0.0f);
		const float Length = Span.Size();
		if (Length < 1.0f)
		{
			continue;
		}
		const float Along = FVector::DotProduct((Point - From) * FVector(1.0f, 1.0f, 0.0f), Span / Length) / Length;
		const FVector Closest = From + (To - From) * Along;
		if (Along > 0.1f && Along < 0.9f && FVector::Dist2D(Point, Closest) <= 180.0f + It->GetSimpleCollisionRadius())
		{
			Breaker = *It;
		}
	}
	if (Breaker)
	{
		AELEnemyCharacter* Victim = Partner ? Target : this;
		UAbilitySystemComponent* HeroAbilitySystem = Breaker->GetAbilitySystemComponent();
		if (HeroAbilitySystem && Victim->GetAbilitySystemComponent())
		{
			FGameplayEffectContextHandle Context = HeroAbilitySystem->MakeEffectContext();
			Context.AddInstigator(Breaker, Breaker);
			FGameplayEffectSpecHandle Spec = HeroAbilitySystem->MakeOutgoingSpec(UELDamageEffect::StaticClass(), 1.0f, Context);
			if (Spec.IsValid())
			{
				Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataDamage, EnemyData->RepairAmount * 2.0f);
				Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataPosture, EnemyData->RepairAmount);
				Spec.Data->AddDynamicAssetTag(ELGameplayTags::DamageTypeUnblockable);
				HeroAbilitySystem->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), Victim->GetAbilitySystemComponent());
			}
		}
		if (AELPlayerController* PlayerController = Cast<AELPlayerController>(Breaker->GetController()))
		{
			PlayerController->ClientShowMessage(FText::Format(NSLOCTEXT("Afterform", "RepairTurned", "You stand in the repair beam: it strikes {0} instead"), Victim->GetDisplayName()), 2.0f);
		}
		return;
	}
	if (UAbilitySystemComponent* TargetAbilitySystem = Target->GetAbilitySystemComponent())
	{
		TargetAbilitySystem->SetNumericAttributeBase(UELHealthSet::GetHealthAttribute(), FMath::Min(Target->GetHealth() + EnemyData->RepairAmount, Target->GetMaxHealth()));
	}
}

int32 AELEnemyCharacter::GetSplitCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AELEnemyCharacter>& Copy : Splits)
	{
		Count += Copy.IsValid() && Copy->IsAlive() ? 1 : 0;
	}
	return Count;
}

void AELEnemyCharacter::UpdateSplit(float DeltaSeconds)
{
	if (!HasAuthority() || !EnemyData || EnemyData->SplitAfter <= 0.0f || !IsAlive() || bMirrorCopy || bDecoy)
	{
		return;
	}
	const float Health = GetHealth();
	UnhurtTime = LastHealthSeen >= 0.0f && Health < LastHealthSeen - 0.01f ? 0.0f : UnhurtTime + DeltaSeconds;
	LastHealthSeen = Health;
	// Only in a fight: a hero must be near.
	bool bFight = false;
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It && !bFight; ++It)
	{
		bFight = It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) <= GetAggroRange();
	}
	if (!bFight)
	{
		UnhurtTime = 0.0f;
		return;
	}
	if (UnhurtTime < EnemyData->SplitAfter || GetSplitCount() >= EnemyData->MaxSplits)
	{
		return;
	}
	UnhurtTime = 0.0f;
	// The copy appears beside it: weaker, with half the health and half the damage.
	const FVector Side = FVector::CrossProduct(FVector::UpVector, GetActorForwardVector()) * (FMath::RandBool() ? 1.0f : -1.0f);
	const FTransform SpawnTransform(GetActorRotation(), GetActorLocation() + Side * (GetSimpleCollisionRadius() * 2.0f + 200.0f) + FVector(0.0f, 0.0f, 100.0f));
	AELEnemyCharacter* Copy = GetWorld()->SpawnActorDeferred<AELEnemyCharacter>(GetClass(), SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (Copy)
	{
		Copy->SetEnemyData(EnemyData);
		Copy->SetMirrorCopy(0.5f, 0.5f);
		Copy->FinishSpawning(SpawnTransform);
		Copy->SetCombatTarget(GetCombatTarget());
		Splits.Add(Copy);
	}
}

void AELEnemyCharacter::LashHeroesNear(const FVector& Where, float Radius, float Damage, const FText& Message)
{
	if (!EnemyAbilitySystem)
	{
		return;
	}
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		UAbilitySystemComponent* HeroAbilitySystem = It->GetAbilitySystemComponent();
		if (!HeroAbilitySystem || !It->IsAlive() || FVector::Dist2D(It->GetActorLocation(), Where) > Radius)
		{
			continue;
		}
		FGameplayEffectContextHandle Context = EnemyAbilitySystem->MakeEffectContext();
		Context.AddOrigin(Where);
		FGameplayEffectSpecHandle Spec = EnemyAbilitySystem->MakeOutgoingSpec(UELDamageEffect::StaticClass(), 1.0f, Context);
		if (Spec.IsValid())
		{
			Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataDamage, Damage);
			Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataPosture, 10.0f);
			Spec.Data->AddDynamicAssetTag(ELGameplayTags::DamageTypeUnblockable);
			EnemyAbilitySystem->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), HeroAbilitySystem);
		}
		if (AELPlayerController* PlayerController = Cast<AELPlayerController>(It->GetController()))
		{
			PlayerController->ClientShowMessage(Message, 3.0f);
		}
	}
}

FVector AELEnemyCharacter::GetWeakPointLocation() const
{
	return GetActorTransform().TransformPosition(GetWeakPoint().Offset);
}

float AELEnemyCharacter::GetWeakPointRadius() const
{
	return GetWeakPoint().Radius * (IsMarked() ? MarkedWeakPointScale : 1.0f);
}

bool AELEnemyCharacter::IsMarked() const
{
	return HasGameplayTag(ELGameplayTags::StateMarked);
}

bool AELEnemyCharacter::IsWeakPointHit(const FVector& ShotPoint, const FVector& ShotDirection, float ShotRadius) const
{
	// Armored boss phase: the furnace weak point is closed until it overheats.
	if (IsWeakPointClosed())
	{
		return false;
	}
	const FVector Offset = GetWeakPoint().Offset;
	const FVector Outward = Offset.IsNearlyZero() ? FVector::UpVector : GetActorRotation().RotateVector(Offset).GetSafeNormal();
	return DoesShotPassThroughWeakPoint(GetWeakPointLocation(), Outward, GetWeakPointRadius(), ShotPoint, ShotDirection, ShotRadius);
}

bool AELEnemyCharacter::DoesShotPassThroughWeakPoint(const FVector& WeakPointCenter, const FVector& Outward, float WeakPointRadius,
	const FVector& ShotPoint, const FVector& ShotDirection, float ShotRadius)
{
	const FVector Direction = ShotDirection.GetSafeNormal();
	if (Direction.IsNearlyZero())
	{
		return false;
	}

	// The weak point must look toward the shooter (roughly): no hitting a back weak point through the chest.
	if (FVector::DotProduct(Outward, -Direction) < ELWeakPointVisuals::FacingDot)
	{
		return false;
	}

	return FMath::PointDistToLine(WeakPointCenter, Direction, ShotPoint) <= WeakPointRadius + ShotRadius;
}

void AELEnemyCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (GetNetMode() != NM_DedicatedServer)
	{
		UpdateWeakPointMarker();
		UpdateSignalLamp();
		// An empowered enemy (Elite portal) burns with a red edge of light.
		if (!bEmpowerShown && VoxelMaterial && HasGameplayTag(ELGameplayTags::StateEmpowered))
		{
			bEmpowerShown = true;
			VoxelMaterial->SetVectorParameterValue(TEXT("RimColor"), FLinearColor(1.0f, 0.12f, 0.12f));
			VoxelMaterial->SetScalarParameterValue(TEXT("RimAmount"), 0.65f);
		}
		UpdateDecoyFlicker();
		if (IsAlive())
		{
			UpdateTethers();
		}
	}
	// Debug freeze: the boss mechanics wait too (signals, the cascade, false silhouettes).
	if (!UELDebugSubsystem::AreEnemiesFrozen(this))
	{
		UpdateTrafficSignals(DeltaSeconds);
		UpdateAmberDomain(DeltaSeconds);
		UpdateDecoys(DeltaSeconds);
		UpdateLaws(DeltaSeconds);
		UpdateRules(DeltaSeconds);
		UpdateWeakPointSpot(DeltaSeconds);
		UpdateRepair(DeltaSeconds);
		UpdateSplit(DeltaSeconds);
		UpdateCopy(DeltaSeconds);
		UpdateShards();
	}
	// Slowed (Gwil's Ebb arrow, the snare on elites) or held in Hans's chain zone: 30% slower.
	if (EnemyData)
	{
		const bool bSlowed = HasGameplayTag(ELGameplayTags::StateSlowed) || HasGameplayTag(ELGameplayTags::StateChainBound);
		GetCharacterMovement()->MaxWalkSpeed = EnemyData->Attributes.MoveSpeed * (bSlowed ? SlowedSpeedScale : 1.0f);
	}

	UpdatePhase();
	UpdateChainWeight();
	if (IsAlive())
	{
		UpdateSupportAura();
	}
}

void AELEnemyCharacter::UpdateWeakPointMarker()
{
	if (!WeakPointMesh)
	{
		return;
	}

	// The local player's hero reveals weak points while aiming; a mark reveals them to everybody.
	bool bLocalSight = false;
	const APlayerController* LocalController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (const AELCharacterBase* Viewer = LocalController ? Cast<AELCharacterBase>(LocalController->GetPawn()) : nullptr)
	{
		bLocalSight = Viewer->HasGameplayTag(ELGameplayTags::StateAiming);
	}

	const bool bMarked = IsMarked();
	// Lens Without a Centre: its pupil (the weak point) is always lit, so everybody can follow where it wanders.
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	const bool bPupil = !bDecoy && Phase && Phase->WeakPointSpots.Num() > 0;
	const bool bVisible = IsAlive() && (bMarked || bLocalSight || bPupil) && !IsWeakPointClosed();
	WeakPointMesh->SetVisibility(bVisible);
	if (!bVisible)
	{
		return;
	}

	// A marked weak point pulses gently so it reads from far away.
	const float Pulse = bMarked ? 1.0f + 0.12f * FMath::Sin(GetWorld()->GetTimeSeconds() * 6.0f) : 1.0f;
	WeakPointMesh->SetRelativeScale3D(FVector(GetWeakPointRadius() * 2.0f / 100.0f * Pulse));
	if (WeakPointMaterial)
	{
		WeakPointMaterial->SetVectorParameterValue(TEXT("Color"), bMarked ? ELWeakPointVisuals::MarkedColor : ELWeakPointVisuals::SightColor);
	}
}

const FELEnemyAttack& AELEnemyCharacter::GetAttack() const
{
	return GetAttackAt(SelectedAttack);
}

int32 AELEnemyCharacter::GetAttackCount() const
{
	if (const FELBossPhase* Phase = GetPhase(CurrentPhase))
	{
		if (Phase->Attacks.Num() > 0)
		{
			return Phase->Attacks.Num();
		}
	}
	return EnemyData ? 1 + EnemyData->ExtraAttacks.Num() : 1;
}

const FELEnemyAttack& AELEnemyCharacter::GetAttackAt(int32 Index) const
{
	if (!EnemyData)
	{
		return FallbackAttack;
	}
	// Bosses: the attacks of the current phase.
	if (const FELBossPhase* Phase = GetPhase(CurrentPhase))
	{
		if (Phase->Attacks.Num() > 0)
		{
			return Phase->Attacks[FMath::Clamp(Index, 0, Phase->Attacks.Num() - 1)];
		}
	}
	return EnemyData->ExtraAttacks.IsValidIndex(Index - 1) ? EnemyData->ExtraAttacks[Index - 1] : EnemyData->Attack;
}

bool AELEnemyCharacter::IsElite() const
{
	return EnemyData && EnemyData->bElite;
}

AELTerraceField* AELEnemyCharacter::GetTerraceField() const
{
	return IsValid(TerraceField) ? TerraceField.Get() : nullptr;
}

bool AELEnemyCharacter::IsBoss() const
{
	const EELEnemyRole EnemyRole = GetRole();
	return EnemyRole == EELEnemyRole::MiniBoss || EnemyRole == EELEnemyRole::Boss || EnemyRole == EELEnemyRole::Guardian;
}

bool AELEnemyCharacter::IsGuardian() const
{
	return GetRole() == EELEnemyRole::Guardian;
}

bool AELEnemyCharacter::DoesPhaseReforge() const
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	return Phase && Phase->bReforgeAnchors;
}

void AELEnemyCharacter::UpdateChainWeight()
{
	if (!HasAuthority() || !EnemyData || !EnemyData->bChainWeightAura)
	{
		return;
	}

	// Weight of the Chain: every hero on the Guardian's platform (inside its aggro range) carries the tag.
	// The tag lives on the hero's ability system (the player state), so it is tracked there.
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> InRange;
	if (IsAlive())
	{
		for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
		{
			UAbilitySystemComponent* HeroAbilitySystem = It->GetAbilitySystemComponent();
			if (HeroAbilitySystem && It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) <= GetAggroRange())
			{
				InRange.AddUnique(HeroAbilitySystem);
			}
		}
	}
	SyncAuraTag(ChainWeighted, InRange, ELGameplayTags::StateChainWeight);
}

void AELEnemyCharacter::ClearChainWeight()
{
	SyncAuraTag(ChainWeighted, TArray<TWeakObjectPtr<UAbilitySystemComponent>>(), ELGameplayTags::StateChainWeight);
}

void AELEnemyCharacter::SyncAuraTag(TArray<TWeakObjectPtr<UAbilitySystemComponent>>& Current, const TArray<TWeakObjectPtr<UAbilitySystemComponent>>& Wanted, const FGameplayTag& Tag)
{
	// Every aura adds one count of its tag: two auras on the same character keep it until both are gone.
	for (const TWeakObjectPtr<UAbilitySystemComponent>& Old : Current)
	{
		if (UAbilitySystemComponent* Valid = Old.Get(); Valid && !Wanted.Contains(Old))
		{
			Valid->RemoveLooseGameplayTag(Tag, 1, EGameplayTagReplicationState::TagOnly);
		}
	}
	for (const TWeakObjectPtr<UAbilitySystemComponent>& New : Wanted)
	{
		if (UAbilitySystemComponent* Valid = New.Get(); Valid && !Current.Contains(New))
		{
			Valid->AddLooseGameplayTag(Tag, 1, EGameplayTagReplicationState::TagOnly);
		}
	}
	Current = Wanted;
}

float AELEnemyCharacter::GetSupportAuraRadius() const
{
	return EnemyData ? EnemyData->SupportAuraRadius : 0.0f;
}

void AELEnemyCharacter::GetSupportTargets(TArray<AELEnemyCharacter*>& OutTargets) const
{
	OutTargets.Reset();
	const float Radius = GetSupportAuraRadius();
	if (Radius <= 0.0f || !IsAlive() || !GetWorld())
	{
		return;
	}

	// The closest living allies in the radius; other supports are not strengthened (no chains of mutual protection).
	for (TActorIterator<AELEnemyCharacter> It(GetWorld()); It; ++It)
	{
		if (*It != this && It->IsAlive() && It->GetSupportAuraRadius() <= 0.0f && FVector::Dist(It->GetActorLocation(), GetActorLocation()) <= Radius)
		{
			OutTargets.Add(*It);
		}
	}
	const FVector Location = GetActorLocation();
	OutTargets.Sort([Location](const AELEnemyCharacter& A, const AELEnemyCharacter& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), Location) < FVector::DistSquared(B.GetActorLocation(), Location);
	});
	if (EnemyData && OutTargets.Num() > EnemyData->SupportAuraTargets)
	{
		OutTargets.SetNum(EnemyData->SupportAuraTargets);
	}
}

void AELEnemyCharacter::UpdateSupportAura()
{
	if (!HasAuthority() || GetSupportAuraRadius() <= 0.0f)
	{
		return;
	}
	// Anchor Acolyte (GDD 15: strengthens nearby enemies): its chain-bound allies carry State.Fortified.
	TArray<AELEnemyCharacter*> Targets;
	GetSupportTargets(Targets);
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> Wanted;
	for (AELEnemyCharacter* Target : Targets)
	{
		Wanted.Add(Target->GetAbilitySystemComponent());
	}
	SyncAuraTag(Fortified, Wanted, ELGameplayTags::StateFortified);
}

void AELEnemyCharacter::ClearSupportAura()
{
	SyncAuraTag(Fortified, TArray<TWeakObjectPtr<UAbilitySystemComponent>>(), ELGameplayTags::StateFortified);
	for (UStaticMeshComponent* Tether : TetherMeshes)
	{
		Tether->SetVisibility(false);
	}
}

AELEnemyCharacter* AELEnemyCharacter::GetLinkPartner() const
{
	AELEnemyCharacter* Partner = LinkPartner.Get();
	return IsValid(Partner) && Partner->IsAlive() && !Partner->IsActorBeingDestroyed() ? Partner : nullptr;
}

void AELEnemyCharacter::RegisterSummon(AELEnemyCharacter* Summon, int32 MaxSummons)
{
	Summons.RemoveAll([](const TWeakObjectPtr<AELEnemyCharacter>& Old) { return !Old.IsValid() || !Old->IsAlive(); });
	Summons.Add(Summon);
	while (Summons.Num() > FMath::Max(MaxSummons, 1))
	{
		if (AELEnemyCharacter* Oldest = Summons[0].Get())
		{
			Oldest->Destroy();
		}
		Summons.RemoveAt(0);
	}
}

void AELEnemyCharacter::DestroySummons()
{
	for (const TWeakObjectPtr<AELEnemyCharacter>& Summon : Summons)
	{
		if (AELEnemyCharacter* Valid = Summon.Get())
		{
			Valid->Destroy();
		}
	}
	Summons.Reset();
}

void AELEnemyCharacter::DestroyDecoys()
{
	for (const TWeakObjectPtr<AELEnemyCharacter>& Decoy : Decoys)
	{
		if (AELEnemyCharacter* Valid = Decoy.Get())
		{
			Valid->Destroy();
		}
	}
	Decoys.Reset();
}

void AELEnemyCharacter::UpdateTethers()
{
	// Terminals: one cable to the linked partner. Supports: chains to the allies they strengthen.
	TArray<AELEnemyCharacter*> Targets;
	const bool bLink = LinkPartner != nullptr;
	const bool bRepair = RepairTarget != nullptr && !bLink;
	if (bRepair)
	{
		// Paradox Engineer: a green repair beam to the ally it mends.
		Targets.Add(RepairTarget);
	}
	else if (bLink)
	{
		if (AELEnemyCharacter* Partner = GetLinkPartner())
		{
			Targets.Add(Partner);
		}
	}
	else if (GetSupportAuraRadius() > 0.0f)
	{
		// Readability (GDD 15.4): a glowing chain from the anchor over the Acolyte's head to every ally it strengthens.
		// Every machine finds the same allies from the replicated positions, so no extra replication is needed.
		GetSupportTargets(Targets);
	}
	else
	{
		return;
	}
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UMaterialInterface* BasicMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	while (TetherMeshes.Num() < Targets.Num() && Cylinder)
	{
		UStaticMeshComponent* Tether = NewObject<UStaticMeshComponent>(this);
		Tether->SetStaticMesh(Cylinder);
		Tether->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Tether->SetCastShadow(false);
		Tether->SetCanEverAffectNavigation(false);
		Tether->SetUsingAbsoluteLocation(true);
		Tether->SetUsingAbsoluteRotation(true);
		Tether->SetUsingAbsoluteScale(true);
		Tether->SetupAttachment(GetCapsuleComponent());
		Tether->RegisterComponent();
		if (BasicMaterial)
		{
			// Chains of the Acolyte: cold blue. The cable between terminals: the Metropolis's electric turquoise.
			UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(BasicMaterial, this);
			Material->SetVectorParameterValue(TEXT("Color"), bRepair ? FLinearColor(0.35f, 1.0f, 0.3f) : bLink ? FLinearColor(0.15f, 1.0f, 0.85f) : FLinearColor(0.45f, 0.75f, 1.0f));
			Tether->SetMaterial(0, Material);
		}
		TetherMeshes.Add(Tether);
	}

	// The cable hangs between the tops of the two terminals; the chains run from over the Acolyte's head to the allies.
	const float StartHeight = bLink ? 0.8f : 1.1f;
	const float EndHeight = bLink ? 0.8f : 0.3f;
	const FVector Start = GetActorLocation() + FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * StartHeight);
	for (int32 Index = 0; Index < TetherMeshes.Num(); ++Index)
	{
		UStaticMeshComponent* Tether = TetherMeshes[Index];
		if (!Targets.IsValidIndex(Index))
		{
			Tether->SetVisibility(false);
			continue;
		}
		const FVector End = Targets[Index]->GetActorLocation() + FVector(0.0f, 0.0f, Targets[Index]->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * EndHeight);
		const FVector Span = End - Start;
		// The basic cylinder is 100 cm tall along Z: stretch it over the span and turn Z along it.
		Tether->SetWorldLocationAndRotation((Start + End) * 0.5f, FRotationMatrix::MakeFromZ(Span.GetSafeNormal()).Rotator());
		Tether->SetWorldScale3D(FVector(0.12f, 0.12f, Span.Size() / 100.0f));
		Tether->SetVisibility(true);
	}
}

int32 AELEnemyCharacter::GetPhaseCount() const
{
	return EnemyData ? EnemyData->Phases.Num() : 0;
}

const FELBossPhase* AELEnemyCharacter::GetPhase(int32 Index) const
{
	return EnemyData && EnemyData->Phases.IsValidIndex(Index) ? &EnemyData->Phases[Index] : nullptr;
}

bool AELEnemyCharacter::IsStationary() const
{
	return EnemyData && EnemyData->bStationary;
}

bool AELEnemyCharacter::HasOverheatingArmor() const
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	return Phase && Phase->bOverheatingArmor;
}

bool AELEnemyCharacter::IsOverheated() const
{
	return HasOverheatingArmor() && HasGameplayTag(ELGameplayTags::StateOpen) && Heat >= 100.0f;
}

bool AELEnemyCharacter::IsWeakPointClosed() const
{
	return HasOverheatingArmor() && !IsOverheated();
}

void AELEnemyCharacter::NotifyAttackReleased()
{
	if (const FELBossPhase* Phase = GetPhase(CurrentPhase))
	{
		if (Phase->bOverheatingArmor)
		{
			AddHeat(Phase->HeatPerAttack);
		}
	}
}

void AELEnemyCharacter::AddHeat(float Amount)
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	if (!HasAuthority() || !Phase || !Phase->bOverheatingArmor || IsOverheated() || !EnemyAbilitySystem)
	{
		return;
	}
	Heat = FMath::Clamp(Heat + Amount, 0.0f, 100.0f);
	if (Heat < 100.0f)
	{
		return;
	}

	// Overheat (GDD 15, Overheated Armor): the armor comes off, the furnace weak point opens and is shown to everyone.
	// (The strike that overheated it is already in its recovery; the stun keeps the next one from starting.)
	SetArmor(false);
	EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateOpen), Phase->OverheatWindow, true);
	EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateStunned), Phase->OverheatWindow, true);
	EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateMarked), Phase->OverheatWindow, true);
	GetWorldTimerManager().SetTimer(OverheatTimer, this, &AELEnemyCharacter::EndOverheat, Phase->OverheatWindow, false);
	Announce(FText::Format(NSLOCTEXT("Afterform", "BossOverheated", "{0}'s furnaces overheat: strike the furnace!"), GetDisplayName()), 3.0f);
}

void AELEnemyCharacter::EndOverheat()
{
	Heat = 0.0f;
	if (IsAlive() && HasOverheatingArmor())
	{
		SetArmor(true);
	}
}

void AELEnemyCharacter::SetArmor(bool bArmored)
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	if (!EnemyAbilitySystem)
	{
		return;
	}
	const float Reduction = bArmored && Phase ? FMath::Max(Phase->ArmorDamageReduction, BaseDamageReduction) : BaseDamageReduction;
	EnemyAbilitySystem->SetNumericAttributeBase(UELCombatSet::GetDamageReductionAttribute(), Reduction);
}

void AELEnemyCharacter::UpdatePhase()
{
	// A projection of a boss copies its looks, not its phases (the real boss tells it which attacks to show).
	if (!HasAuthority() || !IsAlive() || GetPhaseCount() == 0 || bDecoy)
	{
		return;
	}
	// A big hit can cross two thresholds at once: every phase in between still starts, in order.
	const float HealthFraction = GetHealth() / FMath::Max(GetMaxHealth(), 1.0f);
	while (CurrentPhase + 1 < GetPhaseCount() && HealthFraction < GetPhase(CurrentPhase + 1)->StartsBelowHealth)
	{
		EnterPhase(CurrentPhase + 1);
	}
}

void AELEnemyCharacter::EnterPhase(int32 PhaseIndex)
{
	const FELBossPhase* Phase = GetPhase(PhaseIndex);
	if (!Phase || !EnemyAbilitySystem)
	{
		return;
	}

	// A new phase interrupts the current attack and pauses a moment, so the change can be read (GDD 14.14).
	CurrentPhase = PhaseIndex;
	SelectedAttack = 0;
	FGameplayTagContainer AttackTags(ELGameplayTags::AbilityEnemyAttack);
	EnemyAbilitySystem->CancelAbilities(&AttackTags);
	EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::CooldownEnemyAttack), PhaseChangePause, true);
	UpdateAttackPose();

	// Anchors of the previous phase that would re-forge have no phase to return to any more.
	GetWorldTimerManager().ClearTimer(ReforgeTimer);
	// Law seals belong to their phase: they go with it (a seal broken later would count as a plain anchor).
	const FELBossPhase* LeftPhase = GetPhase(PhaseIndex - 1);
	// Foreign Faces: the masks left standing become the Toll Collector's faces.
	if (LeftPhase && LeftPhase->bAnchorsEmpower)
	{
		int32 Kept = 0;
		for (const TWeakObjectPtr<AELEnemyCharacter>& Mask : Anchors)
		{
			if (AELEnemyCharacter* Valid = Mask.Get())
			{
				if (Valid->IsAlive())
				{
					AddCollectedFace();
					++Kept;
				}
				Valid->OnEnemyDied.RemoveAll(this);
				Valid->Destroy();
			}
		}
		Anchors.Reset();
		AnchorsAlive = 0;
		if (Kept > 0)
		{
			Announce(FText::Format(NSLOCTEXT("Afterform", "ForeignFaces", "{0} takes the masks left standing: {1} foreign faces"), GetDisplayName(), FText::AsNumber(Kept)), 3.0f);
		}
	}
	if (LeftPhase && LeftPhase->bAnchorsSuspendLaws)
	{
		for (const TWeakObjectPtr<AELEnemyCharacter>& Seal : Anchors)
		{
			if (AELEnemyCharacter* Valid = Seal.Get())
			{
				Valid->OnEnemyDied.RemoveAll(this);
				Valid->Destroy();
			}
		}
		Anchors.Reset();
		AnchorsAlive = 0;
		GetWorldTimerManager().ClearTimer(SealRewriteTimer);
		GetWorldTimerManager().ClearTimer(SuspensionTimer);
	}
	SpawnAnchors(*Phase);

	// The signal lanes and traffic signals of the phase (Conductor, Mother Traffic Core).
	const FELBossPhase* PreviousPhase = GetPhase(CurrentPhase - 1);
	if (EnemyAbilitySystem && PreviousPhase && (PreviousPhase->bSignalExposes || PreviousPhase->TerraceMode == EELTerraceMode::TruePath))
	{
		EnemyAbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateInvulnerable, 0, EGameplayTagReplicationState::TagOnly);
	}
	SetupPhaseSignals(*Phase);

	// Overheating armor: the boss is armored and its weak point closed until its furnaces overheat.
	Heat = 0.0f;
	SetArmor(Phase->bOverheatingArmor);

	// From this phase on the middle of the arena is hazardous: the fight moves to the edge and the platforms.
	if (Phase->HazardRadius > 0.0f && !HazardZone.IsValid())
	{
		const FVector Feet = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		const FTransform ZoneTransform(FRotator::ZeroRotator, Feet + FVector(0.0f, 0.0f, 3.0f));
		if (AELStatusZone* Zone = GetWorld()->SpawnActorDeferred<AELStatusZone>(AELStatusZone::StaticClass(), ZoneTransform))
		{
			Zone->Effect = Phase->HazardEffect;
			Zone->Radius = Phase->HazardRadius;
			Zone->BuildupPerSecond = Phase->HazardBuildupPerSecond;
			Zone->bAffectsEnemies = false;
			// Low zone: standing on a platform (an island in the fire) is safe - the fight is about moving between them.
			Zone->Height = 150.0f;
			Zone->FinishSpawning(ZoneTransform);
			HazardZone = Zone;
		}
	}

	// The bridge steadies (Right of Passage): a phase without a hazard clears the old one.
	if (Phase->HazardRadius <= 0.0f && HazardZone.IsValid())
	{
		HazardZone->Destroy();
		HazardZone.Reset();
	}
	// The shards of the Obelisk (Heart of the Rift), copying (Borrowed Executioner), the River's judgement.
	if (Phase->ObeliskShards > 0)
	{
		SpawnShards(*Phase);
	}
	else
	{
		DestroyShards();
	}
	CopiedKind = EELCopyKind::None;
	CopyTimer = 2.0f;
	bLawBrokenThisInterval = false;
	if (Phase->bCollectiveLaws && EnemyAbilitySystem)
	{
		EnemyAbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateInvulnerable, 1, EGameplayTagReplicationState::TagOnly);
	}

	// The rules of the phase come a moment after its name; the pupil starts wandering anew.
	ActiveRules = 0;
	RuleTimer = Phase->RulesAtOnce > 0 ? 2.5f : 0.0f;
	WeakPointTimer = 0.0f;
	if (Phase->WeakPointSpots.Num() == 0)
	{
		SetWeakPointSpot(0);
	}

	// The laws of the phase come a moment after its name; a Verdict seals the boss until a law is broken the right way.
	ActiveLaws = 0;
	SuspendedLaws = 0;
	LawTimer = Phase->LawsAtOnce > 0 ? 2.5f : 0.0f;
	GetWorldTimerManager().ClearTimer(VerdictTimer);
	if (Phase->bLawVerdict)
	{
		EnemyAbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateInvulnerable, 1, EGameplayTagReplicationState::TagOnly);
	}

	Announce(FText::Format(NSLOCTEXT("Afterform", "BossPhase", "{0}: {1}"), GetDisplayName(), Phase->Name), 3.0f);
}

void AELEnemyCharacter::OnAnchorDied(AELEnemyCharacter* Anchor)
{
	AnchorsAlive = FMath::Max(AnchorsAlive - 1, 0);

	// Repair pylons (Repair Paradox): they never protected the boss; when all are down they are built again later.
	const FELBossPhase* CausePhase = GetPhase(CurrentPhase);
	// The masks of the Toll Collector: one less mask, one less toll.
	if (CausePhase && CausePhase->bAnchorsEmpower && IsAlive())
	{
		Announce(FText::Format(NSLOCTEXT("Afterform", "MaskBroken", "A mask breaks: {0} weakens"), GetDisplayName()), 2.0f);
		return;
	}
	if (CausePhase && CausePhase->bAnchorsRepair && IsAlive())
	{
		if (AnchorsAlive == 0)
		{
			GetWorldTimerManager().SetTimer(SealRewriteTimer, this, &AELEnemyCharacter::RewriteSeals, 12.0f, false);
		}
		return;
	}

	// Law of Cause: the hearts must stop in their order; a wrong one lashes out and brings them all back.
	if (CausePhase && CausePhase->OrderedAnchors.Num() > 0 && IsAlive() && Anchor)
	{
		if (Anchor->AnchorOrder != NextAnchorOrder)
		{
			LashHeroesNear(Anchor->GetActorLocation(), 1800.0f, CausePhase->OrderBacklash,
				NSLOCTEXT("Afterform", "WrongCause", "Wrong cause: the law returns. Stop the hearts in their order."));
			for (const TWeakObjectPtr<AELEnemyCharacter>& Heart : Anchors)
			{
				if (AELEnemyCharacter* Valid = Heart.Get())
				{
					Valid->OnEnemyDied.RemoveAll(this);
					if (Valid != Anchor)
					{
						Valid->Destroy();
					}
				}
			}
			Anchors.Reset();
			AnchorsAlive = 0;
			SpawnAnchors(*CausePhase);
			return;
		}
		++NextAnchorOrder;
	}

	// A law seal (Judge of Unwritten Names, Aspect of Ordis): breaking it suspends one law in force for a while; when
	// all are broken they are written again after the suspension. The boss is never protected by them.
	const FELBossPhase* SealPhase = GetPhase(CurrentPhase);
	if (SealPhase && SealPhase->bAnchorsSuspendLaws && IsAlive())
	{
		TArray<EELLaw> Candidates;
		for (const EELLaw Law : { EELLaw::NoJump, EELLaw::NoHeal, EELLaw::NoClose, EELLaw::NoDash, EELLaw::KeepMoving })
		{
			if ((ActiveLaws & ELLaws::Bit(Law)) && !(SuspendedLaws & ELLaws::Bit(Law)))
			{
				Candidates.Add(Law);
			}
		}
		if (Candidates.Num() > 0)
		{
			const EELLaw Suspended = Candidates[FMath::RandRange(0, Candidates.Num() - 1)];
			SuspendedLaws |= ELLaws::Bit(Suspended);
			GetWorldTimerManager().SetTimer(SuspensionTimer, this, &AELEnemyCharacter::EndLawSuspension, SealPhase->LawSuspendTime, false);
			Announce(FText::Format(NSLOCTEXT("Afterform", "LawSuspended", "A seal is broken: the law \"{0}\" is suspended"), ELLaws::GetName(Suspended)), 3.0f);
		}
		if (AnchorsAlive == 0)
		{
			GetWorldTimerManager().SetTimer(SealRewriteTimer, this, &AELEnemyCharacter::RewriteSeals, SealPhase->LawSuspendTime + 2.0f, false);
		}
		return;
	}

	if (AnchorsAlive > 0 || !EnemyAbilitySystem || !IsAlive())
	{
		return;
	}

	// The last anchor broke: the boss is exposed for a moment - the reward for cleansing the anchors.
	EnemyAbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateInvulnerable, 0, EGameplayTagReplicationState::TagOnly);
	FGameplayTagContainer AttackTags(ELGameplayTags::AbilityEnemyAttack);
	EnemyAbilitySystem->CancelAbilities(&AttackTags);
	EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateOpen), AnchorBreakWindow, true);
	EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateStunned), AnchorBreakWindow, true);
	Announce(FText::Format(NSLOCTEXT("Afterform", "BossExposed", "The anchors are broken: {0} is exposed!"), GetDisplayName()), 3.0f);

	// The Unbreakable Chain re-forges its links when the window passes and the phase still holds.
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	if (Phase && Phase->bReforgeAnchors)
	{
		GetWorldTimerManager().SetTimer(ReforgeTimer, this, &AELEnemyCharacter::ReforgeAnchors, AnchorBreakWindow, false);
	}
}

void AELEnemyCharacter::SpawnAnchors(const FELBossPhase& Phase)
{
	// Law of Cause: the ordered hearts are the real anchors of the phase.
	const bool bOrdered = Phase.OrderedAnchors.Num() > 0;
	const int32 RealCount = bOrdered ? Phase.OrderedAnchors.Num() : Phase.AnchorCount;
	if (RealCount <= 0 || (!bOrdered && !Phase.AnchorData) || !EnemyAbilitySystem)
	{
		return;
	}
	NextAnchorOrder = 0;
	int32 RealSpawned = 0;

	// Phase anchors (GDD 7.7): the boss cannot be hurt while any of them stands. Broken ones are forgotten first.
	Anchors.RemoveAll([](const TWeakObjectPtr<AELEnemyCharacter>& Anchor) { return !Anchor.IsValid() || !Anchor->IsAlive(); });
	const FVector Feet = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const float StartAngle = FMath::FRandRange(0.0f, 360.0f);
	// False contracts (Sealed Witness) stand in the same ring; which places are real is drawn anew each time.
	const int32 FalseCount = Phase.FalseAnchorData ? Phase.FalseAnchorCount : 0;
	const int32 Total = RealCount + FalseCount;
	TArray<bool> IsReal;
	IsReal.Init(false, Total);
	for (int32 Real = 0; Real < RealCount; ++Real)
	{
		int32 Pick = FMath::RandRange(0, Total - 1);
		while (IsReal[Pick])
		{
			Pick = (Pick + 1) % Total;
		}
		IsReal[Pick] = true;
	}
	// The false contracts of the previous phase are torn up: every phase writes its own set.
	for (const TWeakObjectPtr<AELEnemyCharacter>& Old : FalseAnchors)
	{
		if (AELEnemyCharacter* Valid = Old.Get())
		{
			Valid->OnEnemyDied.RemoveAll(this);
			Valid->Destroy();
		}
	}
	FalseAnchors.Reset();
	for (int32 Index = 0; Index < Total; ++Index)
	{
		const float Angle = FMath::DegreesToRadians(StartAngle + 360.0f * Index / Total);
		const FVector Spot = Feet + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * Phase.AnchorDistance;
		if (!IsReal[Index])
		{
			SpawnFalseAnchor(Spot);
			continue;
		}
		const FTransform SpawnTransform(FRotator(0.0f, FMath::RadiansToDegrees(Angle) + 180.0f, 0.0f), Spot + FVector(0.0f, 0.0f, 400.0f));
		AELEnemyCharacter* Anchor = GetWorld()->SpawnActorDeferred<AELEnemyCharacter>(AELEnemyCharacter::StaticClass(), SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (Anchor)
		{
			Anchor->SetEnemyData(bOrdered ? Phase.OrderedAnchors[RealSpawned].Get() : Phase.AnchorData.Get());
			Anchor->AnchorOrder = bOrdered ? RealSpawned : -1;
			++RealSpawned;
			Anchor->FinishSpawning(SpawnTransform);
			Anchor->OnEnemyDied.AddUObject(this, &AELEnemyCharacter::OnAnchorDied);
			// The behavior that tells a real contract when they all look alike: a line of ink to the boss.
			if (Phase.bTetherRealAnchors)
			{
				Anchor->SetLinkPartner(this);
			}
			Anchors.Add(Anchor);
			++AnchorsAlive;
		}
	}
	if (AnchorsAlive > 0 && !Phase.bAnchorsSuspendLaws && !Phase.bAnchorsRepair && !Phase.bAnchorsEmpower)
	{
		EnemyAbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateInvulnerable, 1, EGameplayTagReplicationState::TagOnly);
	}
}

FText ELCopy::GetName(EELCopyKind Kind)
{
	switch (Kind)
	{
	case EELCopyKind::Strike:
		return NSLOCTEXT("Afterform", "CopyStrike", "strike");
	case EELCopyKind::Shot:
		return NSLOCTEXT("Afterform", "CopyShot", "shot");
	case EELCopyKind::Dash:
		return NSLOCTEXT("Afterform", "CopyDash", "dash");
	case EELCopyKind::Guard:
		return NSLOCTEXT("Afterform", "CopyGuard", "guard");
	default:
		return FText::GetEmpty();
	}
}

FText ELRules::GetName(EELAreaRule Rule)
{
	switch (Rule)
	{
	case EELAreaRule::Gravity:
		return NSLOCTEXT("Afterform", "RuleGravity", "HEAVY GRAVITY");
	case EELAreaRule::Haste:
		return NSLOCTEXT("Afterform", "RuleHaste", "ACCELERATION");
	case EELAreaRule::FastTime:
		return NSLOCTEXT("Afterform", "RuleFastTime", "FAST TIME");
	case EELAreaRule::SlowTime:
		return NSLOCTEXT("Afterform", "RuleSlowTime", "SLOW TIME");
	case EELAreaRule::Form:
		return NSLOCTEXT("Afterform", "RuleForm", "SHIFTING FORM");
	case EELAreaRule::Inversion:
		return NSLOCTEXT("Afterform", "RuleInversion", "INVERSION");
	default:
		return FText::GetEmpty();
	}
}

FText ELLaws::GetName(EELLaw Law)
{
	switch (Law)
	{
	case EELLaw::NoJump:
		return NSLOCTEXT("Afterform", "LawNoJump", "DO NOT JUMP");
	case EELLaw::NoHeal:
		return NSLOCTEXT("Afterform", "LawNoHeal", "DO NOT HEAL");
	case EELLaw::NoClose:
		return NSLOCTEXT("Afterform", "LawNoClose", "DO NOT STAND CLOSE");
	case EELLaw::NoDash:
		return NSLOCTEXT("Afterform", "LawNoDash", "DO NOT DASH");
	case EELLaw::KeepMoving:
		return NSLOCTEXT("Afterform", "LawKeepMoving", "DO NOT STAND STILL");
	default:
		return FText::GetEmpty();
	}
}

bool AELEnemyCharacter::IsLawVerdict() const
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	return Phase && Phase->bLawVerdict && Phase->LawsAtOnce > 0;
}

void AELEnemyCharacter::ForceLaws(uint8 Laws)
{
	if (!HasAuthority())
	{
		return;
	}
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	ActiveLaws = Laws;
	SuspendedLaws = 0;
	LawTimer = Phase ? Phase->LawInterval : 12.0f;
	// Earlier breaches do not count against the new laws.
	LawWatch.Reset();
}

void AELEnemyCharacter::SpawnFalseAnchor(FVector Spot)
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	if (!HasAuthority() || !IsAlive() || !Phase || !Phase->FalseAnchorData)
	{
		return;
	}
	// A contract written again after a phase change must not add to the new phase's set.
	FalseAnchors.RemoveAll([](const TWeakObjectPtr<AELEnemyCharacter>& Anchor) { return !Anchor.IsValid() || !Anchor->IsAlive(); });
	if (FalseAnchors.Num() >= Phase->FalseAnchorCount)
	{
		return;
	}
	const FRotator Facing = (GetActorLocation() - Spot).GetSafeNormal2D().Rotation();
	const FTransform SpawnTransform(Facing, Spot + FVector(0.0f, 0.0f, 400.0f));
	AELEnemyCharacter* Anchor = GetWorld()->SpawnActorDeferred<AELEnemyCharacter>(AELEnemyCharacter::StaticClass(), SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (Anchor)
	{
		Anchor->SetEnemyData(Phase->FalseAnchorData);
		Anchor->FinishSpawning(SpawnTransform);
		Anchor->OnEnemyDied.AddUObject(this, &AELEnemyCharacter::OnFalseAnchorDied);
		FalseAnchors.Add(Anchor);
	}
}

void AELEnemyCharacter::OnFalseAnchorDied(AELEnemyCharacter* Anchor)
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	if (!Anchor || !Phase || !IsAlive() || !EnemyAbilitySystem)
	{
		return;
	}
	// The ink of a false contract lashes the heroes near it: Weakening and a blow no guard stops.
	const FVector Where = Anchor->GetActorLocation();
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		UAbilitySystemComponent* HeroAbilitySystem = It->GetAbilitySystemComponent();
		if (!HeroAbilitySystem || !It->IsAlive() || FVector::Dist2D(It->GetActorLocation(), Where) > 1500.0f)
		{
			continue;
		}
		FGameplayEffectContextHandle Context = EnemyAbilitySystem->MakeEffectContext();
		Context.AddOrigin(Where);
		FGameplayEffectSpecHandle Spec = EnemyAbilitySystem->MakeOutgoingSpec(UELDamageEffect::StaticClass(), 1.0f, Context);
		if (Spec.IsValid())
		{
			Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataDamage, Phase->FalseAnchorBacklash);
			Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataPosture, 10.0f);
			Spec.Data->AddDynamicAssetTag(ELGameplayTags::DamageTypeUnblockable);
			EnemyAbilitySystem->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), HeroAbilitySystem);
		}
		if (UELStatusEffectsComponent* Effects = It->GetStatusEffects())
		{
			Effects->AddBuildup(EELStatusEffect::Weakening, 80.0f, this);
		}
		if (AELPlayerController* PlayerController = Cast<AELPlayerController>(It->GetController()))
		{
			PlayerController->ClientShowMessage(NSLOCTEXT("Afterform", "FalseContract", "A false contract: the ink lashes back. Find the one tied to the Witness."), 3.0f);
		}
	}
	// Written again a few seconds later at the same place, while the phase holds.
	const FVector Spot = Where - FVector(0.0f, 0.0f, Anchor->GetSimpleCollisionHalfHeight());
	FTimerHandle Rewrite;
	GetWorldTimerManager().SetTimer(Rewrite, FTimerDelegate::CreateUObject(this, &AELEnemyCharacter::SpawnFalseAnchor, Spot), 6.0f, false);
}

void AELEnemyCharacter::RewriteSeals()
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	if (HasAuthority() && IsAlive() && Phase && (Phase->bAnchorsSuspendLaws || Phase->bAnchorsRepair) && AnchorsAlive == 0)
	{
		SpawnAnchors(*Phase);
	}
}

void AELEnemyCharacter::EndLawSuspension()
{
	SuspendedLaws = 0;
}

void AELEnemyCharacter::PickLaws(const FELBossPhase& Phase)
{
	// The River That Accuses: a whole interval without a broken law opens it.
	if (Phase.bCollectiveLaws && ActiveLaws != 0 && !bLawBrokenThisInterval)
	{
		OpenForCleanInterval();
	}
	bLawBrokenThisInterval = false;
	TArray<EELLaw> Pool = Phase.Laws;
	Pool.Remove(EELLaw::None);
	// A new set never repeats the whole old one, so the change is seen.
	const uint8 Previous = ActiveLaws;
	for (int32 Try = 0; Try < 4; ++Try)
	{
		uint8 Picked = 0;
		TArray<EELLaw> Left = Pool;
		for (int32 Count = 0; Count < Phase.LawsAtOnce && Left.Num() > 0; ++Count)
		{
			const int32 Index = FMath::RandRange(0, Left.Num() - 1);
			Picked |= ELLaws::Bit(Left[Index]);
			Left.RemoveAt(Index);
		}
		ActiveLaws = Picked;
		if (Picked != Previous || Pool.Num() <= Phase.LawsAtOnce)
		{
			break;
		}
	}
	SuspendedLaws = 0;
	FString Names;
	for (const EELLaw Law : Pool)
	{
		if (ActiveLaws & ELLaws::Bit(Law))
		{
			Names += (Names.IsEmpty() ? FString() : FString(TEXT(", "))) + ELLaws::GetName(Law).ToString();
		}
	}
	Announce(FText::Format(NSLOCTEXT("Afterform", "NewLaws", "{0} decrees: {1}"), GetDisplayName(), FText::FromString(Names)), 3.0f);
}

void AELEnemyCharacter::UpdateLaws(float DeltaSeconds)
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	if (!HasAuthority() || !IsAlive() || bDecoy || !Phase || Phase->LawsAtOnce <= 0 || Phase->Laws.Num() == 0)
	{
		if (HasAuthority() && ActiveLaws != 0)
		{
			ActiveLaws = 0;
			SuspendedLaws = 0;
		}
		return;
	}

	// Judgment begins when a hero enters the court.
	bool bAnyone = false;
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		bAnyone |= It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) <= GetAggroRange();
	}
	if (!bAnyone)
	{
		return;
	}
	LawTimer -= DeltaSeconds;
	if (LawTimer <= 0.0f)
	{
		PickLaws(*Phase);
		LawTimer = Phase->LawInterval;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	const uint8 InForce = ActiveLaws & ~SuspendedLaws;
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		AELHeroCharacter* Hero = *It;
		if (!Hero->IsAlive() || Hero->IsInSoulForm() || FVector::Dist2D(Hero->GetActorLocation(), GetActorLocation()) > GetAggroRange() * 1.1f)
		{
			continue;
		}
		FELLawWatch& Watch = LawWatch.FindOrAdd(Hero);
		const float Health = Hero->GetHealth();
		const bool bHealed = Watch.LastHealth >= 0.0f && Health > Watch.LastHealth + 0.5f;
		Watch.LastHealth = Health;
		const bool bStill = Hero->GetVelocity().Size2D() < 250.0f;
		Watch.StillTime = bStill ? Watch.StillTime + DeltaSeconds : 0.0f;

		TArray<EELLaw> Broken;
		for (const EELLaw Law : { EELLaw::NoJump, EELLaw::NoHeal, EELLaw::NoClose, EELLaw::NoDash, EELLaw::KeepMoving })
		{
			if (!(InForce & ELLaws::Bit(Law)))
			{
				continue;
			}
			bool bViolated = false;
			switch (Law)
			{
			case EELLaw::NoJump:
				bViolated = Hero->GetCharacterMovement()->IsFalling() && Hero->GetVelocity().Z > 900.0f;
				break;
			case EELLaw::NoHeal:
				bViolated = bHealed;
				break;
			case EELLaw::NoClose:
				bViolated = FVector::Dist2D(Hero->GetActorLocation(), GetActorLocation()) < Phase->LawCloseRadius;
				break;
			case EELLaw::NoDash:
				bViolated = Hero->HasGameplayTag(ELGameplayTags::StateDashing) || Hero->HasGameplayTag(ELGameplayTags::StateDodging);
				break;
			case EELLaw::KeepMoving:
				bViolated = Watch.StillTime > 2.5f;
				if (bViolated)
				{
					Watch.StillTime = 0.0f;
				}
				break;
			default:
				break;
			}
			// One violation of a law counts once in 1.5 s (a held step inside the circle is one breach, not sixty).
			float& Last = Watch.LastViolation[uint8(Law)];
			if (bViolated && Now - Last > 1.5f)
			{
				Last = Now;
				Broken.Add(Law);
			}
		}
		if (Broken.Num() == 0)
		{
			continue;
		}

		if (Phase->bLawVerdict && FMath::CountBits(InForce) >= 2)
		{
			// The Verdict: exactly one law broken lately (and the others kept) opens the Judge; two at once are punished twice.
			int32 Recent = 0;
			for (const EELLaw Law : { EELLaw::NoJump, EELLaw::NoHeal, EELLaw::NoClose, EELLaw::NoDash, EELLaw::KeepMoving })
			{
				Recent += (InForce & ELLaws::Bit(Law)) && Now - Watch.LastViolation[uint8(Law)] < 2.0f ? 1 : 0;
			}
			if (Recent == 1)
			{
				OpenForVerdict(Hero);
			}
			else
			{
				PunishHero(Hero, Broken[0], 2.0f);
			}
			continue;
		}
		PunishHero(Hero, Broken[0], 1.0f);
	}
}

void AELEnemyCharacter::PunishHero(AELHeroCharacter* Hero, EELLaw Law, float Scale)
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	UAbilitySystemComponent* HeroAbilitySystem = Hero ? Hero->GetAbilitySystemComponent() : nullptr;
	if (!Phase || !HeroAbilitySystem || !EnemyAbilitySystem)
	{
		return;
	}
	FGameplayEffectContextHandle Context = EnemyAbilitySystem->MakeEffectContext();
	Context.AddOrigin(GetActorLocation());
	FGameplayEffectSpecHandle Spec = EnemyAbilitySystem->MakeOutgoingSpec(UELDamageEffect::StaticClass(), 1.0f, Context);
	if (Spec.IsValid())
	{
		Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataDamage, Phase->LawPunishDamage * Scale);
		Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataPosture, 15.0f * Scale);
		Spec.Data->AddDynamicAssetTag(ELGameplayTags::DamageTypeUnblockable);
		EnemyAbilitySystem->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), HeroAbilitySystem);
	}
	if (UELStatusEffectsComponent* Effects = Hero->GetStatusEffects())
	{
		Effects->AddBuildup(EELStatusEffect::Weakening, 70.0f * Scale, this);
	}
	if (Phase->bCollectiveLaws)
	{
		// The River That Accuses: the ground under the offender sinks into the red river for a while.
		bLawBrokenThisInterval = true;
		const FVector Feet = Hero->GetActorLocation() - FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() - 3.0f);
		const FTransform ZoneTransform(FRotator::ZeroRotator, Feet);
		if (AELStatusZone* Zone = GetWorld()->SpawnActorDeferred<AELStatusZone>(AELStatusZone::StaticClass(), ZoneTransform))
		{
			Zone->Effect = EELStatusEffect::Bleeding;
			Zone->Radius = 450.0f;
			Zone->BuildupPerSecond = 60.0f;
			Zone->bAffectsEnemies = false;
			Zone->FinishSpawning(ZoneTransform);
			Zone->SetLifeSpan(7.0f);
		}
	}
	if (AELPlayerController* PlayerController = Cast<AELPlayerController>(Hero->GetController()))
	{
		PlayerController->ClientShowMessage(Phase->bCollectiveLaws
			? FText::Format(NSLOCTEXT("Afterform", "RiverAccuses", "The River accuses you: \"{0}\" - the ground sinks, and the team loses its opening"), ELLaws::GetName(Law))
			: FText::Format(NSLOCTEXT("Afterform", "LawBroken", "You broke the law \"{0}\": the court punishes"), ELLaws::GetName(Law)), 2.5f);
	}
}

void AELEnemyCharacter::OpenForVerdict(AELHeroCharacter* Hero)
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	if (!Phase || !EnemyAbilitySystem || HasGameplayTag(ELGameplayTags::StateOpen))
	{
		return;
	}
	EnemyAbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateInvulnerable, 0, EGameplayTagReplicationState::TagOnly);
	EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateOpen), Phase->ExposeWindow, true);
	GetWorldTimerManager().SetTimer(VerdictTimer, this, &AELEnemyCharacter::CloseVerdict, Phase->ExposeWindow, false);
	Announce(FText::Format(NSLOCTEXT("Afterform", "VerdictOpen", "One law broken, the other kept: {0} is open!"), GetDisplayName()), 3.0f);
}

void AELEnemyCharacter::CloseVerdict()
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	if (IsAlive() && EnemyAbilitySystem && (IsLawVerdict() || (Phase && Phase->bCollectiveLaws)))
	{
		EnemyAbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateInvulnerable, 1, EGameplayTagReplicationState::TagOnly);
	}
}

void AELEnemyCharacter::ReforgeAnchors()
{
	const FELBossPhase* Phase = GetPhase(CurrentPhase);
	if (!HasAuthority() || !IsAlive() || !Phase || AnchorsAlive > 0)
	{
		return;
	}
	SpawnAnchors(*Phase);
	Announce(FText::Format(NSLOCTEXT("Afterform", "BossReforged", "The chain re-forges: {0} is bound again!"), GetDisplayName()), 3.0f);
}

void AELEnemyCharacter::CleanUpBossObjects()
{
	for (const TWeakObjectPtr<AELEnemyCharacter>& Anchor : Anchors)
	{
		if (AELEnemyCharacter* Valid = Anchor.Get())
		{
			Valid->OnEnemyDied.RemoveAll(this);
			Valid->Destroy();
		}
	}
	Anchors.Reset();
	AnchorsAlive = 0;
	for (const TWeakObjectPtr<AELEnemyCharacter>& Anchor : FalseAnchors)
	{
		if (AELEnemyCharacter* Valid = Anchor.Get())
		{
			Valid->OnEnemyDied.RemoveAll(this);
			Valid->Destroy();
		}
	}
	FalseAnchors.Reset();
	ActiveLaws = 0;
	SuspendedLaws = 0;
	ActiveRules = 0;
	DestroyShards();
	ReleaseStolen();
	{
		const TArray<TWeakObjectPtr<UAbilitySystemComponent>> Nobody;
		SyncAuraTag(GravityHeroes, Nobody, ELGameplayTags::StateHeavyGravity);
		SyncAuraTag(HasteHeroes, Nobody, ELGameplayTags::StateHaste);
		SyncAuraTag(LensHeroes, Nobody, ELGameplayTags::StateRedacted);
	}
	GetWorldTimerManager().ClearTimer(VerdictTimer);
	GetWorldTimerManager().ClearTimer(SuspensionTimer);
	GetWorldTimerManager().ClearTimer(SealRewriteTimer);
	GetWorldTimerManager().ClearTimer(ReforgeTimer);
	ClearChainWeight();
	GetWorldTimerManager().ClearTimer(SignalExposeTimer);
	CancelCascade();
	SyncAuraTag(AmberDomained, TArray<TWeakObjectPtr<UAbilitySystemComponent>>(), ELGameplayTags::StateAmberDomain);
	ActiveSignals = 0;
	SyncAuraTag(GreenWaved, TArray<TWeakObjectPtr<UAbilitySystemComponent>>(), ELGameplayTags::StateGreenWave);
	if (AELSignalLanes* Lanes = SignalLanes.Get())
	{
		Lanes->Destroy();
	}
	SignalLanes.Reset();
	if (AELTerraceField* Field = GetTerraceField())
	{
		Field->Destroy();
	}
	TerraceField = nullptr;
	GetWorldTimerManager().ClearTimer(ShuffleTimer);
	for (const TWeakObjectPtr<AELEnemyCharacter>& Projection : Projections)
	{
		if (AELEnemyCharacter* Valid = Projection.Get())
		{
			Valid->Destroy();
		}
	}
	Projections.Reset();
	if (AActor* Zone = HazardZone.Get())
	{
		Zone->Destroy();
	}
	HazardZone.Reset();
}

void AELEnemyCharacter::Announce(const FText& Message, float Duration) const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AELPlayerController* PlayerController = Cast<AELPlayerController>(It->Get()))
		{
			PlayerController->ClientShowMessage(Message, Duration);
		}
	}
}

void AELEnemyCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		CleanUpBossObjects();
		ClearSupportAura();
		DestroySummons();
		DestroyDecoys();
	}
	Super::EndPlay(EndPlayReason);
}

EELEnemyRole AELEnemyCharacter::GetRole() const
{
	return EnemyData ? EnemyData->Role : EELEnemyRole::Frontline;
}

float AELEnemyCharacter::GetAggroRange() const
{
	return EnemyData ? EnemyData->AggroRange : 2500.0f;
}

float AELEnemyCharacter::GetPreferredDistance() const
{
	return EnemyData ? EnemyData->PreferredDistance : 0.0f;
}

void AELEnemyCharacter::SetRotationLocked(bool bLocked)
{
	GetCharacterMovement()->bOrientRotationToMovement = !bLocked;
	if (bLocked)
	{
		GetCharacterMovement()->StopMovementImmediately();
	}
}

bool AELEnemyCharacter::TryStartAttack(int32 AttackIndex)
{
	if (!AbilitySystem || AbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateAttacking))
	{
		return false;
	}

	// The ability reads the selected attack while it runs; the windup pose follows the kind of attack.
	SelectedAttack = FMath::Clamp(AttackIndex, 0, GetAttackCount() - 1);
	UpdateAttackPose();
	const bool bStarted = AbilitySystem->TryActivateAbilityByClass(UELAbilityEnemyAttack::StaticClass());
	// Saint Parallax: the projections show the same attack at the same moment.
	if (bStarted && !bDecoy && Projections.Num() > 0)
	{
		MirrorAttack(SelectedAttack);
	}
	return bStarted;
}

void AELEnemyCharacter::UpdateAttackPose()
{
	const FELEnemyAttack& Attack = GetAttack();
	if (VoxelAnimator)
	{
		// Circles around / in front of the enemy are slams; lines, shots and ground markers are one-arm strikes.
		VoxelAnimator->SetHeavyAttacks(!Attack.bProjectile && Attack.Shape == EELTelegraphShape::Circle && Attack.Placement == EELAttackPlacement::InFront);
	}
}

void AELEnemyCharacter::OnRepSelectedAttack()
{
	UpdateAttackPose();
}

FText AELEnemyCharacter::GetDisplayName() const
{
	return EnemyData ? EnemyData->DisplayName : NSLOCTEXT("Afterform", "EnemyFallbackName", "Enemy");
}

void AELEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();

	InitializeAbilitySystem(EnemyAbilitySystem, this);
	if (UMaterialInterface* Material = WeakPointMesh->GetMaterial(0))
	{
		WeakPointMaterial = UMaterialInstanceDynamic::Create(Material, this);
		WeakPointMesh->SetMaterial(0, WeakPointMaterial);
	}
	ApplyLook();

	if (HasAuthority())
	{
		ApplyAttributeDefaults(EnemyData ? EnemyData->Attributes : DefaultAttributes);
		BaseDamageReduction = (EnemyData ? EnemyData->Attributes : DefaultAttributes).DamageReduction;
		if (bDecoy)
		{
			// A false silhouette: any hit shatters it, and the shards vanish at once.
			AbilitySystem->SetNumericAttributeBase(UELHealthSet::GetMaxHealthAttribute(), 1.0f);
			AbilitySystem->SetNumericAttributeBase(UELHealthSet::GetHealthAttribute(), 1.0f);
			AbilitySystem->SetNumericAttributeBase(UELCombatSet::GetDamageReductionAttribute(), 0.0f);
			CorpseLifetime = 0.3f;
		}
		else if (bMirrorCopy)
		{
			// A weak reflection (GDD 15.9, Mirror Seed): less health, softer blows.
			const float CopyHealth = FMath::Max(1.0f, GetMaxHealth() * MirrorHealthScale);
			AbilitySystem->SetNumericAttributeBase(UELHealthSet::GetMaxHealthAttribute(), CopyHealth);
			AbilitySystem->SetNumericAttributeBase(UELHealthSet::GetHealthAttribute(), CopyHealth);
			AbilitySystem->SetNumericAttributeBase(UELCombatSet::GetAttackPowerAttribute(), AbilitySystem->GetNumericAttributeBase(UELCombatSet::GetAttackPowerAttribute()) * MirrorDamageScale);
			CorpseLifetime = 0.5f;
		}
		GrantAbilities(TArray<UELAbilitySet*>());
		ApplyPortalEmpowerment();

		// Where the boss started (on the ground): the middle of its arena (Saint Parallax's ring goes around it).
		HomeLocation = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		FHitResult Ground;
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(ELHomeGround), false, this);
		if (GetWorld()->LineTraceSingleByObjectType(Ground, GetActorLocation(), GetActorLocation() - FVector(0.0f, 0.0f, 3000.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
		{
			HomeLocation = Ground.ImpactPoint;
		}

		// The first phase's lanes and signals start with the fight (later phases start them in EnterPhase), and so do its
		// anchors (the Sealed Witness's contracts stand from the start).
		if (const FELBossPhase* FirstPhase = GetPhase(0))
		{
			SetupPhaseSignals(*FirstPhase);
			if (!bDecoy && (FirstPhase->AnchorCount > 0 || FirstPhase->OrderedAnchors.Num() > 0))
			{
				SpawnAnchors(*FirstPhase);
			}
			if (!bDecoy && FirstPhase->ObeliskShards > 0)
			{
				SpawnShards(*FirstPhase);
			}
			if (!bDecoy && FirstPhase->bCollectiveLaws && EnemyAbilitySystem)
			{
				EnemyAbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateInvulnerable, 1, EGameplayTagReplicationState::TagOnly);
			}
		}
	}
}

void AELEnemyCharacter::ApplyLook()
{
	if (EnemyData)
	{
		BodyColor = EnemyData->BodyColor;

		// Scale the placeholder body and the capsule together so collision matches what the player sees.
		const FVector Scale = EnemyData->BodyScale;
		BodyMesh->SetRelativeScale3D(FVector(2.4f * Scale.X, 2.4f * Scale.Y, 5.8f * Scale.Z));
		GetCapsuleComponent()->SetCapsuleSize(126.0f * FMath::Max(Scale.X, Scale.Y), 288.0f * Scale.Z);
		FacingMesh->SetRelativeLocation(FVector(126.0f * Scale.X, 0.0f, 165.0f * Scale.Z));
		GetCharacterMovement()->MaxWalkSpeed = EnemyData->Attributes.MoveSpeed;

		// Voxel model (authored to the capsule's size): replaces the placeholder cylinder.
		if (USkeletalMesh* Model = EnemyData->BodyModel)
		{
			VoxelBody->SetRelativeLocation(FVector(0.0f, 0.0f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
			VoxelAnimator->Setup(VoxelBody, Model, EELVoxelPoseStyle::Unarmed, EnemyData->Weapons, EnemyData->Animations, FMath::Max(EnemyData->Attributes.MoveSpeed, 300.0f));
			UpdateAttackPose();
			VoxelBody->SetVisibility(true);
			VoxelMaterial = VoxelBody->CreateDynamicMaterialInstance(0);
			// Enemies get a warm, stronger edge of light than the heroes' cold one: the figure stays apart from the floor (GDD 5.5).
			VoxelMaterial->SetVectorParameterValue(TEXT("RimColor"), FLinearColor(1.0f, 0.6f, 0.35f));
			VoxelMaterial->SetScalarParameterValue(TEXT("RimAmount"), 0.32f);
			BodyMesh->SetVisibility(false);
			FacingMesh->SetVisibility(false);
			// Inverted Mechanic: it stands upside down relative to the arena, its feet at the top of the capsule.
			if (EnemyData->bUpsideDown)
			{
				VoxelBody->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()), FRotator(180.0f, -90.0f, 0.0f));
			}
		}
		else if (UStaticMesh* StaticModel = EnemyData->StaticModel)
		{
			// Rigid voxel model (anchors, totems): it replaces the cylinder and keeps its own painted material.
			BodyMesh->SetStaticMesh(StaticModel);
			BodyMesh->EmptyOverrideMaterials();
			BodyMesh->SetRelativeScale3D(FVector::OneVector);
			BodyMesh->SetRelativeLocation(FVector::ZeroVector);
			FacingMesh->SetVisibility(false);
		}

		// Landmark pillar: its model's origin is at its bottom. It rises from a little over the head into the sky, so it is
		// seen across the area without running through the body (owner, 2026-11-07: "a beam stands in the boss").
		if (UStaticMesh* Landmark = EnemyData->LandmarkModel)
		{
			LandmarkMesh->SetStaticMesh(Landmark);
			LandmarkMesh->SetRelativeLocation(FVector(0.0f, 0.0f, GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() * 1.35f));
			LandmarkMesh->SetRelativeScale3D(EnemyData->LandmarkScale);
			LandmarkMesh->SetVisibility(true);

			// In front of the weak point (the heart), far enough to light the whole front of the body.
			const float Height = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
			HeartLight->SetRelativeLocation(GetWeakPoint().Offset + FVector(Height * 0.8f, 0.0f, 0.0f));
			HeartLight->SetAttenuationRadius(Height * 4.0f);
			HeartLight->SetIntensity(Height * 80.0f);
			HeartLight->SetVisibility(true);
		}

		// Signal lamp (Mother Traffic Core): a big lens above the core showing the lit signal.
		const bool bHasSignals = EnemyData->Phases.ContainsByPredicate([](const FELBossPhase& Phase) { return Phase.SignalsAtOnce > 0; });
		if (bHasSignals)
		{
			const FELWeakPoint& Core = GetWeakPoint();
			SignalLamp->SetRelativeLocation(Core.Offset + FVector(Core.Radius * 0.8f, 0.0f, Core.Radius * 2.6f));
			SignalLamp->SetRelativeScale3D(FVector(Core.Radius * 1.6f * 2.0f / 100.0f));
			SignalLamp->SetVisibility(true);
			if (!SignalLampMaterial && SignalLamp->GetMaterial(0))
			{
				SignalLampMaterial = UMaterialInstanceDynamic::Create(SignalLamp->GetMaterial(0), this);
				SignalLamp->SetMaterial(0, SignalLampMaterial);
			}
			SignalLight->SetAttenuationRadius(GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() * 5.0f);
			SignalLight->SetIntensity(GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() * 120.0f);
		}

		// Mirages cast no shadow (Silicon Terraces: the shadow tells the real body from a false silhouette).
		if (bDecoy)
		{
			VoxelBody->SetCastShadow(false);
			BodyMesh->SetCastShadow(false);
		}

		// Central lens (Saint Parallax): a cold light from the weak point of the real body only.
		if (EnemyData->bLensLight && !bDecoy)
		{
			const float Height = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
			HeartLight->SetRelativeLocation(GetWeakPoint().Offset + FVector(Height * 0.4f, 0.0f, 0.0f));
			HeartLight->SetLightColor(FLinearColor(0.55f, 0.95f, 1.0f));
			HeartLight->SetAttenuationRadius(Height * 3.0f);
			HeartLight->SetIntensity(Height * 60.0f);
			HeartLight->SetVisibility(true);
		}

		// Bosses (GDD 14.14): control is shorter, status effects build up and hurt less.
		if (IsBoss())
		{
			OpenDuration = 1.5f;
			PostureBreakStunDuration = 0.6f;
			if (StatusEffects)
			{
				StatusEffects->SetBossRules(true);
			}
		}
	}
	WeakPointMesh->SetRelativeLocation(GetWeakPoint().Offset);
	RefreshBodyColor();
}

UMeshComponent* AELEnemyCharacter::GetBodyMeshForEffects() const
{
	return HasVoxelModel() ? static_cast<UMeshComponent*>(VoxelBody) : Super::GetBodyMeshForEffects();
}

bool AELEnemyCharacter::HasVoxelModel() const
{
	return VoxelAnimator && VoxelAnimator->HasModel();
}

void AELEnemyCharacter::PlayHitReaction(EELImpactWeight Weight)
{
	if (!IsBoss())
	{
		Super::PlayHitReaction(Weight);
	}
	else if (Weight == EELImpactWeight::Crushing && VoxelAnimator)
	{
		VoxelAnimator->PlayHitReaction(false);
	}
}

void AELEnemyCharacter::PlayWeaponSwing(float Duration, float ArcDegrees, bool bHeavy)
{
	if (HasVoxelModel())
	{
		VoxelAnimator->PlaySwing(Duration, ArcDegrees, bHeavy);
	}
}

void AELEnemyCharacter::RefreshBodyColor()
{
	Super::RefreshBodyColor();

	// Tethers of a dead Acolyte vanish on every machine.
	if (HasGameplayTag(ELGameplayTags::StateDead))
	{
		for (UStaticMeshComponent* Tether : TetherMeshes)
		{
			Tether->SetVisibility(false);
		}
	}

	// The law is broken: the pillar of a fallen Guardian goes out (the death tag reaches every machine).
	if (LandmarkMesh && LandmarkMesh->GetStaticMesh())
	{
		LandmarkMesh->SetVisibility(!HasGameplayTag(ELGameplayTags::StateDead));
		HeartLight->SetVisibility(!HasGameplayTag(ELGameplayTags::StateDead));
	}
	else if (EnemyData && EnemyData->bLensLight)
	{
		// The central lens goes out with the real body (a projection never had one).
		HeartLight->SetVisibility(!bDecoy && !HasGameplayTag(ELGameplayTags::StateDead));
	}

	// The voxel model keeps its painted colors and gets a tint for Open (pale gold) and death (dark).
	if (VoxelMaterial)
	{
		FLinearColor Tint = FLinearColor::Black;
		float TintAmount = 0.0f;
		if (HasGameplayTag(ELGameplayTags::StateDead))
		{
			Tint = FLinearColor(0.02f, 0.02f, 0.02f);
			TintAmount = 0.6f;
		}
		else if (HasGameplayTag(ELGameplayTags::StateOpen))
		{
			Tint = FLinearColor(1.0f, 0.85f, 0.3f);
			TintAmount = 0.5f;
		}
		else if (bDecoy && !bDecoyLooksReal)
		{
			// A false silhouette: washed out in mirage violet (Perspective Decomposition: not any more).
			Tint = FLinearColor(0.7f, 0.55f, 1.0f);
			TintAmount = 0.45f;
		}
		else if (EnemyData && EnemyData->bEchoDummy)
		{
			// An echo of an enemy, not a body: the color of souls.
			Tint = FLinearColor(0.35f, 0.9f, 0.85f);
			TintAmount = 0.6f;
		}
		else if (bMirrorCopy)
		{
			// A mirror copy: pale reflective glass.
			Tint = FLinearColor(0.75f, 0.95f, 1.0f);
			TintAmount = 0.5f;
		}
		VoxelMaterial->SetVectorParameterValue(TEXT("TintColor"), Tint);
		VoxelMaterial->SetScalarParameterValue(TEXT("TintAmount"), TintAmount);
	}
}

void AELEnemyCharacter::OnRepEnemyData()
{
	ApplyLook();
}

void AELEnemyCharacter::HandleOutOfHealth(AActor* DamageInstigator, AActor* DamageCauser, const FGameplayEffectSpec* DamageSpec, float DamageMagnitude)
{
	Super::HandleOutOfHealth(DamageInstigator, DamageCauser, DamageSpec, DamageMagnitude);

	// The AI is no longer needed; destroying it prevents controllers piling up as waves respawn.
	if (AController* EnemyController = GetController())
	{
		EnemyController->UnPossess();
		EnemyController->Destroy();
	}

	OnEnemyDied.Broadcast(this);
	SetLifeSpan(FMath::Max(CorpseLifetime, 0.1f));

	// River of Captured Faces: what a Face Thief took comes back; the Collectors near take this face.
	if (HasAuthority())
	{
		ReleaseStolen();
		NotifyCollectors(this);
	}

	// Rewards and the artifacts that listen for kills (they are silent outside a run).
	if (UELRunSubsystem* Run = HasAuthority() ? UELRunSubsystem::Get(this) : nullptr)
	{
		Run->NoteEnemyDefeated(this, DamageInstigator);
	}

	// A dead Acolyte no longer strengthens anyone (GDD: Support is the priority target).
	ClearSupportAura();

	// The Terminal Warden's terminals shut down with it, the Mirror Seed's copies break, the Walker's mirages fade.
	DestroySummons();
	DestroyDecoys();
	RefractCharges = 0;

	// A Guardian that falls in an attempt counts toward the Heart of the Rift on every machine (GDD 26.4).
	if (HasAuthority() && EnemyData && EnemyData->Role == EELEnemyRole::Guardian && !bDecoy && !bMirrorCopy)
	{
		const UELRunSubsystem* Run = UELRunSubsystem::Get(this);
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); Run && Run->IsAttemptRunning() && It; ++It)
		{
			if (AELPlayerController* PlayerController = Cast<AELPlayerController>(It->Get()))
			{
				PlayerController->ClientNoteGuardian(EnemyData->EnemyCode);
			}
		}
	}

	// A broken projection of a boss is not the boss.
	if (IsBoss() && !bDecoy)
	{
		CleanUpBossObjects();
		Announce(FText::Format(NSLOCTEXT("Afterform", "BossDefeated", "{0} is defeated"), GetDisplayName()), 4.0f);
	}
}

void AELEnemyCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AELEnemyCharacter, EnemyData);
	DOREPLIFETIME(AELEnemyCharacter, SelectedAttack);
	DOREPLIFETIME(AELEnemyCharacter, CurrentPhase);
	DOREPLIFETIME(AELEnemyCharacter, AnchorsAlive);
	DOREPLIFETIME(AELEnemyCharacter, Heat);
	DOREPLIFETIME(AELEnemyCharacter, LinkPartner);
	DOREPLIFETIME(AELEnemyCharacter, ActiveSignals);
	DOREPLIFETIME(AELEnemyCharacter, CascadeCharge);
	DOREPLIFETIME(AELEnemyCharacter, bCascadeFiring);
	DOREPLIFETIME(AELEnemyCharacter, bSignalViolated);
	DOREPLIFETIME(AELEnemyCharacter, bDecoy);
	DOREPLIFETIME(AELEnemyCharacter, bMirrorCopy);
	DOREPLIFETIME(AELEnemyCharacter, RefractCharges);
	DOREPLIFETIME(AELEnemyCharacter, bDecoyLooksReal);
	DOREPLIFETIME(AELEnemyCharacter, TerraceField);
	DOREPLIFETIME(AELEnemyCharacter, ActiveLaws);
	DOREPLIFETIME(AELEnemyCharacter, ActiveRules);
	DOREPLIFETIME(AELEnemyCharacter, WeakPointSpot);
	DOREPLIFETIME(AELEnemyCharacter, RepairTarget);
	DOREPLIFETIME(AELEnemyCharacter, FormIndex);
	DOREPLIFETIME(AELEnemyCharacter, CollectedFaces);
	DOREPLIFETIME(AELEnemyCharacter, CopiedKind);
	DOREPLIFETIME(AELEnemyCharacter, SuspendedLaws);
}

void AELEnemyCharacter::OnRepDecoyLook()
{
	RefreshBodyColor();
}
