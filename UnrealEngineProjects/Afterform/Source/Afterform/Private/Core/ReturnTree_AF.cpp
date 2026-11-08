#include "Core/ReturnTree_AF.h"

#include "Core/GameplayTags_AF.h"

namespace ReturnTree_AF
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(ReturnTreeHansA02, "ReturnTree.Hans.A02", "Weight of the Fallen Blade: a heavy strike adds Fracture.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(ReturnTreeHansE01, "ReturnTree.Hans.E01", "Resolve from Impact: a perfect block brings a whole charge of the heavy strike.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(ReturnTreeGwilM01, "ReturnTree.Gwil.M01", "Tidal Step: after a dodge the bow draws faster for 2 seconds.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(ReturnTreeGwilE01, "ReturnTree.Gwil.E01", "Silent Focus: a weak point hit brings a whole charge of a focused arrow.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(StateTidalStep, "State.TidalStep", "Gwil dodged: the bow draws faster for a moment.");
}

const TArray<FTreeNode_AF>& ReturnTree_AF::GetAll()
{
	static const TArray<FTreeNode_AF> Nodes =
	{
#include "ReturnTreeNodes_AF.inl"
	};
	return Nodes;
}

TArray<const FTreeNode_AF*> ReturnTree_AF::GetHeroNodes(const FString& Hero)
{
	TArray<const FTreeNode_AF*> Found;
	for (const FTreeNode_AF& Node : GetAll())
	{
		if (Hero.Equals(Node.Hero, ESearchCase::IgnoreCase))
		{
			Found.Add(&Node);
		}
	}
	return Found;
}

const FTreeNode_AF* ReturnTree_AF::Find(const FString& Id)
{
	for (const FTreeNode_AF& Node : GetAll())
	{
		if (Id.Equals(Node.Id))
		{
			return &Node;
		}
	}
	return nullptr;
}

FWallet_AF ReturnTree_AF::GetPrice(ETreeTier_AF Tier)
{
	FWallet_AF Price;
	switch (Tier)
	{
	case ETreeTier_AF::Tier1:
		Price.Echoes = 300;
		break;
	case ETreeTier_AF::Tier2:
		Price.Echoes = 500;
		Price.Memories = 4;
		break;
	case ETreeTier_AF::Tier3:
		Price.Echoes = 800;
		Price.Memories = 8;
		break;
	case ETreeTier_AF::Soul1:
		Price.Echoes = 600;
		Price.Memories = 4;
		Price.Sparks = 2;
		break;
	case ETreeTier_AF::Soul2:
		Price.Echoes = 800;
		Price.Memories = 6;
		Price.Sparks = 3;
		break;
	case ETreeTier_AF::Awakening1:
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

FGameplayTag ReturnTree_AF::GetNodeTag(const FString& Id)
{
	// A node is for sale only once its effect works: the rest of the tree shows what will come.
	static const TMap<FString, FGameplayTag> Built =
	{
		{ TEXT("RT_HANS_A01"), GameplayTags_AF::ReturnTreeHansA01 },
		{ TEXT("RT_HANS_A02"), ReturnTreeHansA02 },
		{ TEXT("RT_HANS_E01"), ReturnTreeHansE01 },
		{ TEXT("RT_GWIL_A01"), GameplayTags_AF::ReturnTreeGwilA01 },
		{ TEXT("RT_GWIL_M01"), ReturnTreeGwilM01 },
		{ TEXT("RT_GWIL_E01"), ReturnTreeGwilE01 },
	};
	const FGameplayTag* Found = Built.Find(Id);
	return Found ? *Found : FGameplayTag();
}

FText ReturnTree_AF::GetBranchName(ETreeBranch_AF Branch)
{
	switch (Branch)
	{
	case ETreeBranch_AF::Movement:
		return NSLOCTEXT("Afterform", "BranchMovement", "Movement");
	case ETreeBranch_AF::Essence:
		return NSLOCTEXT("Afterform", "BranchEssence", "Essence");
	case ETreeBranch_AF::Soul:
		return NSLOCTEXT("Afterform", "BranchSoul", "Soul");
	case ETreeBranch_AF::Awakening:
		return NSLOCTEXT("Afterform", "BranchAwakening", "Awakening");
	default:
		return NSLOCTEXT("Afterform", "BranchArsenal", "Arsenal");
	}
}

FText ReturnTree_AF::GetTierName(ETreeTier_AF Tier)
{
	switch (Tier)
	{
	case ETreeTier_AF::Tier2:
		return NSLOCTEXT("Afterform", "TierTwo", "Tier 2");
	case ETreeTier_AF::Tier3:
		return NSLOCTEXT("Afterform", "TierThree", "Tier 3");
	case ETreeTier_AF::Soul1:
		return NSLOCTEXT("Afterform", "TierSoulOne", "Soul I");
	case ETreeTier_AF::Soul2:
		return NSLOCTEXT("Afterform", "TierSoulTwo", "Soul II");
	case ETreeTier_AF::Awakening1:
		return NSLOCTEXT("Afterform", "TierAwakeningOne", "Awakening I");
	case ETreeTier_AF::Awakening2:
		return NSLOCTEXT("Afterform", "TierAwakeningTwo", "Awakening II");
	default:
		return NSLOCTEXT("Afterform", "TierOne", "Tier 1");
	}
}
