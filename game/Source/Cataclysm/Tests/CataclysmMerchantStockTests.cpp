// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmMerchant.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Tests/CataclysmSaveFixtures.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmTestRun.h"

/**
 * The merchant's stock, buying, buying back and their saving. Crafting slice 5, approved by the owner on 2026-12-17:
 * a stock that restocks after every walk, one piece for every gear slot, rarity and affixes unknown until bought, rolled
 * one difficulty tier above the walk that ended (at most tier 8); and a buy back list "in case of accidental sales".
 *
 * WHAT IS NOT COVERED HERE, said plainly: the screen's three tabs and the Shift + click rule, which the screen slice
 * tests (`Cataclysm.MerchantScreen.`); and that `ACataclysmDungeonGameMode::ReturnToTheCapital` and
 * `EnterThePendingWalkIfReady` call the restock and the forgetting, in that order against the record's writing, which
 * `tools/tests/test_the_merchant_is_wired_in.py` reads out of the C++. Those two calls are tested here as functions.
 */
namespace CataclysmMerchantStockTest
{
	using FMerchant = UCataclysmMerchant;

	/** A piece with one affix at `Tier` and an upgrade level, so pieces can be told apart and priced. */
	FCataclysmItem PieceAt(int32 Tier, int32 GearLevel, const TCHAR* Base = TEXT("Gloves_Handwraps"))
	{
		FCataclysmItem Item;
		Item.Base = FName(Base);
		Item.GearLevel = GearLevel;
		FCataclysmRolledAffix Rolled;
		Rolled.Affix = FName(TEXT("Affix_0"));
		Rolled.Tier = Tier;
		Item.Affixes.Add(Rolled);
		return Item;
	}

	/** Whether two pieces are the same piece, field for field as far as a test can tell them apart. */
	bool SamePiece(const FCataclysmItem& A, const FCataclysmItem& B)
	{
		if (A.Base != B.Base || A.GearLevel != B.GearLevel || A.EnchantmentCount != B.EnchantmentCount
			|| A.Affixes.Num() != B.Affixes.Num() || A.Enchantments.Num() != B.Enchantments.Num()
			|| A.Sockets.Num() != B.Sockets.Num() || A.bExalted != B.bExalted
			|| A.RoughDraftAffix.Affix != B.RoughDraftAffix.Affix || A.RoughDraftAffix.Tier != B.RoughDraftAffix.Tier
			|| A.RoughDraftAffix.Roll != B.RoughDraftAffix.Roll)
		{
			return false;
		}
		for (int32 Index = 0; Index < A.Affixes.Num(); ++Index)
		{
			if (A.Affixes[Index].Affix != B.Affixes[Index].Affix || A.Affixes[Index].Tier != B.Affixes[Index].Tier
				|| A.Affixes[Index].Roll != B.Affixes[Index].Roll)
			{
				return false;
			}
		}
		for (int32 Index = 0; Index < A.Enchantments.Num(); ++Index)
		{
			if (A.Enchantments[Index].Positive != B.Enchantments[Index].Positive
				|| A.Enchantments[Index].Negative != B.Enchantments[Index].Negative)
			{
				return false;
			}
		}
		return true;
	}

	/** The cell of the bag holding a piece the same as `Item`, or INDEX_NONE. */
	int32 CellHolding(const UCataclysmInventoryComponent& Bag, const FCataclysmItem& Item)
	{
		for (int32 Cell = 0; Cell < UCataclysmInventoryComponent::SlotCount; ++Cell)
		{
			const FCataclysmItem* Held = Bag.ItemAt(Cell);
			if (Held != nullptr && !UCataclysmInventoryComponent::SlotIsEmpty(*Held) && SamePiece(*Held, Item))
			{
				return Cell;
			}
		}
		return INDEX_NONE;
	}

	struct FStockScene
	{
		UWorld* World = nullptr;
		UCataclysmGameInstance* Instance = nullptr;
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmEmpireRun* Run = nullptr;
		FCataclysmCharacterPartition Partition;

		bool IsUsable() const
		{
			return World && Instance && State && Character && Character->GetInventory() && Character->GetEquipment()
				&& Run && Run->Clock;
		}
		UCataclysmInventoryComponent* Bag() const { return Character->GetInventory(); }
		UCataclysmAccountSave* Account() const { return Instance != nullptr ? Instance->AccountFor(Partition) : nullptr; }
		void Destroy() const
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}
	};

	/**
	 * A world with a possessed player holding `Gold` (its own when Solo Self-Found, else nothing of its own) and a run
	 * with no walk under way; nothing carried, nothing worn, no stock and no sales.
	 */
	FStockScene MakeScene(int64 Gold, bool bSoloSelfFound = true)
	{
		FStockScene Out;
		Out.Partition.Lethality = ECataclysmLethality::Standard;
		Out.Partition.Population = ECataclysmPopulation::Offline;
		Out.Partition.bSoloSelfFound = bSoloSelfFound;
		Out.World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Out.World)
		{
			return Out;
		}
		Out.Instance = NewObject<UCataclysmGameInstance>();
		Out.World->SetGameInstance(Out.Instance);
		Out.State = Out.World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = Out.World->SpawnActor<APlayerController>();
		Out.Character = Out.World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (Out.State && Controller && Out.Character)
		{
			Controller->SetPlayerState(Out.State);
			Controller->Possess(Out.Character);
			Out.State->SetIdentity(TEXT("Trader"), Out.Partition);
			Out.State->SetOwnGold(bSoloSelfFound ? Gold : 0);
		}
		Out.Run = NewObject<UCataclysmEmpireRun>(Out.Instance);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Out.Run->Begin(/* InSeed */ 5, ECataclysmSurgeMode::Static, /* LethalityRung */ 0);
		Out.Instance->EmpireRun = Out.Run;
		if (Out.Character && Out.Character->GetInventory() && Out.Character->GetEquipment())
		{
			Out.Character->GetInventory()->RemoveEverything();
			Out.Character->GetEquipment()->RestoreWornGear({});
		}
		if (!bSoloSelfFound && Out.Account() != nullptr)
		{
			Out.Account()->Gold = Gold;
		}
		return Out;
	}

	/** A stock of the given pieces at a tier and seed, none bought, put straight on the player state. */
	void GiveStock(ACataclysmPlayerState& State, const TArray<FCataclysmItem>& Pieces, int32 Tier, int32 Seed = 0)
	{
		TArray<FCataclysmMerchantStockPiece> Stock;
		for (const FCataclysmItem& Item : Pieces)
		{
			FCataclysmMerchantStockPiece Piece;
			Piece.Item = Item;
			Stock.Add(Piece);
		}
		State.SetMerchantStock(Stock, Tier, Seed);
	}

	/** The base table's row for a piece, or null. */
	const FCataclysmItemBaseRow* BaseOf(const FCataclysmItem& Item)
	{
		const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
		return Bases != nullptr ? Bases->FindRow<FCataclysmItemBaseRow>(Item.Base, TEXT("MerchantStockTest")) : nullptr;
	}
}

