// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "UObject/Object.h"
#include "CataclysmFloorModifierPanelLayout.generated.h"

class UDataTable;

/**
 * One dungeon modifier as the floor panel shows it.
 *
 * DATA AND NOT A WIDGET, for the reason `UCataclysmCityScreenLayout` gives: the
 * automation test command passes `-nullrhi`, and a widget built in a headless
 * test has no children to read, so what the panel says is decided here where a
 * test can see it.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmFloorModifierLine
{
	GENERATED_BODY()

	/** The row key, e.g. `Famine_Starvation`. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	FName RowKey;

	/**
	 * What the design calls it, e.g. "Starvation".
	 *
	 * THE KEY ITSELF FOR A KEY THAT IS NOT A ROW, so a mistyped or stale key is
	 * still shown as what it is rather than as a blank line.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	FString Name;

	/** The row's own description, word for word. Empty for a key that is not a row. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	FString Description;

	/** How much of what the row says happens. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	ECataclysmModifierBuilt Built = ECataclysmModifierBuilt::NotBuilt;

	/** Whether the key names a row of the dungeon modifier table. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	bool bIsARow = false;

	/**
	 * Whether the line is the corrupted double's (`UCataclysmFloorModifierPanelLayout::ConsumptionDoubleKey`): not a
	 * row and not a modifier, but the hunt a marked character brings to every floor. Issue #2688. Named plainly, not
	 * dimmed, and not counted in the heading's modifiers.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	bool bIsTheConsumptionDouble = false;

	/**
	 * Whether the line is the Cataclysm Boss's (`UCataclysmFloorModifierPanelLayout::CataclysmBossKey`): not a row and
	 * not a modifier, but the boss on the last floor of the Cataclysm boss dungeon and whether it seals the stairs.
	 * Issue #1324 slice 6d. Named plainly, not dimmed, and not counted in the heading's modifiers, as the double's.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	bool bIsTheCataclysmBoss = false;

	/**
	 * Whether the line is a Rift's (`UCataclysmFloorModifierPanelLayout::RiftAltarsKey`): not a row and not a modifier,
	 * but the Demonic Quest dungeon's four altars, how many have fallen and what seals the way on. Issue #51 slice B1.
	 * Named plainly, not dimmed, and not counted in the heading's modifiers, as the Cataclysm Boss's.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	bool bIsTheRiftAltars = false;

	/**
	 * Whether the line is a boss floor's placed Boss (`UCataclysmFloorModifierPanelLayout::FloorBossKey`): not a row and
	 * not a modifier, but the boss guarding the stairs and whether it still seals them. Issue #3047 B-2. Named plainly,
	 * not dimmed, and not counted in the heading's modifiers, as the Cataclysm Boss's.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	bool bIsTheFloorBoss = false;

	/**
	 * Whether the line is about the voidlings that cling to the player (`UCataclysmFloorModifierPanelLayout::VoidlingsKey`):
	 * not a row and not a modifier. Step 5b of the Void plan. Named plainly, not dimmed, and not counted in the heading's
	 * modifiers, as the Cataclysm Boss's.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	bool bIsTheVoidlings = false;

	/** Whether the line is a Hollow's (`UCataclysmFloorModifierPanelLayout::HollowKey`): not a row and not a modifier. */
	bool bIsTheHollow = false;

	/** Whether the line is War's siege's (`UCataclysmFloorModifierPanelLayout::SiegeKey`): neither as well. */
	bool bIsTheSiege = false;

	/** Whether it is one of the lines above that are no row: named plainly, not dimmed and counted as no modifier. */
	bool IsALineOfItsOwn() const
	{
		return bIsTheConsumptionDouble || bIsTheCataclysmBoss || bIsTheRiftAltars || bIsTheHollow || bIsTheSiege
			|| bIsTheFloorBoss || bIsTheVoidlings;
	}

	/**
	 * What this row is counting right now, e.g. "3 of 20", or empty for a row
	 * that counts nothing.
	 *
	 * WHY A ROW NEEDS THIS AT ALL. Two dungeon rules keep a count that decides
	 * what happens to the player -- `Famine_Wasting_Sickness` and
	 * `Demonic_Brand_of_the_Aggressor` -- and until this field neither count was
	 * shown anywhere. Measured 2026-09-14: outside
	 * `game/Source/Cataclysm/Dungeon/`, nothing in `game/Source` read either one.
	 *
	 * THE SECOND OF THOSE IS WHY IT COULD NOT WAIT. Wasting Sickness's stacks
	 * lower maximum health and mana, so a player sees the bar shrink even without
	 * a number. Brand of the Aggressor changes nothing at all for nineteen blows
	 * and then takes a fifth of maximum health, so with no count there is nothing
	 * to read and nothing to react to.
	 *
	 * A STRING RATHER THAN A NUMBER, because what is worth showing differs by
	 * row and the rule that keeps the count is the only thing that knows. The
	 * layout prints what it is handed and decides nothing.
	 *
	 * EMPTY FOR EVERY OTHER ROW, which is most of them, and `NameLineFor` adds
	 * nothing when it is empty -- so a row that counts nothing reads exactly as
	 * it did before this field existed.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	FString LiveCount;
};

/**
 * What the floor panel says about the modifiers in force on a floor.
 *
 * WHY THE PANEL EXISTS. Before issue #41's first modifier slice, the only place a
 * dungeon's modifiers appeared anywhere in the game was a count and a danger
 * total printed by `Cataclysm.ShowEmpire`. No screen named them, so a player
 * could not tell which modifiers a floor carried, and 116 of the 117 did nothing
 * a player could see.
 *
 * IT SAYS WHICH ONES DO NOTHING. The project owner's answer to question 2 of the
 * modifier plan, on 2026-09-11 and relayed by the coordinating session, was that
 * every row stays in the draw and the unbuilt ones are marked on this panel.
 * `NameLineFor` is where the mark is.
 */
