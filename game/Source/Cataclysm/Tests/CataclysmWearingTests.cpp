// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWearing.h"
#include "Player/CataclysmPlayLoopLog.h"
#include "Tests/CataclysmTestBag.h"

/**
 * Tests for moving an item between the bag and what is worn. Issues #828, #831.
 *
 * **THE ONE THING WORTH GUARDING IS THAT NOTHING IS EVER DESTROYED**, and it is
 * the reason this rule is a class of its own rather than living inside the
 * console command that first needed it. An item is either worn or carried; a
 * step that drops one leaves no trace, throws no error and fails no other test.
 * The player simply does not have a helmet any more.
 *
 * So every test below counts what the character has before and after, and the
 * count has to match. That is a stronger check than looking at the slot the
 * change was aimed at, because it also catches an item lost from somewhere else.
 *
 * THE INTERESTING CASE IS A TWO-HANDED WEAPON ON A FULL BAG. One item goes on
 * and two come off, so the slot the weapon vacated is not enough room. That is
 * the only case that can be refused for want of space, and a refusal has to
 * change nothing at all rather than half-happen.
 *
 * NOTHING HERE NEEDS A WIDGET OR A RENDERER, which is the point of the rule
 * living outside the screen: the automation command in `tools/unreal_build.py`
 * passes `-nullrhi` and no test in this project can watch a widget draw.
 */
namespace CataclysmWearingTest
{
	const TCHAR* HelmBase = TEXT("Head_Helm");
	const TCHAR* BootsBase = TEXT("Boots_Sabatons");
	const TCHAR* OneHandedBase = TEXT("Weapon_Sword");
	const TCHAR* OtherOneHandedBase = TEXT("Weapon_Dagger");
	const TCHAR* TwoHandedBase = TEXT("Weapon_Greatsword");

	/** A character's two components, with no actor. Neither needs a world. */
	struct FCarriedAndWorn
	{
		FCarriedAndWorn()
			: Inventory(NewObject<UCataclysmInventoryComponent>(GetTransientPackage()))
			, Equipment(NewObject<UCataclysmEquipmentComponent>(GetTransientPackage()))
		{
		}

		/**
		 * How many items the character has anywhere.
		 *
		 * WORN PLUS CARRIED, and it is the number every test here checks. A
		 * change that loses an item shows up as this falling, whichever end it
		 * was lost from.
		 */
		int32 Everything() const
		{
			return Inventory->NumItems() + Equipment->NumEquipped();
		}

		UCataclysmInventoryComponent* Inventory = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
	};

	FCataclysmItem Of(const TCHAR* Base, int32 GearLevel = 0)
	{
		FCataclysmItem Item;
		Item.Base = FName(Base);
		Item.GearLevel = GearLevel;
		return Item;
	}

	/** Fills every free cell, so the bag is exactly full. */
	void FillTheBag(FCarriedAndWorn& Character)
	{
		CataclysmTestBag::Fill(*Character.Inventory);
	}
}

