#include "World/RewardShard_AF.h"
#include "Data/GameData_AF.h"
#include "Data/RouteData_AF.h"

#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameMode_AF.h"
#include "Core/PlayerController_AF.h"
#include "Core/PlayerState_AF.h"
#include "Core/RunSubsystem_AF.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "World/DimensionGoal_AF.h"

namespace OfferRules_AF
{
	/** Height of the crystal over the floor (cm). */
	static constexpr float Height = 330.0f;

	/** Seconds between two takes. */
	static constexpr float TakePause = 1.0f;

	/** Share of maximum health a heal gives. */
	static constexpr float SmallHeal = 0.25f;
	static constexpr float MediumHeal = 0.45f;

	/** Share of the maximum resource the refill gives. */
	static constexpr float ResourceRefill = 0.4f;

	/** Buildup a cleanse takes away: more than any effect can hold. */
	static constexpr float CleanseAmount = 400.0f;
}

ARewardShard_AF::ARewardShard_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Crystal = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Crystal"));
	Crystal->SetupAttachment(RootComponent);
	Crystal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Crystal->SetCanEverAffectNavigation(false);
	Crystal->SetRelativeLocation(FVector(0.0f, 0.0f, OfferRules_AF::Height));
	Crystal->SetRelativeScale3D(FVector(1.0f, 1.0f, 1.6f));
	if (CubeMesh.Succeeded())
	{
		Crystal->SetStaticMesh(CubeMesh.Object);
	}

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Crystal);
	Glow->SetMobility(EComponentMobility::Movable);
	Glow->SetCastShadows(false);
	Glow->SetAttenuationRadius(900.0f);
	Glow->SetIntensity(1800.0f);
}

void ARewardShard_AF::Setup(const FOffer_AF& InOffer, ADimensionGoal_AF* InGoal, int32 InOnlyFor)
{
	Offer = InOffer;
	Goal = InGoal;
	OnlyFor = InOnlyFor;
}

void ARewardShard_AF::ChangeOffer(const FOffer_AF& InOffer)
{
	Offer = InOffer;
	TakenBy.Reset();
	UpdateLook();
}

void ARewardShard_AF::OnRepOffer()
{
	UpdateLook();
}

void ARewardShard_AF::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Afterform/Materials/MI_MemoryFire.MI_MemoryFire")))
	{
		CrystalMaterial = UMaterialInstanceDynamic::Create(Material, this);
		Crystal->SetMaterial(0, CrystalMaterial);
	}
	UpdateLook();
}

void ARewardShard_AF::UpdateLook()
{
	const FLinearColor Color = Offer.Kind == EOfferKind_AF::Artifact ? Artifacts_AF::GetRarityColor(Artifacts_AF::GetInfo(Offer.Artifact).Rarity) : FLinearColor(FColor(0xF1, 0xDF, 0xA3));
	if (CrystalMaterial)
	{
		CrystalMaterial->SetVectorParameterValue(TEXT("GlowColor"), Color);
		CrystalMaterial->SetVectorParameterValue(TEXT("LightColor"), Color);
		CrystalMaterial->SetVectorParameterValue(TEXT("DarkColor"), Color * 0.6f);
	}
	Glow->SetLightColor(Color);
}

bool ARewardShard_AF::IsTakenBy(const APlayerState_AF* Player) const
{
	return Player && (TakenBy.Contains(Player->GetPlayerId()) || (OnlyFor != INDEX_NONE && OnlyFor != Player->GetPlayerId()));
}

FText ARewardShard_AF::GetOfferName() const
{
	switch (Offer.Kind)
	{
	case EOfferKind_AF::SmallHeal:
		return NSLOCTEXT("Afterform", "OfferSmallHeal", "Small Healing");
	case EOfferKind_AF::MediumHeal:
		return NSLOCTEXT("Afterform", "OfferMediumHeal", "Medium Healing");
	case EOfferKind_AF::Cleanse:
		return NSLOCTEXT("Afterform", "OfferCleanse", "Cleansing");
	case EOfferKind_AF::Resource:
		return NSLOCTEXT("Afterform", "OfferResource", "Resource Refill");
	case EOfferKind_AF::Reroll:
		return NSLOCTEXT("Afterform", "OfferReroll", "New Goods");
	case EOfferKind_AF::Stabilize:
		return NSLOCTEXT("Afterform", "OfferStabilize", "Stabilize the Route");
	default:
		return Artifacts_AF::GetInfo(Offer.Artifact).Name;
	}
}

FText ARewardShard_AF::GetOfferText() const
{
	switch (Offer.Kind)
	{
	case EOfferKind_AF::SmallHeal:
		return NSLOCTEXT("Afterform", "OfferSmallHealText", "Restores 25% of your health");
	case EOfferKind_AF::MediumHeal:
		return NSLOCTEXT("Afterform", "OfferMediumHealText", "Restores 45% of your health");
	case EOfferKind_AF::Cleanse:
		return NSLOCTEXT("Afterform", "OfferCleanseText", "Takes away negative effects");
	case EOfferKind_AF::Resource:
		return NSLOCTEXT("Afterform", "OfferResourceText", "Restores 40% of your resource");
	case EOfferKind_AF::Reroll:
		return NSLOCTEXT("Afterform", "OfferRerollText", "Replaces the artifacts of this shop");
	case EOfferKind_AF::Stabilize:
		return NSLOCTEXT("Afterform", "OfferStabilizeText", "Lowers Instability by 10");
	default:
		return Artifacts_AF::GetInfo(Offer.Artifact).Effect;
	}
}

