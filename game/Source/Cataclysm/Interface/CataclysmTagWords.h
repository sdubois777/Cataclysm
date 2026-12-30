// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

struct FGameplayTagContainer;

/**
 * THE WORDS A PLAYER READS FOR A SKILL'S TAGS: "Demonic, Heavy, Melee, Area, Damage over time, Burn". The last line of
 * every skill tooltip, and what the Enchanter's search finds an enchantment by.
 *
 * The owner, 2026-12-27: "We need to add the tags to the bottom of skill tooltips".
 *
 * THE DAMAGE TYPE, THE SLOT, THE TYPE AND THE KEYWORDS HAVE A WORD, because affixes, enchantments and tree nodes name
 * skills by those. A weapon has none here, since the tooltip names the weapon already; nor has a `Stat.`, `Trigger.` or
 * `Cooldown.` tag, or a keyword that starts with "No", which tell the code how to work a skill out.
 * `tools/tests/test_every_skill_tag_has_a_word.py` fails when a skill carries a tag of the first four kinds with no word.
 */
class CATACLYSM_API FCataclysmTagWords
{
public:
	/** The words for tags written as a table's cell writes them, "Type.Melee, Slot.Heavy", in the order shown, each once. */
	static TArray<FString> WordsFor(const FString& Tags);

	/** The same for a skill's own tags. */
	static TArray<FString> WordsFor(const FGameplayTagContainer& Tags);

	/** The tooltip's line, "Tags: Demonic, Heavy, Melee"; empty for a skill with no tag that has a word. */
	static FString LineFor(const FGameplayTagContainer& Tags);
};
