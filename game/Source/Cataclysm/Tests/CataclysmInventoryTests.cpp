// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestBag.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Tests for what a character carries. Issue #714.
 *
 * WHAT THE INTERESTING CASE IS, AND IT IS NOT ADDING AN ITEM. The bag is 20
 * cells by 12 since 2026-12-31, a piece takes the cells of its base, and one
 * that does not fit **stays on the floor**: there is no way out of a dungeon
 * partway through, so a full bag is a choice about what is worth carrying. That
 * makes the refusal the behaviour worth guarding, because a refusal that
 * silently succeeded would destroy the item and look like a successful pick-up.
 *
 * THE SIZE IS CHECKED FROM PYTHON AS WELL, by
 * `tools/tests/test_the_carried_bag_is_twenty_by_twelve_cells.py`, which reads
 * the constants out of the header as text and compares them against the design
 * document. Continuous integration compiles no C++, so the tests in this file do
 * not run on a pull request and that one does.
 */
namespace CataclysmInventoryTest
{
	static UWorld* MakeWorldThatHasBegunPlay()
	{
		return CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	}

	/** A component with no actor. The store needs no world, so most of these
	 *  tests need no world either. */
	UCataclysmInventoryComponent* MakeInventory()
	{
		return NewObject<UCataclysmInventoryComponent>(GetTransientPackage());
	}

	/** A slot of an old save: a piece, and no cells. */
	FCataclysmCarriedSlot SavedPiece(const TCHAR* Base)
	{
		FCataclysmCarriedSlot Slot;
		Slot.Item = CataclysmTestBag::PieceOf(Base);
		return Slot;
	}

	FIntPoint CornerOf(const UCataclysmInventoryComponent& Bag, int32 Slot)
	{
		return FIntPoint(Bag.GetSlots()[Slot].Column, Bag.GetSlots()[Slot].Row);
	}

	/**
	 * An item that is distinguishable from every other one this file makes. No table has its base, so it is one cell.
	 *
	 * THE BASE IS WHAT MAKES A SLOT NOT EMPTY, so it is what has to differ; the
	 * upgrade level rides along so a test can tell one stored item from another
	 * after they have been moved about.
	 */
	FCataclysmItem ItemNumber(int32 N)
	{
		FCataclysmItem Item;
		Item.Base = FName(*FString::Printf(TEXT("TestBase%d"), N));
		Item.GearLevel = N % 11;
		return Item;
	}
}

// ---------------------------------------------------------------------------
// The size, and what happens at the edge of it
// ---------------------------------------------------------------------------

