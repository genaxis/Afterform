#pragma once

#include "CoreMinimal.h"
#include "Core/Artifacts_AF.h"
#include "NativeGameplayTags.h"

/** Branch of a hero's Return Tree (GDD 18.1). */
enum class ETreeBranch_AF : uint8
{
	/** Weapon, combos, marks. */
	Arsenal,

	/** Dashes, jumps, getting out of danger. */
	Movement,

	/** The hero's own resource and its rules. */
	Essence,

	/** What the hero does after death. */
	Soul,

	/** Final nodes that change the hero's main rule for a while. */
	Awakening
};

/** Level of a node; it sets the price (GDD 18.1). */
enum class ETreeTier_AF : uint8
{
	Tier1,
	Tier2,
	Tier3,
	Soul1,
	Soul2,
	Awakening1,
	Awakening2
};

/** One node: a row of Afterform_GameData, sheet RETURN TREE (Utilities/MakeReturnTree.py writes them into ReturnTreeNodes_AF.inl). */
struct FTreeNode_AF
{
	/** Id of the sheet, RT_HERO_XNN. */
	const TCHAR* Id;

	/** Hero, by the English name of the hero's data. */
	const TCHAR* Hero;

	/** Hero's name in the player's language. */
	FText HeroName;

	/** Branch. */
	ETreeBranch_AF Branch;

	/** Level. */
	ETreeTier_AF Tier;

	/** Name on the card. */
	FText Name;

	/** What it does. */
	FText Effect;

	/** Nodes it needs first; empty when none. */
	const TCHAR* FirstNeed;
	const TCHAR* SecondNeed;
};

/** Where a node stands for one player. */
enum class ETreeNodeState_AF : uint8
{
	/** Returned already. */
	Owned,

	/** Its effect is not in the game yet: it cannot be bought. */
	NotBuilt,

	/** A node before it is missing. */
	Locked,

	/** The bank cannot pay for it. */
	TooDear,

	/** It can be returned now. */
	Available
};

/** The Return Tree (GDD 18): the nodes, their prices and the tags of the nodes that work. */
namespace ReturnTree_AF
{
	/** Tags of the nodes built after the first two (those live in GameplayTags_AF). */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(ReturnTreeHansA02);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(ReturnTreeHansE01);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(ReturnTreeGwilM01);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(ReturnTreeGwilE01);

	/** Gwil drew faster after a dodge (RT_GWIL_M01). */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StateTidalStep);

	/** Every node of every hero. */
	AFTERFORM_API const TArray<FTreeNode_AF>& GetAll();

	/** The nodes of one hero, in the order of the sheet. */
	AFTERFORM_API TArray<const FTreeNode_AF*> GetHeroNodes(const FString& Hero);

	/** A node by id, or null. */
	AFTERFORM_API const FTreeNode_AF* Find(const FString& Id);

	/** What a level costs (GDD 18.1). */
	AFTERFORM_API FWallet_AF GetPrice(ETreeTier_AF Tier);

	/** The tag that switches a node on; invalid while its effect is not built. */
	AFTERFORM_API FGameplayTag GetNodeTag(const FString& Id);

	/** Name of a branch. */
	AFTERFORM_API FText GetBranchName(ETreeBranch_AF Branch);

	/** Name of a level. */
	AFTERFORM_API FText GetTierName(ETreeTier_AF Tier);
}
