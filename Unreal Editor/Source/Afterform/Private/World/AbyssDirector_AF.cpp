#include "World/AbyssDirector_AF.h"

#include "Afterform.h"

#include "Characters/HeroCharacter_AF.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Core/PlayerController_AF.h"
#include "Core/RunSubsystem_AF.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "World/AbyssPortal_AF.h"

namespace AbyssLook_AF
{
	/** Air control while falling: 1 = full steering. */
	static constexpr float FallAirControl = 1.0f;

	/** How far from its portal a hero back from a dimension steps out (cm), and the gap between heroes. */
	static constexpr float ReturnStep = 450.0f;
	static constexpr float ReturnSpacing = 300.0f;

	/** A hero set back on a block starts this high over it (cm). */
	static constexpr float SetDownHeight = 500.0f;

	/** Squares put up in one frame once the place stands (the first fill puts up all of them at once, under the veil of the map change). */
	static constexpr int32 ChunksPerFrame = 6;

	/** From high above more of the far field is in sight: one more square of view for every HeightPerChunk cm of height, MoreChunks at most. */
	static constexpr float HeightPerChunk = 9000.0f;
	static constexpr int32 MoreChunks = 8;

	/** A square is taken away when it is this many squares beyond the view. */
	static constexpr int32 KeepBeyond = 2;

	/** The blocks: a cube that Nanite draws (Utilities/MakeShapes.py), so thousands of large blocks cost the shadows nothing extra. */
	static const TCHAR* BlockMeshPath = TEXT("/Game/Afterform/Art/Shapes/SM_Block.SM_Block");

	/** The looks of the hanging cubes (AbyssGenerator_AF::FloaterLooks of them). */
	static const TCHAR* FloaterMaterialPaths[] = {
		TEXT("/Game/Afterform/Materials/MI_AbyssStone.MI_AbyssStone"),
		TEXT("/Game/Afterform/Materials/MI_BetweenStone.MI_BetweenStone"),
		TEXT("/Game/Afterform/Materials/MI_ChaosFracture.MI_ChaosFracture"),
		TEXT("/Game/Afterform/Materials/MI_AshBone.MI_AshBone"),
		TEXT("/Game/Afterform/Materials/MI_LivingRoot.MI_LivingRoot"),
	};

	static void MakeSolid(UInstancedStaticMeshComponent* Blocks, bool bSolid)
	{
		Blocks->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
		Blocks->SetCollisionEnabled(bSolid ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		Blocks->RecreatePhysicsState();
	}

	static int32 ChunkDistance(const FIntPoint& A, const FIntPoint& B)
	{
		return FMath::Max(FMath::Abs(A.X - B.X), FMath::Abs(A.Y - B.Y));
	}
}

AAbyssDirector_AF::AAbyssDirector_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	BlockMesh = CubeMesh.Succeeded() ? CubeMesh.Object : nullptr;
	const auto MakeBlocks = [this](const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* Blocks = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Blocks->SetupAttachment(RootComponent);
		Blocks->SetMobility(EComponentMobility::Movable);
		Blocks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Blocks->SetCanEverAffectNavigation(false);
		Blocks->SetStaticMesh(BlockMesh);
		return Blocks;
	};
	StoneBlocks = MakeBlocks(TEXT("StoneBlocks"));
	SeamBlocks = MakeBlocks(TEXT("SeamBlocks"));
}

void AAbyssDirector_AF::BeginPlay()
{
	Super::BeginPlay();

	if (UStaticMesh* Nanite = LoadObject<UStaticMesh>(nullptr, AbyssLook_AF::BlockMeshPath))
	{
		BlockMesh = Nanite;
		StoneBlocks->SetStaticMesh(BlockMesh);
		SeamBlocks->SetStaticMesh(BlockMesh);
	}
	const auto Paint = [](UInstancedStaticMeshComponent* Blocks, const TCHAR* Path)
	{
		if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, Path))
		{
			Blocks->SetMaterial(0, Material);
		}
	};
	Paint(StoneBlocks, TEXT("/Game/Afterform/Materials/MI_AbyssStone.MI_AbyssStone"));
	Paint(SeamBlocks, TEXT("/Game/Afterform/Materials/MI_AbyssSeam.MI_AbyssSeam"));
	FarMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Afterform/Materials/MI_AbyssTower.MI_AbyssTower"));
	for (const TCHAR* Path : AbyssLook_AF::FloaterMaterialPaths)
	{
		FloaterMaterials.Add(LoadObject<UMaterialInterface>(nullptr, Path));
	}

	if (HasAuthority())
	{
		// The run's seed was fixed at the jump; a map opened on its own starts a run here.
		URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
		if (Run && Run->GetRun().Seed == 0)
		{
			Run->BeginAttempt();
		}
		bReturning = Run && Run->IsBackInAbyss();
		Seed = Run ? RunSeeds_AF::ForAbyss(Run->GetRun().Seed) : 1;
		OnRepSeed();
	}
}

