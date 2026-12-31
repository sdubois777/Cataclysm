// Copyright Stephen Dubois. All Rights Reserved.

#include "Items/CataclysmMerchant.h"

#include "Cataclysm.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmForge.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Engine/DataTable.h"
#include "HAL/PlatformTime.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmWearing.h"
#include "Misc/DateTime.h"
#include "Player/CataclysmForgeCraft.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Player/CataclysmPlayLoopLog.h"
#include "Save/CataclysmSaveTriggers.h"
#include "Save/CataclysmSaveWriter.h"

const TCHAR* UCataclysmMerchant::WalkRefusal = TEXT("The merchant trades in the capital, not during a walk.");
const TCHAR* UCataclysmMerchant::NoItemRefusal = TEXT("There is no piece of gear in that cell to sell.");
const TCHAR* UCataclysmMerchant::NoBalanceRefusal = TEXT("There is no gold balance to pay the sale into.");
const TCHAR* UCataclysmMerchant::NoCharacterRefusal = TEXT("No character is playing, so there is nothing to sell.");
const TCHAR* UCataclysmMerchant::WeaponSlot = TEXT("Weapon");
const TCHAR* UCataclysmMerchant::NothingForSaleRefusal = TEXT("There is nothing for sale there.");
const TCHAR* UCataclysmMerchant::BoughtAlreadyRefusal = TEXT("That piece has been bought already.");
const TCHAR* UCataclysmMerchant::NoGoldToPayRefusal = TEXT("There is no gold balance to pay from.");
const TCHAR* UCataclysmMerchant::NoSaleRefusal = TEXT("There is no sale there to buy back.");

int64 UCataclysmMerchant::SellValueOf(const FCataclysmItem& Item)
{
	// NOT A PIECE THE GAME MAKES: more affixes or enchantments than a piece has places for. Nothing, so it is refused.
	if (Item.Affixes.Num() > UCataclysmItemValues::AffixSlotsPerPiece || Item.EnchantmentCount < 0
		|| Item.EnchantmentCount > UCataclysmItemValues::EnchantmentSlotsPerPiece)
	{
		return 0;
	}
	// EACH AFFIX AT ITS OWN TIER, a hybrid included: a hybrid is one affix at its one tier (3 to 7). THE ROUGH DRAFT
	// AFFIX TOO, in its own slot beside the four (empire tree slices 6 and 7): the owner confirmed on 2026-12-17 that
	// it is priced like any other affix. It is held apart from `Affixes`, so the four-affix limit above holds as
	// written.
	int64 Tiers = 0;
	for (const FCataclysmRolledAffix& Affix : Item.AffixesThatCount())
	{
		Tiers += FMath::Max(0, Affix.Tier);
	}
	// THE ENCHANTMENT COUNT, not the enchantment list: the count is the rarity authority, and a piece loaded from a save
	// made before the list existed has a count and an empty list.
	const int64 Price = GoldPerAffixTier * Tiers + GoldPerEnchantment * Item.EnchantmentCount
		+ GoldPerGearLevel * FMath::Max(0, Item.GearLevel);
	// AT LEAST ONE GOLD: a sale of nothing would read as a refusal.
	return FMath::Max<int64>(1, Price);
}

TArray<int32> UCataclysmMerchant::CarriedPiecesOf(const ACataclysmPlayerCharacter* Character)
{
	TArray<int32> Cells;
	const UCataclysmInventoryComponent* Bag = Character != nullptr ? Character->GetInventory() : nullptr;
	if (Bag == nullptr)
	{
		return Cells;
	}
	for (int32 Cell = 0; Cell < Bag->GetSlots().Num(); ++Cell)
	{
		const FCataclysmItem* Item = Bag->ItemAt(Cell);
		if (Item != nullptr && !UCataclysmInventoryComponent::SlotIsEmpty(*Item))
		{
			Cells.Add(Cell);
		}
	}
	return Cells;
}

FString UCataclysmMerchant::RefusalNow(const UObject* WorldContext)
{
	const ACataclysmPlayerCharacter* Character = UCataclysmForgeCraft::CharacterIn(WorldContext);
	if (Character == nullptr || Character->GetInventory() == nullptr)
	{
		return NoCharacterRefusal;
	}
	// NOT DURING A WALK, the forge's rule and for its reason: the merchant is a capital service.
	const UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(WorldContext, /*bStartIfNone*/ false);
	if (Run != nullptr && Run->IsAWalkUnderWay())
	{
		return WalkRefusal;
	}
	return FString();
}

