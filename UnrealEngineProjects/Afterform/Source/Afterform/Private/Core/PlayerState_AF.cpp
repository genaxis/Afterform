#include "Core/PlayerState_AF.h"

#include "Core/ReturnTree_AF.h"

#include "AbilitySystem/Attributes/CombatSet_AF.h"
#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Net/UnrealNetwork.h"

APlayerState_AF::APlayerState_AF()
{
	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent_AF>(TEXT("AbilitySystem"));
	AbilitySystem->SetIsReplicated(true);

	// Mixed: full effect info goes to the owning player, minimal info to everyone else (recommended for player characters).
	AbilitySystem->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	// Attribute sets created as subobjects of the ability system's owner are registered automatically.
	HealthSet = CreateDefaultSubobject<UHealthSet_AF>(TEXT("HealthSet"));
	CombatSet = CreateDefaultSubobject<UCombatSet_AF>(TEXT("CombatSet"));
	ResourceSet = CreateDefaultSubobject<UResourceSet_AF>(TEXT("ResourceSet"));

	// Player states update rarely by default; abilities need fast updates.
	SetNetUpdateFrequency(100.0f);
}

UAbilitySystemComponent* APlayerState_AF::GetAbilitySystemComponent() const
{
	return AbilitySystem;
}

void APlayerState_AF::ConsumeSecondChance(FActiveGameplayEffectHandle ScarHandle)
{
	bSecondChanceUsed = true;
	ReturnScarHandle = ScarHandle;
}

void APlayerState_AF::ResetSecondChance()
{
	bSecondChanceUsed = false;
	if (AbilitySystem && ReturnScarHandle.IsValid())
	{
		AbilitySystem->RemoveActiveGameplayEffect(ReturnScarHandle);
	}
	ReturnScarHandle.Invalidate();
}

void APlayerState_AF::ResetHeroKit()
{
	if (!AbilitySystem || !HasAuthority())
	{
		return;
	}

	AbilitySystem->CancelAllAbilities();
	AbilitySystem->ClearAbilityInput();
	HeroKitHandles.TakeFromAbilitySystem(AbilitySystem);

	// Cooldowns belong to the old kit; the new hero starts with everything ready.
	AbilitySystem->RemoveActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(GameplayTags_AF::Cooldown)));

	// States that belong to one hero's kit (Nemo's protocol, Rice's heat) do not follow into the next hero.
	AbilitySystem->SetLooseGameplayTagCount(GameplayTags_AF::StateVexMode, 0, EGameplayTagReplicationState::TagOnly);
	FGameplayTagContainer KitStates;
	KitStates.AddTag(GameplayTags_AF::StateProtocolSurge);
	KitStates.AddTag(GameplayTags_AF::StateUnseen);
	KitStates.AddTag(GameplayTags_AF::StateOverheated);
	KitStates.AddTag(GameplayTags_AF::StateColdRelease);
	KitStates.AddTag(GameplayTags_AF::StateHovering);
	KitStates.AddTag(GameplayTags_AF::StateAwakeningShellOverload);
	KitStates.AddTag(GameplayTags_AF::StateAwakeningAmberRain);
	KitStates.AddTag(GameplayTags_AF::StateQuickened);
	KitStates.AddTag(GameplayTags_AF::StateAwakeningFinalJoke);
	KitStates.AddTag(GameplayTags_AF::StatePositioned);
	KitStates.AddTag(GameplayTags_AF::StateAwakeningOneLine);
	KitStates.AddTag(GameplayTags_AF::StateOrderAssault);
	KitStates.AddTag(GameplayTags_AF::StateOrderShield);
	KitStates.AddTag(GameplayTags_AF::StateOrderEmpowered);
	KitStates.AddTag(GameplayTags_AF::StateShieldPivot);
	KitStates.AddTag(GameplayTags_AF::StateAwakeningArchiveOfWar);
	KitStates.AddTag(GameplayTags_AF::StateErrorStep);
	KitStates.AddTag(GameplayTags_AF::StateAwakeningClosedProtocol);
	KitStates.AddTag(GameplayTags_AF::StateStandFirst);
	KitStates.AddTag(GameplayTags_AF::StateAwakeningRiftCommand);
	KitStates.AddTag(GameplayTags_AF::StateLivingFilter);
	KitStates.AddTag(GameplayTags_AF::StateAwakeningLastBell);
	AbilitySystem->RemoveActiveEffectsWithGrantedTags(KitStates);
	bAbilitiesInitialized = false;
}

void APlayerState_AF::SetTreeNodes(const TArray<FString>& Nodes)
{
	if (!AbilitySystem || !HasAuthority())
	{
		return;
	}
	for (const FString& Id : Nodes)
	{
		const FGameplayTag Tag = ReturnTree_AF::GetNodeTag(Id);
		if (Tag.IsValid())
		{
			AbilitySystem->SetLooseGameplayTagCount(Tag, 1, EGameplayTagReplicationState::TagOnly);
		}
	}
}

void APlayerState_AF::SetRunRecord(const FWallet_AF& InWallet, const TArray<EArtifact_AF>& InArtifacts)
{
	Wallet = InWallet;
	Artifacts = InArtifacts;
}

bool APlayerState_AF::TakeHaloSave()
{
	if (bHaloUsed || !HasArtifact(EArtifact_AF::BrokenHalo))
	{
		return false;
	}
	bHaloUsed = true;
	return true;
}

bool APlayerState_AF::TakeSealStrike(const AActor* Target)
{
	if (!HasArtifact(EArtifact_AF::WeakPointSeal) || LastSealTarget.Get() == Target)
	{
		return false;
	}
	LastSealTarget = Target;
	return true;
}

void APlayerState_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APlayerState_AF, Wallet);
	DOREPLIFETIME(APlayerState_AF, Artifacts);
	DOREPLIFETIME(APlayerState_AF, bSecondChanceUsed);
}
