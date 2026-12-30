// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Empire/CataclysmCityUpgrade.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmCityScreenLayout.generated.h"

class UCataclysmEmpireRun;

/**
 * One upgrade the city screen offers, and whether it can be bought.
 *
 * A REASON RATHER THAN JUST A FLAG. Five of the twenty-four upgrades cannot be
 * bought because their effect is not built (issue #2781 built five more), and a player looking at a greyed
 * row wants to know which of the several possible reasons applies. The reason is
 * the same text `UCataclysmCityUpgradeRules::ResultText` gives, so the screen and
 * the console command say the same thing about the same refusal.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmCityUpgradeOffer
{
	GENERATED_BODY()

	/** Which row of `game/Data/CityUpgrades.csv` this is. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	FName RowName;

	/** Architect, Explorer, Treasurer or Artisan. Empty for the one whose
	 *  branch is undecided. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	FString Branch;

	/** What it does, in the words the design workbook uses. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	FString Effect;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	ECataclysmCityUpgradeEffect EffectKind = ECataclysmCityUpgradeEffect::None;

	/** Whether the city already has it. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bHeld = false;

	/** Whether buying it now would go through. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bCanBuy = false;

	/** Why it cannot be bought, or empty when it can. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	FString Refusal;

	/** What it costs in this run, in gold (`UCataclysmCityUpgradePurchase::PriceIn`). Issue #2742's second slice. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int64 Price = 0;

	/**
	 * Whether gold is all that stops it: every other rule would sell it, and the character holds less than `Price`.
	 * Such an offer is a greyed button saying how much more is needed, rather than vanishing from the screen.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bShortOfGold = false;

	/**
	 * Whether a Siege dungeon on the city is what stops it (`ECataclysmCityUpgradeResult::CityIsBesieged`). Such an
	 * offer is a greyed button saying so, as one short of gold is, rather than vanishing from the screen. Issue #2742's
	 * second slice, the coordinating session's request of 2026-11-18.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bBesieged = false;

	/** The days it takes to build (`UCataclysmCityUpgradePurchase::BuildDaysIn`). Issue #2825. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 BuildDays = 0;

	/**
	 * Whether another upgrade being built on the city is what stops it (`ECataclysmCityUpgradeResult::BuildUnderWay`).
	 * Such an offer is a greyed button saying so, as a besieged one is, rather than vanishing. Issue #2825.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bWaitsOnABuild = false;

	/**
	 * What buying it now would leave owed: the price less the gold held, when the credit the empire upgrade tree gives
	 * is what lets it be bought (issue #2741 slice 6e, D2); 0 when the balance covers it or it cannot be bought. Its
	 * button says so (D6).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int64 OwedIfBought = 0;

	/** Whether Rapid Funding is held, so the offer has a Rush (`UCataclysmCityUpgradePurchase::CanRushIn`). Issue #2832. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bRushOffered = false;

	/** Whether a rush would go through now: every rule the run asks, at `RushPrice` against the gold held. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bCanRush = false;

	/** Whether gold is all that stops a rush, which is then a greyed button saying how much more is needed. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bRushShortOfGold = false;

	/** What a rush costs (`UCataclysmCityUpgradePurchase::RushPriceIn`) and the days it takes (`BuildDaysIn` with the
	 *  rush). 0 with no Rush offered. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int64 RushPrice = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 RushDays = 0;

	/** What a rush now would leave owed, as `OwedIfBought` for the offer's own price: the rush's price less the gold
	 *  held, when the tree's credit is what lets it be rushed (slice 6e, D2). 0 otherwise. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int64 RushOwedIfBought = 0;

	/** Why a rush cannot be bought, or empty when it can. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	FString RushRefusal;

	// ---- RAISING IT, on an upgrade the city holds. Issue #1265, the coordinating session's rulings of 2026-11-22: in
	// the same slot, for the next tier's gold and days, asked of the run as `UCataclysmCityUpgradePurchase::Raise`
	// asks it. ----

	/** Whether the city holds it, so it has a Raise button: pressable, or greyed and saying why. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bRaiseOffered = false;

	/** The tier a raise would reach, one above the tier held; above 3 when it is at the top. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 RaiseTier = 0;

	/** What the raise does when it is finished, "removes 50% of this city's dungeons when built" (`RaiseWhatFor`).
	 *  Empty when there is no tier to raise it to. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	FString RaiseWhat;

	/** Whether the raise would go through now, at `RaisePrice` against the gold held and the tree's credit. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bCanRaise = false;

	/** Whether gold is all that stops it. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bRaiseShortOfGold = false;

	/** Whether the run's tier is all that stops it: `RaiseRefusal` is then "Level 2 opens in tier 2.", which the button
	 *  says where the price stood (`ECataclysmCityUpgradeResult::LevelNotOpenYet`, 2026-12-30). */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bRaiseLevelNotOpenYet = false;

	/** What it costs (`PriceIn` at the raised tier) and the days it takes (`BuildDaysIn` at that tier). */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int64 RaisePrice = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 RaiseDays = 0;

	/** What it would leave owed on the tree's credit, as `OwedIfBought`. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int64 RaiseOwedIfBought = 0;

	/** Why it cannot be raised, or empty when it can: "Already at level 3." among the run's own words. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	FString RaiseRefusal;

	/** A rush of the raise, with Rapid Funding held (`bRushOffered`), as a purchase's rush: whether it would go
	 *  through, whether gold is all that stops it, its price and days, what it leaves owed, and why not. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bCanRaiseRush = false;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bRaiseRushShortOfGold = false;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int64 RaiseRushPrice = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 RaiseRushDays = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int64 RaiseRushOwedIfBought = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	FString RaiseRushRefusal;
};

/**
 * Every word the city screen shows, and none of the drawing.
 *
 * WHY IT IS SPLIT OFF, which is the reason `UCataclysmEmpireMapLayout` and
 * `UCataclysmCharacterSheetLayout` exist: the automation test command passes
 * `-nullrhi` and draws nothing, so anything that reaches the screen cannot be
 * watched by a test. What each line SAYS is covered here; **whether the result
 * is legible is not, and no test on this project can tell anyone that.**
 *
 * IT READS THE DATATABLE AND THE RUN AND WRITES NOTHING. Buying goes through
 * `UCataclysmEmpireRun::BuyCityUpgrade`, which is where every rule lives. This
 * asks the same rules what they would say, so the screen cannot drift from what
 * a purchase actually does -- a screen that decided for itself which upgrades
 * were available would be a second opinion about a question already answered.
 */
