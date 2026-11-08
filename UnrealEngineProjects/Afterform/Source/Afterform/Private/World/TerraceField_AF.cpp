#include "World/TerraceField_AF.h"

#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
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

namespace TerraceStyle_AF
{
	/** Colors: sandstone blocks, plain tops, the steady cyan of truth, the violet of false steps, red strikes, amber moves. */
	static const FLinearColor Block(0.42f, 0.34f, 0.22f);
	static const FLinearColor Plain(0.2f, 0.16f, 0.11f);
	static const FLinearColor Truth(0.2f, 0.9f, 1.0f);
	static const FLinearColor False(0.6f, 0.3f, 0.95f);
	static const FLinearColor Struck(1.0f, 0.12f, 0.05f);
	static const FLinearColor Shifting(1.0f, 0.6f, 0.1f);

	/** Every block is this tall; it moves up and down whole (only translation: heroes on it ride along). */
	static constexpr float BlockHeight = ATerraceField_AF::MaxLevel * ATerraceField_AF::StepHeight + 600.0f;

	/** The top of a level-0 platform stands this far above the ground. */
	static constexpr float BaseHeight = 20.0f;

	/** How fast a platform moves, in cm per second (one level per second). */
	static constexpr float MoveSpeed = ATerraceField_AF::StepHeight;

	/** How long a struck platform shows red. */
	static constexpr float StruckTime = 0.8f;
}

ATerraceField_AF::ATerraceField_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// The starting staircase: rows climb toward the boss, every other column one level lower (steps and gaps).
	Levels.SetNum(Columns * Rows);
	Marks.Init(ETerraceMark_AF::None, Columns * Rows);
	for (int32 Row = 0; Row < Rows; ++Row)
	{
		for (int32 Column = 0; Column < Columns; ++Column)
		{
			Levels[CellIndex(Column, Row)] = static_cast<uint8>(FMath::Clamp(Row - Column % 2, 0, MaxLevel));
		}
	}
}

void ATerraceField_AF::BeginPlay()
{
	Super::BeginPlay();
	BuildMeshes();
}

void ATerraceField_AF::Configure(const FBossPhase_AF& Phase)
{
	Mode = Phase.TerraceMode;
	Interval = FMath::Max(Phase.TerraceInterval, Phase.TerraceWarning + 1.5f);
	WarningTime = Phase.TerraceWarning;
	FalseMarks = Phase.TerraceFalseMarks;
	Shifts = Phase.TerraceShifts;
	Damage = Phase.TerraceDamage;
	Distortion = Phase.TerraceDistortion;
	bConfigured = true;
	StartCycle();
}

int32 ATerraceField_AF::GetCellAt(const FVector& Location) const
{
	const FVector Local = Location - GetActorLocation();
	const int32 Column = FMath::FloorToInt(Local.X / CellSize + Columns * 0.5f);
	const int32 Row = FMath::FloorToInt(Local.Y / CellSize + Rows * 0.5f);
	if (Column < 0 || Column >= Columns || Row < 0 || Row >= Rows)
	{
		return INDEX_NONE;
	}
	// Standing on (or just above) the top: a hero in the air far above or under it is not on it.
	const int32 Cell = CellIndex(Column, Row);
	const float Top = GetCellTop(Cell).Z;
	return Location.Z >= Top - 150.0f && Location.Z <= Top + 400.0f ? Cell : INDEX_NONE;
}

FVector ATerraceField_AF::GetCellTop(int32 Cell) const
{
	const int32 Column = Cell % Columns;
	const int32 Row = Cell / Columns;
	return GetActorLocation() + FVector((Column - (Columns - 1) * 0.5f) * CellSize, (Row - (Rows - 1) * 0.5f) * CellSize,
		GetLevel(Cell) * StepHeight + TerraceStyle_AF::BaseHeight);
}

int32 ATerraceField_AF::GetLevel(int32 Cell) const
{
	return Levels.IsValidIndex(Cell) ? Levels[Cell] : 0;
}