int64 UCataclysmMerchant::SalePayOf(const UObject* WorldContext, const FCataclysmItem& Item)
{
	const int64 Value = SellValueOf(Item);
	const ACataclysmPlayerState* State = StateIn(WorldContext);
	return State != nullptr ? State->GoldAfterGain(Value) : Value;
}

bool UCataclysmMerchant::Sell(const UObject* WorldContext, int32 CarriedSlot, int64& OutGold, FString& OutMessage)
{
	OutGold = 0;
	OutMessage = RefusalNow(WorldContext);
	if (!OutMessage.IsEmpty())
	{
		return false;
	}
	ACataclysmPlayerCharacter* Character = UCataclysmForgeCraft::CharacterIn(WorldContext);
	UCataclysmInventoryComponent* Bag = Character->GetInventory();
	const FCataclysmItem* Found = Bag->ItemAt(CarriedSlot);
	if (Found == nullptr || UCataclysmInventoryComponent::SlotIsEmpty(*Found))
	{
		OutMessage = NoItemRefusal;
		return false;
	}
	const FCataclysmItem Item = *Found;
	const int64 Price = SellValueOf(Item);
	if (Price <= 0)
	{
		OutMessage = NoItemRefusal;
		return false;
	}

	// THE GOLD FIRST, then the piece, so nothing destroys a piece that was not paid for. A SALE IS AN EARNING (drawbacks
	// slice 2): a character that gains no gold sells for nothing, and the buy back list keeps what was paid, 0.
	bool bIntoTheCharacter = false;
	int64 Paid = 0;
	if (!UCataclysmGameInstance::EarnGoldFor(WorldContext, Price, bIntoTheCharacter, Paid))
	{
		OutMessage = NoBalanceRefusal;
		return false;
	}
	// AND THE SALE IS KEPT FOR BUYING BACK, at the price it sold for (crafting slice 5). BEFORE THE PIECE LEAVES THE
	// BAG, because `RemoveItemAt`'s `InventoryChanged` gathers the character record at once: the sale is in that record.
	ACataclysmPlayerState* State = StateIn(WorldContext);
	TArray<FCataclysmMerchantSale> SalesBefore;
	if (State != nullptr)
	{
		SalesBefore = State->GetMerchantBuyBack();
		RememberSale(*State, Item, Paid);
	}
	if (!Bag->RemoveItemAt(CarriedSlot))
	{
		// CANNOT HAPPEN after the check above, and if it does the gold is taken back and the list put back as it was: a
		// sale is all or nothing.
		if (State != nullptr)
		{
			State->SetMerchantBuyBack(SalesBefore);
		}
		bool bFromTheCharacter = false;
		UCataclysmGameInstance::SpendGoldFor(WorldContext, Paid, bFromTheCharacter);
		OutMessage = NoItemRefusal;
		return false;
	}

	const FString Name = UCataclysmForge::NameOf(Item, UCataclysmItemModifiers::LoadBaseTable(),
												 UCataclysmDropRoll::LoadAffixTable());
	int64 Held = 0;
	UCataclysmGameInstance::GoldHeldBy(WorldContext, Held);
	OutGold = Paid;
	OutMessage = FString::Printf(TEXT("Sold %s for %s."), *Name, *ACataclysmDroppedItem::GoldName(Paid));
	FCataclysmPlayLoopLog::Say(FCataclysmPlayLoopLog::SoldLine(Name, Item.GearLevel, Paid, Held));

	// THE ACCOUNT RECORD when the gold went there; the bag's cell, and a Solo Self-Found character's own balance, are in
	// the character record, which `RemoveItemAt`'s `InventoryChanged` writes.
	if (!bIntoTheCharacter)
	{
		const UWorld* World = GEngine != nullptr
			? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull)
			: nullptr;
		UCataclysmSaveWriter::NoteTriggerIn(World, ECataclysmSaveTrigger::AccountChanged);
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Buying and buying back. Crafting slice 5, approved by the owner on 2026-12-17.
// ---------------------------------------------------------------------------------------------------------------------

namespace CataclysmMerchantPrices
{
	/**
	 * THE BUY PRICE AT EACH DIFFICULTY TIER, 1 to 8: three times the mean sell value of a drop at that tier with no
	 * magic find, rounded to 50. The means are `docs/DECISIONS.md`'s merchant table (213, 281, 348, 405, 456, 503, 546
	 * and 587 gold), and `tools/tests/test_the_merchant_buy_price_is_three_times_the_mean_sell_value.py` reads them
	 * from there and checks these. Above the mean, so buying blind and selling back loses gold on average; below the
	 * best drop, so a lucky piece can still sell for more than it cost.
	 */
	constexpr int64 ByTier[] = {650, 850, 1050, 1200, 1350, 1500, 1650, 1750};

	/**
	 * A seed from the clock, as a new dungeon's is (`ACataclysmDungeonGameMode::ChooseSeed`). Kept with the stock it
	 * rolls, so the clock is read once and the stock can be rolled again from the record.
	 */
	int32 ClockSeed()
	{
		const int64 Rolled = FDateTime::Now().GetTicks() ^ static_cast<int64>(FPlatformTime::Cycles64());
		return static_cast<int32>(Rolled ^ (Rolled >> 32));
	}
}

int32 UCataclysmMerchant::StockTierAfter(int32 WalkTier)
{
	// ONE ABOVE THE WALK THAT ENDED, at most the highest tier: the owner's ruling of 2026-12-17.
	return FMath::Clamp(WalkTier + 1, 1, HighestStockTier);
}

int64 UCataclysmMerchant::BuyPriceAt(int32 Tier)
{
	const int32 Index = FMath::Clamp(Tier, 1, HighestStockTier) - 1;
	return CataclysmMerchantPrices::ByTier[Index];
}

bool UCataclysmMerchant::RollStock(int32 Tier, FRandomStream& Stream, TArray<FCataclysmMerchantStockPiece>& Out)
{
	Out.Reset();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	const UDataTable* Rarities = UCataclysmDropRoll::LoadGearRarityTable();
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	const UDataTable* Sockets = UCataclysmDropRoll::LoadItemSocketTable();
	const UDataTable* Tiers = UCataclysmDropRoll::LoadAffixTierTable();
	const UDataTable* WeaponSkills = UCataclysmWeaponSkills::LoadGeneratedTable();
	const UDataTable* Positives = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
	const UDataTable* Negatives = UCataclysmDropRoll::LoadNegativeEnchantmentTable();
	if (!Bases || !Rarities || !Affixes || !Sockets || !Tiers || !WeaponSkills || !Positives || !Negatives)
	{
		// Each Load* has already said which table is missing and why.
		return false;
	}
	// AS AN ORDINARY DROP: the enchantment effects only for "This weapon has 2-4 damage types", as the drop spawner
	// reads them.
	const UDataTable* Effects = UCataclysmItemModifiers::LoadEnchantmentEffectTable();

	// THE SLOTS AND THE WEAPON TYPES, read off the base table, so a new slot or weapon type needs no change here.
	// SORTED, because a DataTable's row order is not guaranteed and one seed should give one stock.
	TArray<FString> Slots;
	TArray<FString> WeaponTypes;
	Bases->ForeachRow<FCataclysmItemBaseRow>(TEXT("UCataclysmMerchant::RollStock"),
		[&](const FName&, const FCataclysmItemBaseRow& Row)
		{
			if (Row.Slot == WeaponSlot)
			{
				if (!Row.WeaponType.IsEmpty())
				{
					WeaponTypes.AddUnique(Row.WeaponType);
				}
			}
			else if (!Row.Slot.IsEmpty())
			{
				Slots.AddUnique(Row.Slot);
			}
		});
	Slots.Sort();
	WeaponTypes.Sort();

	// FOUR DIFFERENT WEAPON TYPES, drawn without repeating: the coordinating session's acceptance of 2026-12-17.
	for (int32 Index = WeaponTypes.Num() - 1; Index > 0; --Index)
	{
		WeaponTypes.Swap(Index, Stream.RandRange(0, Index));
	}
	WeaponTypes.SetNum(FMath::Min(WeaponsInStock, WeaponTypes.Num()));

	auto RollOne = [&](const FString& Slot, const FString& WeaponType) -> bool
	{
		FCataclysmMerchantStockPiece Piece;
		// NO MAGIC FIND, NO HELD WEAPONS, NO FLOOR RULE AND THE DEFAULT RARITY BOUNDS: a drop at the tier.
		if (!UCataclysmDropRoll::RollItem(Bases, Affixes, Rarities, Sockets, Tiers, WeaponSkills, Positives, Negatives,
										  Slot, Tier, /*MagicFind=*/0.0f, Stream, Piece.Item, /*bChaoticTiers=*/false,
										  Effects, ECataclysmRarity::Everyday, ECataclysmRarity::Cataclysmic,
										  /*RarityTier=*/0, /*HeldWeapons=*/nullptr, WeaponType))
		{
			return false; // RollItem has already said why.
		}
		Out.Add(MoveTemp(Piece));
		return true;
	};
	for (const FString& Slot : Slots)
	{
		if (!RollOne(Slot, FString()))
		{
			Out.Reset();
			return false;
		}
	}
	for (const FString& WeaponType : WeaponTypes)
	{
		if (!RollOne(WeaponSlot, WeaponType))
		{
			Out.Reset();
			return false;
		}
	}
	return Out.Num() > 0;
}

bool UCataclysmMerchant::Restock(ACataclysmPlayerState& State, int32 WalkTier, int32 Seed)
{
	const int32 Tier = StockTierAfter(WalkTier);
	FRandomStream Stream(Seed);
	TArray<FCataclysmMerchantStockPiece> Stock;
	if (!RollStock(Tier, Stream, Stock))
	{
		UE_LOG(LogCataclysm, Error, TEXT("The merchant's stock could not be rolled at tier %d with seed %d; the old "
										 "stock stays."), Tier, Seed);
		return false;
	}
	State.SetMerchantStock(Stock, Tier, Seed);
	UE_LOG(LogCataclysm, Log, TEXT("The merchant restocked %d pieces at tier %d, one above the walk's tier %d, with "
								   "seed %d."), Stock.Num(), Tier, WalkTier, Seed);
	return true;
}

bool UCataclysmMerchant::EnsureStock(ACataclysmPlayerState& State, int32 Seed)
{
	if (State.GetMerchantStockTier() > 0)
	{
		return false;
	}
	// THE SAME "ONE ABOVE" RULE, on the character's difficulty tier: a new character, at tier 1, has a tier 2 stock.
	return Restock(State, State.GetDifficultyTier(), Seed);
}

bool UCataclysmMerchant::EnsureStockFor(const UObject* WorldContext)
{
	ACataclysmPlayerState* State = StateIn(WorldContext);
	if (State == nullptr)
	{
		return false;
	}
	if (!EnsureStock(*State, CataclysmMerchantPrices::ClockSeed()))
	{
		return false;
	}
	// THE CHARACTER RECORD HOLDS THE STOCK, so it is written now: a quit before the next write would roll another.
	const UWorld* World = GEngine != nullptr
		? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull)
		: nullptr;
	UCataclysmSaveWriter::NoteTriggerIn(World, ECataclysmSaveTrigger::InventoryChanged);
	return true;
}

