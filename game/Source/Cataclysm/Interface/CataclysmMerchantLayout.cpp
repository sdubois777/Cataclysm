// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmMerchantLayout.h"

#include "Data/CataclysmDataRows.h"
#include "Interface/CataclysmCraftingLook.h"
#include "Interface/CataclysmItemTooltip.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmGems.h"
#include "Items/CataclysmItem.h"

/** THE MOCKS' MIDDLE DOT AND MULTIPLICATION SIGN, written as escapes so the source stays ASCII. A named namespace: the
 *  module is a unity build. `tools/tests/test_the_crafting_font_ships_with_its_licence_and_covers_the_screen.py` reads
 *  the escapes and checks the font draws both. */
namespace CataclysmMerchantWords
{
	const TCHAR* const Dot = TEXT("\u00B7");
	const TCHAR* const Times = TEXT("\u00D7");
	const TCHAR* const PiecePrefix = TEXT("MerchantPiece_");
	const TCHAR* const TabPrefix = TEXT("MerchantTab_");

	const FCataclysmItemBaseRow* BaseRowOf(const FCataclysmItem& Item)
	{
		const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
		return (BaseTable != nullptr && !Item.Base.IsNone())
			? BaseTable->FindRow<FCataclysmItemBaseRow>(Item.Base, TEXT("merchant screen"), /*bWarnIfRowMissing*/ false)
			: nullptr;
	}

	/** "Ring +0 \u00B7 " for a piece shown with a price after it. */
	FString WhereWithLevel(const FCataclysmItem& Item)
	{
		const FString Slot = UCataclysmMerchantLayout::SlotWordsOf(Item);
		return Slot.IsEmpty() ? FString::Printf(TEXT("+%d %s "), Item.GearLevel, Dot)
							  : FString::Printf(TEXT("%s +%d %s "), *Slot, Item.GearLevel, Dot);
	}

	/** A carried or sold piece in a list, as the Sell and Buy back lists show it. */
	FCataclysmForgeEntry SoldPieceEntry(const FCataclysmItem& Item, int32 Index, int64 Price)
	{
		FCataclysmForgeEntry Entry;
		Entry.ButtonName = UCataclysmMerchantLayout::PieceButtonNameFor(Index);
		Entry.Name = UCataclysmForge::NameOf(Item, UCataclysmItemModifiers::LoadBaseTable(),
											 UCataclysmDropRoll::LoadAffixTable());
		Entry.Label = FString::Printf(TEXT("%s +%d"), *Entry.Name, Item.GearLevel);
		Entry.Where = WhereWithLevel(Item);
		Entry.Price = UCataclysmMerchantLayout::GoldText(Price);
		Entry.Colour = UCataclysmDropSpawner::ColourFor(UCataclysmDropRoll::LoadGearRarityTable(),
														CataclysmCraftPieces::RarityOf(Item));
		Entry.Base = Item.Base;
		return Entry;
	}

	FString Plural(int64 Count, const TCHAR* Singular)
	{
		return FString::Printf(TEXT("%lld %s%s"), Count, Singular, Count == 1 ? TEXT("") : TEXT("s"));
	}
}

const TCHAR* UCataclysmMerchantLayout::Title = TEXT("Merchant");

TArray<ECataclysmMerchantTab> UCataclysmMerchantLayout::Tabs()
{
	return {ECataclysmMerchantTab::Sell, ECataclysmMerchantTab::Buy, ECataclysmMerchantTab::BuyBack};
}

FString UCataclysmMerchantLayout::TabName(ECataclysmMerchantTab Tab)
{
	switch (Tab)
	{
	case ECataclysmMerchantTab::Buy:
		return TEXT("Buy");
	case ECataclysmMerchantTab::BuyBack:
		return TEXT("Buy back");
	case ECataclysmMerchantTab::Sell:
	default:
		return TEXT("Sell");
	}
}

FName UCataclysmMerchantLayout::TabButtonNameFor(ECataclysmMerchantTab Tab)
{
	return FName(*FString::Printf(TEXT("%s%d"), CataclysmMerchantWords::TabPrefix, static_cast<int32>(Tab)));
}