ETerraceMark_AF ATerraceField_AF::GetMark(int32 Cell) const
{
	return Marks.IsValidIndex(Cell) ? Marks[Cell] : ETerraceMark_AF::None;
}

int32 ATerraceField_AF::GetTruePathEnd() const
{
	return TruePathColumn == INDEX_NONE ? INDEX_NONE : CellIndex(TruePathColumn, Rows - 1);
}

void ATerraceField_AF::StartCycle()
{
	if (!HasAuthority())
	{
		return;
	}
	CycleTime = 0.0f;
	bResolved = false;
	PendingShifts.Reset();
	PendingLevels.Reset();
	TruePathColumn = INDEX_NONE;
	for (ETerraceMark_AF& Mark : Marks)
	{
		Mark = ETerraceMark_AF::None;
	}

	auto Shuffled = [](TArray<int32> Items)
	{
		for (int32 Index = Items.Num() - 1; Index > 0; --Index)
		{
			Items.Swap(Index, FMath::RandRange(0, Index));
		}
		return Items;
	};

	if (Mode == ETerraceMode_AF::TruePath)
	{
		// One column glows steady (the true path to the boss), FalseMarks others flicker (false paths).
		TArray<int32> ColumnOrder;
		for (int32 Column = 0; Column < Columns; ++Column)
		{
			ColumnOrder.Add(Column);
		}
		ColumnOrder = Shuffled(ColumnOrder);
		TruePathColumn = ColumnOrder[0];
		for (int32 Index = 0; Index < ColumnOrder.Num() && Index <= FalseMarks; ++Index)
		{
			for (int32 Row = 0; Row < Rows; ++Row)
			{
				Marks[CellIndex(ColumnOrder[Index], Row)] = Index == 0 ? ETerraceMark_AF::TruePath : ETerraceMark_AF::FalsePath;
			}
		}
		return;
	}
	if (Mode == ETerraceMode_AF::None)
	{
		return;
	}

	// False Staircase: of the raised platforms (the ascents) some are false; the rest show they are true.
	TArray<int32> Raised;
	TArray<int32> All;
	for (int32 Cell = 0; Cell < Levels.Num(); ++Cell)
	{
		All.Add(Cell);
		if (Levels[Cell] > 0)
		{
			Raised.Add(Cell);
		}
	}
	Raised = Shuffled(Raised);
	for (int32 Index = 0; Index < Raised.Num(); ++Index)
	{
		Marks[Raised[Index]] = Index < FalseMarks ? ETerraceMark_AF::FalseStep : ETerraceMark_AF::TrueStep;
	}

	// Terrace Fracture: some unmarked-false platforms rise or sink a level after the warning.
	if (Mode == ETerraceMode_AF::Fracture)
	{
		for (const int32 Cell : Shuffled(All))
		{
			if (PendingShifts.Num() >= Shifts)
			{
				break;
			}
			if (Marks[Cell] == ETerraceMark_AF::FalseStep)
			{
				continue;
			}
			const int32 Level = Levels[Cell];
			const int32 Next = Level == 0 ? 1 : Level == MaxLevel ? MaxLevel - 1 : (FMath::RandBool() ? Level + 1 : Level - 1);
			PendingShifts.Add(Cell);
			PendingLevels.Add(static_cast<uint8>(Next));
			Marks[Cell] = ETerraceMark_AF::Shifting;
		}
	}
}

