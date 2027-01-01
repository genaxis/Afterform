#include "Data/ArtifactData_AF.h"

UArtifactData_AF::UArtifactData_AF()
{
	// The cards a new asset starts with: Afterform_GameData, sheet ARTIFACTS, prices of ECONOMY 19.11.2. Edit them in DA_Artifacts.
	// The texts keep their keys in the namespace Afterform, so their Russian lines stay.
	const auto Card = [](EArtifact_AF Artifact, const FText& Name, const FText& Family, const FText& Effect, ERarity_AF Rarity, int32 Echoes, int32 Memories)
	{
		FArtifactInfo_AF Info;
		Info.Artifact = Artifact;
		Info.Name = Name;
		Info.Family = Family;
		Info.Effect = Effect;
		Info.Rarity = Rarity;
		Info.Echoes = Echoes;
		Info.Memories = Memories;
		return Info;
	};
	Artifacts = {
		Card(EArtifact_AF::ExecutionShard, NSLOCTEXT("Afterform", "ArtExecution", "Execution Shard"), NSLOCTEXT("Afterform", "FamAttack", "Attack"),
			NSLOCTEXT("Afterform", "ArtExecutionText", "Killing an elite releases a short damage wave"), ERarity_AF::Rare, 310, 1),
		Card(EArtifact_AF::BrokenHalo, NSLOCTEXT("Afterform", "ArtHalo", "Broken Halo"), NSLOCTEXT("Afterform", "FamDefense", "Defense"),
			NSLOCTEXT("Afterform", "ArtHaloText", "The first lethal hit in a dimension leaves you at 1 health, shaken"), ERarity_AF::Rare, 310, 1),
		Card(EArtifact_AF::VesselOfEchoes, NSLOCTEXT("Afterform", "ArtVessel", "Vessel of Echoes"), NSLOCTEXT("Afterform", "FamResource", "Resource"),
			NSLOCTEXT("Afterform", "ArtVesselText", "Resource gained over the maximum turns into Awakening charge"), ERarity_AF::Common, 120, 0),
		Card(EArtifact_AF::TornCrown, NSLOCTEXT("Afterform", "ArtCrown", "Torn Crown"), NSLOCTEXT("Afterform", "FamCursed", "Cursed"),
			NSLOCTEXT("Afterform", "ArtCrownText", "+25% damage to elites, but elites attack 30% more often"), ERarity_AF::Cursed, 155, 0),
		Card(EArtifact_AF::MarkOfFinalStrike, NSLOCTEXT("Afterform", "ArtMark", "Mark of the Final Strike"), NSLOCTEXT("Afterform", "FamAttack2", "Attack"),
			NSLOCTEXT("Afterform", "ArtMarkText", "Finishing an enemy restores 10% of your resource"), ERarity_AF::Uncommon, 190, 0),
		Card(EArtifact_AF::WeakPointSeal, NSLOCTEXT("Afterform", "ArtSeal", "Weak-Point Seal"), NSLOCTEXT("Afterform", "FamAttack3", "Attack"),
			NSLOCTEXT("Afterform", "ArtSealText", "The first strike on a marked target deals +50% posture damage"), ERarity_AF::Uncommon, 190, 0),
		Card(EArtifact_AF::AshOfFirstReturn, NSLOCTEXT("Afterform", "ArtAsh", "Ash of the First Return"), NSLOCTEXT("Afterform", "FamDefense2", "Defense"),
			NSLOCTEXT("Afterform", "ArtAshText", "After the second chance nothing can stun you for 6 seconds"), ERarity_AF::Uncommon, 190, 0),
	};
}

const FArtifactInfo_AF& UArtifactData_AF::Find(EArtifact_AF Artifact) const
{
	static const FArtifactInfo_AF Nothing;
	const FArtifactInfo_AF* Found = Artifacts.FindByPredicate([Artifact](const FArtifactInfo_AF& Info) { return Info.Artifact == Artifact; });
	return Found ? *Found : Nothing;
}