// =====================================================================================================================
// Cataclysm.MerchantStock.  What the stock is, and when it is rolled.
// =====================================================================================================================

/**
 * A walk at tier 2 ends: the stock is fourteen pieces rolled at tier 3, none bought. One piece for each of the ten
 * slots that are not weapons, each slot once, and four weapons of four different weapon types. CONTROL: the base table
 * has ten such slots and more than four weapon types. Prints "STOCK".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantStockFourteenTest,
	"Cataclysm.MerchantStock.AWalksEndRestocksFourteenPiecesOneTierAbove",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMerchantStockFourteenTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantStockTest;
	FStockScene Scene = MakeScene(0);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("set-up: the item base table loads"), Bases))
	{
		return false;
	}
	TSet<FString> TableSlots;
	TSet<FString> TableWeaponTypes;
	Bases->ForeachRow<FCataclysmItemBaseRow>(TEXT("MerchantStockTest"),
		[&](const FName&, const FCataclysmItemBaseRow& Row)
		{
			if (Row.Slot == FMerchant::WeaponSlot)
			{
				TableWeaponTypes.Add(Row.WeaponType);
			}
			else if (!Row.Slot.IsEmpty())
			{
				TableSlots.Add(Row.Slot);
			}
		});
	TestEqual(TEXT("CONTROL: the base table has ten slots that are not weapons"), TableSlots.Num(), 10);
	TestTrue(TEXT("CONTROL: and more than four weapon types, so four can differ by choice"),
			 TableWeaponTypes.Num() > FMerchant::WeaponsInStock);

	const bool bRestocked = FMerchant::Restock(*Scene.State, /*WalkTier*/ 2, /*Seed*/ 48);
	const TArray<FCataclysmMerchantStockPiece>& Stock = Scene.State->GetMerchantStock();
	TMap<FString, int32> SlotsSeen;
	TSet<FString> WeaponTypesSeen;
	int32 Weapons = 0;
	int32 Bought = 0;
	TArray<FString> Said;
	for (const FCataclysmMerchantStockPiece& Piece : Stock)
	{
		const FCataclysmItemBaseRow* Row = BaseOf(Piece.Item);
		Said.Add(Row != nullptr ? FString::Printf(TEXT("%s/%s"), *Row->Slot, *Row->WeaponType) : TEXT("NO BASE"));
		Bought += Piece.bBought ? 1 : 0;
		if (Row == nullptr)
		{
			continue;
		}
		if (Row->Slot == FMerchant::WeaponSlot)
		{
			++Weapons;
			WeaponTypesSeen.Add(Row->WeaponType);
		}
		else
		{
			SlotsSeen.FindOrAdd(Row->Slot) += 1;
		}
	}
	AddInfo(FString::Printf(TEXT("STOCK: restocked %s, %d pieces at tier %d: %s"), bRestocked ? TEXT("yes") : TEXT("NO"),
							Stock.Num(), Scene.State->GetMerchantStockTier(), *FString::Join(Said, TEXT(", "))));

	TestTrue(TEXT("the restock rolled"), bRestocked);
	TestEqual(TEXT("**fourteen pieces**"), Stock.Num(), 14);
	TestEqual(TEXT("**at tier 3, one above the walk's tier 2**"), Scene.State->GetMerchantStockTier(), 3);
	TestEqual(TEXT("none bought"), Bought, 0);
	TestEqual(TEXT("**every slot that is not a weapon has a piece**"), SlotsSeen.Num(), TableSlots.Num());
	bool bEachOnce = true;
	for (const TPair<FString, int32>& Seen : SlotsSeen)
	{
		bEachOnce &= Seen.Value == 1;
	}
	TestTrue(TEXT("**each of them one piece**"), bEachOnce);
	TestEqual(TEXT("**four weapons**"), Weapons, FMerchant::WeaponsInStock);
	TestEqual(TEXT("**of four different weapon types**"), WeaponTypesSeen.Num(), FMerchant::WeaponsInStock);
	return true;
}

/**
 * The stock's tier is one above the walk's, at most 8 and at least 1: walks at 1, 2, 7, 8 and 0 give 2, 3, 8, 8 and 1.
 * A restock after a tier 8 walk is rolled at 8.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantStockTopTierTest,
	"Cataclysm.MerchantStock.TheStockTierStopsAtEight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMerchantStockTopTierTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantStockTest;
	TestEqual(TEXT("after tier 1, tier 2"), FMerchant::StockTierAfter(1), 2);
	TestEqual(TEXT("after tier 2, tier 3"), FMerchant::StockTierAfter(2), 3);
	TestEqual(TEXT("after tier 7, tier 8"), FMerchant::StockTierAfter(7), 8);
	TestEqual(TEXT("**after tier 8, still tier 8**"), FMerchant::StockTierAfter(8), 8);
	TestEqual(TEXT("a tier below 1 is read as the lowest"), FMerchant::StockTierAfter(0), 1);

	FStockScene Scene = MakeScene(0);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	TestTrue(TEXT("a restock after a tier 8 walk rolls"), FMerchant::Restock(*Scene.State, 8, /*Seed*/ 8));
	TestEqual(TEXT("**at tier 8**"), Scene.State->GetMerchantStockTier(), 8);
	return true;
}

