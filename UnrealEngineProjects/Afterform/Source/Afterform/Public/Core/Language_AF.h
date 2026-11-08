#pragma once

#include "CoreMinimal.h"

/** The language of the game (GDD 21.28): the menu and the console command Afterform.Language switch it. */
namespace Language_AF
{
	/** Switches the game's texts to a culture the game has (en, ru); a built game remembers it for the next start. */
	AFTERFORM_API void SetLanguage(const FString& Culture);

	/** The culture the game's texts use now: en or ru. */
	AFTERFORM_API FString GetLanguage();

	/** The next language of the list after the current one (the menu's arrows). */
	AFTERFORM_API FString GetNextLanguage(int32 Step);

	/** The name of a language in that language itself, as a player looks for it: English, Русский. */
	AFTERFORM_API FText GetLanguageName(const FString& Culture);
}