bool UCataclysmMerchantLayout::TabForButton(FName ButtonName, ECataclysmMerchantTab& OutTab)
{
	for (const ECataclysmMerchantTab Tab : Tabs())
	{
		if (TabButtonNameFor(Tab) == ButtonName)
		{
			OutTab = Tab;
			return true;
		}
	}
	return false;
}

FName UCataclysmMerchantLayout::PieceButtonNameFor(int32 Index)
{
	return FName(*FString::Printf(TEXT("%s%d"), CataclysmMerchantWords::PiecePrefix, Index));
}

int32 UCataclysmMerchantLayout::PieceIndexForButton(FName ButtonName)
{
	const FString Text = ButtonName.ToString();
	const FString Number = Text.RightChop(FCString::Strlen(CataclysmMerchantWords::PiecePrefix));
	return Text.StartsWith(CataclysmMerchantWords::PiecePrefix) && !Number.IsEmpty() && Number.IsNumeric()
		? FCString::Atoi(*Number)
		: INDEX_NONE;
}

FString UCataclysmMerchantLayout::ListHeading(ECataclysmMerchantTab Tab, int32 StockTier, int32 SalesKept)
{
	switch (Tab)
	{
	case ECataclysmMerchantTab::Buy:
		return FString::Printf(TEXT("FOR SALE %s TIER %d STOCK"), CataclysmMerchantWords::Dot, StockTier);
	case ECataclysmMerchantTab::BuyBack:
		return FString::Printf(TEXT("SOLD SINCE YOUR LAST WALK %s %d OF %d"), CataclysmMerchantWords::Dot, SalesKept,
							   UCataclysmMerchant::BuyBackKept);
	case ECataclysmMerchantTab::Sell:
	default:
		return TEXT("CARRIED GEAR");
	}
}

FString UCataclysmMerchantLayout::ListNote(ECataclysmMerchantTab Tab)
{
	switch (Tab)
	{
	case ECataclysmMerchantTab::Buy:
		return TEXT("New stock when your next walk ends, won or lost.");
	case ECataclysmMerchantTab::BuyBack:
		return FString::Printf(TEXT("The %d most recent sales are kept until your next walk begins. A %dth sale removes "
									"the oldest."),
							   UCataclysmMerchant::BuyBackKept, UCataclysmMerchant::BuyBackKept + 1);
	case ECataclysmMerchantTab::Sell:
	default:
		return TEXT("Only carried pieces are sold. Worn gear, materials and gems are not listed.");
	}
}

FString UCataclysmMerchantLayout::ColumnNote(ECataclysmMerchantTab Tab)
{
	switch (Tab)
	{
	case ECataclysmMerchantTab::Buy:
		return TEXT("Once bought, it sells back by the usual rule.");
	case ECataclysmMerchantTab::BuyBack:
		return TEXT("It comes back exactly as it was sold.");
	case ECataclysmMerchantTab::Sell:
	default:
		return TEXT("The same price at every difficulty tier.");
	}
}

FString UCataclysmMerchantLayout::GoldText(int64 Gold)
{
	return ACataclysmDroppedItem::GoldName(Gold);
}

const TCHAR* UCataclysmMerchantLayout::NoGoldGainedText = TEXT("0 gold (you gain no gold)");

FString UCataclysmMerchantLayout::SalePaidText(int64 Paid)
{
	return Paid > 0 ? GoldText(Paid) : FString(NoGoldGainedText);
}

FCataclysmForgeEntry UCataclysmMerchantLayout::SellEntryFor(const FCataclysmItem& Item, int32 Index, int64 Paid)
{
	const int64 Value = UCataclysmMerchant::SellValueOf(Item);
	FCataclysmForgeEntry Entry = CataclysmMerchantWords::SoldPieceEntry(Item, Index, Value);
	if (Paid >= 0 && Paid != Value)
	{
		Entry.Price = SalePaidText(Paid);
	}
	return Entry;
}

