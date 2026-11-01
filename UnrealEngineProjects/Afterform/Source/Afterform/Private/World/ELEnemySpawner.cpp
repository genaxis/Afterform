#include "World/ELEnemySpawner.h"

#include "Characters/ELEnemyCharacter.h"
#include "Components/SphereComponent.h"
#include "Core/ELRunSubsystem.h"
#include "Engine/World.h"
#include "Afterform.h"
#include "TimerManager.h"

AELEnemySpawner::AELEnemySpawner()
{
	AreaPreview = CreateDefaultSubobject<USphereComponent>(TEXT("AreaPreview"));
	RootComponent = AreaPreview;
	AreaPreview->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AreaPreview->SetHiddenInGame(true);
	AreaPreview->InitSphereRadius(1500.0f);
	AreaPreview->ShapeColor = FColor(220, 60, 40);

	EnemyClass = AELEnemyCharacter::StaticClass();
}

void AELEnemySpawner::BeginPlay()
{
	Super::BeginPlay();

	AreaPreview->SetSphereRadius(SpawnRadius);
	// After a crash an attempt can return to a dimension whose goal is done: its enemies have paid already.
	const UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	if (HasAuthority() && bSpawnOnBeginPlay && !(Run && Run->IsDimensionCleared()))
	{
		SpawnWave();
	}
}

void AELEnemySpawner::SpawnWave()
{
	UWorld* World = GetWorld();
	if (!HasAuthority() || !World || !EnemyClass)
	{
		return;
	}

	int32 Total = 0;
	for (const FELSpawnEntry& Entry : Wave)
	{
		Total += FMath::Max(Entry.Count, 0);
	}
	if (Total == 0)
	{
		return;
	}

	int32 Index = 0;
	for (const FELSpawnEntry& Entry : Wave)
	{
		for (int32 Copy = 0; Copy < Entry.Count; ++Copy, ++Index)
		{
			// Spread enemies evenly on a circle, all facing the center.
			const float Angle = 2.0f * PI * Index / Total;
			const FVector Offset(FMath::Cos(Angle) * SpawnRadius, FMath::Sin(Angle) * SpawnRadius, 0.0f);
			const FVector Location = GetActorLocation() + Offset + FVector(0.0f, 0.0f, 300.0f);
			const FTransform SpawnTransform((-Offset).Rotation(), Location);

			AELEnemyCharacter* Enemy = World->SpawnActorDeferred<AELEnemyCharacter>(EnemyClass, SpawnTransform, this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
			if (!Enemy)
			{
				continue;
			}

			Enemy->SetEnemyData(Entry.EnemyData);
			Enemy->FinishSpawning(SpawnTransform);
			Enemy->OnEnemyDied.AddUObject(this, &AELEnemySpawner::HandleEnemyDied);
			AliveEnemies.Add(Enemy);
		}
	}

	UE_LOG(LogAfterform, Log, TEXT("%s spawned %d enemies."), *GetName(), AliveEnemies.Num());
}

void AELEnemySpawner::HandleEnemyDied(AELEnemyCharacter* Enemy)
{
	AliveEnemies.RemoveAll([Enemy](const TWeakObjectPtr<AELEnemyCharacter>& Entry)
	{
		return !Entry.IsValid() || Entry.Get() == Enemy;
	});

	// During a run the place stays cleared: a respawning elite would turn rewards into a farm (GDD 19: rewards for meaningful acts).
	const UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	const bool bInRun = Run && Run->IsAttemptRunning();
	if (AliveEnemies.Num() == 0 && bRespawnWhenCleared && !bInRun)
	{
		GetWorldTimerManager().SetTimer(RespawnTimer, this, &AELEnemySpawner::SpawnWave, FMath::Max(RespawnDelay, 0.1f), false);
	}
}
