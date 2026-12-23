// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmMawGear.generated.h"

class ACataclysmPlayerState;
class UAbilitySystemComponent;
class UDataTable;
struct FCataclysmItem;
enum class ECataclysmRarity : uint8;

/**
 * THE GEAR THAT THE MAW EATS: step 4 of the tree the project owner approved on 2026-12-22. "Each dropped piece of Legendary or
 * better gear has a 1.5% chance to be eaten too, and gives permanent attribute points."
 *
 * A PIECE THAT DROPS, and not one that a player puts down or a saved floor lays out again. So the two places that make gear
 * ask it -- what a creature or a reward drops, and the final boss's hoard -- and `UCataclysmDropSpawner::PutOnTheFloor` does
 * not. What a Corrupted Stalker wore goes by that one: its pieces have no enchantment, so none is ever Legendary. THE PIECE NEVER REACHES THE FLOOR, so it is not sold, teaches no recipe and
 * gives no dust.
 *
 * THE POINTS ARE KEPT APART FROM THOSE SPENT, so a reset of the attributes does not hand them back, and they count only while The
 * Maw is the character's class for Void.
 */
UCLASS()
class CATACLYSM_API UCataclysmMawGear : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** The chance, in per cent, that a dropped piece of Legendary or better gear is eaten. Nought without the starting node. */
	static const TCHAR* EatsGearPercentStat;

	/** For how many seconds the screen says what was eaten. */
	static constexpr float LineSeconds = 8.0f;

	/** What a piece of this rarity gives: Legendary 1, Mythical 2, Ascendant 3, Cataclysmic 4, and nothing below. */
	static int32 PointsFor(ECataclysmRarity Rarity);

	/** Whether The Maw is this character's class for Void, so that the points it ate count. */
	static bool Counts(const ACataclysmPlayerState* State);

	static float ChancePercent(const ACataclysmPlayerState* State);

	/**
	 * `Item` is about to drop in `World`: whether a player's Maw eats it instead. IT ROLLS ONCE FOR EACH CALL, with a chance of
	 * its own that takes nothing from the drop's random numbers, so what the other pieces are does not change. NEVER WHILE A SAVED
	 * FLOOR IS BUILT AGAIN: what a floor lays out then has dropped before, and had its chance then.
	 */
	static bool EatsTheDrop(UWorld* World, const FCataclysmItem& Item, const UDataTable* Bases, const UDataTable* Affixes);

	/** "Ate <piece>: +2 ferocity" for each piece of the last few seconds, or nothing. */
	static FString DisplayLine(const UAbilitySystemComponent* Holder);

	/** An attribute as the character sheet lists it: "ferocity 12", and " + 3 eaten" while The Maw's points count. */
	static FString SheetText(const ACataclysmPlayerState* State, const FString& Attribute);

	/** For a test: what the next rolls are, from 0 to 1. Unset in play. */
	static TOptional<float> RollForTests;
};