FCataclysmForgeEntry UCataclysmMerchantLayout::StockEntryFor(const FCataclysmMerchantStockPiece& Piece, int32 Index,
															  int64 Price)
{
	FCataclysmForgeEntry Entry;
	Entry.ButtonName = PieceButtonNameFor(Index);
	// THE BASE AND THE SLOT ONLY: the rarity and everything rolled are unknown until bought (the owner, 2026-12-17).
	Entry.Name = BaseNameOf(Piece.Item);
	Entry.Label = Entry.Name;
	Entry.Base = Piece.Item.Base;
	Entry.Colour = CataclysmCraftingLook::Material();
	const FString Slot = SlotWordsOf(Piece.Item);
	if (Piece.bBought)
	{
		Entry.Where = FString::Printf(TEXT("%s %s bought"), *Slot, CataclysmMerchantWords::Dot);
		Entry.bGone = true;
	}
	else
	{
		Entry.Where = FString::Printf(TEXT("%s %s "), *Slot, CataclysmMerchantWords::Dot);
		Entry.Price = GoldText(Price);
	}
	return Entry;
}

FCataclysmForgeEntry UCataclysmMerchantLayout::SaleEntryFor(const FCataclysmMerchantSale& Sale, int32 Index)
{
	return CataclysmMerchantWords::SoldPieceEntry(Sale.Item, Index, Sale.Price);
}

FString UCataclysmMerchantLayout::BaseNameOf(const FCataclysmItem& Item)
{
	const FCataclysmItemBaseRow* Row = CataclysmMerchantWords::BaseRowOf(Item);
	return Row != nullptr && !Row->BaseName.IsEmpty() ? Row->BaseName : Item.Base.ToString();
}

FString UCataclysmMerchantLayout::SlotWordsOf(const FCataclysmItem& Item)
{
	const FCataclysmItemBaseRow* Row = CataclysmMerchantWords::BaseRowOf(Item);
	if (Row == nullptr)
	{
		return FString();
	}
	if (Row->Slot == UCataclysmMerchant::WeaponSlot)
	{
		return Row->Hands == 2 ? TEXT("Two-handed weapon") : TEXT("One-handed weapon");
	}
	return Row->Slot;
}

FCataclysmCraftCard UCataclysmMerchantLayout::CardFor(const FCataclysmItem& Item, bool bSold)
{
	// THE FORGE'S CARD, so a piece reads the same on both screens, with the merchant's grey line.
	FCataclysmCraftCard Card = UCataclysmForgeLayout::CardFor(Item, /*MaxSockets*/ 0,
															  UCataclysmDropRoll::LoadPositiveEnchantmentTable(),
															  UCataclysmDropRoll::LoadNegativeEnchantmentTable());
	FString What = UCataclysmGems::RarityName(CataclysmCraftPieces::RarityOf(Item));
	const FString Slot = SlotWordsOf(Item);
	if (!Slot.IsEmpty())
	{
		What += TEXT(" ") + Slot.ToLower();
	}
	if (Item.bExalted)
	{
		What += TEXT(", Exalted");
	}
	Card.Sub = FString::Printf(TEXT("%s %s %s"), *What, CataclysmMerchantWords::Dot,
							   bSold ? TEXT("sold") : TEXT("carried"));
	return Card;
}

FCataclysmCraftCard UCataclysmMerchantLayout::UnknownCardFor(const FCataclysmItem& Item)
{
	using namespace CataclysmCraftPieces;
	FCataclysmCraftCard Card;
	Card.Name = FString::Printf(TEXT("%s +?"), *BaseNameOf(Item));
	Card.NameColour = CataclysmCraftingLook::Material();
	Card.Sub = FString::Printf(TEXT("%s %s rarity unknown"), *SlotWordsOf(Item), CataclysmMerchantWords::Dot);
	const FCataclysmItemBaseRow* Row = CataclysmMerchantWords::BaseRowOf(Item);
	const bool bWeapon = Row != nullptr && Row->Slot == UCataclysmMerchant::WeaponSlot;
	for (const TCHAR* Section : {TEXT("Affixes"), TEXT("Enchantments"), TEXT("Weapon skill and damage types"),
								 TEXT("Sockets and upgrade level")})
	{
		if (!bWeapon && FCString::Strcmp(Section, TEXT("Weapon skill and damage types")) == 0)
		{
			continue;
		}
		Card.Lines.Add(Heading(Section));
		Card.Lines.Add(Line(TEXT("?"), TEXT("unknown until bought")));
	}
	return Card;
}

