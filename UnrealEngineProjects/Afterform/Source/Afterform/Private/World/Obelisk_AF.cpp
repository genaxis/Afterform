#include "World/Obelisk_AF.h"

#include "Characters/CharacterData_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Components/StaticMeshComponent.h"
#include "Core/PlayerController_AF.h"
#include "Core/RunSubsystem_AF.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace ObeliskLook_AF
{
	/** Height of the crystals over the floor (cm): at the hero's head, so the hero never hides the one in front. */
	static constexpr float Height = 620.0f;

	/** Direction of each branch around the Obelisk, degrees from +X: Arsenal looks at the Link of Connection. */
	static const float BranchAngles[] = { 180.0f, 252.0f, 324.0f, 36.0f, 108.0f };

	/** Colors of the states. */
	static FLinearColor GetColor(ETreeNodeState_AF State)
	{
		switch (State)
		{
		case ETreeNodeState_AF::Owned:
			return FLinearColor(FColor(0xF0, 0xB8, 0x4A));
		case ETreeNodeState_AF::Available:
			return FLinearColor(FColor(0x6B, 0xF2, 0xE6));
		case ETreeNodeState_AF::TooDear:
			return FLinearColor(FColor(0x8A, 0x6A, 0x3A));
		case ETreeNodeState_AF::Locked:
			return FLinearColor(FColor(0x5A, 0x5E, 0x6E));
		default:
			return FLinearColor(FColor(0x2A, 0x24, 0x3A));
		}
	}
}

AObelisk_AF::AObelisk_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

FVector AObelisk_AF::GetNodeSpot(const FString& Id) const
{
	TArray<int32> Rows;
	Rows.SetNumZeroed(UE_ARRAY_COUNT(ObeliskLook_AF::BranchAngles));
	for (const FTreeNode_AF* Node : Nodes)
	{
		const int32 Branch = (int32)Node->Branch;
		const int32 Row = Rows[Branch]++;
		if (Id.Equals(Node->Id))
		{
			const float Angle = FMath::DegreesToRadians(ObeliskLook_AF::BranchAngles[Branch]);
			const float Distance = RingStart + Row * RingStep;
			return GetActorLocation() + FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.0f);
		}
	}
	return FVector::ZeroVector;
}

void AObelisk_AF::Rebuild(const FString& Hero)
{
	for (UStaticMeshComponent* Crystal : Crystals)
	{
		if (Crystal)
		{
			Crystal->DestroyComponent();
		}
	}
	Crystals.Reset();
	CrystalMaterials.Reset();
	ShownHero = Hero;
	Nodes = ReturnTree_AF::GetHeroNodes(Hero);
	// Only nodes that work stand at the Obelisk: the game never shows what is still being made (owner, 2026-11-07).
	Nodes.RemoveAll([](const FTreeNode_AF* Node) { return !Node || !ReturnTree_AF::GetNodeTag(Node->Id).IsValid(); });
	Focus = nullptr;
	Charge = 0.0f;

	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* Fire = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Afterform/Materials/MI_MemoryFire.MI_MemoryFire"));
	for (const FTreeNode_AF* Node : Nodes)
	{
		UStaticMeshComponent* Crystal = NewObject<UStaticMeshComponent>(this);
		Crystal->SetStaticMesh(Cube);
		Crystal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Crystal->SetCanEverAffectNavigation(false);
		Crystal->SetMobility(EComponentMobility::Movable);
		Crystal->SetupAttachment(RootComponent);
		Crystal->RegisterComponent();

		// Deeper levels are bigger: the end of a branch reads from across the platform (the world is three times human size).
		const float Size = 1.6f + 0.25f * (int32)Node->Tier;
		Crystal->SetWorldLocation(GetNodeSpot(Node->Id) + FVector(0.0f, 0.0f, ObeliskLook_AF::Height));
		Crystal->SetWorldScale3D(FVector(Size, Size, Size * 1.5f));
		UMaterialInstanceDynamic* Material = Fire ? UMaterialInstanceDynamic::Create(Fire, this) : nullptr;
		if (Material)
		{
			Crystal->SetMaterial(0, Material);
		}
		Crystals.Add(Crystal);
		CrystalMaterials.Add(Material);
	}
}

void AObelisk_AF::UpdateLook(float Now)
{
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	for (int32 Index = 0; Index < Nodes.Num(); ++Index)
	{
		const ETreeNodeState_AF State = Run ? Run->GetNodeState(*Nodes[Index]) : ETreeNodeState_AF::NotBuilt;
		const FLinearColor Color = ObeliskLook_AF::GetColor(State);
		if (UMaterialInstanceDynamic* Material = CrystalMaterials[Index])
		{
			Material->SetVectorParameterValue(TEXT("GlowColor"), Color);
			Material->SetVectorParameterValue(TEXT("LightColor"), Color);
			Material->SetVectorParameterValue(TEXT("DarkColor"), Color * 0.5f);
		}
		const bool bFocused = Nodes[Index] == Focus;
		Crystals[Index]->SetRelativeRotation(FRotator(0.0f, Now * (bFocused ? 90.0f : 25.0f) + Index * 30.0f, 0.0f));
	}
}

void AObelisk_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Only the player at this machine: the tree and the bank are this machine's profile.
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	AHeroCharacter_AF* Hero = Controller && Controller->IsLocalController() ? Cast<AHeroCharacter_AF>(Controller->GetPawn()) : nullptr;
	// The English source name: the tree is keyed by it, the shown name changes with the language.
	const FString HeroName = Hero && Hero->GetHeroData() ? Hero->GetHeroData()->DisplayName.BuildSourceString() : FString();
	if (HeroName != ShownHero)
	{
		Rebuild(HeroName);
	}
	if (!Hero)
	{
		return;
	}

	Focus = nullptr;
	float Nearest = UseRadius;
	for (const FTreeNode_AF* Node : Nodes)
	{
		const float Distance = FVector::Dist2D(GetNodeSpot(Node->Id), Hero->GetActorLocation());
		if (Distance <= Nearest)
		{
			Nearest = Distance;
			Focus = Node;
		}
	}

	bool bHolds = Hero->IsInteractHeld();
#if WITH_DEV_AUTOMATION_TESTS
	bHolds |= bHeldByTest;
#endif
	bWaitRelease = bWaitRelease && bHolds;
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	const bool bCanBuy = Focus && Run && Run->GetNodeState(*Focus) == ETreeNodeState_AF::Available;
	if (bCanBuy && bHolds && !bWaitRelease)
	{
		Charge += DeltaSeconds / HoldTime;
		if (Charge >= 1.0f)
		{
			Buy(Hero);
		}
	}
	else
	{
		Charge = FMath::Max(Charge - DeltaSeconds / HoldTime, 0.0f);
	}
	UpdateLook(GetWorld()->GetTimeSeconds());
}

void AObelisk_AF::Buy(AHeroCharacter_AF* Hero)
{
	Charge = 0.0f;
	bWaitRelease = true;
	URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	APlayerController_AF* Controller = Cast<APlayerController_AF>(Hero->GetController());
	if (!Run || !Focus || !Run->BuyTreeNode(Focus->Id))
	{
		return;
	}
	if (Controller)
	{
		Controller->ShareReturnTree();
		Controller->ClientShowMessage_Implementation(FText::Format(NSLOCTEXT("Afterform", "NodeReturned", "{0} returns to {1}"),
			Focus->Name, Focus->HeroName), 3.0f);
	}
}