UCLASS()
class CATACLYSM_API UCataclysmFloorModifierPanelLayout : public UObject
{
	GENERATED_BODY()

public:
	/**
	 * The key the dungeon game mode lists the corrupted double's line by, after the floor's rows, on a floor it hunts or
	 * while it stands. Issue #2688. Not a row key: no row of the table is named this.
	 */
	static constexpr const TCHAR* ConsumptionDoubleKey = TEXT("Cataclysm_Consumption_Double");

	/** What the corrupted double's line is named. */
	static constexpr const TCHAR* ConsumptionDoubleName = TEXT("Hunted by your corrupted double");

	/**
	 * The key the dungeon game mode lists the Cataclysm Boss's line by, after the floor's rows, on the last floor of the
	 * Cataclysm boss dungeon. Issue #1324 slice 6d. Not a row key, and the same text as
	 * `ACataclysmDungeonGameMode::CataclysmBossSealKey`, which `StairsSealedBy` names while the boss stands.
	 */
	static constexpr const TCHAR* CataclysmBossKey = TEXT("Cataclysm_Boss");

	/** What the Cataclysm Boss's line is named. */
	static constexpr const TCHAR* CataclysmBossName = TEXT("The Cataclysm Boss");

	/**
	 * The key the dungeon game mode lists a Rift's line by, after the floor's rows, on every floor of a Rift. Issue #51
	 * slice B1. Not a row key, and the same text as `ACataclysmDungeonGameMode::RiftAltarsSealKey`, which `StairsSealedBy`
	 * names while an altar stands.
	 */
	static constexpr const TCHAR* RiftAltarsKey = TEXT("Rift_Altars");

	/** What a Rift's line is named: the design's own words, section XI, "Infernal Rifts". */
	static constexpr const TCHAR* RiftAltarsName = TEXT("Infernal Rift");

	/**
	 * The key the dungeon game mode lists a Hollow's line by, after the floor's rows, on every floor of one. 2026-12-23. Not
	 * a row key, and the same text as `ACataclysmDungeonGameMode::HollowSealKey`, which `StairsSealedBy` names while a
	 * seal of the floor is open.
	 */
	static constexpr const TCHAR* HollowKey = TEXT("Hollow_Seal");