TArray<FCataclysmCraftLine> UCataclysmMerchantLayout::SellLinesFor(const FCataclysmItem& Item, int64 Paid)
{
	using namespace CataclysmCraftPieces;
	using namespace CataclysmMerchantWords;
	TArray<FCataclysmCraftLine> Out;
	const FString Name = UCataclysmForge::NameOf(Item, UCataclysmItemModifiers::LoadBaseTable(),
												 UCataclysmDropRoll::LoadAffixTable());
	Out.Add(Heading(FString::Printf(TEXT("What %s +%d sells for"), *Name, Item.GearLevel)));

	// EACH AFFIX THAT COUNTS, AT ITS TIER: the four and the Rough Draft affix, as `SellValueOf` adds them.
	const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
	const UDataTable* AffixTable = UCataclysmDropRoll::LoadAffixTable();
	int64 Tiers = 0;
	for (const FCataclysmRolledAffix& Rolled : Item.AffixesThatCount())
	{
		const int64 Tier = FMath::Max(0, Rolled.Tier);
		Tiers += Tier;
		Out.Add(Line(AffixWordsOf(Rolled, Item, BaseTable, AffixTable),
					 FString::Printf(TEXT("tier %lld %s %lld = %s"), Tier, Times, UCataclysmMerchant::GoldPerAffixTier,
									 *ACataclysmDroppedItem::GoldAmountText(Tier * UCataclysmMerchant::GoldPerAffixTier))));
	}

	// EACH ENCHANTMENT THE COUNT HOLDS, named from the list where the list has it: `SellValueOf` counts the count.
	const UDataTable* PositiveTable = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
	const UDataTable* NegativeTable = UCataclysmDropRoll::LoadNegativeEnchantmentTable();
	const int32 Enchantments = FMath::Max(0, Item.EnchantmentCount);
	for (int32 Index = 0; Index < Enchantments; ++Index)
	{
		FString Benefit;
		if (Item.Enchantments.IsValidIndex(Index))
		{
			const TArray<FString> Halves =
				UCataclysmItemTooltip::EnchantmentLines(Item.Enchantments[Index], PositiveTable, NegativeTable);
			Benefit = Halves.IsEmpty() ? Item.Enchantments[Index].Positive.ToString() : Halves[0];
		}
		FCataclysmCraftLine Each = Line(Benefit.IsEmpty() ? FString(TEXT("Enchantment"))
														  : FString::Printf(TEXT("Enchantment: %s"), *Benefit),
										ACataclysmDroppedItem::GoldAmountText(UCataclysmMerchant::GoldPerEnchantment));
		Each.LeftColour = CataclysmCraftingLook::Enchantment();
		Out.Add(MoveTemp(Each));
	}

	const int64 Level = FMath::Max(0, Item.GearLevel);
	Out.Add(Line(FString::Printf(TEXT("Upgrade level +%lld"), Level),
				 FString::Printf(TEXT("%lld %s %lld = %s"), Level, Times, UCataclysmMerchant::GoldPerGearLevel,
								 *ACataclysmDroppedItem::GoldAmountText(Level * UCataclysmMerchant::GoldPerGearLevel))));

	Out.Add(Line(FString::Printf(TEXT("Sell price (%s, %s, +%lld)"), *Plural(Tiers, TEXT("affix tier")),
								 *Plural(Enchantments, TEXT("enchantment")), Level),
				 GoldText(UCataclysmMerchant::SellValueOf(Item)), ECataclysmCraftLineKind::Sum));
	// WHAT THE SALE PAYS, when the character's `gold_gain` makes it differ from the value (drawbacks slice 2).
	if (Paid >= 0 && Paid != UCataclysmMerchant::SellValueOf(Item))
	{
		Out.Add(Line(TEXT("The sale pays"), SalePaidText(Paid)));
	}
	return Out;
}