/**
 * The pieces roll as drops at the stock's tier with no magic find. 300 restocks after a tier 2 walk give 4,200 pieces
 * at tier 3. Their Masterful share is within three standard errors of tier 3's exact share with no magic find
 * (`UCataclysmDropRoll::RarityDistribution`, 8.35%), and more than ten standard errors from tier 2's (2.99%), so the
 * test tells the stock's tier from the walk's. CONTROL: the two exact shares differ. Prints "STOCK RARITY".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantStockRarityTest,
	"Cataclysm.MerchantStock.ThePiecesRollAtTheStockTierWithNoMagicFind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMerchantStockRarityTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantStockTest;
	const UDataTable* Rarities = UCataclysmDropRoll::LoadGearRarityTable();
	if (!TestNotNull(TEXT("set-up: the gear rarity table loads"), Rarities))
	{
		return false;
	}
	TArray<float> AtStock;
	TArray<float> AtWalk;
	UCataclysmDropRoll::RarityDistribution(Rarities, 3, 0.0f, AtStock);
	UCataclysmDropRoll::RarityDistribution(Rarities, 2, 0.0f, AtWalk);
	const int32 Masterful = static_cast<int32>(ECataclysmRarity::Masterful);
	const double Expected = AtStock[Masterful];
	const double AtTheWalksTier = AtWalk[Masterful];
	TestTrue(TEXT("CONTROL: tier 3's Masterful share is above tier 2's"), Expected > AtTheWalksTier + 0.03);

	FStockScene Scene = MakeScene(0);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	constexpr int32 Restocks = 300;
	int32 Pieces = 0;
	int32 Masterfuls = 0;
	int32 Unread = 0;
	for (int32 Index = 0; Index < Restocks; ++Index)
	{
		if (!FMerchant::Restock(*Scene.State, /*WalkTier*/ 2, /*Seed*/ 2026 + Index))
		{
			AddError(FString::Printf(TEXT("restock %d did not roll"), Index));
			return false;
		}
		for (const FCataclysmMerchantStockPiece& Piece : Scene.State->GetMerchantStock())
		{
			ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
			if (!UCataclysmItemModifiers::RarityOfItem(Piece.Item, Rarity))
			{
				++Unread;
				continue;
			}
			++Pieces;
			Masterfuls += Rarity == ECataclysmRarity::Masterful ? 1 : 0;
		}
	}
	const double Share = Pieces > 0 ? static_cast<double>(Masterfuls) / Pieces : 0.0;
	const double Error = FMath::Sqrt(Expected * (1.0 - Expected) / FMath::Max(1, Pieces));
	AddInfo(FString::Printf(TEXT("STOCK RARITY: %d pieces (%d unread), %d Masterful, %.4f; tier 3 exact %.4f, tier 2 "
								 "exact %.4f, standard error %.4f: %.1f from tier 3, %.1f from tier 2"),
							Pieces, Unread, Masterfuls, Share, Expected, AtTheWalksTier, Error,
							FMath::Abs(Share - Expected) / Error, FMath::Abs(Share - AtTheWalksTier) / Error));
	TestEqual(TEXT("every piece's rarity was read"), Unread, 0);
	TestEqual(TEXT("fourteen pieces a restock"), Pieces, Restocks * 14);
	TestTrue(TEXT("**the Masterful share is within three standard errors of tier 3's**"),
			 FMath::Abs(Share - Expected) <= 3.0 * Error);
	TestTrue(TEXT("**and more than ten from tier 2's**"), FMath::Abs(Share - AtTheWalksTier) > 10.0 * Error);
	return true;
}

/**
 * Every piece of a stock costs its tier's price: 650, 850, 1,050, 1,200, 1,350, 1,500, 1,650 and 1,750 at tiers 1 to
 * 8, three times `docs/DECISIONS.md`'s mean sell value rounded to 50
 * (`tools/tests/test_the_merchant_buy_price_is_three_times_the_mean_sell_value.py` holds the arithmetic). A tier
 * outside 1 to 8 reads as the nearer end. MEASURED BESIDE
 * IT, as a check on the table rather than a definition: three times the mean sell value of 4,200 stock pieces at tier 3
 * is within 10% of 1,050. Prints "STOCK PRICE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantStockPriceTest,
	"Cataclysm.MerchantStock.ThePriceIsThreeTimesTheTiersMeanSellValue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMerchantStockPriceTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantStockTest;
	const int64 Prices[] = {650, 850, 1050, 1200, 1350, 1500, 1650, 1750};
	for (int32 Tier = 1; Tier <= 8; ++Tier)
	{
		TestEqual(*FString::Printf(TEXT("**tier %d's price**"), Tier), FMerchant::BuyPriceAt(Tier), Prices[Tier - 1]);
	}
	TestEqual(TEXT("tier 0 reads as tier 1"), FMerchant::BuyPriceAt(0), static_cast<int64>(650));
	TestEqual(TEXT("tier 9 reads as tier 8"), FMerchant::BuyPriceAt(9), static_cast<int64>(1750));

	FStockScene Scene = MakeScene(0);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	int64 Total = 0;
	int32 Pieces = 0;
	// THE TIER EACH RESTOCK RECORDED, which is the tier its pieces were rolled at: printed as measured beside the
	// expected 3, so the line cannot say "tier 3" when they rolled at another (the coordinator, 2026-12-18, after the
	// guard proof that rolled them at tier 2 printed "at tier 3").
	int32 LowestTier = TNumericLimits<int32>::Max();
	int32 HighestTier = TNumericLimits<int32>::Lowest();
	for (int32 Index = 0; Index < 300; ++Index)
	{
		if (!FMerchant::Restock(*Scene.State, /*WalkTier*/ 2, /*Seed*/ 1050 + Index))
		{
			AddError(TEXT("a restock did not roll"));
			return false;
		}
		LowestTier = FMath::Min(LowestTier, Scene.State->GetMerchantStockTier());
		HighestTier = FMath::Max(HighestTier, Scene.State->GetMerchantStockTier());
		for (const FCataclysmMerchantStockPiece& Piece : Scene.State->GetMerchantStock())
		{
			Total += FMerchant::SellValueOf(Piece.Item);
			++Pieces;
		}
	}
	const double Mean = Pieces > 0 ? static_cast<double>(Total) / Pieces : 0.0;
	const FString Rolled = LowestTier == HighestTier ? FString::Printf(TEXT("%d"), LowestTier)
													 : FString::Printf(TEXT("%d to %d"), LowestTier, HighestTier);
	AddInfo(FString::Printf(TEXT("STOCK PRICE: %d pieces rolled at tier %s (expected 3), mean sell value %.1f, three "
								 "times it %.0f, tier 3's price %lld"),
							Pieces, *Rolled, Mean, 3.0 * Mean, FMerchant::BuyPriceAt(3)));
	TestTrue(TEXT("**three times the stock's mean sell value is within 10% of tier 3's price**"),
			 FMath::Abs(3.0 * Mean - 1050.0) <= 105.0);
	return true;
}

/**
 * A character that has never had a stock gets one when the merchant first asks (`EnsureStock`): one tier above its
 * difficulty tier, so a tier 1 character's is tier 2 and a tier 5 character's tier 6. Asked again, it keeps the stock
 * it has. The coordinating session's ruling of 2026-12-17.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantStockFirstTest,
	"Cataclysm.MerchantStock.AFirstStockIsOneTierAboveTheCharacters",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMerchantStockFirstTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantStockTest;
	FStockScene Scene = MakeScene(0);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: a new character is at tier 1"), Scene.State->GetDifficultyTier(), 1);
	TestEqual(TEXT("CONTROL: and has no stock"), Scene.State->GetMerchantStockTier(), 0);
	TestTrue(TEXT("the first ask rolls a stock"), FMerchant::EnsureStock(*Scene.State, /*Seed*/ 1));
	TestEqual(TEXT("**at tier 2**"), Scene.State->GetMerchantStockTier(), 2);
	TestEqual(TEXT("of fourteen pieces"), Scene.State->GetMerchantStock().Num(), 14);

	const FCataclysmItem First = Scene.State->GetMerchantStock()[0].Item;
	TestFalse(TEXT("**a second ask rolls nothing**"), FMerchant::EnsureStock(*Scene.State, /*Seed*/ 2));
	TestTrue(TEXT("and the stock is the one it had"), SamePiece(Scene.State->GetMerchantStock()[0].Item, First));

	Scene.State->SetMerchantStock({}, 0, 0);
	Scene.State->SetDifficultyTier(5);
	TestTrue(TEXT("a tier 5 character with no stock gets one"), FMerchant::EnsureStock(*Scene.State, /*Seed*/ 3));
	TestEqual(TEXT("**at tier 6**"), Scene.State->GetMerchantStockTier(), 6);
	return true;
}

