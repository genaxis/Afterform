#include "Heroes/Callisto/ELCallistoCharacter.h"

#include "AbilitySystem/Abilities/ELAbilityMovement.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/ELCharacterBase.h"
#include "Core/ELGameplayTags.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Heroes/Callisto/ELCallistoAbilities.h"
#include "Heroes/Callisto/ELCallistoSkills.h"
#include "Net/UnrealNetwork.h"

AELCallistoCharacter::AELCallistoCharacter()
{
	BodyColor = FLinearColor(0.4f, 0.16f, 0.2f);
	DefaultHeroName = NSLOCTEXT("Afterform", "CallistoName", "Callisto");
	DefaultResourceName = NSLOCTEXT("Afterform", "CallistoResource", "Command");
	DefaultResourceColor = FLinearColor(0.95f, 0.72f, 0.28f);

	// Callisto's starting values: a solid frontliner behind a good shield; one charge of Command ready.
	DefaultAttributes.MaxHealth = 110.0f;
	DefaultAttributes.MaxPosture = 100.0f;
	DefaultAttributes.MaxResource = 5.0f;
	DefaultAttributes.StartResource = 1.0f;
	DefaultAttributes.BlockReduction = 0.7f;
	DefaultAttributes.MoveSpeed = 1740.0f;

	// Replace Hans's kit inherited from the parent with Callisto's.
	DefaultAbilities.Reset();
	auto AddDefault = [this](TSubclassOf<UELGameplayAbility> AbilityClass, const FGameplayTag& InputTag)
	{
		FELAbilitySetAbility Entry;
		Entry.Ability = AbilityClass;
		Entry.InputTag = InputTag;
		DefaultAbilities.Add(Entry);
	};
	AddDefault(UELAbilityJump::StaticClass(), ELGameplayTags::InputTagJump);
	AddDefault(UELAbilityMantle::StaticClass(), ELGameplayTags::InputTagJump);
	AddDefault(UELAbilityCallistoDodge::StaticClass(), ELGameplayTags::InputTagAbilityOne);
	AddDefault(UELAbilityCallistoLasta::StaticClass(), ELGameplayTags::InputTagAttackPrimary);
	AddDefault(UELAbilityCallistoJata::StaticClass(), ELGameplayTags::InputTagAttackHeavy);
	AddDefault(UELAbilityCallistoShield::StaticClass(), ELGameplayTags::InputTagAttackSecondary);
	AddDefault(UELAbilityCallistoCommand::StaticClass(), FGameplayTag());
	// Active abilities (Q, X), the special action (C) and the Awakening (Z): prototype kit of GDD 18.4.
	AddDefault(UELAbilityCallistoOrderTarget::StaticClass(), ELGameplayTags::InputTagAbilityTwo);
	AddDefault(UELAbilityCallistoBanner::StaticClass(), ELGameplayTags::InputTagAbilityThree);
	AddDefault(UELAbilityCallistoOrder::StaticClass(), ELGameplayTags::InputTagSpecial);
	AddDefault(UELAbilityCallistoArchive::StaticClass(), ELGameplayTags::InputTagUltimate);
}

AActor* AELCallistoCharacter::GetCommandTarget() const
{
	const AELCharacterBase* Target = Cast<AELCharacterBase>(CommandTarget.Get());
	return Target && Target->IsAlive() && Target->HasGameplayTag(ELGameplayTags::StateCommandTarget) ? CommandTarget.Get() : nullptr;
}

void AELCallistoCharacter::SetCommandTarget(AActor* Enemy, float Seconds)
{
	if (!HasAuthority() || !Enemy)
	{
		return;
	}
	// Only one Command Target at a time: the mark moves.
	if (CommandTarget && CommandTarget != Enemy)
	{
		if (UAbilitySystemComponent* OldSystem = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(CommandTarget))
		{
			OldSystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(ELGameplayTags::StateCommandTarget));
		}
		HitsOnTarget = 0;
	}
	CommandTarget = Enemy;
	if (UELAbilitySystemComponent* TargetSystem = Cast<UELAbilitySystemComponent>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Enemy)))
	{
		TargetSystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateCommandTarget), Seconds, true);
	}
}

