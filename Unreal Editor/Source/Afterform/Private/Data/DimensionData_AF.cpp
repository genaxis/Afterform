#include "Data/DimensionData_AF.h"

#include "Engine/World.h"

UDimensionData_AF::UDimensionData_AF()
{
	// The values a new asset starts with (Afterform_GameData, sheet PORTAL DATA). Edit them in DA_Dimensions.
	// The texts keep their keys in the namespace Afterform, so their Russian lines stay.
	const auto Dimension = [](int32 Index, const FText& Name, const TCHAR* MapName, EPortalWorld_AF World, bool bInDraw)
	{
		FDimensionRow_AF Row;
		Row.Index = Index;
		Row.Name = Name;
		Row.Map = TSoftObjectPtr<UWorld>(FSoftObjectPath(FString::Printf(TEXT("/Game/Afterform/Maps/%s.%s"), MapName, MapName)));
		Row.World = World;
		Row.bInDraw = bInDraw;
		return Row;
	};
	Dimensions = {
		Dimension(0, NSLOCTEXT("Afterform", "DimensionForge", "Forge of Heavenly Chains"), TEXT("L_Forge"), EPortalWorld_AF::Eydora, true),
		Dimension(1, NSLOCTEXT("Afterform", "DimensionAmber", "Amber Metropolis"), TEXT("L_Amber"), EPortalWorld_AF::Eydora, true),
		Dimension(2, NSLOCTEXT("Afterform", "DimensionSilicon", "Silicon Terraces"), TEXT("L_Silicon"), EPortalWorld_AF::Eydora, true),
		Dimension(3, NSLOCTEXT("Afterform", "DimensionArchive", "Archive of the Nameless"), TEXT("L_Archive"), EPortalWorld_AF::Mnemora, true),
		Dimension(4, NSLOCTEXT("Afterform", "DimensionEntropy", "Entropy Engine"), TEXT("L_Entropy"), EPortalWorld_AF::NarKael, true),
		Dimension(5, NSLOCTEXT("Afterform", "DimensionRiver", "River of Captured Faces"), TEXT("L_River"), EPortalWorld_AF::Mnemora, true),
		// The finale (GDD 26.4): no portal of the Abyss leads there.
		Dimension(9, NSLOCTEXT("Afterform", "DimensionHeart", "Heart of the Rift"), TEXT("L_Heart"), EPortalWorld_AF::Eydora, false),
	};
	NoDimensionName = NSLOCTEXT("Afterform", "DimensionNone", "not open yet");

	const auto World = [](EPortalWorld_AF Which, const FText& Name)
	{
		FPortalWorldRow_AF Row;
		Row.World = Which;
		Row.Name = Name;
		return Row;
	};
	Worlds = {
		World(EPortalWorld_AF::Eydora, NSLOCTEXT("Afterform", "WorldEydora", "Eydora")),
		World(EPortalWorld_AF::Mnemora, NSLOCTEXT("Afterform", "WorldMnemora", "Mnemora")),
		World(EPortalWorld_AF::NarKael, NSLOCTEXT("Afterform", "WorldNarKael", "Nar-Kael")),
	};

	const auto Type = [](EPortalType_AF Which, const FText& Name, const FText& Effect, int32 Risk, int32 Reward, int32 Instability, int32 DrawWeight)
	{
		FPortalTypeRow_AF Row;
		Row.Type = Which;
		Row.Name = Name;
		Row.Effect = Effect;
		Row.Risk = Risk;
		Row.Reward = Reward;
		Row.Instability = Instability;
		Row.DrawWeight = DrawWeight;
		return Row;
	};
	Types = {
		Type(EPortalType_AF::Normal, NSLOCTEXT("Afterform", "PortalNormal", "Combat"), FText::GetEmpty(), 1, 1, 0, 3),
		Type(EPortalType_AF::Elite, NSLOCTEXT("Afterform", "PortalElite", "Elite"),
			NSLOCTEXT("Afterform", "PortalEffectElite", "Enemies: health x1.5, blows +25%; richer artifacts"), 3, 3, 5, 2),
		Type(EPortalType_AF::Merchant, NSLOCTEXT("Afterform", "PortalMerchant", "Merchant"),
			NSLOCTEXT("Afterform", "PortalEffectMerchant", "Shop: prices -30%, a fourth artifact"), 1, 2, 0, 1),
		Type(EPortalType_AF::Treasure, NSLOCTEXT("Afterform", "PortalTreasure", "Treasure"),
			NSLOCTEXT("Afterform", "PortalEffectTreasure", "Echoes x1.5, one more artifact to choose"), 2, 4, 5, 1),
		Type(EPortalType_AF::Event, NSLOCTEXT("Afterform", "PortalEvent", "Event"),
			NSLOCTEXT("Afterform", "PortalEffectEvent", "A fallen obelisk: raise it for a gift"), 2, 3, 5, 1),
		Type(EPortalType_AF::Cursed, NSLOCTEXT("Afterform", "PortalCursed", "Cursed"),
			NSLOCTEXT("Afterform", "PortalEffectCursed", "Blood Debt: blows +20%, healing halved; rich reward"), 4, 4, 10, 1),
		// No longer generated (2026-11-08); kept for old data.
		Type(EPortalType_AF::Broken, NSLOCTEXT("Afterform", "PortalBroken", "Broken"), FText::GetEmpty(), 3, 3, 10, 0),
		// Drawn by the Instability of the route, not by weight.
		Type(EPortalType_AF::Unstable, NSLOCTEXT("Afterform", "PortalUnstable", "Unstable"),
			NSLOCTEXT("Afterform", "PortalEffectUnstable", "A rule of Nar-Kael holds the whole dimension"), 3, 3, 15, 0),
	};
	for (FPortalTypeRow_AF& Row : Types)
	{
		// What each type changes in its dimension (owner, 2026-11-08: portals with meaning).
		if (Row.Type == EPortalType_AF::Elite)
		{
			Row.EnemyHealthScale = 1.5f;
		}
		else if (Row.Type == EPortalType_AF::Merchant)
		{
			Row.PriceScale = 0.7f;
			Row.ExtraShelves = 1;
		}
		else if (Row.Type == EPortalType_AF::Treasure)
		{
			Row.EchoesScale = 1.5f;
			Row.ExtraChoices = 1;
		}
	}
}

