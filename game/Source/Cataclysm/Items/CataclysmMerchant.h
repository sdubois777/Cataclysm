// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Templates/Function.h"
#include "Items/CataclysmItem.h"
#include "CataclysmMerchant.generated.h"

class ACataclysmPlayerCharacter;
class ACataclysmPlayerState;
class UCataclysmInventoryComponent;

/**
 * One piece of the merchant's stock: an ordinary rolled item, sold with its rarity and contents unknown until it is
 * bought. Crafting slice 5, the owner's approval of 2026-12-17 (`docs/DECISIONS.md`). Kept in the character record.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmMerchantStockPiece
{
	GENERATED_BODY()

	/** The piece, rolled as a drop when the stock was rolled. Shown in full only once it is bought. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Merchant")
	FCataclysmItem Item;

	/** Whether it has been bought. A bought piece stays listed, greyed, until the next restock. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Merchant")
	bool bBought = false;
};

/**
 * One recent sale the merchant can sell back: the piece as it was sold and the gold it sold for. Crafting slice 5,
 * the owner's "add a buy back tab as well in case of accidental sales" (2026-12-17). Kept in the character record.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmMerchantSale
{
	GENERATED_BODY()

	/** The piece, exactly as it left the bag. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Merchant")
	FCataclysmItem Item;

	/** What the merchant paid for it, and so what buying it back costs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Merchant")
	int64 Price = 0;
};

/**
 * The merchant at the capital: what a carried piece of gear sells for, and selling it. Issue #48, slice S1. The Auto-Loot
 * keystone's Auto-Seller pays 25% of the same price for a drop the loot filter hides (#2846, `FCataclysmAutoLoot`).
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
 * THE BAG IS READ THROUGH THE INVENTORY COMPONENT'S OWN FUNCTIONS (`ItemAt`, `RemoveItemAt`), never its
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

	/**
	 * What selling `Item` pays the character playing: `SellValueOf` after its `gold_gain`
	 * (`ACataclysmPlayerState::GoldAfterGain`), so 0 while it wears "You gain no gold"; `SellValueOf` itself when no
	 * character is playing. What the Sell tab shows. Drawbacks slice 2, 2026-12-18.
	 */
	static int64 SalePayOf(const UObject* WorldContext, const FCataclysmItem& Item);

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

	// -----------------------------------------------------------------------------------------------------------------
	// Buying and buying back. Crafting slice 5, approved by the owner on 2026-12-17 (`docs/DECISIONS.md`).
	// -----------------------------------------------------------------------------------------------------------------

	/** How many recent sales can be bought back. The 13th sale removes the oldest. Diablo III and IV keep 12. */
	static constexpr int32 BuyBackKept = 12;

	/** How many weapons the stock holds, each of a different weapon type. One piece is stocked for every other slot. */
	static constexpr int32 WeaponsInStock = 4;

	/** The highest difficulty tier, and so the highest tier the stock rolls at. */
	static constexpr int32 HighestStockTier = 8;

	/** The base table's slot for weapons, `game/Data/ItemBases.csv`. */
	static const TCHAR* WeaponSlot;

	/** More sentences the merchant says. */
	static const TCHAR* NothingForSaleRefusal;
	static const TCHAR* BoughtAlreadyRefusal;
	static const TCHAR* NoGoldToPayRefusal;
	static const TCHAR* NoSaleRefusal;

	/**
	 * The tier the stock rolls at after a walk at `WalkTier` ends: one above it, at most 8, at least 1. The owner's
	 * ruling of 2026-12-17. The first stock a character ever has uses the same rule on its difficulty tier.
	 */
	static int32 StockTierAfter(int32 WalkTier);

	/**
	 * What every piece of a stock rolled at `Tier` costs: three times the mean sell value of a drop at that tier,
	 * rounded to 50 (the mean is `docs/DECISIONS.md`'s merchant table, "Mean, no magic find"). 650 at tier 1 to 1,750
	 * at tier 8. A tier outside 1 to 8 is read as the nearer end.
	 */
	static int64 BuyPriceAt(int32 Tier);

	/**
	 * Rolls a stock at `Tier`: one piece for each slot of the item base table but weapons, in the slots' sorted order,
	 * then `WeaponsInStock` weapons of different weapon types. Each is `UCataclysmDropRoll::RollItem` at `Tier` with no
	 * magic find and nothing else added, as an ordinary drop is rolled. None is bought.
	 *
	 * THE SAME TIER AND THE SAME STREAM GIVE THE SAME STOCK while the item tables are unchanged, so a stock is
	 * reproduced from the tier and seed the character record keeps (`MerchantStockTier`, `MerchantStockSeed`):
	 * `RollStock(Tier, FRandomStream(Seed), Out)`.
	 *
	 * @return false, with `Out` empty, when a table is missing or a piece could not be rolled
	 */
	static bool RollStock(int32 Tier, FRandomStream& Stream, TArray<FCataclysmMerchantStockPiece>& Out);

	/**
	 * Replaces the character's stock with one rolled at `StockTierAfter(WalkTier)` from a stream seeded with `Seed`,
	 * and keeps the seed with it, so the stock can be rolled again for a test or a reported bug. Called when a walk
	 * ends, won or lost (`ACataclysmDungeonGameMode::ReturnToTheCapital`), before the trip writes the records. Logs the
	 * tier and the seed. A failed roll keeps the old stock and its seed.
	 *
	 * @return whether a new stock was rolled
	 */
	static bool Restock(ACataclysmPlayerState& State, int32 WalkTier, int32 Seed);

	/**
	 * Rolls a first stock when the character has never had one (its stock tier is 0): at `StockTierAfter` its
	 * difficulty tier, so a new character's first stock is tier 2. The coordinating session's ruling of 2026-12-17. A
	 * character whose record was written before the merchant had stock is treated the same.
	 *
	 * @return whether a stock was rolled now
	 */
	static bool EnsureStock(ACataclysmPlayerState& State, int32 Seed);

	/** The same, for the character playing in `WorldContext`, with a seed from the clock, and the record written. */
	static bool EnsureStockFor(const UObject* WorldContext);

	/**
	 * `Restock` for the character playing in `WorldContext`, with a seed from the clock. Said by
	 * `ACataclysmDungeonGameMode::ReturnToTheCapital`, which every walk's end reaches, with the walk's difficulty tier.
	 * It writes nothing itself: the trip to the capital writes the character record next.
	 */
	static bool RestockAfterAWalk(const UObject* WorldContext, int32 WalkTier);

	/**
	 * Empties the character's buy back list: a sale can be bought back "until your next walk begins". Said by
	 * `ACataclysmDungeonGameMode::EnterThePendingWalkIfReady` before the walk is entered and its record written.
	 * Nothing for a null state.
	 */
	static void ForgetSalesAtAWalksStart(ACataclysmPlayerState* State);

	/**
	 * Buys the stock piece at `StockIndex`. Every refusal is checked before any gold moves: a walk under way, nothing
	 * there, bought already, a full bag, too little gold. Then the gold is paid, and only then is the piece put in the
	 * bag; if the bag refuses it, the gold is given back. The piece is marked bought.
	 *
	 * @param OutGold     what was paid, 0 when refused
	 * @param OutMessage  what was bought, or why not
	 */
	static bool Buy(const UObject* WorldContext, int32 StockIndex, int64& OutGold, FString& OutMessage);

	/**
	 * Buys back the sale at `SaleIndex` (0 is the newest) for the gold it sold for. The same refusals and order as
	 * `Buy`. The sale leaves the list.
	 */
	static bool BuyBack(const UObject* WorldContext, int32 SaleIndex, int64& OutGold, FString& OutMessage);

	/** Puts a sale at the front of the character's buy back list, and drops the oldest beyond `BuyBackKept`. */
	static void RememberSale(ACataclysmPlayerState& State, const FCataclysmItem& Item, int64 Price);

	/** "No room in the bag for Greatsword.", or that what lies beside `Bag` is put away first. */
	static FString NoRoomRefusal(const FCataclysmItem& Item, const UCataclysmInventoryComponent* Bag = nullptr);

private:
	/** The player state of the character playing in `WorldContext`, or null. */
	static ACataclysmPlayerState* StateIn(const UObject* WorldContext);

	/** The refusals `Buy` and `BuyBack` share, after `RefusalNow`: no room for `Item`, or less gold held than `Price`. */
	static FString PaymentRefusal(const UObject* WorldContext, int64 Price, const FCataclysmItem& Item);

	/**
	 * Pays `Price`, then calls `Commit`, then puts `Item` in the bag; if the bag refuses it, calls `Undo` and gives the
	 * gold back. `Commit` runs BEFORE the bag changes because the bag's `InventoryChanged` gathers the character record
	 * at once: what `Commit` marks (a piece bought, a sale gone) is then in the record written with the piece.
	 */
	static bool PayAndCarry(const UObject* WorldContext, const FCataclysmItem& Item, int64 Price,
							TFunctionRef<void()> Commit, TFunctionRef<void()> Undo, FString& OutMessage);
};
