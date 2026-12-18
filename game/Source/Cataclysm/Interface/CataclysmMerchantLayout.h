// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Interface/CataclysmForgeLayout.h"
#include "Items/CataclysmMerchant.h"
#include "CataclysmMerchantLayout.generated.h"

/** The merchant screen's three tabs, in the order they are shown (`6_merchant.png`, `_buy`, `_buyback`). Slice 5. */
enum class ECataclysmMerchantTab : uint8
{
	Sell,
	Buy,
	BuyBack,
};

/** One row of the merchant's preview, the mocks' `.preview`: a grey key in a fixed column and its value. */
struct FCataclysmMerchantPreviewRow
{
	FString Key;
	FString Value;
};

/**
 * EVERY WORD THE MERCHANT'S SCREEN SHOWS, from the rules' own functions (`UCataclysmMerchant`). Crafting slice 5, the
 * owner's approval of 2026-12-17 of the three mocks `6_merchant.png`, `6_merchant_buy.png` and `6_merchant_buyback.png`
 * (`docs/DECISIONS.md`). Pure functions a test calls without a world; `UCataclysmMerchantWidget` puts their words on
 * the generated `WBP_Merchant`.
 *
 * WHERE THE WORDS DIFFER FROM THE MOCKS, each because the mock's example cannot be literally true of the game:
 *   - a stock piece is named by its base ("Greatsword"), not by an invented name ("Visage"): a base is what the game has;
 *   - a shield is a "One-handed weapon": the base table has no off-hand slot;
 *   - Buy's first line says "one above tier N", not "one above the walk that ended, tier N": a character's first stock
 *     is one above its difficulty tier, with no walk ended;
 *   - the Buy back hint ends "to buy it back", where the mock's ends "to buy back it".
 */
