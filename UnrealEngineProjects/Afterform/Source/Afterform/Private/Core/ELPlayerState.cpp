#include "Core/ELPlayerState.h"

#include "Core/ELReturnTree.h"

#include "AbilitySystem/Attributes/ELCombatSet.h"
#include "AbilitySystem/Attributes/ELHealthSet.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Core/ELGameplayTags.h"
#include "Net/UnrealNetwork.h"

AELPlayerState::AELPlayerState()
{
	AbilitySystem = CreateDefaultSubobject<UELAbilitySystemComponent>(TEXT("AbilitySystem"));
	AbilitySystem->SetIsReplicated(true);

	// Mixed: full effect info goes to the owning player, minimal info to everyone else (recommended for player characters).
	AbilitySystem->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	// Attribute sets created as subobjects of the ability system's owner are registered automatically.
	HealthSet = CreateDefaultSubobject<UELHealthSet>(TEXT("HealthSet"));
	CombatSet = CreateDefaultSubobject<UELCombatSet>(TEXT("CombatSet"));
	ResourceSet = CreateDefaultSubobject<UELResourceSet>(TEXT("ResourceSet"));

	// Player states update rarely by default; abilities need fast updates.
	SetNetUpdateFrequency(100.0f);
}

UAbilitySystemComponent* AELPlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystem;
}

void AELPlayerState::ConsumeSecondChance(FActiveGameplayEffectHandle ScarHandle)
{
	bSecondChanceUsed = true;
	ReturnScarHandle = ScarHandle;
}

void AELPlayerState::ResetSecondChance()
{
	bSecondChanceUsed = false;
	if (AbilitySystem && ReturnScarHandle.IsValid())
	{
		AbilitySystem->RemoveActiveGameplayEffect(ReturnScarHandle);
	}
	ReturnScarHandle.Invalidate();
}

void AELPlayerState::ResetHeroKit()
{
	if (!AbilitySystem || !HasAuthority())
	{
		return;
	}

	AbilitySystem->CancelAllAbilities();
	AbilitySystem->ClearAbilityInput();
	HeroKitHandles.TakeFromAbilitySystem(AbilitySystem);

	// Cooldowns belong to the old kit; the new hero starts with everything ready.
	AbilitySystem->RemoveActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(ELGameplayTags::Cooldown)));

	// States that belong to one hero's kit (Nemo's protocol, Rice's heat) do not follow into the next hero.
	AbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateVexMode, 0, EGameplayTagReplicationState::TagOnly);
	FGameplayTagContainer KitStates;
	KitStates.AddTag(ELGameplayTags::StateProtocolSurge);
	KitStates.AddTag(ELGameplayTags::StateUnseen);
	KitStates.AddTag(ELGameplayTags::StateOverheated);
	KitStates.AddTag(ELGameplayTags::StateColdRelease);
	KitStates.AddTag(ELGameplayTags::StateHovering);
	KitStates.AddTag(ELGameplayTags::StateAwakeningShellOverload);
	KitStates.AddTag(ELGameplayTags::StateAwakeningAmberRain);
	KitStates.AddTag(ELGameplayTags::StateQuickened);
	KitStates.AddTag(ELGameplayTags::StateAwakeningFinalJoke);
	KitStates.AddTag(ELGameplayTags::StatePositioned);
	KitStates.AddTag(ELGameplayTags::StateAwakeningOneLine);
	KitStates.AddTag(ELGameplayTags::StateOrderAssault);
	KitStates.AddTag(ELGameplayTags::StateOrderShield);
	KitStates.AddTag(ELGameplayTags::StateOrderEmpowered);
	KitStates.AddTag(ELGameplayTags::StateShieldPivot);
	KitStates.AddTag(ELGameplayTags::StateAwakeningArchiveOfWar);
	KitStates.AddTag(ELGameplayTags::StateErrorStep);
	KitStates.AddTag(ELGameplayTags::StateAwakeningClosedProtocol);
	KitStates.AddTag(ELGameplayTags::StateStandFirst);
	KitStates.AddTag(ELGameplayTags::StateAwakeningRiftCommand);
	KitStates.AddTag(ELGameplayTags::StateLivingFilter);
	KitStates.AddTag(ELGameplayTags::StateAwakeningLastBell);
	AbilitySystem->RemoveActiveEffectsWithGrantedTags(KitStates);
	bAbilitiesInitialized = false;
}

void AELPlayerState::SetTreeNodes(const TArray<FString>& Nodes)
{
	if (!AbilitySystem || !HasAuthority())
	{
		return;
	}
	for (const FString& Id : Nodes)
	{
		const FGameplayTag Tag = ELReturnTree::GetNodeTag(Id);
		if (Tag.IsValid())
		{
			AbilitySystem->SetLooseGameplayTagCount(Tag, 1, EGameplayTagReplicationState::TagOnly);
		}
	}
}

void AELPlayerState::SetRunRecord(const FELWallet& InWallet, const TArray<EELArtifact>& InArtifacts)
{
	Wallet = InWallet;
	Artifacts = InArtifacts;
}

bool AELPlayerState::TakeFreeDodge()
{
	if (bFreeDodgeUsed || !HasArtifact(EELArtifact::InterworldBoots))
	{
		return false;
	}
	bFreeDodgeUsed = true;
	return true;
}

bool AELPlayerState::TakeHaloSave()
{
	if (bHaloUsed || !HasArtifact(EELArtifact::BrokenHalo))
	{
		return false;
	}
	bHaloUsed = true;
	return true;
}

bool AELPlayerState::TakeSealStrike(const AActor* Target)
{
	if (!HasArtifact(EELArtifact::WeakPointSeal) || LastSealTarget.Get() == Target)
	{
		return false;
	}
	LastSealTarget = Target;
	return true;
}

void AELPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AELPlayerState, Wallet);
	DOREPLIFETIME(AELPlayerState, Artifacts);
	DOREPLIFETIME(AELPlayerState, bSecondChanceUsed);
}
