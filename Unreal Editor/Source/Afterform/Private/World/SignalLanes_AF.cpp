#include "World/SignalLanes_AF.h"

#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DebugSubsystem_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"

namespace LaneStyle_AF
{
	/** Colors of the lane states: dark street, amber warning, electric turquoise current, a dim false amber. */
	static const FLinearColor Dark(0.035f, 0.04f, 0.045f);
	static const FLinearColor Warning(1.0f, 0.55f, 0.08f);
	static const FLinearColor Live(0.45f, 1.0f, 0.95f);
	static const FLinearColor False(0.32f, 0.2f, 0.05f);

	/** Seconds between damage ticks in a live lane. */
	static constexpr float HurtInterval = 0.5f;

	/** Height of the end posts, in cm. */
	static constexpr float PostHeight = 500.0f;
}

ASignalLanes_AF::ASignalLanes_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ASignalLanes_AF::BeginPlay()
{
	Super::BeginPlay();
	BuildMeshes();
	PaintLanes();
}

void ASignalLanes_AF::Configure(const FBossPhase_AF& Phase)
{
	const int32 Count = FMath::Clamp(Phase.LaneCount, 2, 12);
	// At least one lane always stays safe and honest.
	LiveLanes = FMath::Clamp(Phase.LiveLanes, 1, Count - 1);
	FalseLanes = FMath::Clamp(Phase.FalseLanes, 0, Count - 1 - LiveLanes);
	bSwapLanes = Phase.bSwapLanes;
	Interval = FMath::Max(Phase.LaneInterval, Phase.LaneWarning + 0.5f);
	WarningTime = Phase.LaneWarning;
	DamagePerSecond = Phase.LaneDamagePerSecond;
	ShockPerSecond = Phase.LaneShockPerSecond;
	FieldSize = Phase.LaneFieldSize;
	if (LaneStates.Num() != Count)
	{
		LaneStates.Init(ELaneState_AF::Dark, Count);
	}
	// A new phase starts its own schedule: a swap must not invert the last schedule of the previous phase
	// (with a different number of live lanes that would light the wrong count).
	ScheduledLive.Reset();
	bConfigured = true;
	BuildMeshes();
	StartSchedule();
}

ELaneState_AF ASignalLanes_AF::GetLaneState(int32 Lane) const
{
	return LaneStates.IsValidIndex(Lane) ? LaneStates[Lane] : ELaneState_AF::Dark;
}

int32 ASignalLanes_AF::GetLaneAt(const FVector& Location) const
{
	const FVector Local = Location - GetActorLocation();
	if (LaneStates.Num() == 0 || FMath::Abs(Local.X) > FieldSize.X * 0.5f || FMath::Abs(Local.Y) > FieldSize.Y * 0.5f || FMath::Abs(Local.Z) > 600.0f)
	{
		return INDEX_NONE;
	}
	const float LaneWidth = FieldSize.Y / LaneStates.Num();
	return FMath::Clamp(FMath::FloorToInt((Local.Y + FieldSize.Y * 0.5f) / LaneWidth), 0, LaneStates.Num() - 1);
}

FVector ASignalLanes_AF::GetLaneCenter(int32 Lane) const
{
	const float LaneWidth = FieldSize.Y / FMath::Max(LaneStates.Num(), 1);
	return GetActorLocation() + FVector(0.0f, -FieldSize.Y * 0.5f + LaneWidth * (Lane + 0.5f), 0.0f);
}

