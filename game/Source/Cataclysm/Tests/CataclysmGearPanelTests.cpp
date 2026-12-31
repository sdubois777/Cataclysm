// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Interface/CataclysmGearPanel.h"
#include "Interface/CataclysmInventoryScreen.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"

/**
 * Tests for the panel of worn gear. Issue #831.
 *
 * WHAT CAN AND CANNOT BE CHECKED HERE. Nothing in this project can watch a
 * widget draw -- the automation command in `tools/unreal_build.py` passes
 * `-nullrhi`, which is issue #559 -- so the panel appearing at all is something
 * only a person can confirm. What is covered is every decision made outside the
 * widget, and there are three worth having:
 *
 *   **Nineteen slots and nineteen places.** A slot with no position lands off
 *   the panel, and a position two slots share puts one cell on top of another.
 *   Both look like a missing slot rather than like a fault.
 *
 *   **A slot is as large as what goes in it, and lies on nothing else.** The
 *   places are written by hand round the figure, so nothing but this keeps two of
 *   them apart, or a greatsword's slot as large as a greatsword.
 *
 *   **An empty slot says what it is for.** Nineteen blank squares tell a player
 *   nothing about where a ring goes.
 */
namespace CataclysmGearPanelTest
{
	FCataclysmItem Of(const TCHAR* Base)
	{
		FCataclysmItem Item;
		Item.Base = FName(Base);
		return Item;
	}

