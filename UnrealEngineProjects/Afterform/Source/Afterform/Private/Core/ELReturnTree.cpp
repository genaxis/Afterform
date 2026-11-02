#include "Core/ELReturnTree.h"

#include "Core/ELGameplayTags.h"

namespace ELReturnTree
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(ReturnTreeHansA02, "ReturnTree.Hans.A02", "Weight of the Fallen Blade: a heavy strike adds Fracture.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(ReturnTreeHansE01, "ReturnTree.Hans.E01", "Resolve from Impact: a perfect block brings a whole charge of the heavy strike.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(ReturnTreeGwilM01, "ReturnTree.Gwil.M01", "Tidal Step: after a dodge the bow draws faster for 2 seconds.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(ReturnTreeGwilE01, "ReturnTree.Gwil.E01", "Silent Focus: a weak point hit brings a whole charge of a focused arrow.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(StateTidalStep, "State.TidalStep", "Gwil dodged: the bow draws faster for a moment.");
}

const TArray<FELTreeNode>& ELReturnTree::GetAll()
{
	static const TArray<FELTreeNode> Nodes =
	{
#include "ELReturnTreeNodes.inl"
	};
	return Nodes;
}

TArray<const FELTreeNode*> ELReturnTree::GetHeroNodes(const FString& Hero)
{
	TArray<const FELTreeNode*> Found;
	for (const FELTreeNode& Node : GetAll())
	{
		if (Hero.Equals(Node.Hero, ESearchCase::IgnoreCase))
		{
			Found.Add(&Node);
		}
	}
	return Found;
}

const FELTreeNode* ELReturnTree::Find(const FString& Id)
{
	for (const FELTreeNode& Node : GetAll())
	{
		if (Id.Equals(Node.Id))
		{
			return &Node;
		}
	}
	return nullptr;
}

FELWallet ELReturnTree::GetPrice(EELTreeTier Tier)
{
	FELWallet Price;
	switch (Tier)
	{
	case EELTreeTier::Tier1:
		Price.Echoes = 300;
		break;
	case EELTreeTier::Tier2:
		Price.Echoes = 500;
		Price.Memories = 4;
		break;
	case EELTreeTier::Tier3:
		Price.Echoes = 800;
		Price.Memories = 8;
		break;
	case EELTreeTier::Soul1:
		Price.Echoes = 600;
		Price.Memories = 4;
		Price.Sparks = 2;
		break;
	case EELTreeTier::Soul2:
		Price.Echoes = 800;
		Price.Memories = 6;
		Price.Sparks = 3;
		break;
	case EELTreeTier::Awakening1:
		Price.Echoes = 1200;
		Price.Memories = 8;
		Price.Sparks = 5;
		break;
	default:
		Price.Echoes = 1500;
		Price.Memories = 12;
		Price.Sparks = 8;
		break;
	}
	return Price;
}

FGameplayTag ELReturnTree::GetNodeTag(const FString& Id)
{
	// A node is for sale only once its effect works: the rest of the tree shows what will come.
	static const TMap<FString, FGameplayTag> Built =
	{
		{ TEXT("RT_HANS_A01"), ELGameplayTags::ReturnTreeHansA01 },
		{ TEXT("RT_HANS_A02"), ReturnTreeHansA02 },
		{ TEXT("RT_HANS_E01"), ReturnTreeHansE01 },
		{ TEXT("RT_GWIL_A01"), ELGameplayTags::ReturnTreeGwilA01 },
		{ TEXT("RT_GWIL_M01"), ReturnTreeGwilM01 },
		{ TEXT("RT_GWIL_E01"), ReturnTreeGwilE01 },
	};
	const FGameplayTag* Found = Built.Find(Id);
	return Found ? *Found : FGameplayTag();
}

FText ELReturnTree::GetBranchName(EELTreeBranch Branch)
{
	switch (Branch)
	{
	case EELTreeBranch::Movement:
		return NSLOCTEXT("Afterform", "BranchMovement", "Movement");
	case EELTreeBranch::Essence:
		return NSLOCTEXT("Afterform", "BranchEssence", "Essence");
	case EELTreeBranch::Soul:
		return NSLOCTEXT("Afterform", "BranchSoul", "Soul");
	case EELTreeBranch::Awakening:
		return NSLOCTEXT("Afterform", "BranchAwakening", "Awakening");
	default:
		return NSLOCTEXT("Afterform", "BranchArsenal", "Arsenal");
	}
}

FText ELReturnTree::GetTierName(EELTreeTier Tier)
{
	switch (Tier)
	{
	case EELTreeTier::Tier2:
		return NSLOCTEXT("Afterform", "TierTwo", "Tier 2");
	case EELTreeTier::Tier3:
		return NSLOCTEXT("Afterform", "TierThree", "Tier 3");
	case EELTreeTier::Soul1:
		return NSLOCTEXT("Afterform", "TierSoulOne", "Soul I");
	case EELTreeTier::Soul2:
		return NSLOCTEXT("Afterform", "TierSoulTwo", "Soul II");
	case EELTreeTier::Awakening1:
		return NSLOCTEXT("Afterform", "TierAwakeningOne", "Awakening I");
	case EELTreeTier::Awakening2:
		return NSLOCTEXT("Afterform", "TierAwakeningTwo", "Awakening II");
	default:
		return NSLOCTEXT("Afterform", "TierOne", "Tier 1");
	}
}