void ASignalLanes_AF::StartSchedule()
{
	if (!HasAuthority() || LaneStates.Num() == 0)
	{
		return;
	}
	ScheduleTime = 0.0f;
	const int32 Count = LaneStates.Num();

	// Schedule Change: the lanes that were live become safe, the safe ones go live.
	TArray<int32> NextLive;
	if (bSwapLanes && ScheduledLive.Num() > 0)
	{
		for (int32 Lane = 0; Lane < Count; ++Lane)
		{
			if (!ScheduledLive.Contains(Lane))
			{
				NextLive.Add(Lane);
			}
		}
	}
	else
	{
		// Random lanes, preferably not side by side, so the safe ground is spread across the field.
		TArray<int32> Order;
		for (int32 Lane = 0; Lane < Count; ++Lane)
		{
			Order.Add(Lane);
		}
		for (int32 Index = Order.Num() - 1; Index > 0; --Index)
		{
			Order.Swap(Index, FMath::RandRange(0, Index));
		}
		for (const int32 Lane : Order)
		{
			if (NextLive.Num() < LiveLanes && !NextLive.Contains(Lane - 1) && !NextLive.Contains(Lane + 1))
			{
				NextLive.Add(Lane);
			}
		}
		for (const int32 Lane : Order)
		{
			if (NextLive.Num() < LiveLanes && !NextLive.Contains(Lane))
			{
				NextLive.Add(Lane);
			}
		}
	}
	// Never every lane at once: one stays safe.
	while (NextLive.Num() >= Count)
	{
		NextLive.RemoveAt(FMath::RandRange(0, NextLive.Num() - 1));
	}
	ScheduledLive = NextLive;

	// Line Fault: some of the safe lanes lie.
	TArray<int32> Safe;
	for (int32 Lane = 0; Lane < Count; ++Lane)
	{
		LaneStates[Lane] = ScheduledLive.Contains(Lane) ? ELaneState_AF::Warning : ELaneState_AF::Dark;
		if (!ScheduledLive.Contains(Lane))
		{
			Safe.Add(Lane);
		}
	}
	for (int32 Index = 0; Index < FalseLanes && Safe.Num() > 1; ++Index)
	{
		const int32 Pick = FMath::RandRange(0, Safe.Num() - 1);
		LaneStates[Safe[Pick]] = ELaneState_AF::FalseSignal;
		Safe.RemoveAt(Pick);
	}
	PaintLanes();
}

void ASignalLanes_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Debug freeze: the schedule waits.
	if (HasAuthority() && bConfigured && !UDebugSubsystem_AF::AreEnemiesFrozen(this))
	{
		ScheduleTime += DeltaSeconds;
		if (ScheduleTime >= WarningTime)
		{
			// The warning is over: real warnings go live, false ones go dark.
			bool bChanged = false;
			for (ELaneState_AF& State : LaneStates)
			{
				if (State == ELaneState_AF::Warning || State == ELaneState_AF::FalseSignal)
				{
					State = State == ELaneState_AF::Warning ? ELaneState_AF::Live : ELaneState_AF::Dark;
					bChanged = true;
				}
			}
			if (bChanged)
			{
				HurtTimer = LaneStyle_AF::HurtInterval;
			}
		}
		HurtTimer += DeltaSeconds;
		if (HurtTimer >= LaneStyle_AF::HurtInterval)
		{
			HurtTimer = 0.0f;
			HurtHeroes();
		}
		if (ScheduleTime >= Interval)
		{
			StartSchedule();
		}
	}

	if (GetNetMode() != NM_DedicatedServer)
	{
		PaintLanes();
	}
}

void ASignalLanes_AF::HurtHeroes()
{
	for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It; ++It)
	{
		AHeroCharacter_AF* Hero = *It;
		UAbilitySystemComponent_AF* AbilitySystem = Hero->GetELAbilitySystem();
		const FVector Feet = Hero->GetActorLocation() - FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight());
		const int32 Lane = GetLaneAt(Feet);
		if (!AbilitySystem || !Hero->IsAlive() || Lane == INDEX_NONE || LaneStates[Lane] != ELaneState_AF::Live)
		{
			continue;
		}
		// The current goes through the hero: no block stops it, only stepping off the lane (or a dodge) does.
		FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(UDamageEffect_AF::StaticClass(), 1.0f, AbilitySystem->MakeEffectContext());
		if (Spec.IsValid())
		{
			Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataDamage, DamagePerSecond * LaneStyle_AF::HurtInterval);
			Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataPosture, 0.0f);
			Spec.Data->AddDynamicAssetTag(GameplayTags_AF::DamageTypeUnblockable);
			AbilitySystem->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
		}
		if (Hero->GetStatusEffects() && !Hero->HasGameplayTag(GameplayTags_AF::StateDodging))
		{
			Hero->GetStatusEffects()->AddBuildup(EStatusEffect_AF::Shock, ShockPerSecond * LaneStyle_AF::HurtInterval, this);
		}
	}
}