// ---------------------------------------------------------------------------
// Putting something on
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWearingMovesFromBagToBody,
	"Cataclysm.Wearing.AnItemLeavesTheBagAndIsWorn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWearingMovesFromBagToBody::RunTest(const FString& Parameters)
{
	using namespace CataclysmWearingTest;

	FCarriedAndWorn Character;
	const int32 Slot = Character.Inventory->AddItem(Of(HelmBase, 4));
	const int32 Before = Character.Everything();

	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	const ECataclysmWearResult Result = UCataclysmWearing::WearFromCarried(
		Character.Inventory, Character.Equipment, Slot, Went);

	TestTrue(TEXT("the helm goes on"), Result == ECataclysmWearResult::Worn);
	TestTrue(TEXT("and it went on the head"), Went == ECataclysmGearSlot::Head);
	TestEqual(TEXT("the character still has exactly one item"),
		Character.Everything(), Before);
	TestEqual(TEXT("the bag is empty"), Character.Inventory->NumItems(), 0);

	const FCataclysmItem* Worn =
		Character.Equipment->EquippedAt(ECataclysmGearSlot::Head);
	if (TestNotNull(TEXT("the head slot holds something"), Worn))
	{
		TestEqual(TEXT("and it is the same helm, upgrade level and all"),
			Worn->GearLevel, 4);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWearingSwapsIntoTheBag,
	"Cataclysm.Wearing.WhatComesOffGoesIntoTheBagEvenWhenItWasFull",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWearingSwapsIntoTheBag::RunTest(const FString& Parameters)
{
	using namespace CataclysmWearingTest;

	FCarriedAndWorn Character;

	// Wear one helm, then fill the bag completely and try to swap it for
	// another. A ONE-FOR-ONE SWAP ALWAYS FITS, because the slot the new item
	// came out of is free by the time the old one needs somewhere to go. A rule
	// that simply refused on a full bag would refuse this, which is the common
	// case rather than the awkward one.
	const int32 First = Character.Inventory->AddItem(Of(HelmBase, 1));
	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	UCataclysmWearing::WearFromCarried(Character.Inventory, Character.Equipment,
									   First, Went);

	Character.Inventory->AddItem(Of(HelmBase, 9));
	FillTheBag(Character);
	TestTrue(TEXT("the bag is full"), CataclysmTestBag::IsFull(*Character.Inventory));

	const int32 Before = Character.Everything();
	const int32 Second = 0;   // the second helm went into the first free slot
	const int32 Changes = Character.Inventory->ChangeCount();

	const ECataclysmWearResult Result = UCataclysmWearing::WearFromCarried(
		Character.Inventory, Character.Equipment, Second, Went);

	TestTrue(TEXT("the swap happens even with a full bag"),
		Result == ECataclysmWearResult::Swapped);

	// THE BAG CHANGES ONCE, AND THE RECORD IS WRITTEN AS IT DOES: two changes would write one that holds the helm nowhere.
	TestEqual(TEXT("in one change of the bag"), Character.Inventory->ChangeCount(), Changes + 1);
	TestEqual(TEXT("and nothing was destroyed"),
		Character.Everything(), Before);

	const FCataclysmItem* Worn =
		Character.Equipment->EquippedAt(ECataclysmGearSlot::Head);
	if (TestNotNull(TEXT("a helm is worn"), Worn))
	{
		TestEqual(TEXT("and it is the new one"), Worn->GearLevel, 9);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWearingRefusesRatherThanLosing,
	"Cataclysm.Wearing.ATwoHandedWeaponOnAFullBagIsRefusedAndNothingMoves",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWearingRefusesRatherThanLosing::RunTest(const FString& Parameters)
{
	using namespace CataclysmWearingTest;

	// THE ONLY CASE THAT CAN BE REFUSED FOR WANT OF ROOM. One item goes on and
	// two come off, so the slot the weapon vacated is one short. Without this
	// check the second weapon would have nowhere to go and would be destroyed,
	// and nothing else in the project would notice.
	FCarriedAndWorn Character;

	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	const int32 Sword = Character.Inventory->AddItem(Of(OneHandedBase));
	UCataclysmWearing::WearFromCarried(Character.Inventory, Character.Equipment,
									   Sword, Went);
	const int32 Shield = Character.Inventory->AddItem(Of(TEXT("Weapon_Shield")));
	UCataclysmWearing::WearFromCarried(Character.Inventory, Character.Equipment,
									   Shield, Went);
	TestEqual(TEXT("both hands are full"), Character.Equipment->NumEquipped(), 2);

	const int32 Staff = Character.Inventory->AddItem(Of(TEXT("Weapon_Staff")));
	FillTheBag(Character);

	const int32 Before = Character.Everything();
	const int32 WornBefore = Character.Equipment->NumEquipped();

	const ECataclysmWearResult Result = UCataclysmWearing::WearFromCarried(
		Character.Inventory, Character.Equipment, Staff, Went);

	TestTrue(TEXT("it is refused"),
		Result == ECataclysmWearResult::NoRoomInTheBag);
	TestEqual(TEXT("and nothing was destroyed"),
		Character.Everything(), Before);
	TestEqual(TEXT("and nothing was even moved"),
		Character.Equipment->NumEquipped(), WornBefore);

	const FCataclysmItem* StillCarried = Character.Inventory->ItemAt(Staff);
	if (TestNotNull(TEXT("the staff is still in the bag"), StillCarried))
	{
		TestEqual(TEXT("in the slot it was in"),
			StillCarried->Base, FName(TEXT("Weapon_Staff")));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWearingTwoHandedWithRoom,
	"Cataclysm.Wearing.ATwoHandedWeaponWithRoomHandsBackBothWeapons",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWearingTwoHandedWithRoom::RunTest(const FString& Parameters)
{
	using namespace CataclysmWearingTest;

	FCarriedAndWorn Character;

	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	const int32 Sword = Character.Inventory->AddItem(Of(OneHandedBase));
	UCataclysmWearing::WearFromCarried(Character.Inventory, Character.Equipment,
									   Sword, Went);
	const int32 Dagger = Character.Inventory->AddItem(Of(OtherOneHandedBase));
	UCataclysmWearing::WearFromCarried(Character.Inventory, Character.Equipment,
									   Dagger, Went);

	// ON A FULL BAG: the greatsword's own twelve cells are the room, and the sword and the dagger need six.
	const int32 Greatsword = Character.Inventory->AddItem(Of(TwoHandedBase));
	FillTheBag(Character);
	const int32 CarriedBefore = Character.Inventory->NumItems();
	const int32 Before = Character.Everything();

	const ECataclysmWearResult Result = UCataclysmWearing::WearFromCarried(
		Character.Inventory, Character.Equipment, Greatsword, Went);

	TestTrue(TEXT("the greatsword goes on"),
		Result == ECataclysmWearResult::Swapped);
	TestEqual(TEXT("and nothing was destroyed"),
		Character.Everything(), Before);
	TestEqual(TEXT("one weapon is worn"), Character.Equipment->NumEquipped(), 1);
	TestEqual(TEXT("and both the others are carried"),
		Character.Inventory->NumItems(), CarriedBefore + 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWearingRefusesWhatCannotBeWorn,
	"Cataclysm.Wearing.SomethingThatFitsNoSlotStaysInTheBag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWearingRefusesWhatCannotBeWorn::RunTest(const FString& Parameters)
{
	using namespace CataclysmWearingTest;

	FCarriedAndWorn Character;

	// AN ITEM WHOSE BASE IS NOT IN THE TABLE CANNOT BE JUDGED, so it is refused
	// -- and the point of the test is that it goes back in the bag rather than
	// being taken out and dropped on the floor of a function.
	const int32 Slot = Character.Inventory->AddItem(Of(TEXT("NotARealBase")));
	const int32 Before = Character.Everything();

	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	const ECataclysmWearResult Result = UCataclysmWearing::WearFromCarried(
		Character.Inventory, Character.Equipment, Slot, Went);

	TestTrue(TEXT("it cannot be worn"),
		Result == ECataclysmWearResult::CannotBeWorn);
	TestEqual(TEXT("and it was not destroyed"),
		Character.Everything(), Before);
	TestEqual(TEXT("it is still carried"), Character.Inventory->NumItems(), 1);
	TestEqual(TEXT("and nothing is worn"), Character.Equipment->NumEquipped(), 0);

	// AN EMPTY SLOT ANSWERS "NOTHING TO WEAR", and so does slot 1, where a stack
	// of materials went until issue #2849: since then the stack is in the
	// materials tab and in no slot at all, so nothing a slot is asked can reach
	// it. Neither disturbs anything, the stack included.
	const FName Shard(TEXT("Material_Aetherial_Shard"));
	if (!TestTrue(TEXT("set-up: three shards are carried"),
			Character.Inventory->AddMaterial(Shard, 3)))
	{
		return false;
	}
	const int32 WithMaterial = Character.Everything();

	TestTrue(TEXT("an empty slot holds nothing to wear"),
		UCataclysmWearing::WearFromCarried(Character.Inventory,
										   Character.Equipment, 40, Went)
			== ECataclysmWearResult::NothingToWear);
	TestTrue(TEXT("nor does slot 1, where the stack went before the materials tab"),
		UCataclysmWearing::WearFromCarried(Character.Inventory,
										   Character.Equipment, 1, Went)
			== ECataclysmWearResult::NothingToWear);
	TestEqual(TEXT("and neither disturbed anything"),
		Character.Everything(), WithMaterial);
	TestEqual(TEXT("the three shards are still carried"),
		Character.Inventory->CountOfMaterial(Shard), 3);

	return true;
}

// ---------------------------------------------------------------------------
// Taking something off
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWearingTakesOffIntoTheBag,
	"Cataclysm.Wearing.TakingSomethingOffPutsItInTheBag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWearingTakesOffIntoTheBag::RunTest(const FString& Parameters)
{
	using namespace CataclysmWearingTest;

	FCarriedAndWorn Character;

	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	const int32 Slot = Character.Inventory->AddItem(Of(HelmBase, 3));
	UCataclysmWearing::WearFromCarried(Character.Inventory, Character.Equipment,
									   Slot, Went);
	const int32 Before = Character.Everything();

	const ECataclysmWearResult Result = UCataclysmWearing::TakeOffInto(
		Character.Inventory, Character.Equipment, ECataclysmGearSlot::Head);

	TestTrue(TEXT("it comes off"), Result == ECataclysmWearResult::TakenOff);
	TestEqual(TEXT("and nothing was destroyed"),
		Character.Everything(), Before);
	TestEqual(TEXT("it is carried"), Character.Inventory->NumItems(), 1);
	TestEqual(TEXT("and nothing is worn"), Character.Equipment->NumEquipped(), 0);

	// AN EMPTY SLOT HAS NOTHING TO TAKE OFF, and answers so rather than putting
	// an item with no base in the bag.
	TestTrue(TEXT("an empty gear slot has nothing to take off"),
		UCataclysmWearing::TakeOffInto(Character.Inventory, Character.Equipment,
									   ECataclysmGearSlot::Head)
			== ECataclysmWearResult::NothingWorn);
	TestEqual(TEXT("and asking did not add a phantom to the bag"),
		Character.Inventory->NumItems(), 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWearingKeepsItOnWhenTheBagIsFull,
	"Cataclysm.Wearing.TakingSomethingOffIsRefusedWhenTheBagIsFull",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWearingKeepsItOnWhenTheBagIsFull::RunTest(const FString& Parameters)
{
	using namespace CataclysmWearingTest;

	// THERE IS NO FLOOR TO DROP IT ON FROM A SCREEN. Taking the piece off first
	// and then finding nowhere to put it would leave it in a local variable
	// about to go out of scope, so the room is asked for before anything moves.
	FCarriedAndWorn Character;

	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	const int32 Slot = Character.Inventory->AddItem(Of(HelmBase));
	UCataclysmWearing::WearFromCarried(Character.Inventory, Character.Equipment,
									   Slot, Went);
	FillTheBag(Character);

	const int32 Before = Character.Everything();

	const ECataclysmWearResult Result = UCataclysmWearing::TakeOffInto(
		Character.Inventory, Character.Equipment, ECataclysmGearSlot::Head);

	TestTrue(TEXT("it is refused"),
		Result == ECataclysmWearResult::NoRoomInTheBag);
	TestEqual(TEXT("and nothing was destroyed"),
		Character.Everything(), Before);
	TestNotNull(TEXT("the helm is still worn"),
		Character.Equipment->EquippedAt(ECataclysmGearSlot::Head));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWearingExplainsItself,
	"Cataclysm.Wearing.EveryOutcomeCanBeExplained",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWearingExplainsItself::RunTest(const FString& Parameters)
{
	// THE CONSOLE COMMAND AND THE SCREEN BOTH SHOW THIS, so an outcome added
	// later with no sentence behind it would print nothing at all and read as
	// the command having done nothing.
	const UEnum* Enum = StaticEnum<ECataclysmWearResult>();
	if (!TestNotNull(TEXT("the outcome enum exists"), Enum))
	{
		return false;
	}

	// NumEnums includes the hidden _MAX entry the engine appends, so the last
	// one is skipped.
	for (int32 Index = 0; Index < Enum->NumEnums() - 1; ++Index)
	{
		const ECataclysmWearResult Result =
			static_cast<ECataclysmWearResult>(Enum->GetValueByIndex(Index));
		TestFalse(FString::Printf(TEXT("%s has a sentence"),
								  *Enum->GetNameStringByIndex(Index)),
			UCataclysmWearing::Explain(Result).IsEmpty());
	}

	return true;
}

// ---------------------------------------------------------------------------
// Taking off every weapon. Issue #2983
// ---------------------------------------------------------------------------

/**
 * ANY WEAPON COMES OFF, THE LAST ONE INCLUDED. The project owner, 2026-11-28:
 * "Allow unarmed" (issue #2983). Until then `TakeOffInto` refused the only
 * weapon worn, a rule that came in with the starting weapon in #840 so a
 * character could never be unarmed; the owner could not take every weapon off to
 * put them back in the hands they wanted.
 *
 * A CHARACTER HOLDING NOTHING HAS NO ATTACK, and that is ruled too: "No attack
 * for now". `Cataclysm.Wearing.AnUnarmedCharacterHasNoAttack` holds it.
 *
 * THESE THREE TESTS USED TO ASSERT THE REFUSAL, under names that stated it.
 * They are the same three cases, one weapon, the second of two, and a two-handed
 * weapon, now asserting that each comes off into the bag.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWearingTakesOffTheLastWeapon,
	"Cataclysm.Wearing.TheOnlyWeaponComesOffIntoTheBag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWearingTakesOffTheLastWeapon::RunTest(const FString& Parameters)
{
	using namespace CataclysmWearingTest;

	FCarriedAndWorn Character;

	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	const int32 Slot = Character.Inventory->AddItem(Of(OneHandedBase, 3));
	UCataclysmWearing::WearFromCarried(Character.Inventory, Character.Equipment,
									   Slot, Went);
	if (!TestEqual(TEXT("CONTROL: the sword is worn, in the first hand"),
			Went, ECataclysmGearSlot::Weapon1))
	{
		return false;
	}
	const int32 Before = Character.Everything();

	int32 CarriedAt = INDEX_NONE;
	const ECataclysmWearResult Result = UCataclysmWearing::TakeOffInto(
		Character.Inventory, Character.Equipment, Went, &CarriedAt);

	TestEqual(TEXT("the only weapon comes off"), Result,
		ECataclysmWearResult::TakenOff);
	TestEqual(TEXT("and nothing was destroyed"),
		Character.Everything(), Before);
	TestEqual(TEXT("nothing is worn at all"),
		Character.Equipment->NumEquipped(), 0);
	for (const ECataclysmGearSlot Hand : UCataclysmGearSlots::WeaponSlots())
	{
		TestTrue(FString::Printf(TEXT("hand %d is empty"), static_cast<int32>(Hand)),
			Character.Equipment->SlotIsEmpty(Hand));
	}
	const FCataclysmItem* InTheBag = Character.Inventory->ItemAt(CarriedAt);
	if (TestNotNull(TEXT("the sword is in the bag, where TakeOffInto said"), InTheBag))
	{
		TestEqual(TEXT("and it is the same sword"), InTheBag->Base,
			FName(OneHandedBase));
		TestEqual(TEXT("upgrade level and all"), InTheBag->GearLevel, 3);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWearingTakesOffBothWeapons,
	"Cataclysm.Wearing.BothWeaponsComeOffAndGoBackInTheOtherHands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWearingTakesOffBothWeapons::RunTest(const FString& Parameters)
{
	using namespace CataclysmWearingTest;

	// THE OWNER'S CASE, issue #2983: every weapon off, then each back on in the
	// hand the player wants.
	FCarriedAndWorn Character;

	ECataclysmGearSlot First = ECataclysmGearSlot::Count;
	ECataclysmGearSlot Second = ECataclysmGearSlot::Count;
	UCataclysmWearing::WearFromCarried(Character.Inventory, Character.Equipment,
		Character.Inventory->AddItem(Of(OneHandedBase)), First);
	UCataclysmWearing::WearFromCarried(Character.Inventory, Character.Equipment,
		Character.Inventory->AddItem(Of(OtherOneHandedBase)), Second);

	if (!TestEqual(TEXT("CONTROL: the sword is in the first hand"),
			First, ECataclysmGearSlot::Weapon1)
		|| !TestEqual(TEXT("CONTROL: and the dagger in the second"),
			Second, ECataclysmGearSlot::Weapon2))
	{
		return false;
	}
	const int32 Before = Character.Everything();

	int32 SwordAt = INDEX_NONE;
	int32 DaggerAt = INDEX_NONE;
	TestEqual(TEXT("the sword comes off"),
		UCataclysmWearing::TakeOffInto(Character.Inventory, Character.Equipment,
									   First, &SwordAt), ECataclysmWearResult::TakenOff);
	// THE COUNT IS READ EACH TIME: this second take-off is the one the old rule
	// refused, because the dagger was the last weapon by then.
	TestEqual(TEXT("and then the dagger, the last weapon, comes off too"),
		UCataclysmWearing::TakeOffInto(Character.Inventory, Character.Equipment,
									   Second, &DaggerAt), ECataclysmWearResult::TakenOff);
	TestEqual(TEXT("both hands are empty"),
		Character.Equipment->NumEquipped(), 0);
	TestEqual(TEXT("and nothing was destroyed"),
		Character.Everything(), Before);

	// BACK ON IN THE OTHER HANDS, each named.
	ECataclysmGearSlot DaggerWent = ECataclysmGearSlot::Count;
	ECataclysmGearSlot SwordWent = ECataclysmGearSlot::Count;
	TestEqual(TEXT("the dagger goes into the first hand"),
		UCataclysmWearing::WearFromCarried(Character.Inventory, Character.Equipment,
			DaggerAt, DaggerWent, false, 1, ECataclysmGearSlot::Weapon1),
		ECataclysmWearResult::Worn);
	TestEqual(TEXT("the sword goes into the second hand"),
		UCataclysmWearing::WearFromCarried(Character.Inventory, Character.Equipment,
			SwordAt, SwordWent, false, 1, ECataclysmGearSlot::Weapon2),
		ECataclysmWearResult::Worn);

	const FCataclysmItem* InFirst = Character.Equipment->EquippedAt(ECataclysmGearSlot::Weapon1);
	const FCataclysmItem* InSecond = Character.Equipment->EquippedAt(ECataclysmGearSlot::Weapon2);
	if (TestNotNull(TEXT("the first hand holds something"), InFirst)
		&& TestNotNull(TEXT("and so does the second"), InSecond))
	{
		TestEqual(TEXT("the first hand holds the dagger"), InFirst->Base,
			FName(OtherOneHandedBase));
		TestEqual(TEXT("and the second the sword"), InSecond->Base,
			FName(OneHandedBase));
	}
	TestEqual(TEXT("and still nothing was destroyed"),
		Character.Everything(), Before);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWearingTakesOffATwoHandedWeapon,
	"Cataclysm.Wearing.ATwoHandedWeaponComesOffAndLeavesBothHandsEmpty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWearingTakesOffATwoHandedWeapon::RunTest(const FString& Parameters)
{
	using namespace CataclysmWearingTest;

	// A TWO-HANDED WEAPON IS STORED IN THE FIRST WEAPON SLOT ALONE and leaves
	// the second empty. Taking it off must empty the first and leave nothing
	// behind in the second.
	FCarriedAndWorn Character;

	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	UCataclysmWearing::WearFromCarried(Character.Inventory, Character.Equipment,
		Character.Inventory->AddItem(Of(TwoHandedBase)), Went);
	if (!TestEqual(TEXT("CONTROL: the greatsword is worn"),
			Character.Equipment->NumEquipped(), 1))
	{
		return false;
	}
	const int32 Before = Character.Everything();

	TestEqual(TEXT("the greatsword comes off"),
		UCataclysmWearing::TakeOffInto(Character.Inventory, Character.Equipment,
									   Went), ECataclysmWearResult::TakenOff);
	TestEqual(TEXT("and nothing was destroyed"),
		Character.Everything(), Before);
	for (const ECataclysmGearSlot Hand : UCataclysmGearSlots::WeaponSlots())
	{
		TestTrue(FString::Printf(TEXT("hand %d is empty"), static_cast<int32>(Hand)),
			Character.Equipment->SlotIsEmpty(Hand));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWearingStillTakesOffArmour,
	"Cataclysm.Wearing.ArmourStillComesOffWhileTheOnlyWeaponIsWorn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWearingStillTakesOffArmour::RunTest(const FString& Parameters)
{
	using namespace CataclysmWearingTest;

	// THE RULE IS ABOUT WEAPON SLOTS AND NOTHING ELSE. A version that refused
	// whenever one item was worn would lock the character into its whole outfit,
	// and every other test here would still pass.
	FCarriedAndWorn Character;

	ECataclysmGearSlot WeaponWent = ECataclysmGearSlot::Count;
	ECataclysmGearSlot HelmWent = ECataclysmGearSlot::Count;
	UCataclysmWearing::WearFromCarried(Character.Inventory, Character.Equipment,
		Character.Inventory->AddItem(Of(OneHandedBase)), WeaponWent);
	UCataclysmWearing::WearFromCarried(Character.Inventory, Character.Equipment,
		Character.Inventory->AddItem(Of(HelmBase)), HelmWent);
	const int32 Before = Character.Everything();

	TestTrue(TEXT("the helm comes off even though one weapon is worn"),
		UCataclysmWearing::TakeOffInto(Character.Inventory, Character.Equipment,
									   HelmWent) == ECataclysmWearResult::TakenOff);
	TestEqual(TEXT("and nothing was destroyed"),
		Character.Everything(), Before);
	TestNotNull(TEXT("the weapon is untouched"),
		Character.Equipment->EquippedAt(WeaponWent));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWearingSwapsTheOnlyWeapon,
	"Cataclysm.Wearing.TheOnlyWeaponCanStillBeSwappedForAnother",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWearingSwapsTheOnlyWeapon::RunTest(const FString& Parameters)
{
	using namespace CataclysmWearingTest;

	// THE POINT OF THE WHOLE RULE IS THAT THIS STILL WORKS. Issue #840 was
	// reported as putting a whip on making the character worse; if keeping a
	// weapon on had been written as "refuse to empty a weapon slot" rather than
	// as a check inside TakeOffInto, changing weapon would have been refused too
	// and the fix would have been worse than the fault.
	FCarriedAndWorn Character;

	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	UCataclysmWearing::WearFromCarried(Character.Inventory, Character.Equipment,
		Character.Inventory->AddItem(Of(OneHandedBase)), Went);

	const int32 Carried = Character.Inventory->AddItem(Of(TwoHandedBase, 3));
	const int32 Before = Character.Everything();

	// A TWO-HANDED WEAPON OVER A ONE-HANDED ONE TAKES THE OLD ONE OFF, so this
	// is the case that empties the weapon the character was holding.
	ECataclysmGearSlot SwappedInto = ECataclysmGearSlot::Count;
	const ECataclysmWearResult Result = UCataclysmWearing::WearFromCarried(
		Character.Inventory, Character.Equipment, Carried, SwappedInto);

	TestTrue(TEXT("the new weapon goes on and the old one comes off"),
		Result == ECataclysmWearResult::Swapped);
	TestEqual(TEXT("and nothing was destroyed"),
		Character.Everything(), Before);

	const FCataclysmItem* Worn = Character.Equipment->EquippedAt(SwappedInto);
	if (TestNotNull(TEXT("a weapon is worn afterwards"), Worn))
	{
		TestEqual(TEXT("and it is the new one"), Worn->Base,
			FName(TwoHandedBase));
		TestEqual(TEXT("upgrade level and all"), Worn->GearLevel, 3);
	}

	return true;
}


// ---------------------------------------------------------------------------
// Moving a carried slot with the cursor. Issue #853.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWearingPicksUpAndPutsDown,
	"Cataclysm.Wearing.ACarriedSlotGoesOnTheCursorAndComesBackOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWearingPicksUpAndPutsDown::RunTest(const FString& Parameters)
{
	using namespace CataclysmWearingTest;

	FCarriedAndWorn Character;
	const int32 Where = Character.Inventory->AddItem(Of(HelmBase, 3));
	const int32 Before = Character.Everything();

	TestFalse(TEXT("nothing is held to begin with"),
		Character.Inventory->IsHolding());

	TestEqual(TEXT("picking it up succeeds"),
		UCataclysmWearing::PickUpCarried(Character.Inventory, Where),
		ECataclysmWearResult::PickedUp);
	TestTrue(TEXT("something is held"), Character.Inventory->IsHolding());
	TestEqual(TEXT("and it is the slot that was pressed"),
		Character.Inventory->HeldSlot(), Where);

	// THE ITEM DID NOT GO ANYWHERE, and that is the whole design. It is drawn as
	// though it were on the cursor and it is still one of the 48, so a save taken
	// now writes it out and there is no third place for it to be lost from.
	TestEqual(TEXT("the character still has everything it had"),
		Character.Everything(), Before);
	const FCataclysmItem* Still = Character.Inventory->ItemAt(Where);
	TestTrue(TEXT("the item is still in the slot it was picked up from"),
		Still != nullptr && Still->Base == FName(HelmBase));

	// PUTTING IT BACK WHERE IT CAME FROM IS HOW A PLAYER CANCELS.
	TestEqual(TEXT("putting it back down where it came from succeeds"),
		UCataclysmWearing::PutDownCarried(Character.Inventory, FIntPoint(0, 0)),
		ECataclysmWearResult::PutDown);
	TestFalse(TEXT("nothing is held afterwards"),
		Character.Inventory->IsHolding());
	TestEqual(TEXT("and nothing was lost"), Character.Everything(), Before);

	// LETTING GO WITHOUT PUTTING IT DOWN, which is what closing the screen does.
	UCataclysmWearing::PickUpCarried(Character.Inventory, Where);
	UCataclysmWearing::ReleaseHeld(Character.Inventory);
	TestFalse(TEXT("releasing clears the cursor"),
		Character.Inventory->IsHolding());
	TestEqual(TEXT("and it loses nothing, because nothing had moved"),
		Character.Everything(), Before);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWearingExchangesTwoSlots,
	"Cataclysm.Wearing.PuttingOneDownOnAnotherExchangesThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWearingExchangesTwoSlots::RunTest(const FString& Parameters)
{
	using namespace CataclysmWearingTest;

	// A HELM AT 0,0 AND BOOTS UNDER IT AT 0,2, two cells by two each.
	FCarriedAndWorn Character;
	UCataclysmInventoryComponent& Bag = *Character.Inventory;
	const int32 Helm = Bag.AddItem(Of(HelmBase));
	const int32 Boots = Bag.AddItem(Of(BootsBase));
	const int32 Before = Character.Everything();

	UCataclysmWearing::PickUpCarried(&Bag, Helm);
	TestEqual(TEXT("putting it half over the boots is an exchange"),
		UCataclysmWearing::PutDownCarried(&Bag, FIntPoint(0, 1)), ECataclysmWearResult::Exchanged);
	TestEqual(TEXT("the helm lies where it was put"), Bag.PieceAt(FIntPoint(0, 1)), Helm);
	TestEqual(TEXT("and the boots are held next"), Bag.HeldSlot(), Boots);
	TestEqual(TEXT("in a place of their own, the first free one: they are in the bag all the while"),
		Bag.PieceAt(FIntPoint(0, 3)), Boots);
	TestEqual(TEXT("and the character has exactly what it had"), Character.Everything(), Before);

	TestEqual(TEXT("an empty place is a plain put down"),
		UCataclysmWearing::PutDownCarried(&Bag, FIntPoint(18, 10)), ECataclysmWearResult::PutDown);
	TestFalse(TEXT("nothing is held after it"), Bag.IsHolding());
	TestEqual(TEXT("the boots lie in the last corner"), Bag.PieceAt(FIntPoint(19, 11)), Boots);

	// WHAT DOES NOT FIT IS REFUSED AND STAYS HELD: half outside, and over two pieces at once.
	UCataclysmWearing::PickUpCarried(&Bag, Boots);
	TestEqual(TEXT("half outside the bag is refused"),
		UCataclysmWearing::PutDownCarried(&Bag, FIntPoint(19, 5)), ECataclysmWearResult::DoesNotFitThere);
	TestEqual(TEXT("and the boots are still held"), Bag.HeldSlot(), Boots);
	UCataclysmWearing::ReleaseHeld(&Bag);
	const int32 Gloves = Bag.AddItem(Of(TEXT("Gloves_Gauntlets")));
	int32 Other = INDEX_NONE;
	TestTrue(TEXT("set-up: the gauntlets lie to the right of the helm"), Gloves != INDEX_NONE && Bag.PutAt(Gloves, FIntPoint(2, 1), Other));
	UCataclysmWearing::PickUpCarried(&Bag, Boots);
	TestEqual(TEXT("over the helm and the gauntlets at once is refused"),
		UCataclysmWearing::PutDownCarried(&Bag, FIntPoint(1, 1)), ECataclysmWearResult::DoesNotFitThere);
	TestEqual(TEXT("and still nothing was lost"), Character.Everything(), Before + 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWearingCursorRefusals,
	"Cataclysm.Wearing.TheCursorRefusesWhatItShould",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWearingCursorRefusals::RunTest(const FString& Parameters)
{
	using namespace CataclysmWearingTest;

	FCarriedAndWorn Character;
	const int32 Where = Character.Inventory->AddItem(Of(HelmBase));
	const int32 Empty = Character.Inventory->AddItem(Of(BootsBase));
	Character.Inventory->RemoveItemAt(Empty);

	TestEqual(TEXT("putting down with nothing held is refused"),
		UCataclysmWearing::PutDownCarried(Character.Inventory, FIntPoint(0, 0)),
		ECataclysmWearResult::NothingHeld);

	TestEqual(TEXT("picking up an empty cell is refused"),
		UCataclysmWearing::PickUpCarried(Character.Inventory, Empty),
		ECataclysmWearResult::NothingToPickUp);
	TestFalse(TEXT("and nothing is held after that refusal"),
		Character.Inventory->IsHolding());

	TestEqual(TEXT("picking up a cell outside the bag is refused"),
		UCataclysmWearing::PickUpCarried(Character.Inventory, 999),
		ECataclysmWearResult::NothingToPickUp);

	// ONE THING AT A TIME. A second pick up while holding would have to decide
	// what happens to the first, and every answer is a rule the player has to
	// learn. Refusing is the one answer that needs no explaining.
	UCataclysmWearing::PickUpCarried(Character.Inventory, Where);
	const int32 Other = Character.Inventory->AddItem(Of(BootsBase));
	TestEqual(TEXT("picking up a second thing is refused"),
		UCataclysmWearing::PickUpCarried(Character.Inventory, Other),
		ECataclysmWearResult::AlreadyHolding);
	TestEqual(TEXT("and the first thing is still the one held"),
		Character.Inventory->HeldSlot(), Where);

	TestEqual(TEXT("no inventory at all is refused"),
		UCataclysmWearing::PickUpCarried(nullptr, 0),
		ECataclysmWearResult::NothingToWorkWith);
	TestEqual(TEXT("and so is putting down without one"),
		UCataclysmWearing::PutDownCarried(nullptr, FIntPoint(0, 0)),
		ECataclysmWearResult::NothingToWorkWith);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWearingPicksUpAWornPiece,
	"Cataclysm.Wearing.AWornPieceComesOffOntoTheCursor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWearingPicksUpAWornPiece::RunTest(const FString& Parameters)
{
	using namespace CataclysmWearingTest;

	FCarriedAndWorn Character;
	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	UCataclysmWearing::WearFromCarried(Character.Inventory, Character.Equipment,
		Character.Inventory->AddItem(Of(HelmBase)), Went);
	const int32 Before = Character.Everything();

	TestEqual(TEXT("taking it off onto the cursor succeeds"),
		UCataclysmWearing::PickUpWorn(Character.Inventory, Character.Equipment,
									  Went),
		ECataclysmWearResult::PickedUp);
	TestTrue(TEXT("something is held"), Character.Inventory->IsHolding());

	// IT IS IN THE BAG, in the slot the cursor is pointing at. A worn piece is
	// not a carried slot, so it has to land in one before it can be held.
	const FCataclysmItem* Held =
		Character.Inventory->ItemAt(Character.Inventory->HeldSlot());
	TestTrue(TEXT("the held slot holds the piece that came off"),
		Held != nullptr && Held->Base == FName(HelmBase));
	TestEqual(TEXT("and the character has exactly what it had"),
		Character.Everything(), Before);

	// A REFUSAL TakeOffInto MAKES COMES BACK UNCHANGED, and nothing is left on
	// the cursor after it. A full bag is the one left since issue #2983.
	FCarriedAndWorn Full;
	ECataclysmGearSlot WentToo = ECataclysmGearSlot::Count;
	UCataclysmWearing::WearFromCarried(Full.Inventory, Full.Equipment,
		Full.Inventory->AddItem(Of(HelmBase)), WentToo);
	FillTheBag(Full);
	TestEqual(TEXT("a full bag refuses it"),
		UCataclysmWearing::PickUpWorn(Full.Inventory, Full.Equipment, WentToo),
		ECataclysmWearResult::NoRoomInTheBag);
	TestFalse(TEXT("and nothing is held after that refusal"),
		Full.Inventory->IsHolding());

	// A CHARACTER'S ONLY WEAPON COMES OFF ONTO THE CURSOR LIKE ANY PIECE, since
	// the owner's "Allow unarmed" of 2026-11-28 (issue #2983). It was refused here
	// until then.
	FCarriedAndWorn Armed;
	ECataclysmGearSlot WeaponSlot = ECataclysmGearSlot::Count;
	UCataclysmWearing::WearFromCarried(Armed.Inventory, Armed.Equipment,
		Armed.Inventory->AddItem(Of(OneHandedBase)), WeaponSlot);
	TestEqual(TEXT("a character's only weapon comes off onto the cursor"),
		UCataclysmWearing::PickUpWorn(Armed.Inventory, Armed.Equipment,
									  WeaponSlot),
		ECataclysmWearResult::PickedUp);
	const FCataclysmItem* HeldWeapon =
		Armed.Inventory->ItemAt(Armed.Inventory->HeldSlot());
	TestTrue(TEXT("and the weapon is what is held"),
		Armed.Inventory->IsHolding() && HeldWeapon != nullptr
			&& HeldWeapon->Base == FName(OneHandedBase));
	TestTrue(TEXT("with its hand empty"), Armed.Equipment->SlotIsEmpty(WeaponSlot));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWearingCursorLosesNothing,
	"Cataclysm.Wearing.NoItemIsLostHoweverOftenTheCursorMovesThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWearingCursorLosesNothing::RunTest(const FString& Parameters)
{
	using namespace CataclysmWearingTest;

	// THE ONE RULE THIS MODULE STATES TWICE, applied to the cursor. Every path
	// leaves every item either worn or carried, or changes nothing at all.
	FCarriedAndWorn Character;
	const TCHAR* Bases[] = { HelmBase, BootsBase, OneHandedBase,
							 OtherOneHandedBase, TwoHandedBase };
	for (const TCHAR* Base : Bases)
	{
		Character.Inventory->AddItem(Of(Base));
	}

	/** How many of each base the character holds anywhere. */
	auto Census = [&Character]() -> TMap<FName, int32>
	{
		TMap<FName, int32> Counted;
		for (const FCataclysmCarriedSlot& Slot : Character.Inventory->GetSlots())
		{
			if (!UCataclysmInventoryComponent::SlotIsEmpty(Slot.Item))
			{
				++Counted.FindOrAdd(Slot.Item.Base);
			}
		}
		return Counted;
	};

	const TMap<FName, int32> Before = Census();
	const int32 CountBefore = Character.Everything();

	// A LONG SEQUENCE, INCLUDING THE REFUSALS. A rule that only holds for the
	// gestures that succeed is not the rule this module states.
	const int32 Slots = Character.Inventory->GetSlots().Num();
	for (int32 Step = 0; Step < 200; ++Step)
	{
		const int32 Target = (Step * 7 + 3) % Slots;
		if (Character.Inventory->IsHolding())
		{
			UCataclysmWearing::PutDownCarried(Character.Inventory, FIntPoint(Step * 7 % 20, Step * 5 % 12));
		}
		else
		{
			UCataclysmWearing::PickUpCarried(Character.Inventory, Target);
		}
	}
	UCataclysmWearing::ReleaseHeld(Character.Inventory);

	const TMap<FName, int32> After = Census();
	TestEqual(TEXT("the character has the same number of things"),
		Character.Everything(), CountBefore);
	TestEqual(TEXT("and the same kinds of them"), After.Num(), Before.Num());

	for (const TPair<FName, int32>& Each : Before)
	{
		const int32* Now = After.Find(Each.Key);
		TestTrue(FString::Printf(TEXT("%s is still here"), *Each.Key.ToString()),
			Now != nullptr && *Now == Each.Value);
	}

	return true;
}

/**
 * Six hundred random steps -- picking up, lifting, putting down, wearing, taking off, sorting, dropping, being handed a piece on a
 * full bag, saving and loading -- and after each every piece ever made is in exactly one place, and no two lie on one cell.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWearingRandomSteps,
	"Cataclysm.Wearing.InSixHundredRandomStepsNoPieceIsLostDoubledOrOnAnothersCells",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWearingRandomSteps::RunTest(const FString& Parameters)
{
	using namespace CataclysmWearingTest;

	const UDataTable* Table = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("the table of bases"), Table))
	{
		return false;
	}
	const TArray<FName> Bases = Table->GetRowNames();
	FRandomStream Random(20261231);
	FCarriedAndWorn Character;
	UCataclysmInventoryComponent& Bag = *Character.Inventory;

	// EACH PIECE HAS A NUMBER, kept in its residue, which nothing here changes.
	int32 Made = 0;
	const auto NumberOf = [](const FCataclysmItem& Item) { return FMath::RoundToInt32(Item.Residue * 1000.0f); };
	const auto Make = [&]
	{
		FCataclysmItem Item;
		Item.Base = Bases[Random.RandRange(0, Bases.Num() - 1)];
		Item.Residue = ++Made / 1000.0f;
		return Item;
	};
	TArray<int32> OnTheFloor;
	int32 MostBeside = 0;
	int32 Worn = 0;
	int32 Refused = 0;
	int32 Moved = 0;

	for (int32 Step = 0; Step < 600; ++Step)
	{
		const int32 Slot = Random.RandRange(0, FMath::Max(0, Bag.GetSlots().Num() - 1));
		ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
		const int32 What = Random.RandRange(0, 19);
		if (What < 7)
		{
			const FCataclysmItem Found = Make();
			if (Bag.AddItem(Found) == INDEX_NONE)
			{
				OnTheFloor.Add(NumberOf(Found));
				++Refused;
			}
		}
		else if (What < 12)
		{
			const FIntPoint Corner(Random.RandRange(-1, 19), Random.RandRange(-1, 11));
			const ECataclysmWearResult Result = Bag.IsHolding() ? UCataclysmWearing::PutDownCarried(&Bag, Corner)
																: UCataclysmWearing::PickUpCarried(&Bag, Slot);
			Moved += Result == ECataclysmWearResult::PutDown || Result == ECataclysmWearResult::Exchanged ? 1 : 0;
		}
		else if (What < 15)
		{
			const ECataclysmWearResult Result = UCataclysmWearing::WearFromCarried(&Bag, Character.Equipment, Slot, Went, true);
			Worn += Result == ECataclysmWearResult::Worn || Result == ECataclysmWearResult::Swapped ? 1 : 0;
		}
		else if (What == 15)
		{
			UCataclysmWearing::TakeOffInto(&Bag, Character.Equipment,
										   static_cast<ECataclysmGearSlot>(Random.RandRange(0, static_cast<int32>(ECataclysmGearSlot::Count) - 1)));
		}
		else if (What == 16)
		{
			Bag.Sort();
		}
		else if (What == 17)
		{
			if (const FCataclysmItem* Leaving = Bag.ItemAt(Slot))
			{
				OnTheFloor.Add(NumberOf(*Leaving));
				Bag.RemoveItemAt(Slot);
			}
		}
		else if (What == 18 && Step % 3 == 0)
		{
			Bag.Stow(Make());
		}
		else
		{
			const TArray<FCataclysmCarriedSlot> Saved = Bag.GetSlots();
			Bag.RestoreSlots(Saved);
		}
		MostBeside = FMath::Max(MostBeside, Bag.NumBeside());

		// EVERY PIECE ONCE, AND EVERY CELL HELD BY ONE.
		TArray<int32> Found = OnTheFloor;
		TMap<FIntPoint, int32> Cells;
		bool bGood = true;
		for (int32 Each = 0; Each < Bag.GetSlots().Num(); ++Each)
		{
			const FCataclysmCarriedSlot& Carried = Bag.GetSlots()[Each];
			if (UCataclysmInventoryComponent::SlotIsEmpty(Carried.Item))
			{
				continue;
			}
			Found.Add(NumberOf(Carried.Item));
			const FIntPoint Size = UCataclysmInventoryComponent::CellsOf(Carried.Item);
			for (int32 Cell = 0; !Bag.IsBeside(Each) && Cell < Size.X * Size.Y; ++Cell)
			{
				const FIntPoint At(Carried.Column + Cell % Size.X, Carried.Row + Cell / Size.X);
				bGood = bGood && At.X >= 0 && At.X < 20 && At.Y >= 0 && At.Y < 12 && !Cells.Contains(At) && Bag.PieceAt(At) == Each;
				Cells.Add(At, Each);
			}
		}
		for (const ECataclysmGearSlot GearSlot : UCataclysmGearSlots::AllSlots())
		{
			if (const FCataclysmItem* On = Character.Equipment->EquippedAt(GearSlot))
			{
				Found.Add(NumberOf(*On));
			}
		}
		Found.Sort();
		bGood = bGood && Found.Num() == Made && Cells.Num() == Bag.NumCellsUsed();
		for (int32 Each = 0; bGood && Each < Found.Num(); ++Each)
		{
			bGood = Found[Each] == Each + 1;
		}
		if (!TestTrue(FString::Printf(TEXT("after step %d (kind %d): %d pieces made, %d found, each once, no two on one cell"), Step, What,
									  Made, Found.Num()), bGood))
		{
			return false;
		}
	}
	AddInfo(FString::Printf(TEXT("RANDOM BAG: %d pieces made, %d worn, %d put down by hand, %d refused, at most %d beside the bag"), Made, Worn,
							Moved, Refused, MostBeside));

	// CONTROL: the steps did meet what they are here for.
	TestTrue(TEXT("CONTROL: pieces were worn, moved, refused and stood beside the bag"), Worn > 20 && Moved > 20 && Refused > 5 && MostBeside > 0);
	return true;
}

namespace CataclysmWearingTest
{
	/** The PLAY LOOP lines said while it lives, in order, without their prefix. */
	struct FWoreLines : public FOutputDevice
	{
		TArray<FString> Lines;

		FWoreLines()
		{
			if (GLog)
			{
				GLog->AddOutputDevice(this);
			}
		}

		virtual ~FWoreLines() override
		{
			if (GLog)
			{
				GLog->RemoveOutputDevice(this);
			}
		}

		virtual void Serialize(const TCHAR* Text, ELogVerbosity::Type Verbosity, const FName& Category) override
		{
			const FString Line(Text);
			if (Category == FName(TEXT("LogCataclysm")) && Line.StartsWith(FCataclysmPlayLoopLog::Prefix))
			{
				Lines.Add(Line.RightChop(FCString::Strlen(FCataclysmPlayLoopLog::Prefix)));
			}
		}

		/** What was said, after the log is flushed: a line written off the game thread is buffered until then. */
		const TArray<FString>& Said()
		{
			if (GLog)
			{
				GLog->Flush();
			}
			return Lines;
		}
	};
}

/**
 * Wearing a piece says a PLAY LOOP line naming it, the slot it went to, and the basic attack's hit before and after.
 * The coordinating session's ruling of 2026-11-19. Prints "WORE".
 *
 * THESE COMPONENTS BELONG TO NO ACTOR, so there is no ability system to read a hit from and the line says 0 to 0, which
 * is what `FCataclysmPlayLoopLog::HitsOf` answers for that. The figures a real character's line carries are the item
 * comparison's, held by `Cataclysm.ItemComparison.ANecklaceAgainstTheRunsFamilyRaisesItsLineAndNotThePlainHit`, and
 * the words by `Cataclysm.PlayLoop.ThePickedUpAndWoreLinesNameThePieceAndTheHitBeforeAndAfter`. This one holds that
 * the wear says it, once, and that a refused wear says nothing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWearingSaysAPlayLoopLine,
	"Cataclysm.Wearing.WearingAPieceSaysAPlayLoopLineWithItsNameAndSlot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWearingSaysAPlayLoopLine::RunTest(const FString& Parameters)
{
	using namespace CataclysmWearingTest;

	FCarriedAndWorn Character;
	const int32 Slot = Character.Inventory->AddItem(Of(HelmBase, 4));

	FWoreLines Capture;
	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	const ECataclysmWearResult Result = UCataclysmWearing::WearFromCarried(
		Character.Inventory, Character.Equipment, Slot, Went);
	TestTrue(TEXT("CONTROL: the helm goes on"), Result == ECataclysmWearResult::Worn);
	TestEqual(TEXT("one line, naming the helm by its base's name and the slot it went to"), Capture.Said(),
			  TArray<FString>{TEXT("wore Helm in Head: basic attack hit 0 to 0")});

	// A REFUSED WEAR SAYS NOTHING: an empty cell has nothing to wear.
	UCataclysmWearing::WearFromCarried(Character.Inventory, Character.Equipment, Slot, Went);
	TestEqual(TEXT("and a wear that did not happen adds no line"), Capture.Said().Num(), 1);

	AddInfo(TEXT("WORE: ") + FString::Join(Capture.Said(), TEXT(" | ")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