/**
 * A restock keeps its seed with the stock, and the tier and seed kept roll the same fourteen pieces again: how a test or
 * a reported bug reproduces a stock from a character record (`MerchantStockTier`, `MerchantStockSeed`). CONTROL: the
 * next seed rolls a different stock, so "the same" is not every stock. Prints "STOCK SEED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantStockSeedTest,
	"Cataclysm.MerchantStock.TheKeptSeedRollsTheSameStockAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMerchantStockSeedTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantStockTest;
	FStockScene Scene = MakeScene(0);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	TestTrue(TEXT("set-up: a restock rolls"), FMerchant::Restock(*Scene.State, /*WalkTier*/ 2, /*Seed*/ 777));
	TestEqual(TEXT("**the seed is kept with the stock**"), Scene.State->GetMerchantStockSeed(), 777);
	const TArray<FCataclysmMerchantStockPiece> Kept = Scene.State->GetMerchantStock();

	auto Same = [](const TArray<FCataclysmMerchantStockPiece>& A, const TArray<FCataclysmMerchantStockPiece>& B)
	{
		bool bSame = A.Num() == B.Num();
		for (int32 Index = 0; bSame && Index < A.Num(); ++Index)
		{
			bSame = SamePiece(A[Index].Item, B[Index].Item);
		}
		return bSame;
	};
	FRandomStream Again(Scene.State->GetMerchantStockSeed());
	TArray<FCataclysmMerchantStockPiece> Rolled;
	const bool bRolled = FMerchant::RollStock(Scene.State->GetMerchantStockTier(), Again, Rolled);
	FRandomStream Next(778);
	TArray<FCataclysmMerchantStockPiece> Other;
	FMerchant::RollStock(Scene.State->GetMerchantStockTier(), Next, Other);
	AddInfo(FString::Printf(TEXT("STOCK SEED: kept %d at tier %d; rolled again %s, %s; seed 778 %s"),
							Scene.State->GetMerchantStockSeed(), Scene.State->GetMerchantStockTier(),
							bRolled ? TEXT("yes") : TEXT("NO"), Same(Kept, Rolled) ? TEXT("the same") : TEXT("DIFFERS"),
							Same(Kept, Other) ? TEXT("THE SAME") : TEXT("differs")));
	TestTrue(TEXT("the kept tier and seed roll"), bRolled);
	TestTrue(TEXT("**the same fourteen pieces, in the same order**"), Same(Kept, Rolled));
	TestFalse(TEXT("CONTROL: the next seed rolls a different stock"), Same(Kept, Other));
	return true;
}

/**
 * The call a walk's end makes (`RestockAfterAWalk`, from `ACataclysmDungeonGameMode::ReturnToTheCapital`) restocks the
 * character playing in the world, one tier above the walk's, and replaces the stock it had: a stock with a bought
 * piece at tier 2 becomes a new one at tier 5 after a tier 4 walk, nothing bought. With no character playing, nothing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantStockWalkEndTest,
	"Cataclysm.MerchantStock.TheWalksEndCallRestocksTheCharacterPlaying",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMerchantStockWalkEndTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantStockTest;
	TestFalse(TEXT("with no world, nothing"), FMerchant::RestockAfterAWalk(nullptr, 4));
	FStockScene Scene = MakeScene(0);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	GiveStock(*Scene.State, {PieceAt(1, 0)}, 2);
	Scene.State->EditMerchantStock()[0].bBought = true;
	TestTrue(TEXT("the walk's end restocks"), FMerchant::RestockAfterAWalk(Scene.World, /*WalkTier*/ 4));
	TestEqual(TEXT("**at tier 5**"), Scene.State->GetMerchantStockTier(), 5);
	TestEqual(TEXT("**fourteen new pieces**"), Scene.State->GetMerchantStock().Num(), 14);
	bool bAnyBought = false;
	for (const FCataclysmMerchantStockPiece& Piece : Scene.State->GetMerchantStock())
	{
		bAnyBought |= Piece.bBought;
	}
	TestFalse(TEXT("**none of them bought**"), bAnyBought);
	return true;
}

// =====================================================================================================================
// Cataclysm.MerchantBuy.  Buying a piece of the stock.
// =====================================================================================================================