void AAbyssDirector_AF::OnRepSeed()
{
	if (Seed == 0 || bAssembled)
	{
		return;
	}
	Layout = AbyssGenerator_AF::Build(Seed, 0.0f);
	BuildField();
	// The whole view of the far field at once: the map change still hides the screen (owner, 2026-11-12: the heroes fall into a
	// place that already stands).
	UpdateChunks(true);
	bAssembled = true;
	if (HasAuthority())
	{
		OpenPortals();
	}
	UE_LOG(LogAfterform, Display, TEXT("Abyss: seed %d, %d blocks, %d portals, %d squares of the far field%s"), Seed, Layout.Blocks.Num(), Layout.Portals.Num(), Chunks.Num(),
		bReturning ? TEXT(", the team is back from a dimension") : TEXT(""));
}

void AAbyssDirector_AF::BuildField()
{
	TArray<FTransform> Stone;
	TArray<FTransform> Seam;
	for (const FAbyssBlock_AF& Block : Layout.Blocks)
	{
		// The landing and the portal bases are the lighter stone: the eye finds the places that matter.
		const FVector2D Center = Block.GetCenter();
		const FVector2D Half = Block.GetHalfSize();
		const FTransform Place(FRotator::ZeroRotator, FVector(Center.X, Center.Y, (Block.Top + Block.Bottom) * 0.5f), FVector(Half.X / 50.0f, Half.Y / 50.0f, (Block.Top - Block.Bottom) / 100.0f));
		(Block.Kind == FAbyssBlock_AF::Field ? Stone : Seam).Add(Place);
	}
	StoneBlocks->AddInstances(Stone, false, true);
	SeamBlocks->AddInstances(Seam, false, true);
	AbyssLook_AF::MakeSolid(StoneBlocks, true);
	AbyssLook_AF::MakeSolid(SeamBlocks, true);
}

float AAbyssDirector_AF::GetDriftTime() const
{
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	return GameState ? float(GameState->GetServerWorldTimeSeconds()) : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f);
}

int32 AAbyssDirector_AF::GetSolidChunkCount() const
{
	int32 Count = 0;
	for (const TPair<FIntPoint, FChunkView>& Entry : Chunks)
	{
		Count += Entry.Value.bSolid ? 1 : 0;
	}
	return Count;
}

const FAbyssChunk_AF* AAbyssDirector_AF::FindChunk(const FIntPoint& Coordinates) const
{
	const FChunkView* View = Chunks.Find(Coordinates);
	return View ? &View->Data : nullptr;
}

bool AAbyssDirector_AF::IsChunkSolid(const FIntPoint& Coordinates) const
{
	const FChunkView* View = Chunks.Find(Coordinates);
	return View && View->bSolid;
}

UInstancedStaticMeshComponent* AAbyssDirector_AF::TakeComponent()
{
	if (SpareComponents.Num() > 0)
	{
		UInstancedStaticMeshComponent* Spare = SpareComponents.Pop(EAllowShrinking::No);
		Spare->SetVisibility(true);
		return Spare;
	}
	UInstancedStaticMeshComponent* Blocks = NewObject<UInstancedStaticMeshComponent>(this);
	Blocks->SetMobility(EComponentMobility::Movable);
	Blocks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Blocks->SetCanEverAffectNavigation(false);
	Blocks->SetCastShadow(false);
	Blocks->SetStaticMesh(BlockMesh);
	Blocks->SetupAttachment(RootComponent);
	Blocks->RegisterComponent();
	ChunkComponents.Add(Blocks);
	return Blocks;
}

