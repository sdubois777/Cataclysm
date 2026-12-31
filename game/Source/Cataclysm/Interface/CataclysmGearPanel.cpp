// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmGearPanel.h"

#include "Algo/Find.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Interface/CataclysmInventoryScreen.h"
#include "Items/CataclysmItem.h"

namespace CataclysmGearPlaces
{
	/** One slot: where its top left corner is on the panel, its cells, and the base whose picture stands in it while it is empty. */
	struct FPlace
	{
		ECataclysmGearSlot Slot;
		FVector2f Corner;
		FIntPoint Cells;
		const TCHAR* Ghost;
	};

	// READ BY `tools/inventory_pictures.py`, which sinks each place into the panel's picture: one line for each slot.
	const FPlace Places[] = {
		{ECataclysmGearSlot::Head, FVector2f(28, 28), FIntPoint(2, 2), TEXT("Head_Helm")},
		{ECataclysmGearSlot::Shoulders, FVector2f(28, 129), FIntPoint(2, 2), TEXT("Shoulders_Pauldrons")},
		{ECataclysmGearSlot::Gloves, FVector2f(28, 230), FIntPoint(2, 2), TEXT("Gloves_Gauntlets")},
		{ECataclysmGearSlot::Weapon1, FVector2f(28, 331), FIntPoint(2, 6), TEXT("Weapon_Sword")},
		{ECataclysmGearSlot::Necklace, FVector2f(542, 28), FIntPoint(1, 1), TEXT("Necklace_Amulet")},
		{ECataclysmGearSlot::Relic, FVector2f(590, 28), FIntPoint(1, 2), TEXT("Relic_Idol")},
		{ECataclysmGearSlot::Chest, FVector2f(542, 129), FIntPoint(2, 3), TEXT("Chest_Cuirass")},
		{ECataclysmGearSlot::Belt, FVector2f(542, 278), FIntPoint(2, 1), TEXT("Belt_Cinch")},
		{ECataclysmGearSlot::Weapon2, FVector2f(542, 331), FIntPoint(2, 6), TEXT("Weapon_Sword")},
		{ECataclysmGearSlot::Pants, FVector2f(123, 630), FIntPoint(2, 2), TEXT("Pants_Greaves")},
		{ECataclysmGearSlot::Ring1, FVector2f(234, 630), FIntPoint(1, 1), TEXT("Ring_Band")},
		{ECataclysmGearSlot::Ring2, FVector2f(284, 630), FIntPoint(1, 1), TEXT("Ring_Band")},
		{ECataclysmGearSlot::Ring3, FVector2f(334, 630), FIntPoint(1, 1), TEXT("Ring_Band")},
		{ECataclysmGearSlot::Ring4, FVector2f(384, 630), FIntPoint(1, 1), TEXT("Ring_Band")},
		{ECataclysmGearSlot::Ring5, FVector2f(234, 680), FIntPoint(1, 1), TEXT("Ring_Band")},
		{ECataclysmGearSlot::Ring6, FVector2f(284, 680), FIntPoint(1, 1), TEXT("Ring_Band")},
		{ECataclysmGearSlot::Ring7, FVector2f(334, 680), FIntPoint(1, 1), TEXT("Ring_Band")},
		{ECataclysmGearSlot::Ring8, FVector2f(384, 680), FIntPoint(1, 1), TEXT("Ring_Band")},
		{ECataclysmGearSlot::Boots, FVector2f(447, 630), FIntPoint(2, 2), TEXT("Boots_Sabatons")},
	};

	const FPlace* Of(ECataclysmGearSlot Slot)
	{
		return Algo::FindBy(Places, Slot, &FPlace::Slot);
	}
}

FBox2f UCataclysmGearPanel::PlaceOf(ECataclysmGearSlot Slot)
{
	const CataclysmGearPlaces::FPlace* Place = CataclysmGearPlaces::Of(Slot);
	return Place ? FBox2f(Place->Corner, Place->Corner + FVector2f(Place->Cells) * UCataclysmInventoryScreen::CellPx)
				 : FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
}

FIntPoint UCataclysmGearPanel::CellsOf(ECataclysmGearSlot Slot)
{
	const CataclysmGearPlaces::FPlace* Place = CataclysmGearPlaces::Of(Slot);
	return Place ? Place->Cells : FIntPoint(1, 1);
}