/**
 * A Solo Self-Found player with 2,000 gold buys the first piece of a tier 3 stock: 1,050 is paid, 950 held, the piece
 * is in the bag as it was in the stock, and it is marked bought. Prints "BUY".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantBuyTest,
	"Cataclysm.MerchantBuy.BuyingPaysAndPutsThePieceInTheBag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMerchantBuyTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantStockTest;
	FStockScene Scene = MakeScene(2000);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	const FCataclysmItem Offered = PieceAt(4, 0, TEXT("Head_Helm"));
	GiveStock(*Scene.State, {Offered, PieceAt(1, 0)}, 3);
	int64 Gold = 0;
	FString Message;
	const bool bBought = FMerchant::Buy(Scene.World, 0, Gold, Message);
	AddInfo(FString::Printf(TEXT("BUY: %s, paid %lld, %lld held, said \"%s\""), bBought ? TEXT("bought") : TEXT("REFUSED"),
							Gold, Scene.State->GetOwnGold(), *Message));
	TestTrue(TEXT("the piece is bought"), bBought);
	TestEqual(TEXT("**1,050 paid**"), Gold, static_cast<int64>(1050));
	TestEqual(TEXT("**950 held**"), Scene.State->GetOwnGold(), static_cast<int64>(950));
	TestNotEqual(TEXT("**the piece is in the bag, as it was in the stock**"), CellHolding(*Scene.Bag(), Offered),
				 static_cast<int32>(INDEX_NONE));
	TestTrue(TEXT("**it is marked bought**"), Scene.State->GetMerchantStock()[0].bBought);
	TestFalse(TEXT("the other piece is not"), Scene.State->GetMerchantStock()[1].bBought);
	TestTrue(TEXT("the message names the purchase"),
			 Message.StartsWith(TEXT("Bought ")) && Message.EndsWith(TEXT(" for 1,050 gold.")));
	return true;
}

/** A bought piece is refused the second time, with its sentence, and no more gold is taken. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantBuyTwiceTest,
	"Cataclysm.MerchantBuy.ABoughtPieceCannotBeBoughtAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMerchantBuyTwiceTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantStockTest;
	FStockScene Scene = MakeScene(5000);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	GiveStock(*Scene.State, {PieceAt(2, 0)}, 1);
	int64 Gold = 0;
	FString Message;
	TestTrue(TEXT("CONTROL: the first purchase is made"), FMerchant::Buy(Scene.World, 0, Gold, Message));
	TestEqual(TEXT("CONTROL: for 650"), Scene.State->GetOwnGold(), static_cast<int64>(4350));
	TestFalse(TEXT("**the second is refused**"), FMerchant::Buy(Scene.World, 0, Gold, Message));
	TestEqual(TEXT("with its sentence"), Message, FString(FMerchant::BoughtAlreadyRefusal));
	TestEqual(TEXT("**and no more gold was taken**"), Scene.State->GetOwnGold(), static_cast<int64>(4350));
	TestEqual(TEXT("**nor a second piece carried**"), FMerchant::CarriedPiecesOf(Scene.Character).Num(), 1);
	TestFalse(TEXT("a piece the stock does not have is refused"), FMerchant::Buy(Scene.World, 14, Gold, Message));
	TestEqual(TEXT("with its sentence"), Message, FString(FMerchant::NothingForSaleRefusal));
	return true;
}

/**
 * With every cell of the bag holding a piece, buying is refused before any gold moves: the gold held is the same, the
 * piece is not marked bought. CONTROL: the bag says it is full.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantBuyFullBagTest,
	"Cataclysm.MerchantBuy.AFullBagIsRefusedAndTakesNoGold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMerchantBuyFullBagTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantStockTest;
	FStockScene Scene = MakeScene(5000);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	for (int32 Cell = 0; Cell < UCataclysmInventoryComponent::SlotCount; ++Cell)
	{
		Scene.Bag()->AddItem(PieceAt(1, Cell % 10));
	}
	TestTrue(TEXT("CONTROL: the bag is full"), Scene.Bag()->IsFull());
	GiveStock(*Scene.State, {PieceAt(3, 0)}, 1);
	int64 Gold = 0;
	FString Message;
	TestFalse(TEXT("**the purchase is refused**"), FMerchant::Buy(Scene.World, 0, Gold, Message));
	TestEqual(TEXT("**with the full bag's sentence**"), Message, FString(FMerchant::BagFullRefusal));
	TestEqual(TEXT("**no gold was taken**"), Scene.State->GetOwnGold(), static_cast<int64>(5000));
	TestFalse(TEXT("**the piece is not bought**"), Scene.State->GetMerchantStock()[0].bBought);
	return true;
}

/** With 1,049 gold, a 1,050 piece is refused, saying what it costs and what is held; nothing moves. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantBuyShortTest,
	"Cataclysm.MerchantBuy.TooLittleGoldIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMerchantBuyShortTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantStockTest;
	FStockScene Scene = MakeScene(1049);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	GiveStock(*Scene.State, {PieceAt(3, 0)}, 3);
	int64 Gold = 0;
	FString Message;
	TestFalse(TEXT("**the purchase is refused**"), FMerchant::Buy(Scene.World, 0, Gold, Message));
	TestEqual(TEXT("**saying what it costs and what is held**"), Message,
			  FString(TEXT("That costs 1,050 gold, and you hold 1,049 gold.")));
	TestEqual(TEXT("no gold was taken"), Scene.State->GetOwnGold(), static_cast<int64>(1049));
	TestFalse(TEXT("the piece is not bought"), Scene.State->GetMerchantStock()[0].bBought);
	TestEqual(TEXT("nothing is carried"), FMerchant::CarriedPiecesOf(Scene.Character).Num(), 0);

	Scene.State->SetOwnGold(1050);
	TestTrue(TEXT("CONTROL: with exactly 1,050 it is bought"), FMerchant::Buy(Scene.World, 0, Gold, Message));
	TestEqual(TEXT("CONTROL: leaving nothing"), Scene.State->GetOwnGold(), static_cast<int64>(0));
	return true;
}

/** During a walk, buying is refused with the walk sentence, and nothing moves. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantBuyWalkTest,
	"Cataclysm.MerchantBuy.BuyingIsRefusedDuringAWalk",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMerchantBuyWalkTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantStockTest;
	FStockScene Scene = MakeScene(5000);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	GiveStock(*Scene.State, {PieceAt(3, 0)}, 1);
	Scene.Run->Clock->EnterDungeon(/*DungeonId*/ 7);
	TestTrue(TEXT("CONTROL: a walk is under way"), Scene.Run->IsAWalkUnderWay());
	int64 Gold = 0;
	FString Message;
	TestFalse(TEXT("**the purchase is refused**"), FMerchant::Buy(Scene.World, 0, Gold, Message));
	TestEqual(TEXT("**with the walk sentence**"), Message, FString(FMerchant::WalkRefusal));
	TestEqual(TEXT("no gold was taken"), Scene.State->GetOwnGold(), static_cast<int64>(5000));
	TestFalse(TEXT("the piece is not bought"), Scene.State->GetMerchantStock()[0].bBought);
	return true;
}

/**
 * A Solo Self-Found character pays from its own gold; any other character from its lethality mode's account. Each
 * buys a 650 piece holding 1,000, and the other balance is untouched. Prints "BUY FROM".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantBuyFromTest,
	"Cataclysm.MerchantBuy.EachCharacterPaysFromTheGoldItHolds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMerchantBuyFromTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantStockTest;
	{
		FStockScene Scene = MakeScene(1000, /*bSoloSelfFound*/ true);
		ON_SCOPE_EXIT { Scene.Destroy(); };
		if (!TestTrue(TEXT("set-up: the Solo Self-Found scene was built"), Scene.IsUsable()))
		{
			return false;
		}
		GiveStock(*Scene.State, {PieceAt(3, 0)}, 1);
		int64 Gold = 0;
		FString Message;
		TestTrue(TEXT("the Solo Self-Found character buys"), FMerchant::Buy(Scene.World, 0, Gold, Message));
		TestEqual(TEXT("**from its own gold**"), Scene.State->GetOwnGold(), static_cast<int64>(350));
	}
	{
		FStockScene Scene = MakeScene(1000, /*bSoloSelfFound*/ false);
		ON_SCOPE_EXIT { Scene.Destroy(); };
		if (!TestTrue(TEXT("set-up: the account scene was built"), Scene.IsUsable() && Scene.Account() != nullptr))
		{
			return false;
		}
		GiveStock(*Scene.State, {PieceAt(3, 0)}, 1);
		int64 Gold = 0;
		FString Message;
		const bool bBought = FMerchant::Buy(Scene.World, 0, Gold, Message);
		AddInfo(FString::Printf(TEXT("BUY FROM: the account's character %s, account %lld, own %lld, said \"%s\""),
								bBought ? TEXT("bought") : TEXT("REFUSED"), Scene.Account()->Gold,
								Scene.State->GetOwnGold(), *Message));
		TestTrue(TEXT("the account's character buys"), bBought);
		TestEqual(TEXT("**from the account's gold**"), Scene.Account()->Gold, static_cast<int64>(350));
		TestEqual(TEXT("and none of its own"), Scene.State->GetOwnGold(), static_cast<int64>(0));
	}
	return true;
}

// =====================================================================================================================
// Cataclysm.MerchantBuyBack.  Buying back a recent sale.
// =====================================================================================================================

