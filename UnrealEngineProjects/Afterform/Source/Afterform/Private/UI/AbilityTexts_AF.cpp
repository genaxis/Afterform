#include "UI/AbilityTexts_AF.h"

namespace AbilityTexts_AF
{
	/** One description: the ability class name without the U prefix, and the text. */
	struct FEntry
	{
		const TCHAR* ClassName;
		FText Text;
	};

	/** Every description, built once; the texts follow the language by themselves (FText). */
	static const TArray<FEntry>& GetEntries()
	{
		static const TArray<FEntry> Entries = {
#include "AbilityTexts_AF.inl"
		};
		return Entries;
	}

	FText Find(const UClass* AbilityClass)
	{
		for (const UClass* Class = AbilityClass; Class; Class = Class->GetSuperClass())
		{
			const FString Name = Class->GetName();
			for (const FEntry& Entry : GetEntries())
			{
				if (Name == Entry.ClassName)
				{
					return Entry.Text;
				}
			}
		}
		return FText::GetEmpty();
	}
}