FName UCataclysmGearPanel::GhostFor(ECataclysmGearSlot Slot)
{
	const CataclysmGearPlaces::FPlace* Place = CataclysmGearPlaces::Of(Slot);
	return Place ? FName(Place->Ghost) : FName();
}

FBox2f UCataclysmGearPanel::FigurePlace()
{
	return FBox2f(FVector2f(131.0f, 22.0f), FVector2f(535.0f, 626.0f));
}

FString UCataclysmGearPanel::LabelFor(ECataclysmGearSlot Slot,
									  const FCataclysmItem* Worn,
									  const UDataTable* BaseTable)
{
	if (Worn && BaseTable)
	{
		if (const FCataclysmItemBaseRow* Base =
				BaseTable->FindRow<FCataclysmItemBaseRow>(
					Worn->Base, TEXT("UCataclysmGearPanel::LabelFor"),
					/*bWarnIfMissing=*/false))
		{
			// THE BASE'S NAME, THE SAME AS THE CARRIED GRID SHOWS. The whole
			// name is in the tool tip; a cell has room for one word.
			return Base->BaseName;
		}
	}

	// THE SLOT'S OWN NAME WHEN NOTHING IS WORN. The carried grid leaves an empty
	// cell blank because every one of its cells accepts anything; here a blank
	// square would not say where a ring goes.
	return UCataclysmGearSlots::DisplayName(Slot);
}

FString UCataclysmGearPanel::DisabledNoteFor(
	ECataclysmGearSlot Slot, const UCataclysmEquipmentComponent* Equipment)
{
	return Equipment && Slot != ECataclysmGearSlot::Count
			&& Equipment->GetDisabledSlot() == Slot
		? FString(TEXT(" (off this floor)"))
		: FString();
}

bool UCataclysmGearPanel::SlotIsBlocked(
	ECataclysmGearSlot Slot, const UCataclysmEquipmentComponent* Equipment)
{
	if (!Equipment)
	{
		return false;
	}

	// THE ONE CASE. A two-handed weapon is stored in the first weapon slot
	// alone, so the second reads as empty while both hands are full. Saying so
	// is the difference between a player seeing a free hand and seeing why they
	// have not got one.
	return Slot == ECataclysmGearSlot::Weapon2
		&& Equipment->TwoHandedOccupiesBothWeaponSlots();
}

FString UCataclysmGearPanel::EmptyWeaponHandNote(
	ECataclysmGearSlot Slot, const UCataclysmEquipmentComponent* Equipment)
{
	if (!Equipment || !UCataclysmGearSlots::IsWeaponSlot(Slot))
	{
		return FString();
	}

	// SOMETHING IS IN THIS HAND, so there is nothing to say about it.
	if (Equipment->EquippedAt(Slot) != nullptr)
	{
		return FString();
	}

	// HELD BY A TWO-HANDED WEAPON RATHER THAN EMPTY. SlotIsBlocked says that
	// one, and saying both would contradict itself.
	if (SlotIsBlocked(Slot, Equipment))
	{
		return FString();
	}

	// IS THE OTHER HAND HOLDING ANYTHING? The two cases read differently to a
	// player. One empty hand beside a weapon is a loss they can do something
	// about; two empty hands is being unarmed, which is a different problem and
	// a much more obvious one.
	bool bHoldingSomething = false;
	for (const ECataclysmGearSlot Other : UCataclysmGearSlots::AllSlots())
	{
		if (Other != Slot && UCataclysmGearSlots::IsWeaponSlot(Other)
			&& Equipment->EquippedAt(Other) != nullptr)
		{
			bHoldingSomething = true;
			break;
		}
	}

	if (!bHoldingSomething)
	{
		return TEXT("Both hands are empty.");
	}

	// NO NUMBERS, ON PURPOSE. What a second weapon is worth depends on which
	// two weapons, so a figure here would be wrong for most pairs. What is true
	// of every pair is that the damage sums.
	return TEXT("This hand is empty. A second one-handed weapon adds its "
				"damage to every swing; a shield adds armour and block "
				"instead, and no damage.");
}