/**
 * A player with 100 gold sells a +3 piece with one tier 4 affix for 1,000 (400 + 600) and holds 1,100. The sale is on
 * the buy back list at 1,000. Buying it back pays 1,000, leaves 100, puts the same piece in the bag, and empties the
 * list. Prints "BUY BACK".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantBuyBackTest,
	"Cataclysm.MerchantBuyBack.ASaleCanBeBoughtBackAtItsSalePrice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMerchantBuyBackTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantStockTest;
	FStockScene Scene = MakeScene(100);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	const FCataclysmItem Sold = PieceAt(4, 3);
	const int32 Cell = Scene.Bag()->AddItem(Sold);
	int64 Gold = 0;
	FString Message;
	TestTrue(TEXT("CONTROL: the sale is made"), FMerchant::Sell(Scene.World, Cell, Gold, Message));
	TestEqual(TEXT("CONTROL: for 1,000, so 1,100 held"), Scene.State->GetOwnGold(), static_cast<int64>(1100));
	const TArray<FCataclysmMerchantSale>& Sales = Scene.State->GetMerchantBuyBack();
	if (!TestEqual(TEXT("**the sale is on the buy back list**"), Sales.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("**at the 1,000 it sold for**"), Sales[0].Price, static_cast<int64>(1000));
	TestTrue(TEXT("**as the piece it was**"), SamePiece(Sales[0].Item, Sold));

	const bool bBack = FMerchant::BuyBack(Scene.World, 0, Gold, Message);
	AddInfo(FString::Printf(TEXT("BUY BACK: %s, paid %lld, %lld held, said \"%s\""),
							bBack ? TEXT("bought back") : TEXT("REFUSED"), Gold, Scene.State->GetOwnGold(), *Message));
	TestTrue(TEXT("it is bought back"), bBack);
	TestEqual(TEXT("**for 1,000**"), Gold, static_cast<int64>(1000));
	TestEqual(TEXT("**leaving 100, as before the sale**"), Scene.State->GetOwnGold(), static_cast<int64>(100));
	TestNotEqual(TEXT("**the same piece is in the bag**"), CellHolding(*Scene.Bag(), Sold),
				 static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("**and the list is empty**"), Scene.State->GetMerchantBuyBack().Num(), 0);
	TestTrue(TEXT("the message names it"),
			 Message.StartsWith(TEXT("Bought back ")) && Message.EndsWith(TEXT(" for 1,000 gold.")));
	TestFalse(TEXT("a sale the list does not have is refused"), FMerchant::BuyBack(Scene.World, 0, Gold, Message));
	TestEqual(TEXT("with its sentence"), Message, FString(FMerchant::NoSaleRefusal));
	return true;
}

/**
 * An Exalted piece with four affixes and a Rough Draft affix in its own fifth slot (empire tree slices 6 and 7) is
 * sold, not refused: the merchant's limit is four in `Affixes`, and the fifth is held apart. It sells for its value
 * with the fifth affix's tier counted, and buying it back returns it with its fifth affix and its Exalted mark, for
 * what it sold for. CONTROL: five affixes in `Affixes` is not a piece the game makes, and is refused.
 * Prints "BUY BACK ROUGH DRAFT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantBuyBackRoughDraftTest,
	"Cataclysm.MerchantBuyBack.AnExaltedRoughDraftPieceComesBackAsItWasSold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMerchantBuyBackRoughDraftTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantStockTest;
	FStockScene Scene = MakeScene(0);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	FCataclysmItem Piece = PieceAt(4, 3);
	// A COPY OF THE FIRST AFFIX, not `Piece.Affixes[0]` itself: adding an element of an array to that array asserts in
	// `TArray` ("Attempting to use a container element ... which already comes from the container being modified"),
	// which stopped the merchant window of 2026-12-18.
	const FCataclysmRolledAffix First = Piece.Affixes[0];
	while (Piece.Affixes.Num() < UCataclysmItemValues::AffixSlotsPerPiece)
	{
		Piece.Affixes.Add(First);
	}
	FCataclysmItem WithoutTheFifth = Piece;
	Piece.bExalted = true;
	Piece.RoughDraftAffix.Affix = FName(TEXT("Affix_5"));
	Piece.RoughDraftAffix.Tier = 2;
	Piece.RoughDraftAffix.Roll = 0.25f;
	FCataclysmItem FiveInTheFour = WithoutTheFifth;
	FiveInTheFour.Affixes.Add(Piece.RoughDraftAffix);
	const int64 Worth = FMerchant::SellValueOf(Piece);
	const int64 WorthWithout = FMerchant::SellValueOf(WithoutTheFifth);

	const int32 Cell = Scene.Bag()->AddItem(Piece);
	int64 Gold = 0;
	FString Message;
	const bool bSold = FMerchant::Sell(Scene.World, Cell, Gold, Message);
	const int64 SoldFor = Gold;
	const TArray<FCataclysmMerchantSale> Sales = Scene.State->GetMerchantBuyBack();
	const bool bBack = FMerchant::BuyBack(Scene.World, 0, Gold, Message);
	const int32 BackAt = CellHolding(*Scene.Bag(), Piece);
	const FCataclysmItem* Back = BackAt != INDEX_NONE ? Scene.Bag()->ItemAt(BackAt) : nullptr;
	AddInfo(FString::Printf(TEXT("BUY BACK ROUGH DRAFT: worth %lld (%lld without the fifth); sold %s for %lld; %d on "
								 "the list; bought back %s for %lld; the piece back %s, Exalted %s, fifth affix %s; "
								 "five in the four worth %lld"),
							Worth, WorthWithout, bSold ? TEXT("yes") : TEXT("NO"), SoldFor, Sales.Num(),
							bBack ? TEXT("yes") : TEXT("NO"), Gold, Back ? TEXT("yes") : TEXT("NO"),
							Back && Back->bExalted ? TEXT("yes") : TEXT("no"),
							Back ? *Back->RoughDraftAffix.Affix.ToString() : TEXT("-"),
							FMerchant::SellValueOf(FiveInTheFour)));

	TestEqual(TEXT("**the fifth affix's tier is priced**"), Worth - WorthWithout,
			  FMerchant::GoldPerAffixTier * Piece.RoughDraftAffix.Tier);
	TestTrue(TEXT("**four affixes and a Rough Draft affix are sold, not refused**"), bSold);
	TestEqual(TEXT("**for the piece's worth**"), SoldFor, Worth);
	if (TestEqual(TEXT("it is on the buy back list"), Sales.Num(), 1))
	{
		TestEqual(TEXT("at what it sold for"), Sales[0].Price, Worth);
	}
	TestTrue(TEXT("it is bought back"), bBack);
	TestEqual(TEXT("**for what it sold for**"), Gold, Worth);
	TestEqual(TEXT("leaving no gold, as before the sale"), Scene.State->GetOwnGold(), static_cast<int64>(0));
	if (TestNotNull(TEXT("**the piece is in the bag**"), Back))
	{
		TestTrue(TEXT("**still Exalted**"), Back->bExalted);
		TestEqual(TEXT("**with its Rough Draft affix**"), Back->RoughDraftAffix.Affix, Piece.RoughDraftAffix.Affix);
		TestEqual(TEXT("**at its tier**"), Back->RoughDraftAffix.Tier, 2);
		TestEqual(TEXT("**and roll**"), Back->RoughDraftAffix.Roll, 0.25f);
		TestEqual(TEXT("and its four affixes"), Back->Affixes.Num(), UCataclysmItemValues::AffixSlotsPerPiece);
	}
	TestEqual(TEXT("CONTROL: five affixes in the four are worth nothing, so they are refused"),
			  FMerchant::SellValueOf(FiveInTheFour), static_cast<int64>(0));
	return true;
}

/**
 * Thirteen sales, of pieces at +0 to +12: the list keeps twelve, newest first. The first is the +12 and the last the
 * +1; the +0, the oldest, is gone.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantBuyBackTwelveTest,
	"Cataclysm.MerchantBuyBack.TheThirteenthSaleRemovesTheOldest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMerchantBuyBackTwelveTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantStockTest;
	FStockScene Scene = MakeScene(0);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	int32 Made = 0;
	for (int32 Level = 0; Level <= 12; ++Level)
	{
		const int32 Cell = Scene.Bag()->AddItem(PieceAt(1, Level));
		int64 Gold = 0;
		FString Message;
		Made += FMerchant::Sell(Scene.World, Cell, Gold, Message) ? 1 : 0;
	}
	TestEqual(TEXT("CONTROL: thirteen sales were made"), Made, 13);
	const TArray<FCataclysmMerchantSale>& Sales = Scene.State->GetMerchantBuyBack();
	if (!TestEqual(TEXT("**twelve are kept**"), Sales.Num(), FMerchant::BuyBackKept))
	{
		return false;
	}
	TestEqual(TEXT("**the newest first: the +12**"), Sales[0].Item.GearLevel, 12);
	TestEqual(TEXT("**the last kept is the +1**"), Sales.Last().Item.GearLevel, 1);
	bool bOldestKept = false;
	for (const FCataclysmMerchantSale& Sale : Sales)
	{
		bOldestKept |= Sale.Item.GearLevel == 0;
	}
	TestFalse(TEXT("**the +0, the oldest, is gone**"), bOldestKept);
	return true;
}

/**
 * Buying back is refused, before any gold moves, with a full bag and with too little gold; the sale stays on the list.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantBuyBackRefusedTest,
	"Cataclysm.MerchantBuyBack.AFullBagOrTooLittleGoldIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMerchantBuyBackRefusedTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantStockTest;
	FStockScene Scene = MakeScene(0);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	const int32 Cell = Scene.Bag()->AddItem(PieceAt(5, 0));
	int64 Gold = 0;
	FString Message;
	TestTrue(TEXT("CONTROL: a sale for 500"), FMerchant::Sell(Scene.World, Cell, Gold, Message) && Gold == 500);

	Scene.State->SetOwnGold(499);
	TestFalse(TEXT("**with 499 gold, refused**"), FMerchant::BuyBack(Scene.World, 0, Gold, Message));
	TestEqual(TEXT("saying what it costs and what is held"), Message,
			  FString(TEXT("That costs 500 gold, and you hold 499 gold.")));
	TestEqual(TEXT("no gold was taken"), Scene.State->GetOwnGold(), static_cast<int64>(499));

	Scene.State->SetOwnGold(5000);
	for (int32 Index = 0; Index < UCataclysmInventoryComponent::SlotCount; ++Index)
	{
		Scene.Bag()->AddItem(PieceAt(1, Index % 10));
	}
	TestTrue(TEXT("CONTROL: the bag is full"), Scene.Bag()->IsFull());
	TestFalse(TEXT("**with a full bag, refused**"), FMerchant::BuyBack(Scene.World, 0, Gold, Message));
	TestEqual(TEXT("with the full bag's sentence"), Message, FString(FMerchant::BagFullRefusal));
	TestEqual(TEXT("no gold was taken"), Scene.State->GetOwnGold(), static_cast<int64>(5000));
	TestEqual(TEXT("**the sale is still on the list**"), Scene.State->GetMerchantBuyBack().Num(), 1);
	return true;
}

/**
 * The call a walk's start makes (`ForgetSalesAtAWalksStart`, from `ACataclysmDungeonGameMode::
 * EnterThePendingWalkIfReady`) empties the buy back list, and leaves the stock as it was. A null state is nothing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantBuyBackWalkTest,
	"Cataclysm.MerchantBuyBack.AWalksStartEmptiesTheList",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMerchantBuyBackWalkTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantStockTest;
	FMerchant::ForgetSalesAtAWalksStart(nullptr);
	FStockScene Scene = MakeScene(0);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	GiveStock(*Scene.State, {PieceAt(1, 0), PieceAt(2, 0)}, 2);
	FMerchant::RememberSale(*Scene.State, PieceAt(3, 1), 300);
	FMerchant::RememberSale(*Scene.State, PieceAt(3, 2), 300);
	TestEqual(TEXT("CONTROL: two sales are on the list"), Scene.State->GetMerchantBuyBack().Num(), 2);
	FMerchant::ForgetSalesAtAWalksStart(Scene.State);
	TestEqual(TEXT("**a walk's start empties the list**"), Scene.State->GetMerchantBuyBack().Num(), 0);
	TestEqual(TEXT("**and leaves the stock**"), Scene.State->GetMerchantStock().Num(), 2);
	TestEqual(TEXT("at its tier"), Scene.State->GetMerchantStockTier(), 2);
	return true;
}

// =====================================================================================================================
// Cataclysm.MerchantSave.  The stock and the buy back list in the character record.
// =====================================================================================================================

/**
 * A stock of two at tier 4 with seed 4,321, the first bought, and two sales go into the character record (`CharacterFrom`), through its
 * JSON, and back onto a player state cleared of them (`CharacterInto`): the same pieces, the same marks, the same
 * tier and seed, the same sales at the same prices, in the same order. Prints "MERCHANT SAVE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantSaveTest,
	"Cataclysm.MerchantSave.TheStockAndTheBuyBackListSurviveASaveAndLoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMerchantSaveTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantStockTest;
	FStockScene Scene = MakeScene(0);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	const FCataclysmItem Helm = PieceAt(6, 2, TEXT("Head_Helm"));
	const FCataclysmItem Gloves = PieceAt(3, 5);
	GiveStock(*Scene.State, {Helm, Gloves}, 4, /*Seed*/ 4321);
	Scene.State->EditMerchantStock()[0].bBought = true;
	FMerchant::RememberSale(*Scene.State, PieceAt(2, 7), 1600);
	FMerchant::RememberSale(*Scene.State, PieceAt(1, 9), 1900);

	UCataclysmCharacterSave* Gathered = NewObject<UCataclysmCharacterSave>();
	Gathered->SchemaVersion = UCataclysmCharacterSave::SchemaVersionNow;
	TestTrue(TEXT("set-up: the character record is gathered"), FCataclysmSaveGather::CharacterFrom(*Scene.Character, *Gathered));
	FString Json;
	FString Error;
	if (!TestTrue(TEXT("set-up: it converts to JSON"), FCataclysmSaveStorage::ToJson(Gathered, Json, Error)))
	{
		AddError(Error);
		return false;
	}
	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	const UCataclysmCharacterSave* Read = Cast<UCataclysmCharacterSave>(FCataclysmSaveStorage::FromJson(
		Json, UCataclysmCharacterSave::StaticClass(), GetTransientPackage(), Result, Message));
	if (!TestNotNull(TEXT("set-up: and back"), Read))
	{
		AddError(Message);
		return false;
	}

	Scene.State->SetMerchantStock({}, 0, 0);
	Scene.State->SetMerchantBuyBack({});
	int32 SkillsRefused = 0;
	FString Why;
	FCataclysmSaveApply::CharacterInto(*Read, *Scene.Character, SkillsRefused, Why);
	const TArray<FCataclysmMerchantStockPiece>& Stock = Scene.State->GetMerchantStock();
	const TArray<FCataclysmMerchantSale>& Sales = Scene.State->GetMerchantBuyBack();
	AddInfo(FString::Printf(TEXT("MERCHANT SAVE: %d stock pieces at tier %d, %d sales; the JSON holds MerchantStock %s"),
							Stock.Num(), Scene.State->GetMerchantStockTier(), Sales.Num(),
							Json.Contains(TEXT("\"MerchantStock\"")) ? TEXT("yes") : TEXT("NO")));
	TestEqual(TEXT("**the stock's tier is back**"), Scene.State->GetMerchantStockTier(), 4);
	TestEqual(TEXT("**and its seed**"), Scene.State->GetMerchantStockSeed(), 4321);
	if (TestEqual(TEXT("**both pieces are back**"), Stock.Num(), 2))
	{
		TestTrue(TEXT("**the helm, as it was**"), SamePiece(Stock[0].Item, Helm));
		TestTrue(TEXT("**marked bought**"), Stock[0].bBought);
		TestTrue(TEXT("the gloves, as they were"), SamePiece(Stock[1].Item, Gloves));
		TestFalse(TEXT("not bought"), Stock[1].bBought);
	}
	if (TestEqual(TEXT("**both sales are back**"), Sales.Num(), 2))
	{
		TestEqual(TEXT("**newest first, at its price**"), Sales[0].Price, static_cast<int64>(1900));
		TestEqual(TEXT("the newest is the +9"), Sales[0].Item.GearLevel, 9);
		TestEqual(TEXT("the older at its price"), Sales[1].Price, static_cast<int64>(1600));
	}
	return true;
}