void AAbyssDirector_AF::AddChunk(const FIntPoint& Coordinates)
{
	FChunkView& View = Chunks.Add(Coordinates);
	View.Data = AbyssGenerator_AF::BuildChunk(Layout, Coordinates);
	const float Time = GetDriftTime();

	if (View.Data.Blocks.Num() > 0)
	{
		TArray<FTransform> Places;
		Places.Reserve(View.Data.Blocks.Num());
		for (int32 Index = 0; Index < View.Data.Blocks.Num(); ++Index)
		{
			Places.Add(View.Data.Blocks[Index].GetTransform(Time));
			if (View.Data.Blocks[Index].Drift > 0.0f)
			{
				View.Drifting.Add(Index);
			}
		}
		View.Blocks = TakeComponent();
		View.Blocks->SetMaterial(0, FarMaterial);
		View.Blocks->AddInstances(Places, false, true);
	}
	if (View.Data.Floaters.Num() > 0)
	{
		TArray<FTransform> Places;
		Places.Reserve(View.Data.Floaters.Num());
		for (const FAbyssFloater_AF& Floater : View.Data.Floaters)
		{
			Places.Add(Floater.GetTransform(Time));
		}
		View.Floaters = TakeComponent();
		View.Floaters->SetMaterial(0, FloaterMaterials.IsValidIndex(View.Data.Look) ? FloaterMaterials[View.Data.Look].Get() : FarMaterial.Get());
		View.Floaters->AddInstances(Places, false, true);
	}
}

void AAbyssDirector_AF::RemoveChunk(const FIntPoint& Coordinates)
{
	FChunkView View;
	if (!Chunks.RemoveAndCopyValue(Coordinates, View))
	{
		return;
	}
	for (UInstancedStaticMeshComponent* Blocks : { View.Blocks.Get(), View.Floaters.Get() })
	{
		if (Blocks)
		{
			if (View.bSolid)
			{
				AbyssLook_AF::MakeSolid(Blocks, false);
			}
			Blocks->SetCastShadow(false);
			Blocks->ClearInstances();
			Blocks->SetVisibility(false);
			SpareComponents.Add(Blocks);
		}
	}
}

void AAbyssDirector_AF::UpdateChunks(bool bAllAtOnce)
{
	// Who the place is shown to: every hero (the server and the other machines need the ground under them), and this machine's view.
	TArray<FIntPoint> HeroChunks;
	for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It; ++It)
	{
		HeroChunks.AddUnique(AbyssGenerator_AF::GetChunkAt(FVector2D(It->GetActorLocation())));
	}
	TArray<FIntPoint> ViewChunkList = HeroChunks;
	FIntPoint CameraChunk = HeroChunks.Num() > 0 ? HeroChunks[0] : FIntPoint::ZeroValue;
	const APlayerController* LocalPlayer = GetWorld()->GetFirstPlayerController();
	if (LocalPlayer && LocalPlayer->IsLocalController() && LocalPlayer->PlayerCameraManager)
	{
		CameraChunk = AbyssGenerator_AF::GetChunkAt(FVector2D(LocalPlayer->PlayerCameraManager->GetCameraLocation()));
		ViewChunkList.AddUnique(CameraChunk);
	}
	// How far the field is shown: farther from high above, so a falling hero never sees where it ends.
	float ViewHeight = bAllAtOnce && !bReturning ? ArrivalHeight : 0.0f;
	if (LocalPlayer && LocalPlayer->IsLocalController() && LocalPlayer->PlayerCameraManager)
	{
		ViewHeight = FMath::Max(ViewHeight, float(LocalPlayer->PlayerCameraManager->GetCameraLocation().Z));
	}
	const int32 Reach = ViewChunks + FMath::Clamp(FMath::FloorToInt(ViewHeight / AbyssLook_AF::HeightPerChunk), 0, AbyssLook_AF::MoreChunks);
	if (ViewChunkList.IsEmpty())
	{
		// Nobody has arrived yet: the middle, where they will.
		ViewChunkList.Add(FIntPoint::ZeroValue);
	}

	const auto Nearest = [](const TArray<FIntPoint>& From, const FIntPoint& To)
	{
		int32 Best = MAX_int32;
		for (const FIntPoint& Each : From)
		{
			Best = FMath::Min(Best, AbyssLook_AF::ChunkDistance(Each, To));
		}
		return Best;
	};

	// Far squares go away.
	TArray<FIntPoint> Gone;
	for (const TPair<FIntPoint, FChunkView>& Entry : Chunks)
	{
		if (Nearest(ViewChunkList, Entry.Key) > Reach + AbyssLook_AF::KeepBeyond)
		{
			Gone.Add(Entry.Key);
		}
	}
	for (const FIntPoint& Each : Gone)
	{
		RemoveChunk(Each);
	}

	// Missing squares come, the nearest first, a few a frame.
	TArray<TPair<int32, FIntPoint>> Missing;
	for (const FIntPoint& Middle : ViewChunkList)
	{
		for (int32 Y = -Reach; Y <= Reach; ++Y)
		{
			for (int32 X = -Reach; X <= Reach; ++X)
			{
				const FIntPoint Coordinates = Middle + FIntPoint(X, Y);
				if (!Chunks.Contains(Coordinates))
				{
					Missing.AddUnique(TPair<int32, FIntPoint>(Nearest(ViewChunkList, Coordinates), Coordinates));
				}
			}
		}
	}
	Missing.Sort([](const TPair<int32, FIntPoint>& A, const TPair<int32, FIntPoint>& B) { return A.Key < B.Key; });
	// A square a hero is about to stand on never waits for its turn.
	int32 Budget = bAllAtOnce ? Missing.Num() : AbyssLook_AF::ChunksPerFrame;
	for (const TPair<int32, FIntPoint>& Entry : Missing)
	{
		if (Budget <= 0 && Nearest(HeroChunks, Entry.Value) > SolidChunks)
		{
			break;
		}
		AddChunk(Entry.Value);
		--Budget;
	}

	// What each square is now: solid near a hero, with shadows near the camera.
	for (TPair<FIntPoint, FChunkView>& Entry : Chunks)
	{
		FChunkView& View = Entry.Value;
		const bool bSolid = Nearest(HeroChunks, Entry.Key) <= SolidChunks;
		const bool bShadows = AbyssLook_AF::ChunkDistance(CameraChunk, Entry.Key) <= ShadowChunks;
		for (UInstancedStaticMeshComponent* Blocks : { View.Blocks.Get(), View.Floaters.Get() })
		{
			if (Blocks && bSolid != View.bSolid)
			{
				AbyssLook_AF::MakeSolid(Blocks, bSolid);
			}
			if (Blocks && bShadows != View.bShadows)
			{
				Blocks->SetCastShadow(bShadows);
			}
		}
		View.bSolid = bSolid;
		View.bShadows = bShadows;
	}
}