TArray<FCataclysmCraftLine> UCataclysmMerchantLayout::BuyLinesFor(const FCataclysmItem& Item, int32 StockTier)
{
	using namespace CataclysmCraftPieces;
	TArray<FCataclysmCraftLine> Out;
	Out.Add(Heading(FString::Printf(TEXT("How %s was rolled"), *BaseNameOf(Item))));
	// ONE ABOVE THE TIER IT FOLLOWS: the walk that ended, or for a first stock the character's own tier.
	Out.Add(Line(FString::Printf(TEXT("As a drop at difficulty tier %d"), StockTier),
				 StockTier >= UCataclysmMerchant::HighestStockTier
					 ? FString(TEXT("the highest tier"))
					 : FString::Printf(TEXT("one above tier %d"), StockTier - 1)));
	Out.Add(Line(TEXT("Magic find"), TEXT("none")));
	Out.Add(Heading(FString::Printf(TEXT("Rarity chances at tier %d"), StockTier)));
	Out.Append(OddsLinesFor(StockTier));
	return Out;
}

TArray<FCataclysmCraftLine> UCataclysmMerchantLayout::OddsLinesFor(int32 Tier)
{
	using namespace CataclysmCraftPieces;
	TArray<FCataclysmCraftLine> Out;
	const UDataTable* RarityTable = UCataclysmDropRoll::LoadGearRarityTable();
	TArray<float> Shares;
	UCataclysmDropRoll::RarityDistribution(RarityTable, Tier, /*MagicFind*/ 0.0f, Shares);
	const int32 Ascendant = static_cast<int32>(ECataclysmRarity::Ascendant);
	float AscendantAndAbove = 0.0f;
	for (int32 Index = 0; Index < Shares.Num(); ++Index)
	{
		const ECataclysmRarity Rarity = static_cast<ECataclysmRarity>(Index);
		if (Index >= Ascendant)
		{
			AscendantAndAbove += Shares[Index];
			continue;
		}
		FCataclysmCraftLine Each = Line(UCataclysmGems::RarityName(Rarity), ChanceText(Shares[Index]),
										ECataclysmCraftLineKind::Odds);
		Each.LeftColour = UCataclysmDropSpawner::ColourFor(RarityTable, Rarity);
		Out.Add(MoveTemp(Each));
	}
	if (Shares.Num() > Ascendant)
	{
		FCataclysmCraftLine Rest = Line(TEXT("Ascendant and above"), ChanceText(AscendantAndAbove),
										ECataclysmCraftLineKind::Odds);
		Rest.LeftColour = UCataclysmDropSpawner::ColourFor(RarityTable, ECataclysmRarity::Ascendant);
		Out.Add(MoveTemp(Rest));
	}
	return Out;
}

FString UCataclysmMerchantLayout::ChanceText(float Share)
{
	const double Percent = static_cast<double>(Share) * 100.0;
	if (Share <= 0.0f)
	{
		return TEXT("none");
	}
	if (Percent >= 1.0)
	{
		return FString::Printf(TEXT("%.1f%%"), Percent);
	}
	if (Percent >= 0.005)
	{
		return FString::Printf(TEXT("%.2f%%"), Percent);
	}
	return TEXT("under 0.01%");
}

TArray<FCataclysmCraftLine> UCataclysmMerchantLayout::BuyBackLinesFor(const FCataclysmItem& Item, int64 Price)
{
	using namespace CataclysmCraftPieces;
	TArray<FCataclysmCraftLine> Out;
	const FString Name = UCataclysmForge::NameOf(Item, UCataclysmItemModifiers::LoadBaseTable(),
												 UCataclysmDropRoll::LoadAffixTable());
	Out.Add(Heading(FString::Printf(TEXT("Buying back %s +%d"), *Name, Item.GearLevel)));
	Out.Add(Line(TEXT("You sold it for"), GoldText(Price)));
	Out.Add(Line(TEXT("Buy back price"), FString::Printf(TEXT("%s, the same"), *GoldText(Price))));
	Out.Add(Line(TEXT("Kept until"), TEXT("your next walk begins")));
	Out.Add(Line(TEXT("Kept through"), TEXT("closing this screen, and quitting and reloading")));
	return Out;
}