void ATerraceField_AF::Resolve()
{
	bResolved = true;
	AEnemyCharacter_AF* Boss = Cast<AEnemyCharacter_AF>(GetOwner());
	bool bTruePathReached = false;

	for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It; ++It)
	{
		AHeroCharacter_AF* Hero = *It;
		if (!Hero->IsAlive())
		{
			continue;
		}
		const FVector Feet = Hero->GetActorLocation() - FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight());
		const int32 Cell = GetCellAt(Feet);
		const ETerraceMark_AF Mark = GetMark(Cell);
		if (Mark == ETerraceMark_AF::FalseStep || Mark == ETerraceMark_AF::FalsePath)
		{
			StrikeHero(Hero);
		}
		bTruePathReached |= Cell != INDEX_NONE && Cell == GetTruePathEnd();
	}

	// The marks show what happened: false ones strike red, true ones go plain; moving platforms take their level.
	for (ETerraceMark_AF& Mark : Marks)
	{
		Mark = Mark == ETerraceMark_AF::FalseStep || Mark == ETerraceMark_AF::FalsePath ? ETerraceMark_AF::Struck : ETerraceMark_AF::None;
	}
	for (int32 Index = 0; Index < PendingShifts.Num(); ++Index)
	{
		Levels[PendingShifts[Index]] = PendingLevels[Index];
	}
	PendingShifts.Reset();
	PendingLevels.Reset();

	// True Path: a hero who read the steady line and stands at its end opens the boss.
	if (Mode == ETerraceMode_AF::TruePath && bTruePathReached && Boss)
	{
		Boss->ExposeOnTruePath();
	}
}

void ATerraceField_AF::StrikeHero(AHeroCharacter_AF* Hero) const
{
	UAbilitySystemComponent_AF* AbilitySystem = Hero->GetELAbilitySystem();
	if (!AbilitySystem || Hero->HasGameplayTag(GameplayTags_AF::StateDodging) || Hero->HasGameplayTag(GameplayTags_AF::StateInvulnerable))
	{
		return;
	}
	// The false step gives way under the hero: no block stops it, only a dodge at that moment does.
	FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(UDamageEffect_AF::StaticClass(), 1.0f, AbilitySystem->MakeEffectContext());
	if (Spec.IsValid())
	{
		Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataDamage, Damage);
		Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataPosture, 0.0f);
		Spec.Data->AddDynamicAssetTag(GameplayTags_AF::DamageTypeUnblockable);
		AbilitySystem->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
	}
	if (Hero->GetStatusEffects() && Distortion > 0.0f)
	{
		Hero->GetStatusEffects()->AddBuildup(EStatusEffect_AF::Distortion, Distortion, GetOwner());
	}
}

void ATerraceField_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Debug freeze: the cycle waits.
	if (HasAuthority() && bConfigured && Mode != ETerraceMode_AF::None && !UDebugSubsystem_AF::AreEnemiesFrozen(this))
	{
		CycleTime += DeltaSeconds;
		if (!bResolved && CycleTime >= WarningTime)
		{
			Resolve();
		}
		if (bResolved && CycleTime >= WarningTime + TerraceStyle_AF::StruckTime)
		{
			for (ETerraceMark_AF& Mark : Marks)
			{
				if (Mark == ETerraceMark_AF::Struck)
				{
					Mark = ETerraceMark_AF::None;
				}
			}
		}
		if (CycleTime >= Interval)
		{
			StartCycle();
		}
	}
	UpdateMeshes(DeltaSeconds);
}