bool UCataclysmMerchant::RestockAfterAWalk(const UObject* WorldContext, int32 WalkTier)
{
	ACataclysmPlayerState* State = StateIn(WorldContext);
	if (State == nullptr)
	{
		UE_LOG(LogCataclysm, Log, TEXT("The walk ended with no character playing: the merchant did not restock."));
		return false;
	}
	return Restock(*State, WalkTier, CataclysmMerchantPrices::ClockSeed());
}

void UCataclysmMerchant::ForgetSalesAtAWalksStart(ACataclysmPlayerState* State)
{
	if (State != nullptr)
	{
		State->EditMerchantBuyBack().Reset();
	}
}

ACataclysmPlayerState* UCataclysmMerchant::StateIn(const UObject* WorldContext)
{
	ACataclysmPlayerCharacter* Character = UCataclysmForgeCraft::CharacterIn(WorldContext);
	return Character != nullptr ? Character->GetPlayerState<ACataclysmPlayerState>() : nullptr;
}

FString UCataclysmMerchant::NoRoomRefusal(const FCataclysmItem& Item, const UCataclysmInventoryComponent* Bag)
{
	return UCataclysmWearing::NoRoomLine(UCataclysmForge::NameOf(Item, UCataclysmItemModifiers::LoadBaseTable(),
																 UCataclysmDropRoll::LoadAffixTable()), Bag);
}