UCLASS()
class CATACLYSM_API UCataclysmMerchantLayout : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** The screen's title, "Merchant". */
	static const TCHAR* Title;

	/** The tabs, in order, and each one's name and button. */
	static TArray<ECataclysmMerchantTab> Tabs();
	static FString TabName(ECataclysmMerchantTab Tab);
	static FName TabButtonNameFor(ECataclysmMerchantTab Tab);
	static bool TabForButton(FName ButtonName, ECataclysmMerchantTab& OutTab);

	/** A listed piece's button, "MerchantPiece_3", by its place in the tab's list, and back; INDEX_NONE for another. */
	static FName PieceButtonNameFor(int32 Index);
	static int32 PieceIndexForButton(FName ButtonName);

	/** The list's heading: "CARRIED GEAR", "FOR SALE \u00B7 TIER 3 STOCK", "SOLD SINCE YOUR LAST WALK \u00B7 3 OF 12". */
	static FString ListHeading(ECataclysmMerchantTab Tab, int32 StockTier, int32 SalesKept);

	/** The grey note under the list (`.quiet`). */
	static FString ListNote(ECataclysmMerchantTab Tab);

	/** The grey note under the right-hand column's lines (`.quiet`). */
	static FString ColumnNote(ECataclysmMerchantTab Tab);

	/** "1,200 gold". */
	static FString GoldText(int64 Gold);

	/** What a sale that pays nothing says it pays: "0 gold (you gain no gold)". Drawbacks slice 2, ruled 2026-12-18. */
	static const TCHAR* NoGoldGainedText;

	/** What a sale pays, in words: `GoldText`, or `NoGoldGainedText` for 0. */
	static FString SalePaidText(int64 Paid);

	/**
	 * A carried piece in the Sell list: its name in its rarity's colour, "Ring +0 \u00B7 ", and what it sells for.
	 * `Paid`, when given (`UCataclysmMerchant::SalePayOf`), is what the sale pays the character, shown in place of the
	 * value when the two differ.
	 */
	static FCataclysmForgeEntry SellEntryFor(const FCataclysmItem& Item, int32 Index, int64 Paid = -1);

	/**
	 * A stock piece in the Buy list: its base's name in the unknown colour, "Two-handed weapon \u00B7 " and the price; or,
	 * once bought, "Ring \u00B7 bought" with no price, greyed. Nothing of the rolled piece but its base shows.
	 */
	static FCataclysmForgeEntry StockEntryFor(const FCataclysmMerchantStockPiece& Piece, int32 Index, int64 Price);

	/** A sale in the Buy back list: as the Sell list shows a piece, at the price it sold for. */
	static FCataclysmForgeEntry SaleEntryFor(const FCataclysmMerchantSale& Sale, int32 Index);

	/** The base's own name, "Greatsword", from the item base table; the base's row name for a base the table lacks. */
	static FString BaseNameOf(const FCataclysmItem& Item);

	/** The slot in words: "Ring", "Head", "Two-handed weapon", "One-handed weapon". */
	static FString SlotWordsOf(const FCataclysmItem& Item);

	/**
	 * The card for a carried piece or a sale: the forge's card (`UCataclysmForgeLayout::CardFor`), with the grey line
	 * the merchant's mocks draw, "Superb ring \u00B7 carried" or "\u00B7 sold".
	 */
	static FCataclysmCraftCard CardFor(const FCataclysmItem& Item, bool bSold);

	/**
	 * The card for a stock piece, which says only what the list says: "Greatsword +?", "Two-handed weapon \u00B7 rarity
	 * unknown", and under each heading "?" and "unknown until bought". The weapon heading only on a weapon.
	 */
	static FCataclysmCraftCard UnknownCardFor(const FCataclysmItem& Item);

	/**
	 * What a piece sells for, line by line, as `UCataclysmMerchant::SellValueOf` adds it: the heading, one line per affix
	 * that counts (the Rough Draft affix included), one per enchantment, the upgrade level, and the sum. `Paid`, when
	 * given and not the sum, adds "The sale pays" with what it pays (`SalePaidText`).
	 */
	static TArray<FCataclysmCraftLine> SellLinesFor(const FCataclysmItem& Item, int64 Paid = -1);

	/** How a stock piece was rolled, and the rarity chances at the stock's tier. */
	static TArray<FCataclysmCraftLine> BuyLinesFor(const FCataclysmItem& Item, int32 StockTier);

	/**
	 * The rarity chances of a drop at `Tier` with no magic find (`UCataclysmDropRoll::RarityDistribution`): one line per
	 * rarity from Everyday to Mythical, each name in its colour from the gear rarity table, then "Ascendant and above".
	 */
	static TArray<FCataclysmCraftLine> OddsLinesFor(int32 Tier);

	/** A chance as the mock writes it: one decimal place from 1%, two below it, "under 0.01%" below 0.005%. */
	static FString ChanceText(float Share);

	/** What buying a sale back costs and how long it is kept. */
	static TArray<FCataclysmCraftLine> BuyBackLinesFor(const FCataclysmItem& Item, int64 Price);

	/** The preview under the column: what the trade does, its gold, the gold after it and the days it costs. */
	static TArray<FCataclysmMerchantPreviewRow> PreviewFor(ECataclysmMerchantTab Tab, const FString& PieceName,
														   int64 Price, int64 GoldHeld);

	/** The grey line above the buttons: "A plain click only chooses a piece. Shift + click ... to sell it." */
	static FString HintText(ECataclysmMerchantTab Tab);

	/** The confirm button's words with a piece chosen: "Shift + click: Sell for 1,200 gold". */
	static FString ConfirmText(ECataclysmMerchantTab Tab, int64 Price);

	/** The confirm button's words with nothing chosen: "Choose a piece to sell". */
	static FString ConfirmIdleText(ECataclysmMerchantTab Tab);

	/** What a plain click on the confirm button says, and trades nothing: "Hold Shift and click to sell". */
	static FString HoldShiftText(ECataclysmMerchantTab Tab);

	/** The verb the tab's words use: "sell", "buy", "buy back". */
	static FString VerbFor(ECataclysmMerchantTab Tab);
};
