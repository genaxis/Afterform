#pragma once

#include "CoreMinimal.h"

class UEconomyData_AF;
class UHeroData_AF;

/**
 * The Data layer of the game (owner's architecture rules of 2026-11-14: Data, Game Logic, View, Input, UI, Save/Load, Utils).
 * Content is never written into code: every kind of content has a config structure of its own, kept in assets under
 * /Game/Afterform/Data, and the other layers ask for it here. A new kind of content gets its structure in Public/Data
 * (or in the data of the hero or enemy it belongs to), its assets from a script of Utilities, and its getter in this file.
 */
namespace GameData_AF
{
	/** Every hero of the game: the hero data assets of /Game/Afterform/Data/Heroes, ordered by their codes (HERO_001...). */
	AFTERFORM_API TArray<const UHeroData_AF*> GetHeroes();

	/** The data of a hero by its English name (Hans, Gwil...); null when no hero has it. */
	AFTERFORM_API const UHeroData_AF* FindHero(const FString& EnglishName);

	/** The numbers of the reward economy (never null: the values of the class stand in until the asset is made). */
	AFTERFORM_API const UEconomyData_AF* GetEconomy();
}