void ATerraceField_AF::BuildMeshes()
{
	if (BlockMeshes.Num() > 0)
	{
		return;
	}
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* BasicMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!Cube || !BasicMaterial)
	{
		return;
	}
	ShownHeights.SetNum(Levels.Num());
	for (int32 Cell = 0; Cell < Levels.Num(); ++Cell)
	{
		// The block is solid ground on every machine (the server's copy is the one that counts).
		UStaticMeshComponent* Block = NewObject<UStaticMeshComponent>(this);
		Block->SetMobility(EComponentMobility::Movable);
		Block->SetStaticMesh(Cube);
		Block->SetCollisionProfileName(TEXT("BlockAll"));
		Block->SetCanEverAffectNavigation(false);
		Block->SetupAttachment(GetRootComponent());
		Block->SetRelativeScale3D(FVector(CellSize * 0.96f / 100.0f, CellSize * 0.96f / 100.0f, TerraceStyle_AF::BlockHeight / 100.0f));
		Block->RegisterComponent();
		UMaterialInstanceDynamic* BlockMaterial = UMaterialInstanceDynamic::Create(BasicMaterial, this);
		BlockMaterial->SetVectorParameterValue(TEXT("Color"), TerraceStyle_AF::Block * (0.85f + 0.08f * (Cell % 3)));
		Block->SetMaterial(0, BlockMaterial);
		BlockMeshes.Add(Block);

		UStaticMeshComponent* Top = NewObject<UStaticMeshComponent>(this);
		Top->SetMobility(EComponentMobility::Movable);
		Top->SetStaticMesh(Cube);
		Top->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Top->SetCanEverAffectNavigation(false);
		Top->SetCastShadow(false);
		Top->SetupAttachment(GetRootComponent());
		Top->SetRelativeScale3D(FVector(CellSize * 0.8f / 100.0f, CellSize * 0.8f / 100.0f, 0.06f));
		Top->RegisterComponent();
		UMaterialInstanceDynamic* TopMaterial = UMaterialInstanceDynamic::Create(BasicMaterial, this);
		Top->SetMaterial(0, TopMaterial);
		TopMeshes.Add(Top);
		TopMaterials.Add(TopMaterial);

		ShownHeights[Cell] = Levels[Cell] * StepHeight;
	}
	UpdateMeshes(0.0f);
}

void ATerraceField_AF::UpdateMeshes(float DeltaSeconds)
{
	if (BlockMeshes.Num() != Levels.Num())
	{
		return;
	}
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	for (int32 Cell = 0; Cell < Levels.Num(); ++Cell)
	{
		ShownHeights[Cell] = FMath::FInterpConstantTo(ShownHeights[Cell], Levels[Cell] * StepHeight, DeltaSeconds, TerraceStyle_AF::MoveSpeed);
		const FVector Center = GetCellTop(Cell) - GetActorLocation();
		const float TopZ = ShownHeights[Cell] + TerraceStyle_AF::BaseHeight;
		BlockMeshes[Cell]->SetRelativeLocation(FVector(Center.X, Center.Y, TopZ - TerraceStyle_AF::BlockHeight * 0.5f));
		TopMeshes[Cell]->SetRelativeLocation(FVector(Center.X, Center.Y, TopZ + 4.0f));

		if (GetNetMode() == NM_DedicatedServer)
		{
			continue;
		}
		// Truth is steady; lies flicker and break up (GDD 24.12: the real signal is always the cleaner one).
		const bool bFlicker = FMath::Fmod(Now * 6.0f + Cell * 0.37f, 1.0f) < 0.45f;
		FLinearColor Color = TerraceStyle_AF::Plain * (1.0f + 0.25f * Levels[Cell]);
		switch (Marks[Cell])
		{
		case ETerraceMark_AF::TrueStep:
		case ETerraceMark_AF::TruePath:
			Color = TerraceStyle_AF::Truth;
			break;
		case ETerraceMark_AF::FalseStep:
			Color = bFlicker ? TerraceStyle_AF::False : TerraceStyle_AF::False * 0.25f;
			break;
		case ETerraceMark_AF::FalsePath:
			Color = bFlicker ? TerraceStyle_AF::Truth : TerraceStyle_AF::Truth * 0.2f;
			break;
		case ETerraceMark_AF::Struck:
			Color = TerraceStyle_AF::Struck;
			break;
		case ETerraceMark_AF::Shifting:
			Color = TerraceStyle_AF::Shifting * (0.6f + 0.4f * FMath::Sin(Now * 12.0f));
			break;
		default:
			break;
		}
		TopMaterials[Cell]->SetVectorParameterValue(TEXT("Color"), Color);
	}
}

void ATerraceField_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATerraceField_AF, Levels);
	DOREPLIFETIME(ATerraceField_AF, Marks);
	DOREPLIFETIME(ATerraceField_AF, Mode);
}