const FDimensionRow_AF* UDimensionData_AF::FindDimension(int32 Index) const
{
	return Dimensions.FindByPredicate([Index](const FDimensionRow_AF& Row) { return Row.Index == Index; });
}

TArray<int32> UDimensionData_AF::GetDrawn() const
{
	TArray<int32> Drawn;
	for (const FDimensionRow_AF& Row : Dimensions)
	{
		if (Row.bInDraw)
		{
			Drawn.AddUnique(Row.Index);
		}
	}
	return Drawn;
}

TArray<int32> UDimensionData_AF::GetDrawnOf(EPortalWorld_AF World) const
{
	TArray<int32> Drawn;
	for (const FDimensionRow_AF& Row : Dimensions)
	{
		if (Row.bInDraw && Row.World == World)
		{
			Drawn.AddUnique(Row.Index);
		}
	}
	return Drawn;
}

const FPortalTypeRow_AF& UDimensionData_AF::FindType(EPortalType_AF Type) const
{
	static const FPortalTypeRow_AF Plain;
	const FPortalTypeRow_AF* Found = Types.FindByPredicate([Type](const FPortalTypeRow_AF& Row) { return Row.Type == Type; });
	return Found ? *Found : Plain;
}

FText UDimensionData_AF::GetWorldName(EPortalWorld_AF World) const
{
	const FPortalWorldRow_AF* Found = Worlds.FindByPredicate([World](const FPortalWorldRow_AF& Row) { return Row.World == World; });
	return Found ? Found->Name : FText::GetEmpty();
}