FString UCataclysmMerchant::PaymentRefusal(const UObject* WorldContext, int64 Price, const FCataclysmItem& Item)
{
	const ACataclysmPlayerCharacter* Character = UCataclysmForgeCraft::CharacterIn(WorldContext);
	const UCataclysmInventoryComponent* Bag = Character != nullptr ? Character->GetInventory() : nullptr;
	if (Bag == nullptr)
	{
		return NoCharacterRefusal;
	}
	if (!Bag->HasRoomFor(Item))
	{
		return NoRoomRefusal(Item, Bag);
	}
	int64 Held = 0;
	if (!UCataclysmGameInstance::GoldHeldBy(WorldContext, Held))
	{
		return NoGoldToPayRefusal;
	}
	if (Held < Price)
	{
		return FString::Printf(TEXT("That costs %s, and you hold %s."), *ACataclysmDroppedItem::GoldName(Price),
							   *ACataclysmDroppedItem::GoldName(Held));
	}
	return FString();
}

bool UCataclysmMerchant::PayAndCarry(const UObject* WorldContext, const FCataclysmItem& Item, int64 Price,
									 TFunctionRef<void()> Commit, TFunctionRef<void()> Undo, FString& OutMessage)
{
	// A PRICE OF 0 IS PAID BY SPENDING NOTHING: a piece sold while the character gained no gold is bought back for what
	// it paid, 0 (drawbacks slice 2), and `SpendGoldFor` refuses an amount of 0.
	bool bFromTheCharacter = false;
	if (Price > 0 && !UCataclysmGameInstance::SpendGoldFor(WorldContext, Price, bFromTheCharacter))
	{
		// CANNOT HAPPEN after `PaymentRefusal`, and if it does nothing has moved.
		OutMessage = NoGoldToPayRefusal;
		return false;
	}
	// MARKED BEFORE THE BAG CHANGES, so the character record `AddItem` writes holds it.
	Commit();
	ACataclysmPlayerCharacter* Character = UCataclysmForgeCraft::CharacterIn(WorldContext);
	UCataclysmInventoryComponent* Bag = Character != nullptr ? Character->GetInventory() : nullptr;
	if (Bag == nullptr || Bag->AddItem(Item) == INDEX_NONE)
	{
		// UNDONE, AND THE GOLD IS GIVEN BACK: a purchase is all or nothing, as a sale is.
		Undo();
		bool bIntoTheCharacter = false;
		UCataclysmGameInstance::AddGoldFor(WorldContext, Price, bIntoTheCharacter);
		OutMessage = NoRoomRefusal(Item, Bag);
		return false;
	}
	// THE ACCOUNT RECORD when the gold came from there; the bag, and a Solo Self-Found character's own gold, are in the
	// character record, which `AddItem`'s `InventoryChanged` writes.
	if (!bFromTheCharacter)
	{
		const UWorld* World = GEngine != nullptr
			? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull)
			: nullptr;
		UCataclysmSaveWriter::NoteTriggerIn(World, ECataclysmSaveTrigger::AccountChanged);
	}
	return true;
}

