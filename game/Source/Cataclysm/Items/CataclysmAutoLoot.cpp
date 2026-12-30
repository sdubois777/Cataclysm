// Copyright Stephen Dubois. All Rights Reserved.

#include "Items/CataclysmAutoLoot.h"

#include "AbilitySystemComponent.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Engine/World.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmMerchant.h"
#include "Player/CataclysmEmpireTree.h"
#include "Player/CataclysmForgeCraft.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmGameMode.h"
#include "Player/CataclysmPlayLoopLog.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveTriggers.h"
#include "Save/CataclysmSaveWriter.h"

namespace CataclysmAutoLootWords
{
	/** "1 hidden item", "3 hidden items". */
	FString Items(int32 Count)
	{
		return FString::Printf(TEXT("%d hidden item%s"), Count, Count == 1 ? TEXT("") : TEXT("s"));
	}
}

void FCataclysmAutoLootTally::Add(const FCataclysmAutoLootTally& More)
{
	Sold += More.Sold;
	Gold += More.Gold;
	Dismantled += More.Dismantled;
	Given.Fragments += More.Given.Fragments;
	Given.Dust += More.Given.Dust;
	Given.RefundStones.Append(More.Given.RefundStones);
	Given.BaseStones.Append(More.Given.BaseStones);
	Given.Gems.Append(More.Given.Gems);
	Enchantments += More.Enchantments;
}

FString FCataclysmAutoLootTally::Text() const
{
	TArray<FString> Parts;
	if (Sold > 0)
	{
		Parts.Add(FString::Printf(TEXT("sold %s for %s"), *CataclysmAutoLootWords::Items(Sold),
								  *ACataclysmDroppedItem::GoldName(Gold)));
	}
	if (Dismantled > 0)
	{
		// MOST PIECES GIVE NOTHING BY THEMSELVES (a common one 6% of a fragment and 2.5% of a stone), so that is said plainly.
		const bool bGave = Given.Fragments > 0 || Given.Dust > 0 || Given.Gems.Num() > 0
			|| Given.RefundStones.Num() + Given.BaseStones.Num() > 0;
		FString Part = FString::Printf(TEXT("dismantled %s: %s"), *CataclysmAutoLootWords::Items(Dismantled),
									   bGave ? *UCataclysmForge::DismantleGiven(Given) : TEXT("no materials this time"));
		if (Enchantments > 0)
		{
			Part += FString::Printf(TEXT(", %d enchantment%s learned"), Enchantments, Enchantments == 1 ? TEXT("") : TEXT("s"));
		}
		Parts.Add(Part);
	}
	return Parts.IsEmpty() ? FString() : FCataclysmPlayLoopLog::AutoLootLine(FString::Join(Parts, TEXT(" and ")));
}

FCataclysmAutoLoot::FCataclysmAutoLoot(UWorld* InWorld, float InMagicFind)
	: World(InWorld)
	, MagicFind(InMagicFind)
{
}

FCataclysmAutoLoot::~FCataclysmAutoLoot()
{
	HandOver();
}

void FCataclysmAutoLoot::Read()
{
	bRead = true;
	// NEVER WHILE A SAVED FLOOR IS BUILT AGAIN, as the Maw: what a floor lays out then has dropped before.
	const ACataclysmDungeonGameMode* Floors = ACataclysmDungeonGameMode::InWorld(World);
	const ACataclysmPlayerCharacter* Character = UCataclysmForgeCraft::CharacterIn(World);
	if (Character == nullptr || (Floors != nullptr && Floors->IsBuildingASavedFloor()))
	{
		return;
	}
	const FCataclysmEmpireTreePlayerBonuses Tree = UCataclysmGameInstance::EmpireTreePlayerBonusesFor(World);
	SoldShare = Tree.HiddenDropsSoldShare;
	bDismantles = Tree.bHiddenDropsDismantled;
	if (SoldShare > 0.0f || bDismantles)
	{
		Filter = UCataclysmGameInstance::ActiveLootFilterIn(World);
		Context = UCataclysmLootFilterRules::ContextOf(Character);
	}
}

bool FCataclysmAutoLoot::Takes(const FCataclysmItem& Item)
{
	if (World == nullptr)
	{
		return false;
	}
	if (!bRead)
	{
		Read();
	}
	if (SoldShare <= 0.0f && !bDismantles)
	{
		return false;
	}
	const FCataclysmLootFacts Facts =
		UCataclysmLootFilterRules::FactsOfGear(Item, UCataclysmItemModifiers::LoadBaseTable());
	if (!UCataclysmLootFilterRules::VerdictFor(Filter, Facts, Context).bHidden)
	{
		return false;
	}
	return bDismantles ? Dismantles(Item) : Sells(Item);
}

int64 FCataclysmAutoLoot::GoldFor(int64 SellingPrice, float Share)
{
	return SellingPrice <= 0 || Share <= 0.0f
		? 0
		: FMath::Max<int64>(1, FMath::RoundToInt64(static_cast<double>(SellingPrice) * static_cast<double>(Share)));
}

