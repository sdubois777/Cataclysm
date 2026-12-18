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
#include "Items/CataclysmInventoryComponent.h"
#include "Player/CataclysmForgeCraft.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayLoopLog.h"
#include "Save/CataclysmSaveTriggers.h"
#include "Save/CataclysmSaveWriter.h"

const TCHAR* UCataclysmMerchant::WalkRefusal = TEXT("The merchant trades in the capital, not during a walk.");
const TCHAR* UCataclysmMerchant::NoItemRefusal = TEXT("There is no piece of gear in that cell to sell.");
const TCHAR* UCataclysmMerchant::NoBalanceRefusal = TEXT("There is no gold balance to pay the sale into.");
const TCHAR* UCataclysmMerchant::NoCharacterRefusal = TEXT("No character is playing, so there is nothing to sell.");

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
	for (int32 Cell = 0; Cell < UCataclysmInventoryComponent::SlotCount; ++Cell)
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

	// THE GOLD FIRST, then the piece, so nothing destroys a piece that was not paid for.
	bool bIntoTheCharacter = false;
	if (!UCataclysmGameInstance::AddGoldFor(WorldContext, Price, bIntoTheCharacter))
	{
		OutMessage = NoBalanceRefusal;
		return false;
	}
	if (!Bag->RemoveItemAt(CarriedSlot))
	{
		// CANNOT HAPPEN after the check above, and if it does the gold is taken back: a sale is all or nothing.
		bool bFromTheCharacter = false;
		UCataclysmGameInstance::SpendGoldFor(WorldContext, Price, bFromTheCharacter);
		OutMessage = NoItemRefusal;
		return false;
	}

	const FString Name = UCataclysmForge::NameOf(Item, UCataclysmItemModifiers::LoadBaseTable(),
												 UCataclysmDropRoll::LoadAffixTable());
	int64 Held = 0;
	UCataclysmGameInstance::GoldHeldBy(WorldContext, Held);
	OutGold = Price;
	OutMessage = FString::Printf(TEXT("Sold %s for %s."), *Name, *ACataclysmDroppedItem::GoldName(Price));
	FCataclysmPlayLoopLog::Say(FCataclysmPlayLoopLog::SoldLine(Name, Item.GearLevel, Price, Held));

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
