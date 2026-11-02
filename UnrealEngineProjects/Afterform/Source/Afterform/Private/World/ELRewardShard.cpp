#include "World/ELRewardShard.h"

#include "AbilitySystem/Attributes/ELHealthSet.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELHeroCharacter.h"
#include "Characters/ELStatusEffectsComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/ELGameMode.h"
#include "Core/ELPlayerController.h"
#include "Core/ELPlayerState.h"
#include "Core/ELRunSubsystem.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "World/ELDimensionGoal.h"

namespace ELOfferRules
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

AELRewardShard::AELRewardShard()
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
	Crystal->SetRelativeLocation(FVector(0.0f, 0.0f, ELOfferRules::Height));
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

void AELRewardShard::Setup(const FELOffer& InOffer, AELDimensionGoal* InGoal, int32 InOnlyFor)
{
	Offer = InOffer;
	Goal = InGoal;
	OnlyFor = InOnlyFor;
}

void AELRewardShard::ChangeOffer(const FELOffer& InOffer)
{
	Offer = InOffer;
	TakenBy.Reset();
	UpdateLook();
}

void AELRewardShard::OnRepOffer()
{
	UpdateLook();
}

void AELRewardShard::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Afterform/Materials/MI_ELMemoryFire.MI_ELMemoryFire")))
	{
		CrystalMaterial = UMaterialInstanceDynamic::Create(Material, this);
		Crystal->SetMaterial(0, CrystalMaterial);
	}
	UpdateLook();
}

void AELRewardShard::UpdateLook()
{
	const FLinearColor Color = Offer.Kind == EELOfferKind::Artifact ? ELArtifacts::GetRarityColor(ELArtifacts::GetInfo(Offer.Artifact).Rarity) : FLinearColor(FColor(0xF1, 0xDF, 0xA3));
	if (CrystalMaterial)
	{
		CrystalMaterial->SetVectorParameterValue(TEXT("GlowColor"), Color);
		CrystalMaterial->SetVectorParameterValue(TEXT("LightColor"), Color);
		CrystalMaterial->SetVectorParameterValue(TEXT("DarkColor"), Color * 0.6f);
	}
	Glow->SetLightColor(Color);
}

bool AELRewardShard::IsTakenBy(const AELPlayerState* Player) const
{
	return Player && (TakenBy.Contains(Player->GetPlayerId()) || (OnlyFor != INDEX_NONE && OnlyFor != Player->GetPlayerId()));
}

FText AELRewardShard::GetOfferName() const
{
	switch (Offer.Kind)
	{
	case EELOfferKind::SmallHeal:
		return NSLOCTEXT("Afterform", "OfferSmallHeal", "Small Healing");
	case EELOfferKind::MediumHeal:
		return NSLOCTEXT("Afterform", "OfferMediumHeal", "Medium Healing");
	case EELOfferKind::Cleanse:
		return NSLOCTEXT("Afterform", "OfferCleanse", "Cleansing");
	case EELOfferKind::Resource:
		return NSLOCTEXT("Afterform", "OfferResource", "Resource Refill");
	case EELOfferKind::Reroll:
		return NSLOCTEXT("Afterform", "OfferReroll", "New Goods");
	case EELOfferKind::Stabilize:
		return NSLOCTEXT("Afterform", "OfferStabilize", "Stabilize the Route");
	default:
		return ELArtifacts::GetInfo(Offer.Artifact).Name;
	}
}

FText AELRewardShard::GetOfferText() const
{
	switch (Offer.Kind)
	{
	case EELOfferKind::SmallHeal:
		return NSLOCTEXT("Afterform", "OfferSmallHealText", "Restores 25% of your health");
	case EELOfferKind::MediumHeal:
		return NSLOCTEXT("Afterform", "OfferMediumHealText", "Restores 45% of your health");
	case EELOfferKind::Cleanse:
		return NSLOCTEXT("Afterform", "OfferCleanseText", "Takes away negative effects");
	case EELOfferKind::Resource:
		return NSLOCTEXT("Afterform", "OfferResourceText", "Restores 40% of your resource");
	case EELOfferKind::Reroll:
		return NSLOCTEXT("Afterform", "OfferRerollText", "Replaces the artifacts of this shop");
	case EELOfferKind::Stabilize:
		return NSLOCTEXT("Afterform", "OfferStabilizeText", "Lowers Instability by 10");
	default:
		return ELArtifacts::GetInfo(Offer.Artifact).Effect;
	}
}