void ARewardShard_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Now = GetWorld()->GetTimeSeconds();
	Crystal->SetRelativeRotation(FRotator(0.0f, Now * 50.0f, 0.0f));
	Crystal->SetRelativeLocation(FVector(0.0f, 0.0f, OfferRules_AF::Height + 30.0f * FMath::Sin(Now * 1.6f)));

	// The local player no longer sees what that player has taken.
	const APlayerController* LocalPlayer = GetWorld()->GetFirstPlayerController();
	const APlayerState_AF* LocalState = LocalPlayer ? LocalPlayer->GetPlayerState<APlayerState_AF>() : nullptr;
	const bool bTaken = IsTakenBy(LocalState);
	Crystal->SetVisibility(!bTaken, true);

	if (!HasAuthority() || Now < NextTakeTime)
	{
		return;
	}
	for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It; ++It)
	{
		APlayerState_AF* Player = It->GetPlayerState<APlayerState_AF>();
		bool bHolds = It->IsInteractHeld();
#if WITH_DEV_AUTOMATION_TESTS
		bHolds |= bHeldByTest;
#endif
		if (Player && bHolds && !IsTakenBy(Player) && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) <= UseRadius)
		{
			NextTakeTime = Now + OfferRules_AF::TakePause;
			TryTake(*It, Player);
			return;
		}
	}
}

void ARewardShard_AF::TryTake(AHeroCharacter_AF* Hero, APlayerState_AF* Player)
{
	URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	APlayerController_AF* PlayerController = Cast<APlayerController_AF>(Hero->GetController());
	if (!Run)
	{
		return;
	}
	if (Offer.bFreeChoice && Goal && Goal->HasTakenChoice(Player))
	{
		return;
	}
	// The shop is shared: its goods may be what this player already carries.
	if (Offer.Kind == EOfferKind_AF::Artifact && Player->HasArtifact(Offer.Artifact))
	{
		if (PlayerController)
		{
			PlayerController->ClientShowMessage(NSLOCTEXT("Afterform", "OfferOwned", "You already carry this."), 2.0f);
		}
		return;
	}
	if (!Run->Pay(Player, Offer.Echoes, Offer.Memories))
	{
		if (PlayerController)
		{
			PlayerController->ClientShowMessage(NSLOCTEXT("Afterform", "OfferTooDear", "You cannot pay for this."), 2.0f);
		}
		return;
	}

	UAbilitySystemComponent_AF* AbilitySystem = Hero->GetELAbilitySystem();
	const auto Heal = [Hero, AbilitySystem](float Share)
	{
		AbilitySystem->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), FMath::Min(Hero->GetHealth() + Hero->GetMaxHealth() * Share, Hero->GetMaxHealth()));
	};
	bool bKeepOnSale = false;
	switch (Offer.Kind)
	{
	case EOfferKind_AF::SmallHeal:
		Heal(OfferRules_AF::SmallHeal);
		break;
	case EOfferKind_AF::MediumHeal:
		Heal(OfferRules_AF::MediumHeal);
		break;
	case EOfferKind_AF::Cleanse:
		if (Hero->GetStatusEffects())
		{
			Hero->GetStatusEffects()->ReduceAllBuildup(OfferRules_AF::CleanseAmount);
		}
		break;
	case EOfferKind_AF::Resource:
		AbilitySystem->SetNumericAttributeBase(UResourceSet_AF::GetResourceAttribute(), FMath::Min(Hero->GetResource() + Hero->GetMaxResource() * OfferRules_AF::ResourceRefill, Hero->GetMaxResource()));
		break;
	case EOfferKind_AF::Reroll:
		// The offer itself stays on sale at a higher price, until the third time (GDD 19.6).
		bKeepOnSale = Goal && Goal->RerollShop(this);
		break;
	case EOfferKind_AF::Stabilize:
		Run->AddInstability(-GameData_AF::GetRoute()->StabilizeAmount);
		break;
	default:
		Run->AddArtifact(Player, Offer.Artifact);
		break;
	}

	if (PlayerController)
	{
		PlayerController->ClientShowMessage(FText::Format(NSLOCTEXT("Afterform", "OfferTaken", "{0}"), GetOfferName()), 2.0f);
	}
	if (!bKeepOnSale)
	{
		TakenBy.Add(Player->GetPlayerId());
		if (Offer.bFreeChoice && Goal)
		{
			Goal->NoteChoiceTaken(Player);
		}

		// Gone for everyone once everyone has had it.
		const AGameStateBase* GameState = GetWorld()->GetGameState();
		if (OnlyFor != INDEX_NONE || (GameState && TakenBy.Num() >= GameState->PlayerArray.Num()))
		{
			Destroy();
		}
	}

	// A reward taken and a price paid are confirmed: a crash neither takes them back nor repeats them (GDD 23.16).
	if (Goal)
	{
		Goal->SaveProgress();
	}
}

void ARewardShard_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARewardShard_AF, Offer);
	DOREPLIFETIME(ARewardShard_AF, TakenBy);
	DOREPLIFETIME(ARewardShard_AF, OnlyFor);
}
