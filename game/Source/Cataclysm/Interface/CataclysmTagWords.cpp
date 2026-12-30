// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmTagWords.h"

#include "GameplayTagContainer.h"

/** A NAMED NAMESPACE, for the unity build. */
namespace CataclysmTagWordTable
{
	struct FEntry
	{
		const TCHAR* Tag;
		const TCHAR* Word;
	};

	/** EVERY TAG WITH A WORD, IN THE ORDER A TOOLTIP SHOWS THEM: damage type, slot, how it strikes, what it leaves. */
	const FEntry Entries[] = {
		{TEXT("Element.Demonic"), TEXT("Demonic")},
		{TEXT("Element.Death"), TEXT("Death")},
		{TEXT("Element.War"), TEXT("War")},
		{TEXT("Element.Void"), TEXT("Void")},
		{TEXT("Element.Chaos"), TEXT("Chaos")},
		{TEXT("Element.Famine"), TEXT("Famine")},
		{TEXT("Element.Celestial"), TEXT("Celestial")},
		{TEXT("Element.Pestilence"), TEXT("Pestilence")},
		{TEXT("Slot.Basic"), TEXT("Basic attack")},
		{TEXT("Slot.Heavy"), TEXT("Heavy")},
		{TEXT("Slot.Special"), TEXT("Special")},
		{TEXT("Slot.Support"), TEXT("Support")},
		{TEXT("Slot.Ultimate"), TEXT("Ultimate")},
		{TEXT("Slot.Movement"), TEXT("Movement")},
		{TEXT("Slot.Aura"), TEXT("Aura")},
		{TEXT("Type.Melee"), TEXT("Melee")},
		{TEXT("Type.Ranged"), TEXT("Ranged")},
		{TEXT("Type.Strike"), TEXT("Strike")},
		{TEXT("Type.Spell"), TEXT("Spell")},
		{TEXT("Type.Projectile"), TEXT("Projectile")},
		{TEXT("Type.AOE.PointBlank"), TEXT("Area")},
		{TEXT("Type.AOE.Persistent"), TEXT("Lasting area")},
		{TEXT("Type.AOE.Aura"), TEXT("Aura")},
		{TEXT("Type.Channel"), TEXT("Channelled")},
		{TEXT("Type.Summon"), TEXT("Summon")},
		{TEXT("Keyword.Summon"), TEXT("Summon")},
		{TEXT("Type.Minion"), TEXT("Minion")},
		{TEXT("Type.Deployable"), TEXT("Deployable")},
		{TEXT("Type.Gadget"), TEXT("Gadget")},
		{TEXT("Type.Trap"), TEXT("Trap")},
		{TEXT("Type.Buff"), TEXT("Buff")},
		{TEXT("Type.Debuff"), TEXT("Debuff")},
		{TEXT("Type.Heal"), TEXT("Healing")},
		{TEXT("Keyword.CC"), TEXT("Crowd control")},
		{TEXT("Keyword.Stagger"), TEXT("Stagger")},
		{TEXT("Keyword.Charge"), TEXT("Charge")},
		{TEXT("Keyword.Consume"), TEXT("Consume")},
		{TEXT("Keyword.Shield"), TEXT("Energy shield")},
		{TEXT("Keyword.Leech"), TEXT("Leech")},
		{TEXT("Keyword.DoT.Generic"), TEXT("Damage over time")},
		{TEXT("Keyword.DoT.Burn"), TEXT("Burn")},
		{TEXT("Keyword.DoT.Bleed"), TEXT("Bleed")},
		{TEXT("Keyword.DoT.Poison"), TEXT("Poison")},
		{TEXT("Keyword.DoT.Necrosis"), TEXT("Necrosis")},
		{TEXT("Keyword.DoT.VoidSplinter"), TEXT("Void Splinter")},
		{TEXT("Keyword.DoT.Disease"), TEXT("Disease")},
	};

	/** What every damage over time tag also says, once and before its own word. */
	const TCHAR* const DamageOverTimePrefix = TEXT("Keyword.DoT.");
	const TCHAR* const DamageOverTimeWord = TEXT("Damage over time");
}

TArray<FString> FCataclysmTagWords::WordsFor(const FString& Tags)
{
	TArray<FString> Held;
	Tags.ParseIntoArray(Held, TEXT(","), /*InCullEmpty=*/true);
	for (FString& Each : Held)
	{
		Each.TrimStartAndEndInline();
	}
	TArray<FString> Words;
	for (const CataclysmTagWordTable::FEntry& Entry : CataclysmTagWordTable::Entries)
	{
		// `FString`'S OWN COMPARISON, which ignores case, as a gameplay tag's does.
		if (!Held.Contains(Entry.Tag))
		{
			continue;
		}
		if (FCString::Strnicmp(Entry.Tag, CataclysmTagWordTable::DamageOverTimePrefix,
							   FCString::Strlen(CataclysmTagWordTable::DamageOverTimePrefix)) == 0)
		{
			Words.AddUnique(CataclysmTagWordTable::DamageOverTimeWord);
		}
		Words.AddUnique(Entry.Word);
	}
	return Words;
}

TArray<FString> FCataclysmTagWords::WordsFor(const FGameplayTagContainer& Tags)
{
	return WordsFor(Tags.ToStringSimple());
}

FString FCataclysmTagWords::LineFor(const FGameplayTagContainer& Tags)
{
	const TArray<FString> Words = WordsFor(Tags);
	return Words.IsEmpty() ? FString() : TEXT("Tags: ") + FString::Join(Words, TEXT(", "));
}