	/** What a Hollow's line is named. */
	static constexpr const TCHAR* HollowName = TEXT("The Hollow");

	/** The same of War's siege, on each of its eight floors: the text of `ACataclysmDungeonGameMode::SiegeSealKey`. 2027-01-01. */
	static constexpr const TCHAR* SiegeKey = TEXT("War_Siege");
	static constexpr const TCHAR* SiegeName = TEXT("The siege");

	/**
	 * The key the dungeon game mode lists a boss floor's placed Boss by, after the floor's rows: every floor of an Elite
	 * dungeon and the last floor of any other but a Horde. Issue #3047 B-2. Not a row key, and the same text as
	 * `ACataclysmDungeonGameMode::FloorBossSealKey`, which `StairsSealedBy` names while the boss stands.
	 */
	static constexpr const TCHAR* FloorBossKey = TEXT("Floor_Boss");

	/** What a boss floor's Boss line is named. */
	static constexpr const TCHAR* FloorBossName = TEXT("The floor's boss");

	/**
	 * The key the dungeon game mode lists the voidlings that cling to the player by, after the floor's rows, while any
	 * does and on a floor without Void Parasite, whose own line says it. Step 5b of the Void plan, 2026-12-21. Not a row
	 * key.
	 */
	static constexpr const TCHAR* VoidlingsKey = TEXT("Clinging_Voidlings");

	/** What that line is named. */
	static constexpr const TCHAR* VoidlingsName = TEXT("Voidlings cling to you");

	/**
	 * One line per modifier, in the order the floor carries them.
	 *
	 * @param RowKeys              `FCataclysmFloorBrief::Modifiers`
	 * @param DungeonModifierTable where names and descriptions come from. Null
	 *                             gives lines holding only the keys
	 * @param LiveCounts           what each row is counting now, by row key.
	 *                             Defaulted empty, so every caller that has no
	 *                             counts to give is unchanged and every line
	 *                             reads as it did before this parameter existed
	 */
	static TArray<FCataclysmFloorModifierLine> LinesFor(
		const TArray<FName>& RowKeys, const UDataTable* DungeonModifierTable,
		const TMap<FName, FString>& LiveCounts = TMap<FName, FString>());

	/** The panel's heading, e.g. "Floor 5: 2 dungeon modifiers". */
	static FString HeadingFor(int32 FloorNumber, int32 ModifierCount);

	/**
	 * A modifier's name with what is built of it, e.g. "Edict of Silence (not
	 * built yet)".
	 *
	 * NOTHING AFTER A BUILT ONE'S NAME, so the mark stands out on the ones that
	 * need it rather than being on every line.
	 *
	 * EXCEPT A LIVE COUNT, WHICH IS APPENDED WHEN THE LINE CARRIES ONE, e.g.
	 * "Brand of the Aggressor (3 of 20)". A row that counts nothing is unchanged,
	 * which is what keeps every existing assertion about this text true.
	 */
	static FString NameLineFor(const FCataclysmFloorModifierLine& Line);

	/**
	 * How far one notch of the mouse wheel moves the list, in Slate units.
	 *
	 * A JUDGEMENT, NOT A MEASUREMENT: about three of the panel's 15-point name
	 * lines, taken from the Windows default of three lines per wheel notch. The
	 * coordinating session accepted it on 2026-12-14.
	 */
	static constexpr float ListScrollStepPerNotch = 60.0f;

	/**
	 * Where the list's scroll offset goes after a turn of the wheel.
	 *
	 * A WHEEL PUSHED FORWARD REPORTS A POSITIVE NOTCH AND MOVES THE LIST UP,
	 * toward its first line, as every scrolled list does. Clamped to 0 and End,
	 * so it never scrolls past the first line or the last.
	 *
	 * @param Current where the list is now
	 * @param Notches the wheel's turn; positive is forward
	 * @param End     the furthest the list can scroll: 0 when it fits its box
	 */
	static float ScrolledListOffset(float Current, float Notches, float End,
									float Step = ListScrollStepPerNotch);
};
