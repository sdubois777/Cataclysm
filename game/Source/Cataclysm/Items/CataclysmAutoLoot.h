// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmLootFilter.h"

class UAbilitySystemComponent;
class UWorld;
struct FCataclysmItem;

/** What Auto-Loot has taken while its line stands on the screen: how many pieces, and what came of them. */
struct FCataclysmAutoLootTally
{
	int32 Sold = 0;
	int64 Gold = 0;
	int32 Dismantled = 0;

	/** Everything the dismantled pieces gave, added up, as one drawn dismantle. */
	FCataclysmForgeDismantle Given;

	/** How many enchantments they taught. */
	int32 Enchantments = 0;

	void Add(const FCataclysmAutoLootTally& More);
	int32 Pieces() const { return Sold + Dismantled; }

	/** "Auto-Loot sold 3 hidden items for 120 gold", "Auto-Loot dismantled 2 hidden items: 1 Schematic Fragment, 1
	 *  enchantment learned", both when both happened, or nothing. */
	FString Text() const;
};

/**
 * AUTO-LOOT, the empire tree's keystone. Issue #2846; built on 2026-12-30 after the owner's words of 2026-12-27: "Auto loot
 * doesn't let you pick between dismantle or gold? Does it work?" The player picks one of two:
 *
 *   Auto-Seller   a piece that the loot filter hides is sold as it drops, for 25% of what the merchant pays
 *   Auto-Shatter  it is dismantled as it drops: what the forge's dismantle gives and teaches, at the KILL's magic find
 *
 * ONE OF THESE STANDS FOR ONE LOT OF DROPS: `UCataclysmDropSpawner::SpawnDropsFor` and `SpawnTheHoardFor`, and a Corrupted
 * Stalker's `DropWhatItWore`, make one before their loop and offer it each piece of gear before the piece reaches the floor.
 * What it took is handed over when it goes out of scope: the materials into the bag, one line in the play log, and ONE SAVE of
 * the character for the lot, however many pieces it was, with one of the account when its gold or learning changed.
 *
 * AN INFESTED PIECE IS NEVER OFFERED (ruled 2026-12-30): taking one is the player's own choice of risk.
 *
 * ONLY GEAR, AND ONLY WHAT DROPS. A hidden material or gem already is what a dismantle gives, and it has no selling price.
 * What the player puts down and what a saved floor lays out again go by `PutOnTheFloor` or are asked for while the floor is
 * built, and neither is taken.
 *
 * WITH NEITHER OPTION CHOSEN IT TAKES NOTHING.
 */
class CATACLYSM_API FCataclysmAutoLoot
{
public:
	/** For how many seconds after the last piece the screen says what was taken. */
	static constexpr float LineSeconds = 5.0f;

	/** `InMagicFind` is the magic find the lot was rolled with: the player's and the creature's together. */
	FCataclysmAutoLoot(UWorld* InWorld, float InMagicFind);
	~FCataclysmAutoLoot();
	FCataclysmAutoLoot(const FCataclysmAutoLoot&) = delete;
	FCataclysmAutoLoot& operator=(const FCataclysmAutoLoot&) = delete;

	/** Whether this piece was sold or dismantled, and so must not be put on the floor. */
	bool Takes(const FCataclysmItem& Item);

	/** What this share of a piece's selling price comes to: rounded to a whole coin, and never less than one. */
	static int64 GoldFor(int64 SellingPrice, float Share);

	/** What Auto-Loot took in the last few seconds, for the line above the skill bar, or nothing. */
	static FString DisplayLine(const UAbilitySystemComponent* Holder);

private:
	/** The tree, the filter and what is worn, read when the first piece of the lot is offered: most kills drop none. */
	void Read();
	bool Sells(const FCataclysmItem& Item);
	bool Dismantles(const FCataclysmItem& Item);
	void HandOver();

	UWorld* World = nullptr;
	float MagicFind = 0.0f;
	bool bRead = false;
	float SoldShare = 0.0f;
	bool bDismantles = false;
	FCataclysmLootFilter Filter;
	FCataclysmLootContext Context;
	FCataclysmAutoLootTally Taken;
	bool bAccountChanged = false;
};