void AAbyssDirector_AF::MoveChunks()
{
	// The void lives: one far block in twelve drifts up and down, and the cubes in the air go round (owner, 2026-11-12: they
	// move). Slower than a walk, so a hero rides them. Far away the motion cannot be seen and is not made.
	TArray<FIntPoint> Near;
	for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It; ++It)
	{
		Near.AddUnique(AbyssGenerator_AF::GetChunkAt(FVector2D(It->GetActorLocation())));
	}
	const APlayerController* LocalPlayer = GetWorld()->GetFirstPlayerController();
	if (LocalPlayer && LocalPlayer->IsLocalController() && LocalPlayer->PlayerCameraManager)
	{
		Near.AddUnique(AbyssGenerator_AF::GetChunkAt(FVector2D(LocalPlayer->PlayerCameraManager->GetCameraLocation())));
	}
	const float Time = GetDriftTime();
	for (TPair<FIntPoint, FChunkView>& Entry : Chunks)
	{
		FChunkView& View = Entry.Value;
		bool bMoves = false;
		for (const FIntPoint& Each : Near)
		{
			bMoves |= AbyssLook_AF::ChunkDistance(Each, Entry.Key) <= MovingChunks;
		}
		if (!bMoves)
		{
			continue;
		}
		if (View.Blocks && View.Drifting.Num() > 0)
		{
			for (int32 Order = 0; Order < View.Drifting.Num(); ++Order)
			{
				const int32 Index = View.Drifting[Order];
				View.Blocks->UpdateInstanceTransform(Index, View.Data.Blocks[Index].GetTransform(Time), true, Order == View.Drifting.Num() - 1, true);
			}
		}
		if (View.Floaters)
		{
			TArray<FTransform> Places;
			Places.Reserve(View.Data.Floaters.Num());
			for (const FAbyssFloater_AF& Floater : View.Data.Floaters)
			{
				Places.Add(Floater.GetTransform(Time));
			}
			View.Floaters->BatchUpdateInstancesTransforms(0, Places, true, true, true);
		}
	}
}

void AAbyssDirector_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bAssembled)
	{
		return;
	}
	UpdateChunks(false);
	MoveChunks();
	if (HasAuthority())
	{
		UpdateHeroes(DeltaSeconds);
	}
}