bool UCataclysmMerchant::Buy(const UObject* WorldContext, int32 StockIndex, int64& OutGold, FString& OutMessage)
{
	OutGold = 0;
	OutMessage = RefusalNow(WorldContext);
	if (!OutMessage.IsEmpty())
	{
		return false;
	}
	ACataclysmPlayerState* State = StateIn(WorldContext);
	if (State == nullptr)
	{
		OutMessage = NoCharacterRefusal;
		return false;
	}
	if (!State->GetMerchantStock().IsValidIndex(StockIndex))
	{
		OutMessage = NothingForSaleRefusal;
		return false;
	}
	if (State->GetMerchantStock()[StockIndex].bBought)
	{
		OutMessage = BoughtAlreadyRefusal;
		return false;
	}
	const int64 Price = BuyPriceAt(State->GetMerchantStockTier());
	OutMessage = PaymentRefusal(WorldContext, Price, State->GetMerchantStock()[StockIndex].Item);
	if (!OutMessage.IsEmpty())
	{
		return false;
	}

	// THE GOLD FIRST, then the piece is marked bought, then it goes in the bag. Copied before paying.
	const FCataclysmItem Item = State->GetMerchantStock()[StockIndex].Item;
	if (!PayAndCarry(WorldContext, Item, Price,
					 [State, StockIndex]() { State->EditMerchantStock()[StockIndex].bBought = true; },
					 [State, StockIndex]() { State->EditMerchantStock()[StockIndex].bBought = false; }, OutMessage))
	{
		return false;
	}

	const FString Name = UCataclysmForge::NameOf(Item, UCataclysmItemModifiers::LoadBaseTable(),
												 UCataclysmDropRoll::LoadAffixTable());
	int64 Held = 0;
	UCataclysmGameInstance::GoldHeldBy(WorldContext, Held);
	OutGold = Price;
	OutMessage = FString::Printf(TEXT("Bought %s for %s."), *Name, *ACataclysmDroppedItem::GoldName(Price));
	FCataclysmPlayLoopLog::Say(FCataclysmPlayLoopLog::BoughtLine(Name, Item.GearLevel, Price, Held));
	return true;
}