void ASignalLanes_AF::BuildMeshes()
{
	if (GetNetMode() == NM_DedicatedServer || LaneStates.Num() == 0)
	{
		return;
	}
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UMaterialInterface* BasicMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!Cube || !Cylinder || !BasicMaterial)
	{
		return;
	}
	auto MakeMesh = [this, BasicMaterial](UStaticMesh* Mesh, TArray<TObjectPtr<UStaticMeshComponent>>& Meshes, TArray<TObjectPtr<UMaterialInstanceDynamic>>& Materials)
	{
		UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(this);
		Component->SetStaticMesh(Mesh);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCanEverAffectNavigation(false);
		Component->SetCastShadow(false);
		Component->SetupAttachment(GetRootComponent());
		Component->RegisterComponent();
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(BasicMaterial, this);
		Component->SetMaterial(0, Material);
		Meshes.Add(Component);
		Materials.Add(Material);
	};
	while (LaneMeshes.Num() < LaneStates.Num())
	{
		MakeMesh(Cube, LaneMeshes, LaneMaterials);
		MakeMesh(Cylinder, PostMeshes, PostMaterials);
		MakeMesh(Cylinder, PostMeshes, PostMaterials);
	}

	// Lanes slightly narrower than their share, so the gaps between them read as borders.
	const float LaneWidth = FieldSize.Y / LaneStates.Num();
	for (int32 Lane = 0; Lane < LaneMeshes.Num(); ++Lane)
	{
		const bool bUsed = Lane < LaneStates.Num();
		LaneMeshes[Lane]->SetVisibility(bUsed);
		PostMeshes[Lane * 2]->SetVisibility(bUsed);
		PostMeshes[Lane * 2 + 1]->SetVisibility(bUsed);
		if (!bUsed)
		{
			continue;
		}
		const float Y = -FieldSize.Y * 0.5f + LaneWidth * (Lane + 0.5f);
		LaneMeshes[Lane]->SetRelativeLocation(FVector(0.0f, Y, 3.0f));
		LaneMeshes[Lane]->SetRelativeScale3D(FVector(FieldSize.X / 100.0f, LaneWidth * 0.9f / 100.0f, 0.04f));
		for (int32 Side = 0; Side < 2; ++Side)
		{
			UStaticMeshComponent* Post = PostMeshes[Lane * 2 + Side];
			Post->SetRelativeLocation(FVector((Side == 0 ? -0.5f : 0.5f) * FieldSize.X, Y, LaneStyle_AF::PostHeight * 0.5f));
			Post->SetRelativeScale3D(FVector(0.7f, 0.7f, LaneStyle_AF::PostHeight / 100.0f));
		}
	}
}

void ASignalLanes_AF::PaintLanes()
{
	if (GetNetMode() == NM_DedicatedServer || LaneMaterials.Num() < LaneStates.Num())
	{
		return;
	}
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	for (int32 Lane = 0; Lane < LaneStates.Num(); ++Lane)
	{
		FLinearColor LaneColor = LaneStyle_AF::Dark;
		FLinearColor PostColor = FLinearColor(0.08f, 0.08f, 0.09f);
		switch (LaneStates[Lane])
		{
		case ELaneState_AF::Warning:
			// A steady amber pulse; both end posts burn amber: this one is real.
			LaneColor = LaneStyle_AF::Warning * (0.65f + 0.35f * FMath::Sin(Now * 10.0f));
			PostColor = LaneStyle_AF::Warning;
			break;
		case ELaneState_AF::Live:
			LaneColor = LaneStyle_AF::Live * (0.8f + 0.2f * FMath::Sin(Now * 30.0f + Lane));
			PostColor = LaneStyle_AF::Live;
			break;
		case ELaneState_AF::FalseSignal:
			// A broken, irregular flicker and dark posts: a false signal of the Line Fault.
			LaneColor = FMath::Fmod(Now * 7.3f + Lane * 1.7f, 1.0f) < 0.45f ? LaneStyle_AF::False : LaneStyle_AF::Dark;
			break;
		default:
			break;
		}
		LaneMaterials[Lane]->SetVectorParameterValue(TEXT("Color"), LaneColor);
		PostMaterials[Lane * 2]->SetVectorParameterValue(TEXT("Color"), PostColor);
		PostMaterials[Lane * 2 + 1]->SetVectorParameterValue(TEXT("Color"), PostColor);
	}
}

void ASignalLanes_AF::OnRepLanes()
{
	BuildMeshes();
	PaintLanes();
}

void ASignalLanes_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ASignalLanes_AF, LaneStates);
	DOREPLIFETIME(ASignalLanes_AF, FieldSize);
}
