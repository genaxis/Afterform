#include "Heroes/Callisto/CallistoCharacter_AF.h"

#include "AbilitySystem/Abilities/AbilityMovement_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/CharacterBase_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Heroes/Callisto/CallistoAbilities_AF.h"
#include "Heroes/Callisto/CallistoSkills_AF.h"
#include "Net/UnrealNetwork.h"

ACallistoCharacter_AF::ACallistoCharacter_AF()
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
	auto AddDefault = [this](TSubclassOf<UGameplayAbility_AF> AbilityClass, const FGameplayTag& InputTag)
	{
		FAbilitySetAbility_AF Entry;
		Entry.Ability = AbilityClass;
		Entry.InputTag = InputTag;
		DefaultAbilities.Add(Entry);
	};
	AddDefault(UAbilityJump_AF::StaticClass(), GameplayTags_AF::InputTagJump);
	AddDefault(UAbilityMantle_AF::StaticClass(), GameplayTags_AF::InputTagJump);
	AddDefault(UAbilityCallistoDodge_AF::StaticClass(), GameplayTags_AF::InputTagAbilityOne);
	AddDefault(UAbilityCallistoLasta_AF::StaticClass(), GameplayTags_AF::InputTagAttackPrimary);
	AddDefault(UAbilityCallistoJata_AF::StaticClass(), GameplayTags_AF::InputTagAttackHeavy);
	AddDefault(UAbilityCallistoShield_AF::StaticClass(), GameplayTags_AF::InputTagAttackSecondary);
	AddDefault(UAbilityCallistoCommand_AF::StaticClass(), FGameplayTag());
	// Active abilities (Q, X), the special action (C) and the Awakening (Z): prototype kit of GDD 18.4.
	AddDefault(UAbilityCallistoOrderTarget_AF::StaticClass(), GameplayTags_AF::InputTagAbilityTwo);
	AddDefault(UAbilityCallistoBanner_AF::StaticClass(), GameplayTags_AF::InputTagAbilityThree);
	AddDefault(UAbilityCallistoOrder_AF::StaticClass(), GameplayTags_AF::InputTagSpecial);
	AddDefault(UAbilityCallistoArchive_AF::StaticClass(), GameplayTags_AF::InputTagUltimate);
}

AActor* ACallistoCharacter_AF::GetCommandTarget() const
{
	const ACharacterBase_AF* Target = Cast<ACharacterBase_AF>(CommandTarget.Get());
	return Target && Target->IsAlive() && Target->HasGameplayTag(GameplayTags_AF::StateCommandTarget) ? CommandTarget.Get() : nullptr;
}

void ACallistoCharacter_AF::SetCommandTarget(AActor* Enemy, float Seconds)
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
			OldSystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(GameplayTags_AF::StateCommandTarget));
		}
		HitsOnTarget = 0;
	}
	CommandTarget = Enemy;
	if (UAbilitySystemComponent_AF* TargetSystem = Cast<UAbilitySystemComponent_AF>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Enemy)))
	{
		TargetSystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateCommandTarget), Seconds, true);
	}
}

void ACallistoCharacter_AF::NoteHitOnTarget(AActor* Target)
{
	if (!Target)
	{
		return;
	}
	for (TActorIterator<ACallistoCharacter_AF> It(Target->GetWorld()); It; ++It)
	{
		// Every second hit on the Target makes a charge.
		if (It->CommandTarget == Target && ++It->HitsOnTarget >= 2)
		{
			It->HitsOnTarget = 0;
			if (UAbilitySystemComponent_AF* AbilitySystem = It->GetELAbilitySystem())
			{
				AbilitySystem->ChangeResource(1.0f);
			}
		}
	}
}

void ACallistoCharacter_AF::NoteOrder(ECallistoOrder_AF Form, AActor* Victim)
{
	// A free repeat empties Firo; any other order fills it.
	StoredOrder = StoredOrder == Form ? ECallistoOrder_AF::None : Form;

	FCallistoOrderRecord_AF Record;
	Record.Form = Form;
	Record.Victim = Victim;
	RecentOrders.Add(Record);
	if (RecentOrders.Num() > 3)
	{
		RecentOrders.RemoveAt(0);
	}
}

void ACallistoCharacter_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACallistoCharacter_AF, CommandTarget);
	DOREPLIFETIME(ACallistoCharacter_AF, StoredOrder);
}

TArray<FString> ACallistoCharacter_AF::GetControlsHint() const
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