bool FCataclysmAutoLoot::Sells(const FCataclysmItem& Item)
{
	const int64 Price = GoldFor(UCataclysmMerchant::SellValueOf(Item), SoldShare);
	bool bIntoTheCharacter = false;
	int64 Paid = 0;
	// THE GOLD FIRST, AND THE PIECE IS TAKEN ONLY WHEN IT WAS SETTLED, as the merchant's sale. AN EARNING, as his is: a
	// character that gains no gold sells for nothing. NOT ON HIS BUY-BACK LIST, which its own sales would be pushed out of.
	if (Price <= 0 || !UCataclysmGameInstance::EarnGoldFor(World, Price, bIntoTheCharacter, Paid))
	{
		return false;
	}
	++Taken.Sold;
	Taken.Gold += Paid;
	bAccountChanged = bAccountChanged || (Paid > 0 && !bIntoTheCharacter);
	return true;
}

bool FCataclysmAutoLoot::Dismantles(const FCataclysmItem& Item)
{
	FCataclysmForgeDismantle Plan = UCataclysmForgeCraft::DismantlePlanOf(World, Item);
	if (!Plan.bPossible)
	{
		return false;
	}
	// THE KILL'S MAGIC FIND, and not the player's own as at the forge: the ruling of 2026-11-22 (D3) kept it for this.
	FRandomStream Stream(FMath::Rand());
	UCataclysmForge::DrawDismantle(Plan, UCataclysmDropRoll::LoadMaterialTierTable(), MagicFind,
								   UCataclysmForge::DismantleStoneTier(Item, ACataclysmGameMode::DifficultyTierIn(World)),
								   Stream);

	// LEARNED AT ONCE, so the next piece of the same lot is planned against what this one taught.
	bAccountChanged =
		UCataclysmForgeCraft::LearnWhatWasTaught(World, Plan.Teaches, Plan.TeachesEnchantments) || bAccountChanged;
	if (!Plan.Teaches.IsEmpty() || !Plan.TeachesEnchantments.IsEmpty())
	{
		FCataclysmPlayLoopLog::Say(FCataclysmPlayLoopLog::AutoLootLearnedLine(
			UCataclysmForge::NameOf(Item, UCataclysmItemModifiers::LoadBaseTable(), UCataclysmDropRoll::LoadAffixTable()),
			UCataclysmForge::TaughtText(Plan.Teaches, UCataclysmDropRoll::LoadAffixTable(), Plan.TeachesEnchantments,
										UCataclysmDropRoll::LoadPositiveEnchantmentTable())));
	}

	FCataclysmAutoLootTally One;
	One.Dismantled = 1;
	One.Enchantments = Plan.TeachesEnchantments.Num();
	One.Given = MoveTemp(Plan);
	Taken.Add(One);
	return true;
}

void FCataclysmAutoLoot::HandOver()
{
	if (Taken.Pieces() == 0)
	{
		return;
	}

	// THE MATERIALS, ONE ADD FOR EACH KIND: every add writes the records. The stores refuse nothing for room (#2849).
	const ACataclysmPlayerCharacter* Character = UCataclysmForgeCraft::CharacterIn(World);
	if (UCataclysmInventoryComponent* Bag = Character != nullptr ? Character->GetInventory() : nullptr)
	{
		TMap<FName, int32> Materials;
		Materials.Add(FName(UCataclysmForge::SchematicFragmentsRow), Taken.Given.Fragments);
		Materials.Add(FName(UCataclysmForge::DismantlingDustRow), Taken.Given.Dust);
		for (const TArray<FName>* Stones : {&Taken.Given.RefundStones, &Taken.Given.BaseStones})
		{
			for (const FName& Stone : *Stones)
			{
				++Materials.FindOrAdd(Stone);
			}
		}
		for (const TPair<FName, int32>& Each : Materials)
		{
			if (Each.Value > 0)
			{
				Bag->AddMaterial(Each.Key, Each.Value);
			}
		}
		for (const TPair<FName, ECataclysmRarity>& Gem : Taken.Given.Gems)
		{
			Bag->AddGems(Gem.Key, Gem.Value, 1);
		}
	}

	FCataclysmPlayLoopLog::Say(Taken.Text());
	if (ACataclysmPlayerState* State = Character != nullptr ? Character->GetPlayerState<ACataclysmPlayerState>() : nullptr)
	{
		State->NoteAutoLoot(Taken);
	}

	// AND SAVED ONCE FOR THE LOT: the account when its gold or its learning changed; and the character's own record, which
	// holds the bag and a Solo Self-Found character's gold and learning.
	if (bAccountChanged)
	{
		UCataclysmSaveWriter::NoteTriggerIn(World, ECataclysmSaveTrigger::AccountChanged);
	}
	UCataclysmSaveWriter::NoteTriggerIn(World, ECataclysmSaveTrigger::InventoryChanged);
}

FString FCataclysmAutoLoot::DisplayLine(const UAbilitySystemComponent* Holder)
{
	const ACataclysmPlayerState* State = Holder ? Cast<ACataclysmPlayerState>(Holder->GetOwnerActor()) : nullptr;
	const UWorld* InWorld = State ? State->GetWorld() : nullptr;
	return InWorld ? State->AutoLootLineAt(InWorld->GetTimeSeconds()) : FString();
}