/**
 * The committed character file holds a stock of one bought piece at tier 3, seed 48, and one sale at 3,300 (CONTROL).
 * The same file with the four merchant fields taken out, as a record written before them is, still loads: with no
 * stock, at tier 0, which `EnsureStock` reads as never rolled, seed 0, and no sales. Prints "MERCHANT OLDER".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantSaveOlderTest,
	"Cataclysm.MerchantSave.ARecordWithoutThemReadsAsNoStockYet",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMerchantSaveOlderTest::RunTest(const FString&)
{
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Character_v19.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}
	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	const UCataclysmCharacterSave* Committed = Cast<UCataclysmCharacterSave>(FCataclysmSaveStorage::FromJson(
		Text, UCataclysmCharacterSave::StaticClass(), GetTransientPackage(), Result, Message));
	if (!TestNotNull(TEXT("set-up: the committed file loads"), Committed))
	{
		AddError(Message);
		return false;
	}
	TestEqual(TEXT("CONTROL: the committed file's stock is at tier 3"), Committed->MerchantStockTier, 3);
	TestEqual(TEXT("CONTROL: from seed 48"), Committed->MerchantStockSeed, 48);
	TestTrue(TEXT("CONTROL: of one bought piece"),
			 Committed->MerchantStock.Num() == 1 && Committed->MerchantStock[0].bBought);
	TestTrue(TEXT("CONTROL: and one sale at 3,300"),
			 Committed->MerchantBuyBack.Num() == 1 && Committed->MerchantBuyBack[0].Price == 3300);

	// THE OLDER SHAPE: each field's lines taken out, from its key to the line closing it at the record's own depth.
	FString Older = Text;
	for (const TCHAR* Key :
		 {TEXT("MerchantStock"), TEXT("MerchantStockTier"), TEXT("MerchantStockSeed"), TEXT("MerchantBuyBack")})
	{
		const FString Opening = FString::Printf(TEXT("\t\"%s\": "), Key);
		const int32 Start = Older.Find(Opening, ESearchCase::CaseSensitive);
		if (!TestNotEqual(*FString::Printf(TEXT("set-up: the file carries %s"), Key), Start, static_cast<int32>(INDEX_NONE)))
		{
			return false;
		}
		const bool bBlock = Older[Start + Opening.Len()] == TCHAR('[');
		int32 End = bBlock ? Older.Find(TEXT("\n\t],"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Start)
						   : Older.Find(TEXT(","), ESearchCase::CaseSensitive, ESearchDir::FromStart, Start);
		if (!TestNotEqual(*FString::Printf(TEXT("set-up: %s ends"), Key), End, static_cast<int32>(INDEX_NONE)))
		{
			return false;
		}
		End += bBlock ? 4 : 1;
		while (End < Older.Len() && (Older[End] == TCHAR('\r') || Older[End] == TCHAR('\n')))
		{
			++End;
		}
		Older = Older.Left(Start) + Older.Mid(End);
	}
	if (!TestFalse(TEXT("the older file really is missing the four fields"), Older.Contains(TEXT("Merchant"))))
	{
		return false;
	}
	const UCataclysmCharacterSave* Loaded = Cast<UCataclysmCharacterSave>(FCataclysmSaveStorage::FromJson(
		Older, UCataclysmCharacterSave::StaticClass(), GetTransientPackage(), Result, Message));
	AddInfo(FString::Printf(TEXT("MERCHANT OLDER: %s"), Loaded != nullptr ? TEXT("loads") : *Message));
	if (!TestNotNull(TEXT("**the file without them still loads**"), Loaded))
	{
		return false;
	}
	TestEqual(TEXT("**at tier 0, no stock yet**"), Loaded->MerchantStockTier, 0);
	TestEqual(TEXT("**seed 0**"), Loaded->MerchantStockSeed, 0);
	TestEqual(TEXT("**with no pieces**"), Loaded->MerchantStock.Num(), 0);
	TestEqual(TEXT("**and no sales**"), Loaded->MerchantBuyBack.Num(), 0);
	TestEqual(TEXT("and the rest of the record as it was: its level"), Loaded->Level, Committed->Level);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