bool UCataclysmMerchant::BuyBack(const UObject* WorldContext, int32 SaleIndex, int64& OutGold, FString& OutMessage)
{
	OutGold = 0;
	OutMessage = RefusalNow(WorldContext);
	if (!OutMessage.IsEmpty())
	{
		return false;
	}
	ACataclysmPlayerState* State = StateIn(WorldContext);
	if (State == nullptr)
	{
		OutMessage = NoCharacterRefusal;
		return false;
	}
	if (!State->GetMerchantBuyBack().IsValidIndex(SaleIndex))
	{
		OutMessage = NoSaleRefusal;
		return false;
	}
	// THE PRICE IT SOLD FOR, so selling and buying back never makes or loses gold.
	const FCataclysmMerchantSale Sale = State->GetMerchantBuyBack()[SaleIndex];
	OutMessage = PaymentRefusal(WorldContext, Sale.Price, Sale.Item);
	if (!OutMessage.IsEmpty())
	{
		return false;
	}
	// THE GOLD FIRST, then the sale leaves the list, then the piece goes in the bag; put back if the bag refuses it.
	if (!PayAndCarry(WorldContext, Sale.Item, Sale.Price,
					 [State, SaleIndex]() { State->EditMerchantBuyBack().RemoveAt(SaleIndex); },
					 [State, SaleIndex, &Sale]() { State->EditMerchantBuyBack().Insert(Sale, SaleIndex); }, OutMessage))
	{
		return false;
	}

	const FString Name = UCataclysmForge::NameOf(Sale.Item, UCataclysmItemModifiers::LoadBaseTable(),
												 UCataclysmDropRoll::LoadAffixTable());
	int64 Held = 0;
	UCataclysmGameInstance::GoldHeldBy(WorldContext, Held);
	OutGold = Sale.Price;
	OutMessage = FString::Printf(TEXT("Bought back %s for %s."), *Name, *ACataclysmDroppedItem::GoldName(Sale.Price));
	FCataclysmPlayLoopLog::Say(FCataclysmPlayLoopLog::BoughtBackLine(Name, Sale.Item.GearLevel, Sale.Price, Held));
	return true;
}

void UCataclysmMerchant::RememberSale(ACataclysmPlayerState& State, const FCataclysmItem& Item, int64 Price)
{
	FCataclysmMerchantSale Sale;
	Sale.Item = Item;
	Sale.Price = Price;
	TArray<FCataclysmMerchantSale>& Sales = State.EditMerchantBuyBack();
	Sales.Insert(Sale, 0); // NEWEST FIRST.
	if (Sales.Num() > BuyBackKept)
	{
		Sales.SetNum(BuyBackKept); // The oldest beyond the twelve are dropped.
	}
}
