// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "CataclysmGearPanel.generated.h"

struct FCataclysmItem;
class UDataTable;

/**
 * Every judgement the panel of worn gear makes, outside the widget.
 *
 * WHY THIS EXISTS. Issue #831. Equipment landed in issue #828 and the only way
 * to use it was three console commands: the inventory screen drew the carried
 * cells and had nowhere to show what a character was wearing.
 *
 * WHY IT IS A SEPARATE CLASS FROM THE WIDGET, which is the same reason
 * `UCataclysmInventoryScreen` and `UCataclysmItemTooltip` are. The automation
 * test command in `tools/unreal_build.py` passes `-nullrhi`, so nothing that
 * reaches the screen can be watched by a test. Everything here is a static
 * function over plain values.
 *
 * WHY IT IS SEPARATE FROM `UCataclysmInventoryScreen` AS WELL, which is less
 * obvious. That class is about a grid of cells whose contents are decided by
 * what the player put where. This one is about 19 named places,
 * each of which accepts one kind of thing and says what it is when empty. The
 * two share a cell's colours and sizes and share nothing else.
 */
UCLASS()
class CATACLYSM_API UCataclysmGearPanel : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Where a slot stands on the inventory's panel, in its pixels, and how many of the bag's cells it is wide and high: as large as
	 * the largest piece that goes there, so a worn piece is drawn as large as it lies in the bag.
	 *
	 * IN TWO COLUMNS BESIDE THE FIGURE AND A ROW UNDER IT, each piece about where the body wears it: helm, shoulders, gloves and the
	 * main hand on the left; necklace, relic, chest, belt and the other hand on the right; pants, the eight rings and boots below. NOT
	 * IN THE MIDDLE, over the figure: nineteen slots of this size would hide it. Accepted by the coordinator on 2026-12-31.
	 *
	 * @return an empty box for a slot nobody has given a place
	 */
	static FBox2f PlaceOf(ECataclysmGearSlot Slot);
	static FIntPoint CellsOf(ECataclysmGearSlot Slot);

	/** The part of the panel between the two columns, where the figure is seen. */
	static FBox2f FigurePlace();

	/** The base whose picture stands, dark, in an empty slot. */
	static FName GhostFor(ECataclysmGearSlot Slot);

	/**
	 * What a slot's cell says.
	 *
	 * The worn item's base name when something is worn, and the slot's own name
	 * when nothing is. **An empty slot says what it is for rather than being
	 * blank**, because nineteen blank squares tell a player nothing about where
	 * a ring goes; the carried grid can be blank because every one of its cells
	 * accepts anything.
	 */
	static FString LabelFor(ECataclysmGearSlot Slot, const FCataclysmItem* Worn,
							const UDataTable* BaseTable);

	/**
	 * Whether a slot's cell should be drawn as filled.
	 *
	 * SEPARATE FROM "SOMETHING IS WORN THERE" BY ONE CASE. The second weapon
	 * slot holds nothing while a two-handed weapon is held, and it is not free:
	 * the weapon occupies both hands and is stored once so its affixes are not
	 * counted twice. A player looking at an empty second hand would reasonably
	 * try to put something in it.
	 */
	static bool SlotIsBlocked(ECataclysmGearSlot Slot,
							  const UCataclysmEquipmentComponent* Equipment);

	/**
	 * What an empty weapon hand costs, in one sentence, or empty for any slot
	 * this does not apply to.
	 *
	 * WHY AN EMPTY HAND NEEDS SAYING AND AN EMPTY BOOT SLOT DOES NOT. Every
	 * other gear slot is worth nothing while empty and obviously so. A weapon
	 * hand is different: `UCataclysmItemModifiers::BlendedWeaponDamage` SUMS the
	 * attack damage of both weapons, so a character holding one one-handed
	 * weapon deals a little over half the base damage of the same character
	 * holding two, and nothing on the screen said so.
	 *
	 * IT IS EASY TO END UP HERE BY ACCIDENT, which is why this exists.
	 * `UCataclysmEquipmentComponent::EquipInto` takes a two-handed weapon off
	 * when a one-handed one is put into either hand, and leaves the other hand
	 * empty. The player asked to wear one item and silently stopped holding
	 * two. Issue #1184.
	 *
	 * A SHIELD IS NAMED BECAUSE IT LOOKS LIKE AN ANSWER AND IS NOT.
	 * `BlendedWeaponDamage` skips a weapon supplying no attack damage, and a
	 * Shield's implicits are block chance and armour, so an Axe and a Shield
	 * deal exactly what the Axe deals alone. That is deliberate and documented;
	 * what was missing is anywhere that says it.
	 *
	 * NOT SHOWN FOR A BLOCKED SLOT. A second hand held by a two-handed weapon
	 * is not empty, and `SlotIsBlocked` already explains that one.
	 */
	static FString EmptyWeaponHandNote(
		ECataclysmGearSlot Slot,
		const UCataclysmEquipmentComponent* Equipment);

	/**
	 * What a worn slot's label adds when a floor rule has switched it off, or nothing.
	 * `Famine_Scarcity`; issues #1820 and #41. ADDED TO THE LABEL, which is set every
	 * frame, and not to the pop-up, which is rebuilt only when what is worn changes and so
	 * would not notice a new floor.
	 */
	static FString DisabledNoteFor(
		ECataclysmGearSlot Slot,
		const UCataclysmEquipmentComponent* Equipment);
};