void AAbyssDirector_AF::OpenPortals()
{
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	for (int32 Index = 0; Index < Layout.Portals.Num(); ++Index)
	{
		const FAbyssPortalSite_AF& Site = Layout.Portals[Index];
		FPortalSpec_AF Spec = Site.Spec;
		Spec.Site = Index;
		// On the way back a spent portal stays dark and a played dimension is not offered twice.
		if (Run)
		{
			Spec = Run->GetAbyssPortal(Spec);
		}
		const FTransform Spot(FRotator(0.0f, Site.Yaw, 0.0f), FVector(Site.Location.X, Site.Location.Y, Site.Height));
		if (AAbyssPortal_AF* Portal = GetWorld()->SpawnActorDeferred<AAbyssPortal_AF>(AAbyssPortal_AF::StaticClass(), Spot, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Portal->Setup(Spec);
			Portal->FinishSpawning(Spot);
		}
	}
	if (bReturning)
	{
		OpenWayHome();
	}
}

void AAbyssDirector_AF::OpenWayHome()
{
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	FPortalSpec_AF Spec;
	Spec.Action = EPortalAction_AF::Return;
	Spec.Type = EPortalType_AF::Normal;
	Spec.bActive = true;
	Spec.RiskTier = 1;
	Spec.RewardTier = 1;
	Spec.Seed = Run ? Run->GetRun().Seed : Seed;
	const FTransform Spot(FRotator::ZeroRotator, FVector(Layout.LandingCenter.X, Layout.LandingCenter.Y, 0.0f));
	if (AAbyssPortal_AF* Portal = GetWorld()->SpawnActorDeferred<AAbyssPortal_AF>(AAbyssPortal_AF::StaticClass(), Spot, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		Portal->Setup(Spec);
		Portal->FinishSpawning(Spot);
	}
}

FVector AAbyssDirector_AF::FindStandingPlace(const FVector& Location) const
{
	// The nearest block that stands still: of the field of the portals, or of the far field's squares around the point.
	FVector Best(Layout.LandingCenter.X, Layout.LandingCenter.Y, 0.0f);
	double BestDistance = TNumericLimits<double>::Max();
	const FVector2D Where(Location);
	for (const FAbyssBlock_AF& Block : Layout.Blocks)
	{
		const double Distance = FVector2D::DistSquared(Block.GetCenter(), Where);
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = FVector(Block.GetCenter().X, Block.GetCenter().Y, Block.Top);
		}
	}
	const FIntPoint Middle = AbyssGenerator_AF::GetChunkAt(Where);
	for (int32 Y = -1; Y <= 1; ++Y)
	{
		for (int32 X = -1; X <= 1; ++X)
		{
			const FChunkView* View = Chunks.Find(Middle + FIntPoint(X, Y));
			for (int32 Index = 0; View && Index < View->Data.Blocks.Num(); ++Index)
			{
				const FAbyssTower_AF& Tower = View->Data.Blocks[Index];
				const double Distance = FVector2D::DistSquared(Tower.Center, Where);
				if (Tower.Drift <= 0.0f && Distance < BestDistance)
				{
					BestDistance = Distance;
					Best = FVector(Tower.Center.X, Tower.Center.Y, Tower.Top);
				}
			}
		}
	}
	return Best;
}

void AAbyssDirector_AF::PlaceReturningHero(AHeroCharacter_AF* Hero)
{
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	const int32 SiteIndex = Run ? Run->GetRun().EnteredPortal.Site : INDEX_NONE;
	FVector2D From = Layout.LandingCenter;
	FVector2D Toward(1.0f, 0.0f);
	float Ground = 0.0f;
	if (Layout.Portals.IsValidIndex(SiteIndex))
	{
		// In front of the portal the team took, facing the landing platform.
		const FAbyssPortalSite_AF& Site = Layout.Portals[SiteIndex];
		Toward = (Layout.LandingCenter - Site.Location).GetSafeNormal();
		From = Site.Location + Toward * AbyssLook_AF::ReturnStep;
		Ground = Site.Height;
	}
	const int32 Order = LandedHeroes.Num();
	const FVector2D Side(-Toward.Y, Toward.X);
	const FVector2D Spot = From + Side * ((Order % 2 == 0 ? 1.0f : -1.0f) * ((Order + 1) / 2) * AbyssLook_AF::ReturnSpacing);
	const FRotator Facing(0.0f, FMath::RadiansToDegrees(FMath::Atan2(Toward.Y, Toward.X)), 0.0f);
	Hero->GetCharacterMovement()->StopMovementImmediately();
	Hero->SetActorLocationAndRotation(FVector(Spot.X, Spot.Y, Ground + Hero->GetSimpleCollisionHalfHeight() + 60.0f), Facing, false, nullptr, ETeleportType::TeleportPhysics);
	if (AController* Controller = Hero->GetController())
	{
		Controller->SetControlRotation(Facing);
	}
	if (APlayerController_AF* PlayerController = Cast<APlayerController_AF>(Hero->GetController()))
	{
		PlayerController->ClientShowMessage(Run && Run->IsRouteComplete()
			? NSLOCTEXT("Afterform", "AbyssBackDone", "Back in the Abyss. The route is complete: the way home stands in the middle.")
			: NSLOCTEXT("Afterform", "AbyssBack", "Back in the Abyss: choose the next portal, or the way home in the middle."), 5.0f);
	}
}

void AAbyssDirector_AF::UpdateHeroes(float DeltaSeconds)
{
	for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It; ++It)
	{
		AHeroCharacter_AF* Hero = *It;
		UCharacterMovementComponent* Movement = Hero->GetCharacterMovement();
		const bool bLanded = LandedHeroes.Contains(Hero);

		// Back from a dimension: the heroes step out of their portal onto the standing floor.
		if (!bLanded && bReturning)
		{
			PlaceReturningHero(Hero);
			LandedHeroes.Add(Hero);
			continue;
		}

		if (!bLanded && !StartedHeroes.Contains(Hero))
		{
			// The fall from the Edge goes on here, from high above the place (owner, 2026-11-12: from higher): the hero arrives
			// already falling, not hanging still.
			StartedHeroes.Add(Hero);
			FVector Start = Hero->GetActorLocation();
			Start.Z = ArrivalHeight;
			Hero->SetActorLocation(Start, false, nullptr, ETeleportType::TeleportPhysics);
			Movement->SetMovementMode(MOVE_Falling);
			Movement->Velocity.Z = FMath::Min(Movement->Velocity.Z, -FallSpeed * 0.75f);
		}

		// Under the place: the void sets the hero back on a block. The push upward of before never reached the floor from this
		// depth and threw the hero up again and again (owner, 2026-11-12). A hero who has stood here goes back to where they
		// stood last; one still on the first fall, onto the nearest block that stands still.
		const FVector Where = Hero->GetActorLocation();
		if (Where.Z < AbyssGenerator_AF::GetLandHeight(Seed, FVector2D(Where)) - CatchDepth)
		{
			if (bLanded)
			{
				Hero->HandleFallIntoAbyss(true);
			}
			else
			{
				const FVector Place = FindStandingPlace(Where);
				Movement->StopMovementImmediately();
				Hero->SetActorLocation(Place + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + AbyssLook_AF::SetDownHeight), false, nullptr, ETeleportType::TeleportPhysics);
				Movement->SetMovementMode(MOVE_Falling);
				if (APlayerController_AF* PlayerController = Cast<APlayerController_AF>(Hero->GetController()))
				{
					PlayerController->ClientShowMessage(NSLOCTEXT("Afterform", "AbyssSetDown", "The void sets you back on the stone"), 3.0f);
				}
			}
			continue;
		}
		if (bLanded)
		{
			continue;
		}

		if (Movement->IsMovingOnGround())
		{
			LandedHeroes.Add(Hero);
			Movement->AirControl = GetDefault<UCharacterMovementComponent>(Movement->GetClass())->AirControl;
			if (APlayerController_AF* PlayerController = Cast<APlayerController_AF>(Hero->GetController()))
			{
				PlayerController->ClientShowMessage(NSLOCTEXT("Afterform", "AbyssLanded", "Choose your portal"), 3.0f);
			}
			continue;
		}

		// The choice of a trajectory (GDD 8): full steering, and a fall slow enough to use it.
		Movement->AirControl = AbyssLook_AF::FallAirControl;
		Movement->Velocity.Z = FMath::Max(Movement->Velocity.Z, -FallSpeed);
	}
}

void AAbyssDirector_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AAbyssDirector_AF, Seed);
	DOREPLIFETIME(AAbyssDirector_AF, bReturning);
}