TArray<FCataclysmMerchantPreviewRow> UCataclysmMerchantLayout::PreviewFor(ECataclysmMerchantTab Tab,
																		  const FString& PieceName, int64 Price,
																		  int64 GoldHeld)
{
	TArray<FCataclysmMerchantPreviewRow> Out;
	const bool bSell = Tab == ECataclysmMerchantTab::Sell;
	const int64 After = bSell ? GoldHeld + Price : GoldHeld - Price;
	switch (Tab)
	{
	case ECataclysmMerchantTab::Buy:
		Out.Add({TEXT("Buy"), FString::Printf(TEXT("%s, revealed in your bag"), *PieceName)});
		break;
	case ECataclysmMerchantTab::BuyBack:
		Out.Add({TEXT("Buy back"), FString::Printf(TEXT("%s returns to your bag"), *PieceName)});
		break;
	case ECataclysmMerchantTab::Sell:
	default:
		Out.Add({TEXT("Sell"), FString::Printf(TEXT("%s leaves your bag"), *PieceName)});
		break;
	}
	Out.Add({bSell ? TEXT("You receive") : TEXT("You pay"), GoldText(Price)});
	// TOO LITTLE GOLD IS SAID HERE, before a press: the press would be refused for it.
	Out.Add({TEXT("Gold after"), After >= 0 ? GoldText(After) : FString::Printf(TEXT("%s short"), *GoldText(-After))});
	Out.Add({TEXT("Time"), TEXT("no days pass")});
	if (bSell)
	{
		Out.Add({TEXT("Buy back"), FString::Printf(TEXT("until your next walk begins, for the same %s"), *GoldText(Price))});
	}
	return Out;
}

FString UCataclysmMerchantLayout::VerbFor(ECataclysmMerchantTab Tab)
{
	return Tab == ECataclysmMerchantTab::Buy ? TEXT("buy") : Tab == ECataclysmMerchantTab::BuyBack ? TEXT("buy back")
																									: TEXT("sell");
}

FString UCataclysmMerchantLayout::HintText(ECataclysmMerchantTab Tab)
{
	const TCHAR* Ending = Tab == ECataclysmMerchantTab::Buy ? TEXT("buy it")
		: Tab == ECataclysmMerchantTab::BuyBack				 ? TEXT("buy it back")
															 : TEXT("sell it");
	return FString::Printf(TEXT("A plain click only chooses a piece. Shift + click a piece or this button to %s."), Ending);
}

FString UCataclysmMerchantLayout::ConfirmText(ECataclysmMerchantTab Tab, int64 Price)
{
	const TCHAR* Action = Tab == ECataclysmMerchantTab::Buy ? TEXT("Buy")
		: Tab == ECataclysmMerchantTab::BuyBack				 ? TEXT("Buy back")
															 : TEXT("Sell");
	// A SALE SAYS WHAT IT PAYS, "0 gold (you gain no gold)" for nothing (drawbacks slice 2); a price is never 0.
	return FString::Printf(TEXT("Shift + click: %s for %s"), Action,
						   *(Tab == ECataclysmMerchantTab::Sell ? SalePaidText(Price) : GoldText(Price)));
}

FString UCataclysmMerchantLayout::ConfirmIdleText(ECataclysmMerchantTab Tab)
{
	return FString::Printf(TEXT("Choose a piece to %s"), *VerbFor(Tab));
}

FString UCataclysmMerchantLayout::HoldShiftText(ECataclysmMerchantTab Tab)
{
	return FString::Printf(TEXT("Hold Shift and click to %s"), *VerbFor(Tab));
}
