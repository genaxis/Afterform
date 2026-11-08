#include "World/ELRiftEvent.h"

#include "Characters/ELCharacterData.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Core/ELDebugSubsystem.h"
#include "Core/ELGameMode.h"
#include "Core/ELRunSubsystem.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "World/ELDimensionGoal.h"

namespace ELRiftEventRules
{
	/** Restoration lost per second while nobody stands in the circle. */
	constexpr float DecayPerSecond = 0.02f;

	/** Instability the restored obelisk takes away. */
	constexpr float Calm = 5.0f;
}

AELRiftEvent::AELRiftEvent()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// A fallen obelisk: a long stone lying on its side, slightly sunk and tilted.
	Stone = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Stone"));
	Stone->SetupAttachment(Root);
	Stone->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, 150.0f), FRotator(8.0f, 25.0f, 4.0f));
	Stone->SetRelativeScale3D(FVector(9.0f, 2.4f, 2.4f));
	Stone->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Pillar = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pillar"));
	Pillar->SetupAttachment(Root);
	Pillar->SetRelativeLocation(FVector(0.0f, 0.0f, 6000.0f));
	Pillar->SetRelativeScale3D(FVector(3.0f, 3.0f, 120.0f));
	Pillar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Pillar->SetCastShadow(false);

	Circle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Circle"));
	Circle->SetupAttachment(Root);
	Circle->SetRelativeLocation(FVector(0.0f, 0.0f, 3.0f));
	Circle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Circle->SetCastShadow(false);
	if (CubeMesh.Succeeded())
	{
		Stone->SetStaticMesh(CubeMesh.Object);
	}
	if (CylinderMesh.Succeeded())
	{
		Pillar->SetStaticMesh(CylinderMesh.Object);
		Circle->SetStaticMesh(CylinderMesh.Object);
	}
}

void AELRiftEvent::BeginPlay()
{
	Super::BeginPlay();
	// The circle shows its real size (the cylinder mesh is 100 cm wide).
	Circle->SetRelativeScale3D(FVector(Radius * 2.0f / 100.0f, Radius * 2.0f / 100.0f, 0.02f));
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		Glow = UMaterialInstanceDynamic::Create(Base, this);
		Glow->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.75f, 0.35f));
		Stone->SetMaterial(0, Glow);
		Pillar->SetMaterial(0, Glow);
		Circle->SetMaterial(0, Glow);
	}

	// Portals with meaning: only an Event portal wakes it.
	if (HasAuthority())
	{
		const UELRunSubsystem* Run = UELRunSubsystem::Get(this);
		if (Run && Run->GetDimensionPortalType() == EELPortalType::Event)
		{
			Activate();
		}
	}
	ApplyLook();
}

void AELRiftEvent::Activate()
{
	if (!HasAuthority() || bActive)
	{
		return;
	}
	bActive = true;
	WaveTimer = 2.0f;
	ApplyLook();
}

void AELRiftEvent::OnRepState()
{
	ApplyLook();
}

void AELRiftEvent::ApplyLook()
{
	SetActorHiddenInGame(!bActive);
	Pillar->SetVisibility(bActive && !bDone);
	Circle->SetVisibility(bActive && !bDone);
	if (bDone)
	{
		// Restored: the stone stands upright.
		Stone->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, 900.0f), FRotator(90.0f, 0.0f, 0.0f));
	}
}

void AELRiftEvent::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Glow)
	{
		// The stone and the pillar burn brighter as the obelisk rises.
		const float Light = bDone ? 1.0f : 0.35f + Charge * 0.65f;
		Glow->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f * Light, 0.75f * Light, 0.35f * Light));
	}
	if (!HasAuthority() || !bActive || bDone || UELDebugSubsystem::AreEnemiesFrozen(this))
	{
		return;
	}

	bool bSomeone = false;
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It && !bSomeone; ++It)
	{
		bSomeone = It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) <= Radius;
	}
	if (!bSomeone)
	{
		Charge = FMath::Max(Charge - ELRiftEventRules::DecayPerSecond * DeltaSeconds, 0.0f);
		return;
	}
	if (!bStarted)
	{
		bStarted = true;
		if (const AELGameMode* GameMode = GetWorld()->GetAuthGameMode<AELGameMode>())
		{
			GameMode->BroadcastMessage(NSLOCTEXT("Afterform", "EventStarted", "The fallen obelisk stirs: hold its circle, the dimension will try to stop you"), 3.5f);
		}
	}
	Charge = FMath::Min(Charge + DeltaSeconds / ChargeTime, 1.0f);
	WaveTimer -= DeltaSeconds;
	if (WaveTimer <= 0.0f)
	{
		WaveTimer = WaveInterval;
		SpawnWave();
	}
	if (Charge >= 1.0f)
	{
		Complete();
	}
}

void AELRiftEvent::SpawnWave()
{
	Spawned.RemoveAll([](const TWeakObjectPtr<AELEnemyCharacter>& Enemy) { return !Enemy.IsValid() || !Enemy->IsAlive(); });
	if (WaveEnemies.Num() == 0 || !EnemyClass)
	{
		return;
	}
	for (int32 Count = 0; Count < 2 && Spawned.Num() < MaxAlive; ++Count)
	{
		UELEnemyData* Data = WaveEnemies[NextEnemy % WaveEnemies.Num()];
		++NextEnemy;
		if (!Data)
		{
			continue;
		}
		// From the edge of the circle, on the ground of the event.
		const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
		const FVector Spot = GetActorLocation() + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * Radius * 1.1f + FVector(0.0f, 0.0f, 400.0f);
		const FTransform SpawnTransform((GetActorLocation() - Spot).GetSafeNormal2D().Rotation(), Spot);
		AELEnemyCharacter* Enemy = GetWorld()->SpawnActorDeferred<AELEnemyCharacter>(EnemyClass, SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (Enemy)
		{
			Enemy->SetEnemyData(Data);
			Enemy->FinishSpawning(SpawnTransform);
			Spawned.Add(Enemy);
		}
	}
}

void AELRiftEvent::Complete()
{
	bDone = true;
	ApplyLook();
	if (UELRunSubsystem* Run = UELRunSubsystem::Get(this))
	{
		Run->AddInstability(-ELRiftEventRules::Calm);
	}
	for (TActorIterator<AELDimensionGoal> It(GetWorld()); It; ++It)
	{
		It->OfferEventReward(GetActorLocation());
		break;
	}
	if (const AELGameMode* GameMode = GetWorld()->GetAuthGameMode<AELGameMode>())
	{
		GameMode->BroadcastMessage(NSLOCTEXT("Afterform", "EventDone", "The obelisk stands again: Instability eases, its gift waits beside it"), 4.0f);
	}
}

void AELRiftEvent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AELRiftEvent, bActive);
	DOREPLIFETIME(AELRiftEvent, bDone);
	DOREPLIFETIME(AELRiftEvent, Charge);
}
