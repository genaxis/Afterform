#include "World/Obelisk_AF.h"

#include "Characters/CharacterData_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Math/RandomStream.h"
#include "World/HeroSwitchPoint_AF.h"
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

	/**
	 * The tree of each hero (owner, 2026-11-12: every hero's tree has its own model). Built of blocks from these numbers:
	 * the stone of the trunk and of the tree's marks, how tall it is and how thick, how its trunk winds and leans, how its
	 * boughs rise or droop, and what crowns it (0 nothing, 1 a ring of stones, 2 blades standing up, 3 strands hanging down,
	 * 4 a cap of slabs).
	 */
	struct FTreeStyle
	{
		const TCHAR* Hero;
		const TCHAR* Trunk;
		const TCHAR* Marks;
		float Height;
		float Girth;
		float Wind;
		float Lean;
		float Rise;
		int32 Crown;
	};

	static const FTreeStyle Styles[] = {
		{ TEXT("Hans"), TEXT("MI_ChainIron"), TEXT("MI_ForgeHotIron"), 2300.0f, 300.0f, 0.0f, 0.0f, 0.55f, 2 },
		{ TEXT("Gwil"), TEXT("MI_LivingRoot"), TEXT("MI_LivingCrystal"), 2500.0f, 230.0f, 55.0f, 0.10f, 0.75f, 3 },
		{ TEXT("Gark"), TEXT("MI_ObeliskStone"), TEXT("MI_RiverRedGlow"), 2100.0f, 360.0f, 0.0f, 0.0f, 0.30f, 4 },
		{ TEXT("Lancer"), TEXT("MI_AbyssTower"), TEXT("MI_RunicSeam"), 3000.0f, 200.0f, 10.0f, 0.0f, 0.95f, 2 },
		{ TEXT("Nemo"), TEXT("MI_EntropyMachine"), TEXT("MI_EntropyRedGlow"), 2200.0f, 260.0f, 90.0f, 0.0f, 0.45f, 1 },
		{ TEXT("Rice"), TEXT("MI_AmberBronze"), TEXT("MI_AmberGlowBlock"), 2000.0f, 250.0f, 30.0f, 0.16f, 0.60f, 1 },
		{ TEXT("Spite"), TEXT("MI_AshBone"), TEXT("MI_ChaosFracture"), 2300.0f, 220.0f, 130.0f, 0.22f, 0.35f, 3 },
		{ TEXT("Umas"), TEXT("MI_BetweenStone"), TEXT("MI_SiliconCyanGlow"), 2700.0f, 210.0f, 15.0f, 0.05f, 0.85f, 0 },
		{ TEXT("Callisto"), TEXT("MI_ArchiveStone"), TEXT("MI_MemoryGold"), 2400.0f, 320.0f, 0.0f, 0.0f, 0.60f, 4 },
		{ TEXT("Zart"), TEXT("MI_InterworldFloor"), TEXT("MI_ArchiveSealGlow"), 2200.0f, 280.0f, 45.0f, 0.0f, 0.50f, 1 },
		{ TEXT("Okin"), TEXT("MI_ForgeRust"), TEXT("MI_MoltenCore"), 2400.0f, 300.0f, 20.0f, 0.28f, 0.40f, 2 },
		{ TEXT("Frida"), TEXT("MI_FuneralIce"), TEXT("MI_BellBronze"), 2500.0f, 240.0f, 35.0f, 0.08f, 0.20f, 3 },
	};

	static const FTreeStyle& FindStyle(const FString& Hero)
	{
		for (const FTreeStyle& Style : Styles)
		{
			if (Hero.Equals(Style.Hero))
			{
				return Style;
			}
		}
		return Styles[0];
	}

	/** Where the trunk's middle is at a height (cm, in the tree's own space): it winds around the upright and leans. */
	static FVector TrunkAt(const FTreeStyle& Style, float At)
	{
		const float Up = At / Style.Height;
		const float Turn = Up * 2.4f * PI;
		return FVector(FMath::Cos(Turn) * Style.Wind * Up + Style.Lean * At, FMath::Sin(Turn) * Style.Wind * Up, At);
	}

	/** A crystal is read through the tree's camera when it lies within this angle of the middle of the view (degrees). */
	static constexpr float PickAngle = 7.5f;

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
	const auto MakeBlocks = [this](const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* Blocks = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Blocks->SetupAttachment(RootComponent);
		Blocks->SetMobility(EComponentMobility::Movable);
		Blocks->SetCanEverAffectNavigation(false);
		Blocks->SetCollisionProfileName(TEXT("BlockAll"));
		return Blocks;
	};
	TrunkBlocks = MakeBlocks(TEXT("TrunkBlocks"));
	CrownBlocks = MakeBlocks(TEXT("CrownBlocks"));
	CrownBlocks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ViewCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ViewCamera"));
	ViewCamera->SetupAttachment(RootComponent);
	ViewCamera->SetUsingAbsoluteRotation(true);
	ViewCamera->SetUsingAbsoluteLocation(true);
	ViewCamera->bAutoActivate = true;
	bFindCameraComponentWhenViewTarget = true;
}