void AELCallistoCharacter::NoteHitOnTarget(AActor* Target)
{
	if (!Target)
	{
		return;
	}
	for (TActorIterator<AELCallistoCharacter> It(Target->GetWorld()); It; ++It)
	{
		// Every second hit on the Target makes a charge.
		if (It->CommandTarget == Target && ++It->HitsOnTarget >= 2)
		{
			It->HitsOnTarget = 0;
			if (UELAbilitySystemComponent* AbilitySystem = It->GetELAbilitySystem())
			{
				AbilitySystem->ChangeResource(1.0f);
			}
		}
	}
}

void AELCallistoCharacter::NoteOrder(EELCallistoOrder Form, AActor* Victim)
{
	// A free repeat empties Firo; any other order fills it.
	StoredOrder = StoredOrder == Form ? EELCallistoOrder::None : Form;

	FELCallistoOrderRecord Record;
	Record.Form = Form;
	Record.Victim = Victim;
	RecentOrders.Add(Record);
	if (RecentOrders.Num() > 3)
	{
		RecentOrders.RemoveAt(0);
	}
}

void AELCallistoCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AELCallistoCharacter, CommandTarget);
	DOREPLIFETIME(AELCallistoCharacter, StoredOrder);
}

TArray<FString> AELCallistoCharacter::GetControlsHint() const
{
	return {
		FString(TEXT("WASD|")) + NSLOCTEXT("AfterformControls", "MoveJog", "Move (jog)").ToString(),
		FString(TEXT("Shift|")) + NSLOCTEXT("AfterformControls", "HoldToRun", "Hold to run").ToString(),
		FString(TEXT("N|")) + NSLOCTEXT("AfterformControls", "WalkOnOff", "Walk on / off").ToString(),
		FString(TEXT("Space|")) + NSLOCTEXT("AfterformControls", "JumpClimbABoxOrFence", "Jump, climb a box or fence").ToString(),
		FString(TEXT("LMB|")) + NSLOCTEXT("AfterformControls", "LastaTheFirstThrustNamesTheTarget", "Lasta: the first thrust names the Target").ToString(),
		FString(TEXT("Hold LMB|")) + NSLOCTEXT("AfterformControls", "JataLungeOpensAWindowOnTheTarget", "Jata: lunge, opens a window on the Target").ToString(),
		FString(TEXT("RMB|")) + NSLOCTEXT("AfterformControls", "DirpBlock", "Dirp: block").ToString(),
		FString(TEXT("E|")) + NSLOCTEXT("AfterformControls", "DodgeFreeRightAfterABlock", "Dodge (free right after a block)").ToString(),
		FString(TEXT("Q|")) + NSLOCTEXT("AfterformControls", "OrderTargetNameTheEnemy1Charge", "Order Target: name the enemy (1 charge)").ToString(),
		FString(TEXT("X|")) + NSLOCTEXT("AfterformControls", "MorfPlantTheBanner", "Morf: plant the banner").ToString(),
		FString(TEXT("C|")) + NSLOCTEXT("AfterformControls", "OrderAssaultWithRmbOrderShield", "Order Assault, with RMB: Order Shield").ToString(),
		FString(TEXT("Z|")) + NSLOCTEXT("AfterformControls", "AwakeningArchiveOfWar", "Awakening: Archive of War").ToString(),
		FString(TEXT("MMB|")) + NSLOCTEXT("AfterformControls", "PingAPlaceOrAnEnemy", "Ping a place or an enemy").ToString(),
		FString(TEXT("F|")) + NSLOCTEXT("AfterformControls", "InteractRestoreAllySwitchHero", "Interact, restore ally, switch hero").ToString(),
	};
}
