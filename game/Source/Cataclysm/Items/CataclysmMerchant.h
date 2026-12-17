// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Items/CataclysmItem.h"
#include "CataclysmMerchant.generated.h"

class ACataclysmPlayerCharacter;

/**
 * The merchant at the capital: what a carried piece of gear sells for, and selling it. Issue #48, slice S1, which the
 * Auto-Loot keystone's Auto-Seller then applies (#2846, slice LF3).
 *
 * THE PRICE, THE OWNER'S RULING OF 2026-12-17 (docs/DECISIONS.md): 100 gold for each tier of each affix, 500 for each
 * enchantment and 200 for each upgrade level, the same at every difficulty tier. It replaced the rulings of 2026-11-22
 * that priced a piece by its rarity in the tier's gold piles (the owner's O1 and the coordinating session's N1 and N2),
 * after the owner found "5 gold here and there isn't even worth picking them up".
 *
 * THE RULINGS OF 2026-11-22 THAT STAND (`.claude/windows/plan_selling_and_dismantling.md`, sections 5 and 6):
 *   - the owner's O2, "No days (Recommended)": selling costs no day, a departure from #48's "Every service costs time";
 *   - the owner's O5, "Screen from the empire map (Recommended)": the Merchant screen opens from a button beside the
 *     Forge's.
 *
 * ONLY A CARRIED PIECE IS SOLD. A worn piece is never offered and cannot be named: `Sell` takes a cell of the bag. A
 * material, a gem or an empty cell is refused.
 *
 * THE BAG IS READ THROUGH THE INVENTORY COMPONENT'S OWN FUNCTIONS (`ItemAt`, `RemoveItemAt`, `SlotCount`), never its
 * slot array, so the inventory tabs being planned (#2849) have one place to change.
 */
UCLASS()
class CATACLYSM_API UCataclysmMerchant : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** The gold each tier of each affix adds: a tier 7 affix adds 700. The owner's ruling of 2026-12-17. */
	static constexpr int64 GoldPerAffixTier = 100;

	/** The gold each enchantment adds, whatever kind it is. The owner's ruling of 2026-12-17. */
	static constexpr int64 GoldPerEnchantment = 500;

	/** The gold each upgrade level adds: +10 adds 2,000. The owner's ruling of 2026-12-17. */
	static constexpr int64 GoldPerGearLevel = 200;

	/** The sentences the merchant says. */
	static const TCHAR* WalkRefusal;
	static const TCHAR* NoItemRefusal;
	static const TCHAR* NoBalanceRefusal;
	static const TCHAR* NoCharacterRefusal;

	/**
	 * What a piece sells for: `GoldPerAffixTier` times the tiers of its affixes added together, plus
	 * `GoldPerEnchantment` for each enchantment and `GoldPerGearLevel` for each upgrade level. At least 1 gold, so a
	 * piece with no affix, no enchantment and +0 sells for 1. THE SAME AT EVERY DIFFICULTY TIER, by the ruling.
	 *
	 * 0, so that a sale of it is refused, only for a piece the game does not make: more affixes or enchantments than a
	 * piece has places for (`UCataclysmItemValues::AffixSlotsPerPiece`, `EnchantmentSlotsPerPiece`).
	 */
	static int64 SellValueOf(const FCataclysmItem& Item);

	/** The cells of the bag that hold a piece of gear, in order, read with `ItemAt`. Empty with no character. */
	static TArray<int32> CarriedPiecesOf(const ACataclysmPlayerCharacter* Character);

	/**
	 * Why selling is refused now, or empty when it is not: no character playing, or a walk under way ("The merchant
	 * trades in the capital, not during a walk."), the forge's rule (`UCataclysmForgeCraft::WalkRefusal`).
	 */
	static FString RefusalNow(const UObject* WorldContext);

	/**
	 * Sells the piece in a cell of the bag. The gold is banked FIRST, and only then is the piece taken, so nothing
	 * destroys a piece that was not paid for; if the piece could not be taken after the gold was banked, the gold is
	 * taken back. Says the PLAY LOOP line `FCataclysmPlayLoopLog::SoldLine` and raises the save triggers: the account
	 * record's when the gold went there, and the inventory's (which `RemoveItemAt` raises) for the bag.
	 *
	 * NO DEBT IS REPAID FROM A SALE, a judgement: Global Credit's "Debt repaid from next gold drops" names drops, and a
	 * sale is not one. The sale's gold goes into the balance as it is.
	 *
	 * @param OutGold     what the sale paid, 0 when refused
	 * @param OutMessage  the sentence the screen shows: what was sold, or why not
	 * @return whether the piece was sold
	 */
	static bool Sell(const UObject* WorldContext, int32 CarriedSlot, int64& OutGold, FString& OutMessage);
};