void AELRewardShard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Now = GetWorld()->GetTimeSeconds();
	Crystal->SetRelativeRotation(FRotator(0.0f, Now * 50.0f, 0.0f));
	Crystal->SetRelativeLocation(FVector(0.0f, 0.0f, ELOfferRules::Height + 30.0f * FMath::Sin(Now * 1.6f)));

	// The local player no longer sees what that player has taken.
	const APlayerController* LocalPlayer = GetWorld()->GetFirstPlayerController();
	const AELPlayerState* LocalState = LocalPlayer ? LocalPlayer->GetPlayerState<AELPlayerState>() : nullptr;
	const bool bTaken = IsTakenBy(LocalState);
	Crystal->SetVisibility(!bTaken, true);

	if (!HasAuthority() || Now < NextTakeTime)
	{
		return;
	}
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		AELPlayerState* Player = It->GetPlayerState<AELPlayerState>();
		bool bHolds = It->IsInteractHeld();
#if WITH_DEV_AUTOMATION_TESTS
		bHolds |= bHeldByTest;
#endif
		if (Player && bHolds && !IsTakenBy(Player) && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) <= UseRadius)
		{
			NextTakeTime = Now + ELOfferRules::TakePause;
			TryTake(*It, Player);
			return;
		}
	}
}

void AELRewardShard::TryTake(AELHeroCharacter* Hero, AELPlayerState* Player)
{
	UELRunSubsystem* Run = UELRunSubsystem::Get(this);
	AELPlayerController* PlayerController = Cast<AELPlayerController>(Hero->GetController());
	if (!Run)
	{
		return;
	}
	if (Offer.bFreeChoice && Goal && Goal->HasTakenChoice(Player))
	{
		return;
	}
	// The shop is shared: its goods may be what this player already carries.
	if (Offer.Kind == EELOfferKind::Artifact && Player->HasArtifact(Offer.Artifact))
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

	UELAbilitySystemComponent* AbilitySystem = Hero->GetELAbilitySystem();
	const auto Heal = [Hero, AbilitySystem](float Share)
	{
		AbilitySystem->SetNumericAttributeBase(UELHealthSet::GetHealthAttribute(), FMath::Min(Hero->GetHealth() + Hero->GetMaxHealth() * Share, Hero->GetMaxHealth()));
	};
	bool bKeepOnSale = false;
	switch (Offer.Kind)
	{
	case EELOfferKind::SmallHeal:
		Heal(ELOfferRules::SmallHeal);
		break;
	case EELOfferKind::MediumHeal:
		Heal(ELOfferRules::MediumHeal);
		break;
	case EELOfferKind::Cleanse:
		if (Hero->GetStatusEffects())
		{
			Hero->GetStatusEffects()->ReduceAllBuildup(ELOfferRules::CleanseAmount);
		}
		break;
	case EELOfferKind::Resource:
		AbilitySystem->SetNumericAttributeBase(UELResourceSet::GetResourceAttribute(), FMath::Min(Hero->GetResource() + Hero->GetMaxResource() * ELOfferRules::ResourceRefill, Hero->GetMaxResource()));
		break;
	case EELOfferKind::Reroll:
		// The offer itself stays on sale at a higher price, until the third time (GDD 19.6).
		bKeepOnSale = Goal && Goal->RerollShop(this);
		break;
	case EELOfferKind::Stabilize:
		Run->AddInstability(-ELRoute::StabilizeAmount);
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

void AELRewardShard::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AELRewardShard, Offer);
	DOREPLIFETIME(AELRewardShard, TakenBy);
	DOREPLIFETIME(AELRewardShard, OnlyFor);
}