int32 AObelisk_AF::GetBlockCount() const
{
	return TrunkBlocks->GetInstanceCount() + CrownBlocks->GetInstanceCount();
}

FVector AObelisk_AF::GetNodePlace(const FTreeNode_AF& Node, int32 Row) const
{
	// Over its place on the ground, on the bough of its branch: higher with every row for a tree whose boughs rise.
	const ObeliskLook_AF::FTreeStyle& Style = ObeliskLook_AF::FindStyle(ShownHero);
	const FVector Ground = GetNodeSpot(Node.Id);
	const float Out = RingStart + Row * RingStep;
	return FVector(Ground.X, Ground.Y, GetActorLocation().Z + Style.Height * 0.36f + Out * Style.Rise * 0.5f + ObeliskLook_AF::Height * 0.5f);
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
	UStaticMesh* Block = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Afterform/Art/Shapes/SM_Block.SM_Block"));
	Block = Block ? Block : Cube;
	UMaterialInterface* Fire = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Afterform/Materials/MI_MemoryFire.MI_MemoryFire"));

	// The tree itself, of this hero's shape and stone. Everything in the tree's own space (the trunk rises from the actor).
	const ObeliskLook_AF::FTreeStyle& Style = ObeliskLook_AF::FindStyle(Hero);
	TrunkBlocks->ClearInstances();
	CrownBlocks->ClearInstances();
	TrunkBlocks->SetStaticMesh(Block);
	CrownBlocks->SetStaticMesh(Block);
	const auto Stone = [](const TCHAR* Name)
	{
		return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Afterform/Materials/%s.%s"), Name, Name));
	};
	TrunkBlocks->SetMaterial(0, Stone(Style.Trunk));
	CrownBlocks->SetMaterial(0, Stone(Style.Marks));
	FRandomStream Random(GetTypeHash(Hero));
	TArray<FTransform> Trunk;
	TArray<FTransform> Marks;
	const auto Add = [](TArray<FTransform>& To, const FVector& Middle, const FVector& Size, const FRotator& Turn)
	{
		To.Add(FTransform(Turn, Middle, Size / 100.0f));
	};
	// The trunk: blocks one on another, thinner toward the top, each turned a little from the one below.
	const int32 Segments = 9;
	for (int32 Index = 0; Index < Segments; ++Index)
	{
		const float Share = float(Index) / float(Segments - 1);
		const float Piece = Style.Height / Segments;
		const float Thick = Style.Girth * FMath::Lerp(1.0f, 0.42f, Share) * Random.FRandRange(0.9f, 1.1f);
		Add(Trunk, ObeliskLook_AF::TrunkAt(Style, (Index + 0.5f) * Piece), FVector(Thick, Thick, Piece * 1.06f), FRotator(0.0f, Index * 23.0f + Style.Wind * Share, 0.0f));
	}
	// The roots: slabs that go out and down from the foot.
	for (int32 Index = 0; Index < 6; ++Index)
	{
		const float Angle = Index * 60.0f + Random.FRandRange(-14.0f, 14.0f);
		const float Reach = Style.Girth * Random.FRandRange(0.9f, 1.5f);
		const FVector Out = FRotator(0.0f, Angle, 0.0f).Vector();
		Add(Trunk, Out * Reach + FVector(0.0f, 0.0f, 40.0f), FVector(Reach * 1.3f, Style.Girth * 0.36f, 110.0f), FRotator(-9.0f, Angle, 0.0f));
	}
	// The boughs: one to a branch of the tree, from the trunk out over the places of its crystals, rising or drooping.
	const float BoughFoot = Style.Height * 0.36f;
	const float BoughReach = RingStart + 3.2f * RingStep;
	for (int32 Branch = 0; Branch < UE_ARRAY_COUNT(ObeliskLook_AF::BranchAngles); ++Branch)
	{
		const float Angle = ObeliskLook_AF::BranchAngles[Branch];
		const FVector Out = FRotator(0.0f, Angle, 0.0f).Vector();
		const FVector Foot = ObeliskLook_AF::TrunkAt(Style, BoughFoot);
		const int32 Pieces = 8;
		for (int32 Index = 0; Index < Pieces; ++Index)
		{
			const float Along = (Index + 0.5f) / Pieces * BoughReach;
			const float Thick = Style.Girth * FMath::Lerp(0.5f, 0.2f, float(Index) / Pieces);
			const FVector Middle = FVector(Foot.X, Foot.Y, BoughFoot) * (1.0f - Along / BoughReach) + Out * Along + FVector(0.0f, 0.0f, Along * Style.Rise * 0.5f + BoughFoot * Along / BoughReach);
			Add(Trunk, Middle, FVector(BoughReach / Pieces * 1.12f, Thick, Thick), FRotator(FMath::RadiansToDegrees(FMath::Atan(Style.Rise * 0.5f)), Angle, Index * 11.0f));
		}
		// The end of a bough carries the tree's mark.
		const FVector Tip = Out * BoughReach + FVector(0.0f, 0.0f, BoughFoot + BoughReach * Style.Rise * 0.5f);
		Add(Marks, Tip, FVector(Style.Girth * 0.34f), FRotator(45.0f, Angle, 35.0f));
	}
	// The crown.
	const FVector Top = ObeliskLook_AF::TrunkAt(Style, Style.Height);
	for (int32 Index = 0; Index < 9 && Style.Crown != 0; ++Index)
	{
		const float Angle = Index * 40.0f;
		const FVector Out = FRotator(0.0f, Angle, 0.0f).Vector();
		switch (Style.Crown)
		{
		case 1:
			Add(Marks, Top + Out * Style.Girth * 1.5f + FVector(0.0f, 0.0f, 60.0f * FMath::Sin(Index * 1.3f)), FVector(Style.Girth * 0.4f), FRotator(Index * 17.0f, Angle, Index * 29.0f));
			break;
		case 2:
			Add(Marks, Top + Out * Style.Girth * (0.3f + 0.25f * (Index % 3)) + FVector(0.0f, 0.0f, 150.0f + 70.0f * (Index % 4)), FVector(Style.Girth * 0.16f, Style.Girth * 0.3f, 420.0f + 110.0f * (Index % 3)),
				FRotator(Out.X * 9.0f, Angle, Out.Y * 9.0f));
			break;
		case 3:
			Add(Marks, Top + Out * Style.Girth * 2.0f - FVector(0.0f, 0.0f, 260.0f + 90.0f * (Index % 3)), FVector(Style.Girth * 0.14f, Style.Girth * 0.14f, 520.0f + 180.0f * (Index % 3)), FRotator(0.0f, Angle, 0.0f));
			Add(Trunk, Top + Out * Style.Girth * 1.0f + FVector(0.0f, 0.0f, 20.0f), FVector(Style.Girth * 2.0f, Style.Girth * 0.2f, Style.Girth * 0.2f), FRotator(0.0f, Angle, 0.0f));
			break;
		default:
			Add(Marks, Top + Out * Style.Girth * (0.9f + 0.3f * (Index % 2)) + FVector(0.0f, 0.0f, 40.0f + 55.0f * (Index % 3)), FVector(Style.Girth * 1.1f, Style.Girth * 0.8f, 70.0f), FRotator(0.0f, Angle + 20.0f, 0.0f));
			break;
		}
	}
	TrunkBlocks->AddInstances(Trunk, false, false);
	CrownBlocks->AddInstances(Marks, false, false);

	TArray<int32> Rows;
	Rows.SetNumZeroed(UE_ARRAY_COUNT(ObeliskLook_AF::BranchAngles));
	for (const FTreeNode_AF* Node : Nodes)
	{
		UStaticMeshComponent* Crystal = NewObject<UStaticMeshComponent>(this);
		Crystal->SetStaticMesh(Cube);
		Crystal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Crystal->SetCanEverAffectNavigation(false);
		Crystal->SetMobility(EComponentMobility::Movable);
		Crystal->SetupAttachment(RootComponent);
		Crystal->RegisterComponent();

		// Deeper levels are bigger: the end of a bough reads from across the place (the world is three times human size).
		const float Size = 1.6f + 0.25f * (int32)Node->Tier;
		Crystal->SetWorldLocation(GetNodePlace(*Node, Rows[(int32)Node->Branch]++));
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

void AObelisk_AF::SetViewing(bool bView)
{
	APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	if (bView == bViewing || !Controller || !Controller->IsLocalController())
	{
		return;
	}
	bViewing = bView;
	bOverview = false;
	Controller->SetIgnoreMoveInput(bView);
	if (bView)
	{
		Controller->SetViewTargetWithBlend(this, 0.35f);
	}
	else
	{
		BrowsedHero.Reset();
		Controller->SetViewTargetWithBlend(Controller->GetPawn(), 0.3f);
	}
}

void AObelisk_AF::TurnHero(int32 Step)
{
	// The heroes whose bodies rest in this place, in their order, and the one the player wears.
	TArray<FString> Heroes;
	for (TActorIterator<AHeroSwitchPoint_AF> It(GetWorld()); It; ++It)
	{
		const AHeroCharacter_AF* Hero = It->GetHeroClass() ? It->GetHeroClass()->GetDefaultObject<AHeroCharacter_AF>() : nullptr;
		if (Hero && Hero->GetHeroData())
		{
			Heroes.AddUnique(Hero->GetHeroData()->DisplayName.BuildSourceString());
		}
	}
	// A place without resting heroes (a test map): every hero that has a tree.
	if (Heroes.Num() == 0)
	{
		for (const ObeliskLook_AF::FTreeStyle& Style : ObeliskLook_AF::Styles)
		{
			Heroes.Add(Style.Hero);
		}
	}
	Heroes.Sort();
	const int32 Now = FMath::Max(Heroes.IndexOfByKey(ShownHero), 0);
	BrowsedHero = Heroes[((Now + Step) % Heroes.Num() + Heroes.Num()) % Heroes.Num()];
}

void AObelisk_AF::UpdateView(AHeroCharacter_AF* Hero, float DeltaSeconds)
{
	APlayerController* Controller = Cast<APlayerController>(Hero->GetController());
	if (!Controller)
	{
		return;
	}
	// The camera turns around the tree with the player's look, a little above the middle of the trunk.
	const ObeliskLook_AF::FTreeStyle& Style = ObeliskLook_AF::FindStyle(ShownHero);
	FRotator Look = Controller->GetControlRotation();
	Look.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Look.Pitch), -40.0f, 25.0f);
	Look.Roll = 0.0f;
	const FVector Middle = GetActorLocation() + FVector(0.0f, 0.0f, Style.Height * (bOverview ? 0.5f : 0.55f));
	const FVector Eye = Middle - Look.Vector() * (bOverview ? WholeView : NearView);
	ViewCamera->SetWorldLocationAndRotation(FMath::VInterpTo(ViewCamera->GetComponentLocation(), Eye, DeltaSeconds, 9.0f), Look);

	// The crystal in the middle of the view.
	Focus = nullptr;
	float Best = FMath::Cos(FMath::DegreesToRadians(ObeliskLook_AF::PickAngle));
	const FVector From = ViewCamera->GetComponentLocation();
	for (int32 Index = 0; Index < Nodes.Num() && Index < Crystals.Num(); ++Index)
	{
		const float Aim = FVector::DotProduct((Crystals[Index]->GetComponentLocation() - From).GetSafeNormal(), Look.Vector());
		if (Aim > Best)
		{
			Best = Aim;
			Focus = Nodes[Index];
		}
	}

	// Keys of the view (the hero does not walk while looking).
	uint8 KeysNow = 0;
	const uint8 KeysBefore = ViewKeysHeld;
	int32 KeyBit = 0;
	const auto Pressed = [Controller, &KeysNow, KeysBefore, &KeyBit](std::initializer_list<FKey> Keys)
	{
		const uint8 Bit = uint8(1 << KeyBit++);
		for (const FKey& Key : Keys)
		{
			if (Controller->IsInputKeyDown(Key))
			{
				KeysNow |= Bit;
			}
		}
		return (KeysNow & Bit) != 0 && (KeysBefore & Bit) == 0;
	};
	if (Pressed({ EKeys::A, EKeys::Left, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftShoulder }))
	{
		TurnHero(-1);
	}
	if (Pressed({ EKeys::D, EKeys::Right, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_RightShoulder }))
	{
		TurnHero(1);
	}
	if (Pressed({ EKeys::S, EKeys::Down, EKeys::Gamepad_DPad_Down }))
	{
		bOverview = true;
	}
	if (Pressed({ EKeys::W, EKeys::Up, EKeys::Gamepad_DPad_Up }))
	{
		bOverview = false;
	}
	ViewKeysHeld = KeysNow;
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
	// The English source name: the tree is keyed by it, the shown name changes with the language. While looking, the player
	// may ask for another hero's tree.
	const FString Worn = Hero && Hero->GetHeroData() ? Hero->GetHeroData()->DisplayName.BuildSourceString() : FString();
	const FString HeroName = bViewing && !BrowsedHero.IsEmpty() ? BrowsedHero : Worn;
	if (HeroName != ShownHero)
	{
		Rebuild(HeroName);
	}
	if (!Hero)
	{
		if (bViewing)
		{
			SetViewing(false);
		}
		return;
	}

	// Interact near the trunk starts the look; Interact away from every crystal ends it.
	const bool bInteract = Hero->IsInteractHeld();
	const bool bPressed = bInteract && !bInteractWasHeld;
	bInteractWasHeld = bInteract;
	bNear = FVector::Dist2D(Hero->GetActorLocation(), GetActorLocation()) <= ViewRadius;
	if (bViewing)
	{
		UpdateView(Hero, DeltaSeconds);
		if ((bPressed && !Focus) || !Hero->IsAlive())
		{
			SetViewing(false);
		}
	}
	else
	{
		// On foot: the crystal the hero stands under.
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
		if (bPressed && bNear && !Focus)
		{
			SetViewing(true);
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