	UCataclysmEquipmentComponent* MakeEquipment()
	{
		return NewObject<UCataclysmEquipmentComponent>(GetTransientPackage());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGearPanelPlacesEverySlot,
	"Cataclysm.GearPanel.EverySlotHasAPlaceOfItsOwn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGearPanelPlacesEverySlot::RunTest(const FString& Parameters)
{
	using FScreen = UCataclysmInventoryScreen;

	// THE FIGURE, THE BAG AND EVERY SLOT: all inside the panel, and none over another.
	TArray<TPair<FString, FBox2f>> Places;
	Places.Emplace(TEXT("the figure"), UCataclysmGearPanel::FigurePlace());
	const FVector2f Bag(FScreen::BagLeftPx, FScreen::BagTopPx);
	Places.Emplace(TEXT("the bag"), FBox2f(Bag, Bag + FVector2f(UCataclysmInventoryComponent::Columns, UCataclysmInventoryComponent::Rows)
														  * FScreen::CellPx));
	for (const ECataclysmGearSlot Slot : UCataclysmGearSlots::AllSlots())
	{
		Places.Emplace(UCataclysmGearSlots::DisplayName(Slot), UCataclysmGearPanel::PlaceOf(Slot));
	}
	TestEqual(TEXT("nineteen slots, the figure and the bag"), Places.Num(), 21);
	const FBox2f Panel(FVector2f::ZeroVector, FVector2f(FScreen::PanelWidthPx, FScreen::PanelHeightPx));
	for (int32 One = 0; One < Places.Num(); ++One)
	{
		TestTrue(*(Places[One].Key + TEXT(" is inside the panel")),
			Panel.IsInsideOrOn(Places[One].Value.Min) && Panel.IsInsideOrOn(Places[One].Value.Max));
		for (int32 Other = One + 1; Other < Places.Num(); ++Other)
		{
			const FBox2f Both = Places[One].Value.Overlap(Places[Other].Value);
			TestTrue(*(Places[One].Key + TEXT(" does not cover ") + Places[Other].Key),
				!Both.bIsValid || Both.GetArea() <= 0.0f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGearPanelSlotSizes,
	"Cataclysm.GearPanel.ASlotIsAsLargeAsTheLargestPieceThatGoesInIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGearPanelSlotSizes::RunTest(const FString& Parameters)
{
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("the table of bases"), Bases))
	{
		return false;
	}
	TMap<ECataclysmGearSlot, FIntPoint> Largest;
	for (const FName& Base : Bases->GetRowNames())
	{
		const FCataclysmItemBaseRow* Row = Bases->FindRow<FCataclysmItemBaseRow>(Base, TEXT("GearPanelTests"));
		FCataclysmItem Item;
		Item.Base = Base;
		for (const ECataclysmGearSlot Slot : UCataclysmGearSlots::CandidateSlotsFor(Row->Slot))
		{
			FIntPoint& Size = Largest.FindOrAdd(Slot, FIntPoint(0, 0));
			Size = Size.ComponentMax(UCataclysmInventoryComponent::CellsOf(Item));
		}
	}
	for (const ECataclysmGearSlot Slot : UCataclysmGearSlots::AllSlots())
	{
		const FString Name = UCataclysmGearSlots::DisplayName(Slot);
		TestEqual(*(Name + TEXT(" is as large as the largest piece for it")), UCataclysmGearPanel::CellsOf(Slot), Largest.FindRef(Slot));
		TestTrue(*(Name + TEXT(" is drawn at that size")),
			UCataclysmGearPanel::PlaceOf(Slot).GetSize().Equals(FVector2f(UCataclysmGearPanel::CellsOf(Slot)) * UCataclysmInventoryScreen::CellPx));
		TestTrue(*(Name + TEXT("'s picture while it is empty is a base's")), Bases->FindRowUnchecked(UCataclysmGearPanel::GhostFor(Slot)) != nullptr);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGearPanelLabels,
	"Cataclysm.GearPanel.AnEmptySlotSaysWhatItIsFor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGearPanelLabels::RunTest(const FString& Parameters)
{
	using namespace CataclysmGearPanelTest;

	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();

	// NINETEEN BLANK SQUARES WOULD SAY NOTHING. The carried grid can leave an
	// empty cell blank because each of its cells accepts anything; here the
	// whole point of a cell is which one thing goes in it.
	for (const ECataclysmGearSlot Slot : UCataclysmGearSlots::AllSlots())
	{
		const FString Empty =
			UCataclysmGearPanel::LabelFor(Slot, nullptr, Bases);
		TestFalse(FString::Printf(TEXT("the empty %s slot says something"),
								  *UCataclysmGearSlots::DisplayName(Slot)),
			Empty.IsEmpty());
	}

	// WHEN SOMETHING IS WORN IT IS THE BASE'S NAME, the same as the carried grid
	// shows. A cell has room for one word; the whole name is in the tool tip.
	const FCataclysmItem Helm = Of(TEXT("Head_Helm"));
	const FString Worn =
		UCataclysmGearPanel::LabelFor(ECataclysmGearSlot::Head, &Helm, Bases);
	TestEqual(TEXT("a worn helm is named by its base"), Worn, FString(TEXT("Helm")));
	TestNotEqual(TEXT("which is not what the empty slot said"), Worn,
		UCataclysmGearPanel::LabelFor(ECataclysmGearSlot::Head, nullptr, Bases));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGearPanelBlockedHand,
	"Cataclysm.GearPanel.TheSecondHandIsMarkedBlockedByATwoHandedWeapon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGearPanelBlockedHand::RunTest(const FString& Parameters)
{
	using namespace CataclysmGearPanelTest;

	// THE ONE CELL THAT IS EMPTY AND NOT FREE. A two-handed weapon is stored in
	// the first weapon slot alone, so its affixes are not counted twice, which
	// leaves the second reading as empty. A player would try to put something in
	// it.
	UCataclysmEquipmentComponent* Equipment = MakeEquipment();

	TestFalse(TEXT("an empty second hand is not blocked"),
		UCataclysmGearPanel::SlotIsBlocked(ECataclysmGearSlot::Weapon2, Equipment));

	FCataclysmItem Removed;
	FCataclysmItem AlsoRemoved;
	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	Equipment->Equip(Of(TEXT("Weapon_Greatsword")), Removed, AlsoRemoved, Went);

	TestTrue(TEXT("a two-handed weapon blocks the second hand"),
		UCataclysmGearPanel::SlotIsBlocked(ECataclysmGearSlot::Weapon2, Equipment));
	TestFalse(TEXT("and does not block the first, which holds it"),
		UCataclysmGearPanel::SlotIsBlocked(ECataclysmGearSlot::Weapon1, Equipment));

	// A ONE-HANDED WEAPON BLOCKS NOTHING.
	Equipment->UnequipEverything();
	Equipment->Equip(Of(TEXT("Weapon_Sword")), Removed, AlsoRemoved, Went);
	TestFalse(TEXT("a one-handed weapon leaves the other hand free"),
		UCataclysmGearPanel::SlotIsBlocked(ECataclysmGearSlot::Weapon2, Equipment));

	// AND NEITHER DOES A HELM, which is the case a check written as "is anything
	// worn" would get wrong.
	TestFalse(TEXT("nothing else is ever blocked"),
		UCataclysmGearPanel::SlotIsBlocked(ECataclysmGearSlot::Head, Equipment));

	return true;
}


/**
 * An empty weapon hand says what it costs; an empty boot slot does not.
 *
 * WHY THE TWO DIFFER. Every other gear slot is worth nothing while empty and
 * obviously so. A weapon hand is not: `UCataclysmItemModifiers::BlendedWeaponDamage`
 * SUMS the attack damage of both weapons, so a character holding one one-handed
 * weapon deals a little over half the base damage of the same character holding
 * two.
 *
 * AND IT IS EASY TO END UP THERE WITHOUT ASKING.
 * `UCataclysmEquipmentComponent::EquipInto` takes a two-handed weapon off when a
 * one-handed one is put into either hand, leaving the other hand empty. Issue
 * #1184 reported exactly that: a hand emptied and 40% of the damage gone, with
 * nothing on screen saying so.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGearPanelSaysAnEmptyHandCosts,
	"Cataclysm.GearPanel.AnEmptyWeaponHandSaysWhatItCostsAndOtherEmptySlotsDoNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGearPanelSaysAnEmptyHandCosts::RunTest(const FString& Parameters)
{
	using namespace CataclysmGearPanelTest;

	UCataclysmEquipmentComponent* Equipment = MakeEquipment();
	if (!TestNotNull(TEXT("equipment"), Equipment))
	{
		return false;
	}

	// NOTHING WORN AT ALL. Both hands are empty and that is its own sentence,
	// because being unarmed is a different problem from having one hand free.
	for (const ECataclysmGearSlot Hand : {ECataclysmGearSlot::Weapon1,
										  ECataclysmGearSlot::Weapon2})
	{
		TestEqual(TEXT("with nothing worn, a hand says both are empty"),
			UCataclysmGearPanel::EmptyWeaponHandNote(Hand, Equipment),
			FString(TEXT("Both hands are empty.")));
	}

	// NO OTHER EMPTY SLOT SAYS ANYTHING. An empty boot slot is worth nothing and
	// the player can see that; adding a note to all nineteen would be noise.
	for (const ECataclysmGearSlot Slot : UCataclysmGearSlots::AllSlots())
	{
		if (UCataclysmGearSlots::IsWeaponSlot(Slot))
		{
			continue;
		}
		TestTrue(*FString::Printf(
			TEXT("the %s slot says nothing about being empty"),
			*UCataclysmGearSlots::DisplayName(Slot)),
			UCataclysmGearPanel::EmptyWeaponHandNote(Slot, Equipment).IsEmpty());
	}

	// ONE ONE-HANDED WEAPON WORN. The other hand now has something to say, and
	// the hand holding the weapon does not.
	FCataclysmItem Removed;
	FCataclysmItem AlsoRemoved;
	ECataclysmGearSlot Where = ECataclysmGearSlot::Count;
	Equipment->Equip(Of(TEXT("Weapon_Sword")), Removed, AlsoRemoved, Where);
	TestEqual(TEXT("the sword went into a weapon slot"),
		static_cast<int32>(UCataclysmGearSlots::IsWeaponSlot(Where)), 1);

	const ECataclysmGearSlot Other =
		Where == ECataclysmGearSlot::Weapon1 ? ECataclysmGearSlot::Weapon2
											 : ECataclysmGearSlot::Weapon1;

	TestTrue(TEXT("the hand holding the sword says nothing"),
		UCataclysmGearPanel::EmptyWeaponHandNote(Where, Equipment).IsEmpty());

	const FString Note =
		UCataclysmGearPanel::EmptyWeaponHandNote(Other, Equipment);
	TestFalse(TEXT("the free hand says something"), Note.IsEmpty());
	TestTrue(TEXT("and it says the damage of a second weapon adds"),
		Note.Contains(TEXT("adds its damage")));

	// A SHIELD IS NAMED, because it looks like an answer and is not: it supplies
	// no attack damage, so Axe and Shield deals what Axe alone deals.
	TestTrue(TEXT("and it warns that a shield adds no damage"),
		Note.Contains(TEXT("shield")));

	// A TWO-HANDED WEAPON WORN. The second hand is not empty, it is held, and
	// SlotIsBlocked already says that. Two different sentences about the same
	// cell would contradict each other.
	UCataclysmEquipmentComponent* TwoHanded = MakeEquipment();
	TwoHanded->Equip(Of(TEXT("Weapon_Greatsword")), Removed, AlsoRemoved, Where);
	TestTrue(TEXT("a two-handed weapon holds both hands"),
		TwoHanded->TwoHandedOccupiesBothWeaponSlots());
	TestTrue(TEXT("so the blocked second hand adds no empty-hand note"),
		UCataclysmGearPanel::EmptyWeaponHandNote(
			ECataclysmGearSlot::Weapon2, TwoHanded).IsEmpty());

	// AND NO EQUIPMENT AT ALL IS NOT A CRASH.
	TestTrue(TEXT("no equipment component says nothing"),
		UCataclysmGearPanel::EmptyWeaponHandNote(
			ECataclysmGearSlot::Weapon1, nullptr).IsEmpty());

	return true;
}

/**
 * A one-handed weapon worn over a two-handed one leaves exactly ONE hand filled.
 *
 * THIS STATES WHAT THE GAME DOES RATHER THAN WHAT IT SHOULD DO, which is what
 * issue #1184 asked for: "a test that a one-handed weapon equipped over a
 * two-handed one leaves exactly one weapon slot filled, which states the current
 * behaviour so a later change to it is deliberate."
 *
 * The behaviour is deliberate -- `EquipInto` records that refusing would leave
 * the player unable to change weapon without an explicit unequip they have no
 * reason to know about -- but it costs a large amount of damage silently, so the
 * gear panel now says so and this pins the shape that note describes.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneHanderOverTwoLeavesAHandEmpty,
	"Cataclysm.GearPanel.AOneHandedWeaponOverATwoHandedOneLeavesExactlyOneHandFilled",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmOneHanderOverTwoLeavesAHandEmpty::RunTest(const FString& Parameters)
{
	using namespace CataclysmGearPanelTest;

	UCataclysmEquipmentComponent* Equipment = MakeEquipment();
	if (!TestNotNull(TEXT("equipment"), Equipment))
	{
		return false;
	}

	FCataclysmItem Removed;
	FCataclysmItem AlsoRemoved;
	ECataclysmGearSlot Where = ECataclysmGearSlot::Count;

	Equipment->Equip(Of(TEXT("Weapon_Greatsword")), Removed, AlsoRemoved, Where);
	TestTrue(TEXT("the two-handed weapon holds both hands"),
		Equipment->TwoHandedOccupiesBothWeaponSlots());

	// THE SWAP. One item goes on and the two-handed weapon comes off.
	Equipment->Equip(Of(TEXT("Weapon_Sword")), Removed, AlsoRemoved, Where);

	int32 HandsFilled = 0;
	for (const ECataclysmGearSlot Slot : UCataclysmGearSlots::AllSlots())
	{
		if (UCataclysmGearSlots::IsWeaponSlot(Slot)
			&& Equipment->EquippedAt(Slot) != nullptr)
		{
			++HandsFilled;
		}
	}

	TestEqual(TEXT("exactly one hand is filled after the swap"), HandsFilled, 1);
	TestFalse(TEXT("and no two-handed weapon is held any more"),
		Equipment->TwoHandedOccupiesBothWeaponSlots());

	// AND THE FREE HAND SAYS SO, which is the whole point of pinning this.
	const ECataclysmGearSlot Free =
		Equipment->EquippedAt(ECataclysmGearSlot::Weapon1) != nullptr
			? ECataclysmGearSlot::Weapon2 : ECataclysmGearSlot::Weapon1;
	TestFalse(TEXT("the hand emptied by the swap explains itself"),
		UCataclysmGearPanel::EmptyWeaponHandNote(Free, Equipment).IsEmpty());

	return true;
}

#endif // WITH_AUTOMATION_TESTS