/**
 * Twenty greatswords of twelve cells fill the 240, and then not even a ring is taken.
 *
 * THE REFUSAL IS THE POINT. `AddItem` answering INDEX_NONE is what lets the drop stay on the floor.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmInventoryFullTest,
	"Cataclysm.Inventory.TwentyGreatswordsFillItAndARingIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmInventoryFullTest::RunTest(const FString&)
{
	using namespace CataclysmInventoryTest;

	UCataclysmInventoryComponent* Bag = MakeInventory();
	TestEqual(TEXT("twenty cells wide"), UCataclysmInventoryComponent::Columns, 20);
	TestEqual(TEXT("and twelve high"), UCataclysmInventoryComponent::Rows, 12);
	TestEqual(TEXT("nothing is carried to begin with"), Bag->NumItems(), 0);

	const FCataclysmItem Greatsword = CataclysmTestBag::PieceOf(TEXT("Weapon_Greatsword"));
	const FCataclysmItem Ring = CataclysmTestBag::PieceOf(TEXT("Ring_Band"));
	for (int32 N = 0; N < 20; ++N)
	{
		TestTrue(TEXT("there is room for a greatsword"), Bag->HasRoomFor(Greatsword));
		TestEqual(FString::Printf(TEXT("greatsword %d is piece %d"), N, N), Bag->AddItem(Greatsword), N);
		TestEqual(FString::Printf(TEXT("column by column, each from the top: greatsword %d"), N), CornerOf(*Bag, N), FIntPoint(N / 2 * 2, N % 2 * 6));
	}
	TestEqual(TEXT("all 240 cells are taken"), Bag->NumCellsUsed(), 240);

	const int32 Before = Bag->ChangeCount();
	TestFalse(TEXT("there is no room for a ring"), Bag->HasRoomFor(Ring));
	TestEqual(TEXT("and it is refused"), Bag->AddItem(Ring), INDEX_NONE);
	TestEqual(TEXT("which changed nothing"), Bag->ChangeCount(), Before);
	TestEqual(TEXT("the twenty are still carried"), Bag->NumItems(), 20);

	// A PIECE THAT LEAVES MAKES ROOM FOR WHAT FITS THERE, AND THE OTHERS KEEP THEIR NUMBERS AND THEIR CELLS.
	TestTrue(TEXT("the sixth leaves"), Bag->RemoveItemAt(5));
	TestNull(TEXT("its number holds nothing"), Bag->ItemAt(5));
	TestEqual(TEXT("the seventh lies where it lay"), CornerOf(*Bag, 6), FIntPoint(6, 0));
	TestFalse(TEXT("a two-handed weapon and a ring do not both fit"), Bag->HasRoomForThese({Greatsword, Ring}));
	TestTrue(TEXT("CONTROL: a chest piece, a sword and a dagger do"), Bag->HasRoomForThese({
		CataclysmTestBag::PieceOf(TEXT("Chest_Cuirass")), CataclysmTestBag::PieceOf(TEXT("Weapon_Sword")),
		CataclysmTestBag::PieceOf(TEXT("Weapon_Dagger"))}));
	TestEqual(TEXT("a ring takes the number and the first cell that are free"), Bag->AddItem(Ring), 5);
	TestEqual(TEXT("there"), CornerOf(*Bag, 5), FIntPoint(4, 6));
	return true;
}

/**
 * The first free place, where a piece fits past a smaller gap.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmInventoryFirstPlaceTest,
	"Cataclysm.Inventory.APieceTakesTheFirstPlaceItFitsIn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmInventoryFirstPlaceTest::RunTest(const FString&)
{
	using namespace CataclysmInventoryTest;

	UCataclysmInventoryComponent* Bag = MakeInventory();
	const auto Add = [Bag](const TCHAR* Base) { return CornerOf(*Bag, Bag->AddItem(CataclysmTestBag::PieceOf(Base))); };
	TestEqual(TEXT("a staff of 1 by 6"), Add(TEXT("Weapon_Staff")), FIntPoint(0, 0));
	TestEqual(TEXT("a sword of 1 by 3 under it"), Add(TEXT("Weapon_Sword")), FIntPoint(0, 6));
	TestEqual(TEXT("a helm of 2 by 2 under that, over two columns"), Add(TEXT("Head_Helm")), FIntPoint(0, 9));
	TestEqual(TEXT("a ring in the one cell left of the first column"), Add(TEXT("Ring_Band")), FIntPoint(0, 11));
	TestEqual(TEXT("a greatsword past the helm"), Add(TEXT("Weapon_Greatsword")), FIntPoint(1, 0));
	TestEqual(TEXT("and a belt of 2 by 1 under the greatsword"), Add(TEXT("Belt_Girdle")), FIntPoint(1, 6));
	return true;
}

// ---------------------------------------------------------------------------
// A bag from before places were kept, and what does not fit
// ---------------------------------------------------------------------------

/**
 * A saved bag of 48 slots without places is laid out largest first, and what does not fit stands beside the bag: it is not lost,
 * nothing is picked up while it stands there, and it can still leave or be put in.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmInventoryOldSaveTest,
	"Cataclysm.Inventory.AnOldSaveLosesNothingAndWhatDoesNotFitStandsBesideTheBag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmInventoryOldSaveTest::RunTest(const FString&)
{
	using namespace CataclysmInventoryTest;

	// THE WORST OLD BAG: 48 GREATSWORDS, 576 CELLS. Twenty fit.
	UCataclysmInventoryComponent* Bag = MakeInventory();
	TArray<FCataclysmCarriedSlot> Saved;
	Saved.Init(SavedPiece(TEXT("Weapon_Greatsword")), 48);
	Bag->RestoreSlots(Saved);
	TestEqual(TEXT("all 48 are carried"), Bag->NumItems(), 48);
	TestEqual(TEXT("28 of them beside the bag"), Bag->NumBeside(), 28);
	TestEqual(TEXT("and the bag is full"), Bag->NumCellsUsed(), 240);

	// SAVED AGAIN AND LOADED AGAIN, they are where they were.
	const TArray<FCataclysmCarriedSlot> Again = Bag->GetSlots();
	Bag->RestoreSlots(Again);
	TestEqual(TEXT("saved and loaded again, 48"), Bag->NumItems(), 48);
	TestEqual(TEXT("and 28 beside it"), Bag->NumBeside(), 28);
	for (int32 Slot = 0; Slot < 48; ++Slot)
	{
		TestEqual(FString::Printf(TEXT("piece %d is where it was"), Slot), CornerOf(*Bag, Slot), FIntPoint(Again[Slot].Column, Again[Slot].Row));
	}

	// NOTHING NEW IS PICKED UP WHILE ONE STANDS THERE, though a ring would fit.
	int32 InTheBag = INDEX_NONE;
	int32 Beside = INDEX_NONE;
	for (int32 Slot = 0; Slot < 48; ++Slot)
	{
		(Bag->IsBeside(Slot) ? Beside : InTheBag) = Slot;
	}
	Bag->RemoveItemAt(InTheBag);
	TestEqual(TEXT("a ring is refused though there is room"), Bag->AddItem(CataclysmTestBag::PieceOf(TEXT("Ring_Band"))), INDEX_NONE);
	int32 Other = INDEX_NONE;
	TestTrue(TEXT("one from beside the bag is put into the gap"), Bag->PutAt(Beside, FIntPoint(Again[InTheBag].Column, Again[InTheBag].Row), Other));
	TestEqual(TEXT("so 27 are left there"), Bag->NumBeside(), 27);

	// LARGEST FIRST: rings saved before a chest piece do not take its place, and each piece keeps its number.
	UCataclysmInventoryComponent* Mixed = MakeInventory();
	Saved.Init(FCataclysmCarriedSlot(), 48);
	Saved[0] = SavedPiece(TEXT("Ring_Band"));
	Saved[9] = SavedPiece(TEXT("Weapon_Sword"));
	Saved[47] = SavedPiece(TEXT("Chest_Cuirass"));
	Mixed->RestoreSlots(Saved);
	TestEqual(TEXT("three pieces"), Mixed->NumItems(), 3);
	TestEqual(TEXT("the chest piece first"), CornerOf(*Mixed, 47), FIntPoint(0, 0));
	TestEqual(TEXT("then the sword"), CornerOf(*Mixed, 9), FIntPoint(0, 3));
	TestEqual(TEXT("then the ring"), CornerOf(*Mixed, 0), FIntPoint(0, 6));

	// SAVED PLACES THAT CANNOT ALL BE KEPT, as when a base has grown since: one keeps its own and the other gets a new one.
	Saved.Reset();
	for (const FIntPoint& Corner : {FIntPoint(4, 4), FIntPoint(5, 5), FIntPoint(19, 11)})
	{
		FCataclysmCarriedSlot Slot = SavedPiece(TEXT("Head_Helm"));
		Slot.Column = Corner.X;
		Slot.Row = Corner.Y;
		Saved.Add(Slot);
	}
	Mixed->RestoreSlots(Saved);
	TestEqual(TEXT("three helms"), Mixed->NumItems(), 3);
	TestEqual(TEXT("in twelve cells"), Mixed->NumCellsUsed(), 12);
	TestEqual(TEXT("the first keeps its place"), CornerOf(*Mixed, 0), FIntPoint(4, 4));
	TestEqual(TEXT("the one that would cover it gets another"), CornerOf(*Mixed, 1), FIntPoint(0, 0));
	TestEqual(TEXT("and so does the one half outside"), CornerOf(*Mixed, 2), FIntPoint(0, 2));
	return true;
}

// ---------------------------------------------------------------------------
// The sort button
// ---------------------------------------------------------------------------

/**
 * One press, one order: the largest first, then by slot, then the rarest, then by name; every piece keeps its number and what stood
 * beside the bag goes in when there is room. When the order does not fit, nothing moves.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmInventorySortTest,
	"Cataclysm.Inventory.SortingLaysTheLargestFirstAndLosesNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmInventorySortTest::RunTest(const FString&)
{
	using namespace CataclysmInventoryTest;

	UCataclysmInventoryComponent* Bag = MakeInventory();
	const auto Put = [Bag](const TCHAR* Base, FIntPoint Corner, int32 Affixes = 0)
	{
		FCataclysmItem Item = CataclysmTestBag::PieceOf(Base);
		Item.Affixes.SetNum(Affixes);
		int32 Other = INDEX_NONE;
		const int32 Slot = Bag->AddItem(Item);
		Bag->PutAt(Slot, Corner, Other);
		return Slot;
	};
	const int32 Ring = Put(TEXT("Ring_Band"), FIntPoint(19, 11));
	const int32 Boots = Put(TEXT("Boots_Sabatons"), FIntPoint(12, 6));
	const int32 PlainHelm = Put(TEXT("Head_Helm"), FIntPoint(9, 9));
	const int32 RareHelm = Put(TEXT("Head_Hood"), FIntPoint(6, 0), 3);
	const int32 Circlet = Put(TEXT("Head_Circlet"), FIntPoint(14, 0));
	const int32 Staff = Put(TEXT("Weapon_Staff"), FIntPoint(17, 0));
	const int32 Greatsword = Put(TEXT("Weapon_Greatsword"), FIntPoint(4, 6));

	Bag->HoldSlot(Ring);
	TestTrue(TEXT("it sorts"), Bag->Sort());
	TestFalse(TEXT("and nothing is on the cursor after it"), Bag->IsHolding());
	TestEqual(TEXT("seven pieces"), Bag->NumItems(), 7);
	TestEqual(TEXT("the greatsword first, 2 by 6"), CornerOf(*Bag, Greatsword), FIntPoint(0, 0));
	TestEqual(TEXT("then the staff, 1 by 6"), CornerOf(*Bag, Staff), FIntPoint(0, 6));
	TestEqual(TEXT("then of 2 by 2 the rarest helm"), CornerOf(*Bag, RareHelm), FIntPoint(1, 6));
	TestEqual(TEXT("the Circlet before the Helm, by name"), CornerOf(*Bag, Circlet), FIntPoint(1, 8));
	TestEqual(TEXT("then the Helm"), CornerOf(*Bag, PlainHelm), FIntPoint(1, 10));
	TestEqual(TEXT("the boots after the helms, by slot"), CornerOf(*Bag, Boots), FIntPoint(2, 0));
	TestEqual(TEXT("and the ring in the first gap"), CornerOf(*Bag, Ring), FIntPoint(2, 2));

	// ONCE MORE CHANGES NOTHING.
	const TArray<FCataclysmCarriedSlot> Sorted = Bag->GetSlots();
	Bag->Sort();
	for (int32 Slot = 0; Slot < Sorted.Num(); ++Slot)
	{
		TestEqual(FString::Printf(TEXT("sorted twice, piece %d stays"), Slot), CornerOf(*Bag, Slot), FIntPoint(Sorted[Slot].Column, Sorted[Slot].Row));
	}

	// WHAT STOOD BESIDE THE BAG GOES IN WHEN THE SORT MAKES ROOM.
	UCataclysmInventoryComponent* Crowded = MakeInventory();
	int32 Other = INDEX_NONE;
	Crowded->PutAt(Crowded->AddItem(ItemNumber(1)), FIntPoint(9, 5), Other);
	while (Crowded->AddItem(CataclysmTestBag::PieceOf(TEXT("Weapon_Greatsword"))) != INDEX_NONE)
	{
	}
	const int32 Beside = Crowded->Stow(CataclysmTestBag::PieceOf(TEXT("Weapon_Greatsword")));
	const int32 Carried = Crowded->NumItems();
	TestTrue(TEXT("set-up: one greatsword stands beside the bag"), Crowded->IsBeside(Beside));
	Crowded->RemoveItemAt(1);
	Crowded->Sort();
	TestEqual(TEXT("sorted, none does"), Crowded->NumBeside(), 0);
	TestEqual(TEXT("and all are carried"), Crowded->NumItems(), Carried - 1);
	return true;
}

/**
 * A piece of gear can be exchanged for those that come off on a bag with no free cell, and never more is beside the bag after it
 * than before.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmInventoryExchangeTest,
	"Cataclysm.Inventory.WhatComesOffTakesTheCellsOfWhatGoesOn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmInventoryExchangeTest::RunTest(const FString&)
{
	using namespace CataclysmInventoryTest;
	using CataclysmTestBag::PieceOf;

	UCataclysmInventoryComponent* Bag = MakeInventory();
	const int32 Greatsword = Bag->AddItem(PieceOf(TEXT("Weapon_Greatsword")));
	CataclysmTestBag::Fill(*Bag);
	const int32 Changes = Bag->ChangeCount();
	TestTrue(TEXT("a sword and a shield fit where the greatsword lay"),
		Bag->HasRoomForThese({PieceOf(TEXT("Weapon_Sword")), PieceOf(TEXT("Weapon_Shield"))}, Greatsword));
	TestTrue(TEXT("and are exchanged for it"), Bag->ExchangeItemAt(Greatsword, {PieceOf(TEXT("Weapon_Sword")), PieceOf(TEXT("Weapon_Shield"))}));
	TestEqual(TEXT("in one change, so that one record is written"), Bag->ChangeCount(), Changes + 1);
	TestEqual(TEXT("twenty-one pieces"), Bag->NumItems(), 21);
	TestEqual(TEXT("none beside the bag"), Bag->NumBeside(), 0);

	// ONE FROM BESIDE THE BAG: what comes off may stand there in its stead, and nothing else may.
	const int32 Beside = Bag->Stow(PieceOf(TEXT("Weapon_Greatsword")));
	TestTrue(TEXT("set-up: a greatsword stands beside the bag"), Bag->IsBeside(Beside));
	TestTrue(TEXT("one may come off for it"), Bag->HasRoomForThese({PieceOf(TEXT("Weapon_Warhammer"))}, Beside));
	TestFalse(TEXT("but not two"), Bag->HasRoomForThese({PieceOf(TEXT("Weapon_Warhammer")), PieceOf(TEXT("Weapon_Greataxe"))}, Beside));
	Bag->ExchangeItemAt(Beside, {PieceOf(TEXT("Weapon_Warhammer"))});
	TestEqual(TEXT("one stands there, as before"), Bag->NumBeside(), 1);
	return true;
}

// ---------------------------------------------------------------------------
// What is refused, and what does not crash
// ---------------------------------------------------------------------------

/**
 * An item with no base is refused, because storing one would fill a slot that
 * every count would go on reading as free.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmInventoryRefusesANonItemTest,
	"Cataclysm.Inventory.AnItemWithNoBaseIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmInventoryRefusesANonItemTest::RunTest(const FString&)
{
	using namespace CataclysmInventoryTest;

	UCataclysmInventoryComponent* Inventory = MakeInventory();
	if (!TestNotNull(TEXT("inventory"), Inventory))
	{
		return false;
	}

	TestTrue(TEXT("a default item reads as an empty slot"),
		UCataclysmInventoryComponent::SlotIsEmpty(FCataclysmItem()));
	TestFalse(TEXT("and one with a base does not"),
		UCataclysmInventoryComponent::SlotIsEmpty(ItemNumber(1)));

	TestEqual(TEXT("an item with no base is refused"),
		Inventory->AddItem(FCataclysmItem()), INDEX_NONE);
	TestEqual(TEXT("and nothing is carried"), Inventory->NumItems(), 0);
	TestEqual(TEXT("and no cell is taken"), Inventory->NumCellsUsed(), 0);

	// AN ITEM CARRYING EVERYTHING BUT A BASE IS STILL NOT AN ITEM. Affixes and
	// sockets do not make one, because nothing can name or value a piece whose
	// base is unknown.
	FCataclysmItem Baseless;
	Baseless.GearLevel = 10;
	Baseless.Sockets.SetNum(3);
	Baseless.Residue = 400.0f;
	TestEqual(TEXT("an item with affixes but no base is refused too"),
		Inventory->AddItem(Baseless), INDEX_NONE);
	TestEqual(TEXT("and still nothing is carried"), Inventory->NumItems(), 0);

	return true;
}

/**
 * A slot number that is not a slot is refused rather than read.
 *
 * `Slots.IsValidIndex` is what does this. Written as a test because the negative
 * case is the one an out-by-one in a future interface would hit, and reading
 * past the end of the array would not fail loudly.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmInventoryRejectsBadSlotsTest,
	"Cataclysm.Inventory.ASlotThatIsNotASlotIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmInventoryRejectsBadSlotsTest::RunTest(const FString&)
{
	using namespace CataclysmInventoryTest;

	UCataclysmInventoryComponent* Inventory = MakeInventory();
	if (!TestNotNull(TEXT("inventory"), Inventory))
	{
		return false;
	}

	Inventory->AddItem(ItemNumber(1));

	const int32 NotSlots[] = { -1, -100, 48, 49, 1000 };
	for (int32 Slot : NotSlots)
	{
		TestNull(FString::Printf(TEXT("slot %d cannot be read"), Slot),
			Inventory->ItemAt(Slot));
		TestFalse(FString::Printf(TEXT("slot %d cannot be emptied"), Slot),
			Inventory->RemoveItemAt(Slot));
	}

	// AN EMPTY SLOT IS A REAL SLOT AND STILL ANSWERS NO. Otherwise a caller
	// could not tell "I took something out" from "there was nothing there".
	TestFalse(TEXT("emptying an already empty slot answers no"),
		Inventory->RemoveItemAt(20));
	TestNull(TEXT("and reading it gives nothing"), Inventory->ItemAt(20));

	TestEqual(TEXT("the one real item survived all of that"),
		Inventory->NumItems(), 1);

	return true;
}

// ---------------------------------------------------------------------------
// What comes out is what went in
// ---------------------------------------------------------------------------

/**
 * A whole item survives being carried: its upgrade level, affixes, sockets and
 * residue all come back out.
 *
 * WHY THIS IS WORTH ASSERTING. The slot stores a copy. A store that kept only
 * the base would pass every count in this file and lose everything that makes
 * one piece different from another.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmInventoryKeepsTheWholeItemTest,
	"Cataclysm.Inventory.AnItemComesBackOutTheWayItWentIn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmInventoryKeepsTheWholeItemTest::RunTest(const FString&)
{
	using namespace CataclysmInventoryTest;

	UCataclysmInventoryComponent* Inventory = MakeInventory();
	if (!TestNotNull(TEXT("inventory"), Inventory))
	{
		return false;
	}

	FCataclysmRolledAffix Affix;
	Affix.Affix = FName(TEXT("IncreasedHealth"));
	Affix.Tier = 6;
	Affix.Roll = 0.75f;
	Affix.DamageTypes = { FName(TEXT("Demonic")) };

	FCataclysmItem Item;
	Item.Base = FName(TEXT("Greataxe"));
	Item.GearLevel = 7;
	Item.Affixes = { Affix };
	Item.EnchantmentCount = 1;
	Item.Sockets.SetNum(2);
	Item.Residue = 312.5f;

	const int32 Slot = Inventory->AddItem(Item);
	if (!TestEqual(TEXT("it went into the first slot"), Slot, 0))
	{
		return false;
	}

	const FCataclysmItem* Stored = Inventory->ItemAt(Slot);
	if (!TestNotNull(TEXT("and it is there"), Stored))
	{
		return false;
	}

	TestEqual(TEXT("the base survived"), Stored->Base, Item.Base);
	TestEqual(TEXT("the upgrade level survived"), Stored->GearLevel, 7);
	TestEqual(TEXT("the enchantment count survived"), Stored->EnchantmentCount, 1);
	TestEqual(TEXT("the socket count survived"), Stored->Sockets.Num(), 2);
	TestEqual(TEXT("the residue survived"), Stored->Residue, 312.5f);

	if (!TestEqual(TEXT("the affix survived"), Stored->Affixes.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("which affix it was"), Stored->Affixes[0].Affix, Affix.Affix);
	TestEqual(TEXT("its tier"), Stored->Affixes[0].Tier, 6);
	TestEqual(TEXT("where in the band it rolled"), Stored->Affixes[0].Roll, 0.75f);
	TestEqual(TEXT("and which damage type it covers"),
		Stored->Affixes[0].DamageTypes.Num(), 1);

	// EMPTYING EVERYTHING.
	Inventory->AddItem(ItemNumber(2));
	Inventory->RemoveEverything();
	TestEqual(TEXT("nothing is carried"), Inventory->NumItems(), 0);
	TestEqual(TEXT("and no cell is taken"), Inventory->NumCellsUsed(), 0);

	return true;
}

// ---------------------------------------------------------------------------
// The player actually carries one
// ---------------------------------------------------------------------------

/**
 * The player character has an inventory, and it is empty.
 *
 * WHY THIS EXISTS SEPARATELY FROM EVERYTHING ABOVE. Every other test in this
 * file builds the component directly, so all of them would still pass if nothing
 * in the game ever created one. That is exactly the failure issue #169 recorded
 * for the weapon slots: the component worked and no pawn had one, so a play
 * session had no ability filled at all.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlayerCarriesAnInventoryTest,
	"Cataclysm.Inventory.ThePlayerCharacterCarriesOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlayerCarriesAnInventoryTest::RunTest(const FString&)
{
	using namespace CataclysmInventoryTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Character =
		World->SpawnActor<ACataclysmPlayerCharacter>(
			FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("player character spawned"), Character))
	{
		return false;
	}

	UCataclysmInventoryComponent* Inventory =
		Character->FindComponentByClass<UCataclysmInventoryComponent>();
	if (!TestNotNull(TEXT("the player character has an inventory"), Inventory))
	{
		return false;
	}

	TestEqual(TEXT("carrying nothing"), Inventory->NumItems(), 0);

	// AND IT WORKS ON THE PAWN, not only in isolation.
	TestEqual(TEXT("an item can be put into it"),
		Inventory->AddItem(ItemNumber(1)), 0);
	TestEqual(TEXT("and is then carried"), Inventory->NumItems(), 1);

	return true;
}


// ---------------------------------------------------------------------------
// Crafting materials, which stack
// ---------------------------------------------------------------------------

/**
 * Every crafting material of one kind is one stack however many are held, and no
 * stack takes a gear slot.
 *
 * WHY IT MATTERS. A Cataclysm Boss averages 24 materials,
 * so without stacking one kill could fill half of it with dust and leave no room
 * for the gear the same kill dropped. The project owner decided on 2026-08-19
 * that all crafting materials stack (issue #717), and on 2026-11-22 that they
 * live in a materials tab of their own, one stack per material with no limit,
 * so the bag's cells hold gear only (issue #2849).
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMaterialsStackTest,
	"Cataclysm.Inventory.CraftingMaterialsStackIntoOneSlot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMaterialsStackTest::RunTest(const FString&)
{
	using namespace CataclysmInventoryTest;

	UCataclysmInventoryComponent* Inventory = MakeInventory();
	if (!TestNotNull(TEXT("inventory"), Inventory))
	{
		return false;
	}

	const FName Mote(TEXT("Material_Corrupted_Mote"));
	const FName Ash(TEXT("Material_Whispering_Ash"));

	TestEqual(TEXT("nothing is carried to begin with"),
		Inventory->CountOfMaterial(Mote), 0);
	TestEqual(TEXT("and the materials tab holds no stack"),
		Inventory->GetMaterialStacks().Num(), 0);

	TestTrue(TEXT("the first one is taken"), Inventory->AddMaterial(Mote, 1));
	TestEqual(TEXT("and one is carried"), Inventory->CountOfMaterial(Mote), 1);
	TestEqual(TEXT("in one stack"), Inventory->GetMaterialStacks().Num(), 1);
	TestEqual(TEXT("and no gear slot is used"), Inventory->NumItems(), 0);

	// TWENTY-THREE MORE, WHICH IS WHAT A CATACLYSM BOSS AVERAGES. Still one stack.
	for (int32 More = 0; More < 23; ++More)
	{
		TestTrue(TEXT("every one after the first joins the stack"),
			Inventory->AddMaterial(Mote, 1));
	}

	TestEqual(TEXT("twenty-four are carried"),
		Inventory->CountOfMaterial(Mote), 24);
	TestEqual(TEXT("in one stack"), Inventory->GetMaterialStacks().Num(), 1);
	TestEqual(TEXT("so no cell is taken"), Inventory->NumCellsUsed(), 0);

	// A DIFFERENT MATERIAL IS A DIFFERENT STACK. Four materials share tier 1 and
	// a Corrupted Mote is not a Whispering Ash; stacking by tier would merge
	// them, which is why the stack key is the material's own name.
	TestTrue(TEXT("another material is taken"), Inventory->AddMaterial(Ash, 5));
	TestEqual(TEXT("five of it are carried"),
		Inventory->CountOfMaterial(Ash), 5);
	TestEqual(TEXT("and the first stack is untouched"),
		Inventory->CountOfMaterial(Mote), 24);
	TestEqual(TEXT("two stacks are held"), Inventory->GetMaterialStacks().Num(), 2);
	TestEqual(TEXT("and still no gear slot is used"), Inventory->NumItems(), 0);

	// SEVERAL AT ONCE, which is what picking up a whole stack would be.
	TestTrue(TEXT("adding several at once joins the same stack"),
		Inventory->AddMaterial(Mote, 10));
	TestEqual(TEXT("thirty-four are carried"),
		Inventory->CountOfMaterial(Mote), 34);
	TestEqual(TEXT("still in two stacks"), Inventory->GetMaterialStacks().Num(), 2);

	// NOTHING IS NOT A DROP.
	TestFalse(TEXT("no material cannot be added"),
		Inventory->AddMaterial(NAME_None, 5));
	TestFalse(TEXT("nor can none of one"),
		Inventory->AddMaterial(Mote, 0));
	TestFalse(TEXT("nor a negative number"),
		Inventory->AddMaterial(Mote, -3));
	TestEqual(TEXT("and none of that changed the stack"),
		Inventory->CountOfMaterial(Mote), 34);

	// A STACK IS NOT IN A GEAR SLOT, so emptying a slot cannot take it (#2849). Until then the stack sat in slot 0 and
	// putting that slot down took the whole stack.
	TestFalse(TEXT("gear slot 0 holds nothing to empty"),
		Inventory->RemoveItemAt(0));
	TestEqual(TEXT("and the stack is all still carried"),
		Inventory->CountOfMaterial(Mote), 34);
	TestEqual(TEXT("as is the other material"),
		Inventory->CountOfMaterial(Ash), 5);

	return true;
}

/**
 * Gear does not stack, and a material stack is not a gear slot.
 *
 * BOTH HALVES MATTER. Two items of one base carry different affixes, upgrade
 * levels, sockets and residue, so merging them would silently destroy one; and a
 * stack of materials must not answer as though it held gear, or the inventory
 * screen would draw a stack of dust as a sword. Since issue #2849 the stack is in
 * the materials tab and takes no gear slot at all.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGearDoesNotStackTest,
	"Cataclysm.Inventory.GearDoesNotStackAndAMaterialSlotHoldsNoItem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGearDoesNotStackTest::RunTest(const FString&)
{
	using namespace CataclysmInventoryTest;

	UCataclysmInventoryComponent* Inventory = MakeInventory();
	if (!TestNotNull(TEXT("inventory"), Inventory))
	{
		return false;
	}

	// THE SAME BASE THREE TIMES TAKES THREE SLOTS.
	FCataclysmItem Sword;
	Sword.Base = FName(TEXT("Greataxe"));

	TestEqual(TEXT("the first goes into slot 0"), Inventory->AddItem(Sword), 0);
	TestEqual(TEXT("the second into slot 1"), Inventory->AddItem(Sword), 1);
	TestEqual(TEXT("the third into slot 2"), Inventory->AddItem(Sword), 2);
	TestEqual(TEXT("three slots are used"), Inventory->NumItems(), 3);

	// A MATERIAL STACK HOLDS NO ITEM, AND TAKES NO GEAR SLOT.
	const FName Mote(TEXT("Material_Corrupted_Mote"));
	if (!TestTrue(TEXT("the material is taken"), Inventory->AddMaterial(Mote, 7))
		|| !TestEqual(TEXT("into one stack"), Inventory->GetMaterialStacks().Num(), 1))
	{
		return false;
	}

	const FCataclysmCarriedSlot& Stack = Inventory->GetMaterialStacks()[0];
	TestTrue(TEXT("the stack holds no item"), Stack.Item.Base.IsNone());
	TestEqual(TEXT("and carries the material"), Stack.Material, Mote);
	TestEqual(TEXT("and its quantity"), Stack.Quantity, 7);
	TestEqual(TEXT("still three gear slots are used"), Inventory->NumItems(), 3);
	TestNull(TEXT("the next gear slot reads as no gear"), Inventory->ItemAt(3));
	TestEqual(TEXT("and does not exist: a stack makes none"), Inventory->GetSlots().Num(), 3);

	// A GEAR SLOT HOLDS NO MATERIAL.
	TestTrue(TEXT("no material is stacked in a gear slot"),
		Inventory->GetSlots()[0].Material.IsNone());
	TestEqual(TEXT("and it has no quantity"),
		Inventory->GetSlots()[0].Quantity, 0);
	TestNotNull(TEXT("but it does hold an item"), Inventory->ItemAt(0));

	return true;
}

/**
 * A full gear tab still takes more of a material it carries, and a material it
 * does not carry as well: the materials tab has no limit and never refuses.
 *
 * UNTIL ISSUE #2849 A NEW MATERIAL WAS REFUSED HERE, because a stack took one of
 * the bag's slots. The owner ruled on 2026-11-22 that materials and gems have a tab
 * each, one stack per kind with no limit. Gear is still refused when the bag is
 * full.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFullBagAndMaterialsTest,
	"Cataclysm.Inventory.AFullBagStillTakesMoreOfAMaterialItCarries",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFullBagAndMaterialsTest::RunTest(const FString&)
{
	using namespace CataclysmInventoryTest;

	UCataclysmInventoryComponent* Inventory = MakeInventory();
	if (!TestNotNull(TEXT("inventory"), Inventory))
	{
		return false;
	}

	const FName Mote(TEXT("Material_Corrupted_Mote"));
	const FName Ash(TEXT("Material_Whispering_Ash"));

	// ONE MATERIAL, AND TWENTY GREATSWORDS FILL THE GEAR TAB: the material takes no cell.
	TestTrue(TEXT("the material is taken"), Inventory->AddMaterial(Mote, 2));
	if (!TestEqual(TEXT("set-up: twenty greatswords fill it"), CataclysmTestBag::Fill(*Inventory), 20))
	{
		return false;
	}

	// MORE OF WHAT IS ALREADY CARRIED STILL FITS.
	TestTrue(TEXT("more of the carried material joins its stack"),
		Inventory->AddMaterial(Mote, 100));
	TestEqual(TEXT("and the stack grew"),
		Inventory->CountOfMaterial(Mote), 102);
	TestTrue(TEXT("and the gear tab is still full"), CataclysmTestBag::IsFull(*Inventory));

	// AND SO DOES A MATERIAL IT IS NOT CARRYING, since #2849.
	TestTrue(TEXT("a new material is taken"),
		Inventory->AddMaterial(Ash, 1));
	TestEqual(TEXT("and one of it is carried"),
		Inventory->CountOfMaterial(Ash), 1);
	TestEqual(TEXT("in a second stack"), Inventory->GetMaterialStacks().Num(), 2);
	TestEqual(TEXT("and the gear tab still holds its twenty"), Inventory->NumItems(), 20);

	// AND SO IS A PIECE OF GEAR.
	TestEqual(TEXT("gear is refused too"),
		Inventory->AddItem(ItemNumber(999)), INDEX_NONE);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmInventoryCountsItsChanges,
	"Cataclysm.Inventory.EveryChangeToWhatIsCarriedRaisesTheChangeCount",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmInventoryCountsItsChanges::RunTest(const FString& Parameters)
{
	using namespace CataclysmInventoryTest;

	// WHAT THE COUNT IS FOR. UCataclysmInventoryWidget refreshes from NativeTick
	// and walks every piece, and an item's tool tip is a dozen table lookups and
	// a string join. Rebuilding all of those every frame would be a great deal of
	// work for something that changes when the player picks something up, so the
	// widget rebuilds them only when this moves. Issue #733.
	//
	// A COUNT THAT MISSES A CHANGE IS THE FAILURE THAT MATTERS, because the
	// player would be shown a tool tip for an item they no longer have. A count
	// that rises when nothing changed only costs one frame's work, which is why
	// the refusal case below is checked but is the less serious of the two.
	UCataclysmInventoryComponent* Inventory = MakeInventory();

	const int32 Start = Inventory->ChangeCount();

	Inventory->AddItem(ItemNumber(1));
	const int32 AfterAdd = Inventory->ChangeCount();
	TestTrue(TEXT("putting an item in raises the count"), AfterAdd > Start);

	Inventory->AddMaterial(FName(TEXT("Material_Aetherial_Shard")), 3);
	const int32 AfterMaterial = Inventory->ChangeCount();
	TestTrue(TEXT("putting a material in raises it"), AfterMaterial > AfterAdd);

	// A SECOND OF THE SAME MATERIAL JOINS THE STACK RATHER THAN TAKING A SLOT,
	// and the stack getting bigger is still a change: the tool tip states how
	// many are carried.
	Inventory->AddMaterial(FName(TEXT("Material_Aetherial_Shard")), 2);
	const int32 AfterStack = Inventory->ChangeCount();
	TestTrue(TEXT("adding to an existing stack raises it"),
		AfterStack > AfterMaterial);

	Inventory->RemoveItemAt(0);
	const int32 AfterRemove = Inventory->ChangeCount();
	TestTrue(TEXT("taking something out raises it"), AfterRemove > AfterStack);

	// A REFUSED CHANGE IS NOT A CHANGE. Removing from an empty slot answers
	// false and touches nothing.
	Inventory->RemoveItemAt(0);
	TestEqual(TEXT("removing from an empty slot does not raise it"),
		Inventory->ChangeCount(), AfterRemove);

	// An item with no base is not an item, so it is refused.
	Inventory->AddItem(FCataclysmItem());
	TestEqual(TEXT("a refused add does not raise it"),
		Inventory->ChangeCount(), AfterRemove);

	Inventory->RemoveEverything();
	TestTrue(TEXT("emptying it raises it"),
		Inventory->ChangeCount() > AfterRemove);

	return true;
}

/**
 * Taking a material out: that many from its stack, or none when fewer are carried; a stack taken to nothing leaves the
 * materials tab (issue #2849; until then it emptied its slot). Issues #1820 and #41, for Forced Tithes, whose altar
 * takes materials as a price.
 *
 * ALL OR NOTHING IS THE POINT. A price is paid whole or not at all, so a request for more than is carried must leave
 * the stack exactly as it was.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemoveMaterialTest,
	"Cataclysm.Inventory.RemovingAMaterialTakesThatManyOrNone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRemoveMaterialTest::RunTest(const FString&)
{
	using namespace CataclysmInventoryTest;

	UCataclysmInventoryComponent* Inventory = MakeInventory();
	if (!TestNotNull(TEXT("inventory"), Inventory))
	{
		return false;
	}
	const FName Mote(TEXT("Material_Corrupted_Mote"));
	const FName Ash(TEXT("Material_Whispering_Ash"));
	Inventory->AddMaterial(Mote, 12);
	Inventory->AddMaterial(Ash, 3);

	const int32 Before = Inventory->ChangeCount();
	TestTrue(TEXT("five of twelve can be taken"), Inventory->RemoveMaterial(Mote, 5));
	TestEqual(TEXT("seven are left"), Inventory->CountOfMaterial(Mote), 7);
	TestTrue(TEXT("in the same stack, still the first"), Inventory->GetMaterialStacks().Num() == 2
		&& Inventory->GetMaterialStacks()[0].Material == Mote && Inventory->GetMaterialStacks()[0].Quantity == 7);
	TestTrue(TEXT("and it is a change"), Inventory->ChangeCount() > Before);

	// FEWER CARRIED THAN ASKED: NONE IS TAKEN.
	const int32 AfterTaking = Inventory->ChangeCount();
	TestFalse(TEXT("five of three cannot be taken"), Inventory->RemoveMaterial(Ash, 5));
	TestEqual(TEXT("and all three are still carried"), Inventory->CountOfMaterial(Ash), 3);
	TestEqual(TEXT("which is not a change"), Inventory->ChangeCount(), AfterTaking);

	// NOTHING TO TAKE.
	TestFalse(TEXT("a material not carried cannot be taken"),
			  Inventory->RemoveMaterial(FName(TEXT("Material_Aetherial_Shard")), 1));
	TestFalse(TEXT("nor none of one"), Inventory->RemoveMaterial(Mote, 0));
	TestFalse(TEXT("nor a negative number"), Inventory->RemoveMaterial(Mote, -2));
	TestEqual(TEXT("and none of that changed the stack"), Inventory->CountOfMaterial(Mote), 7);

	// THE WHOLE STACK: IT LEAVES THE MATERIALS TAB.
	TestTrue(TEXT("all seven can be taken"), Inventory->RemoveMaterial(Mote, 7));
	TestEqual(TEXT("none is carried"), Inventory->CountOfMaterial(Mote), 0);
	TestTrue(TEXT("and only the other stack is left"), Inventory->GetMaterialStacks().Num() == 1
		&& Inventory->GetMaterialStacks()[0].Material == Ash && Inventory->GetMaterialStacks()[0].Quantity == 3);
	TestEqual(TEXT("and no gear slot was ever used"), Inventory->NumItems(), 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