UCLASS()
class CATACLYSM_API UCataclysmCityScreenLayout : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * The heading: which city, and what tier it is.
	 *
	 * SAFE WITH NO RUN AND NO SUCH CITY. It says so rather than being empty, so
	 * a screen opened before a run started shows why it is empty.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString TitleTextFor(const UCataclysmEmpireRun* Run, int32 CityId);

	/**
	 * What the city is worth right now: defence, population, and whether the
	 * Cataclysm can reach it.
	 *
	 * AND ITS VOID STACKS OUT OF TEN, WHEN IT CARRIES ANY, since 2026-10-22. A
	 * fallen city that carries some says how many and that retaking it clears
	 * them, still without a defence figure. A city with none reads as before.
	 *
	 * AND THE EDICT AN ASCENDANT LEFT ON IT, WHILE ITS DAYS RUN, since
	 * 2026-10-22: "Edict of Silence, 12 days left". A city carrying none reads
	 * as before.
	 *
	 * AND, FOR A FALLEN CITY WHOSE FALLEN CITY DUNGEON STANDS ON IT, HOW IT IS
	 * RETAKEN: "Walk its Fallen City dungeon below to retake it." Issue #2866.
	 * A fallen city with no such dungeon reads as before.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString StatusTextFor(const UCataclysmEmpireRun* Run, int32 CityId);

	/** "1 of 3 upgrade slots filled." */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString SlotsTextFor(const UCataclysmEmpireRun* Run, int32 CityId);

	/**
	 * The slot line and the gold the character playing holds, which pays for an upgrade: "1 of 3 upgrade slots
	 * filled.   1,234 gold". Issue #2742's second slice, the owner's request of 2026-11-18 that the city screen show
	 * the balance. The gold is `UCataclysmGameInstance::GoldBalanceText`, the one every screen reads, and is left off
	 * when there is no balance to show.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire", meta = (WorldContext = "WorldContext"))
	static FString SlotsAndGoldTextFor(const UObject* WorldContext, const UCataclysmEmpireRun* Run, int32 CityId);

	/**
	 * One line per dungeon standing on the city, deepest threat first.
	 *
	 * SOONEST TO RESOLVE FIRST, because the whole reason to look at a city is to
	 * decide whether it is about to be bitten and by what.
	 *
	 * "Horde, 12 floors, 9 days until it bites" -- THE SUB-TYPE LEADS when the
	 * dungeon has one, and a dungeon without one reads "12 floors, 9 days until
	 * it bites". A QUEST DUNGEON IS NAMED ONE AFTER ITS SUB-TYPE, since issue
	 * #2800 (ruled 2026-11-21): "Elite Quest, 22 floors, 7 days until it bites",
	 * or "Quest, ..." with no sub-type. No other kind is named.
	 *
	 * A HOLLOW SAYS WHAT ITS NEXT HIT ADDS, since 2026-12-23: "Hollow Quest,
	 * 4 floors, walk 4 days, 9 days until it adds 2 Void stacks".
	 *
	 * AN ASCENDANT SAYS WHAT IT HOLDS, since 2026-10-22: "Ascendant, 30
	 * floors, 2 Edicts by its last floor and a Heavenly Core, 9 days until it
	 * bites". The count is the Edicts it adds by its deepest floor.
	 *
	 * EVERY FORM NAMES THE WALK BEFORE THE DAYS, since 2026-12-03, the owner's
	 * request: "Horde, 12 floors, walk 12 days, 9 days until it bites", the walk
	 * in `UCataclysmEmpireMapLayout::WalkPartFor`'s words. The examples above
	 * are the lines as they were before it.
	 *
	 * A DUNGEON THE VOID SENT, ON A CITY HOLDING VOID STACKS, ENDS WITH WHAT
	 * CLEARING IT TAKES OFF, since 2026-12-21: "..., 9 days until it bites,
	 * clearing it removes 3 Void stacks". Never more than the city holds.
	 *
	 * A QUEST DUNGEON THAT NAMES ITS SENDER ENDS WITH WHOSE LAST BOSS ITS CLEAR
	 * WEAKENS, since 2026-12-23: ". Clearing it takes the strength of one
	 * ordinary dungeon off the last boss of Death."
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static TArray<FString> DungeonLinesFor(const UCataclysmEmpireRun* Run,
										   int32 CityId);

	/**
	 * The dungeons standing on the city, by identifier, in the order
	 * `DungeonLinesFor` lists them: one per line, the same index. Issue #2715.
	 *
	 * WHAT THE WALK BUTTONS ARE MADE FROM. The screen puts a Walk button under
	 * each dungeon line, and the button under line N has to walk the dungeon
	 * line N describes. `DungeonLinesFor` walks this same list, so the two
	 * cannot be sorted apart.
	 *
	 * EMPTY WITH NO RUN, NO SUCH CITY, OR NO CLOCK, as `DungeonLinesFor` is.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static TArray<int32> DungeonIdsFor(const UCataclysmEmpireRun* Run,
									   int32 CityId);

	/**
	 * One line per upgrade the city has already bought, in the order bought, AND LAST THE ONE IT IS BUILDING, since
	 * issue #2825, in `BuildLineFor`'s words.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static TArray<FString> HeldLinesFor(const UCataclysmEmpireRun* Run,
										int32 CityId);

	/**
	 * The upgrade the city is building, and when it will be finished: "Increase max defense by 20%  --  being built, 4
	 * days left, ready on day 57", or "... being built, 4 days left, paused while a Siege dungeon stands on this city",
	 * or "... paused while this city is fallen". Empty when it is building nothing. Issue #2825. THE ONE WORDING: the
	 * map's city detail says the same line.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString BuildLineFor(const UCataclysmEmpireRun* Run, int32 CityId);

	/**
	 * Every upgrade in `game/Data/CityUpgrades.csv`, in table order, with
	 * whether this city could buy it and why not.
	 *
	 * ALL TWENTY-FOUR AND NOT ONLY THE BUYABLE ONES. The screen shows the ones
	 * that cannot be built in a section of their own; hiding them would make the
	 * game look as though it has nineteen city upgrades rather than twenty-four
	 * with five waiting on other systems.
	 *
	 * EMPTY WHEN THE DATATABLE IS MISSING, which is the same answer
	 * `UCataclysmCityUpgradeMapping::AllRowNames` gives, and the screen says so
	 * rather than showing nothing.
	 *
	 * WITH ITS PRICE, AND ASKED WITH THE GOLD HELD, since issue #2742's second
	 * slice: the run answers with the price at its difficulty tier and
	 * `GoldHeld`, exactly as `UCataclysmCityUpgradePurchase::Buy` asks it, so
	 * an offer the character cannot afford reads "Costs 30,000 gold; 2,500 more
	 * needed." The gold is passed in, not looked up, so the layout needs no
	 * world; the screen passes `UCataclysmCityUpgradePurchase::GoldHeldIn`.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static TArray<FCataclysmCityUpgradeOffer> OffersFor(
		const UObject* WorldContext, const UCataclysmEmpireRun* Run,
		int32 CityId, int64 GoldHeld);

	/** The heading over the upgrades a city could buy now. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString BuyableHeading();

	/** The heading over the upgrades no city can buy yet, and why they are
	 *  shown at all. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString NotBuiltHeading(int32 Count);

	/** The heading over what the city already has. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString HeldHeading();

	/** The heading over the dungeons standing on the city. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString DungeonHeading(int32 Count);

	/** What a button for one offer says. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString ButtonTextFor(const FCataclysmCityUpgradeOffer& Offer);

	/**
	 * The words on an offer's Rush button, issue #2832: "Rush  --  15,000 gold, 4 days to build"; on credit, "Rush  --
	 * 15,000 gold on credit, 1,000 owed, 4 days to build"; or, when gold is all that stops it, "Rush  --  Costs 15,000
	 * gold; 5,000 more needed."
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString RushButtonTextFor(const FCataclysmCityUpgradeOffer& Offer);

	/**
	 * The words on a held upgrade's Raise button, issue #1265: "Raise to level 2: removes 50% of this city's dungeons
	 * when built  --  20,000 gold, 12 days to build"; on credit, "... 20,000 gold on credit, 1,000 owed, 12 days to
	 * build"; when gold is all that stops it, "...  --  Costs 20,000 gold; 5,000 more needed."; and otherwise
	 * "Raise  --  " and the reason, "Already at level 3." among them.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString RaiseButtonTextFor(const FCataclysmCityUpgradeOffer& Offer);

	/** The words on a raise's Rush button, as `RushButtonTextFor`'s: "Rush the raise  --  30,000 gold, 10 days to
	 *  build". */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString RaiseRushButtonTextFor(const FCataclysmCityUpgradeOffer& Offer);

	/**
	 * What an upgrade of that effect does at those figures, in a few words for a Raise button, the coordinating
	 * session's ruling of 2026-11-22: "removes 50% of this city's dungeons when built", "raises max defence by 30%",
	 * "every 10 days this city's defences heal 10%". Empty for an effect that is not built.
	 */
	static FString RaiseWhatFor(ECataclysmCityUpgradeEffect Effect, float Value, float IntervalDays);

	/** What one row in the not-built section says. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString NotBuiltLineFor(const FCataclysmCityUpgradeOffer& Offer);

private:
	/** Fills an offer's raise fields for an upgrade the city holds (issue #1265). */
	static void AddTheRaise(const UObject* WorldContext, const UCataclysmEmpireRun* Run, int32 CityId, int64 GoldHeld,
							FCataclysmCityUpgradeOffer& Offer);
};
