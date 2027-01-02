// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmDungeonModifier.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmSurge.h"
#include "Math/RandomStream.h"
#include "UObject/Object.h"
#include "CataclysmEmpireRun.generated.h"

/**
 * Which way a dungeon took points off a city. Issue #2733 slice 3.
 */
UENUM(BlueprintType)
enum class ECataclysmCityHitKind : uint8
{
	/** An ordinary dungeon's hit: its timer ran out, or a death resolved it. Then it left the map, or its city fell. */
	Ordinary,
	/** A Quest dungeon's timer ran out: an ordinary dungeon's hit for the city's tier. */
	QuestTimer,
	/** A Siege took its daily share of the city it stands on. */
	SiegeShare,
};

/**
 * One hit dealt to a city on one day, and what it actually took. Issue #2733 slice 3, ruled by the coordinating session
 * on 2026-11-17 (Q6): the map a walk's end returns to says what the days away did, and until this nothing said how
 * much a hit took.
 *
 * MEASURED, NOT WORKED OUT AGAIN: the city's defence and population just before the hit, less what they are after it,
 * so a hit larger than what was left records what was lost, a city's upgrades that resist a loss are counted, and a
 * fall -- which sets the defence to nought -- is in the figure. NOT SAVED: a day's report is not, and the summary of
 * the days away keeps each city's totals (`FCataclysmCityLosses`) instead.
 */
USTRUCT(BlueprintType)
struct CATACLYSMEMPIRE_API FCataclysmCityHit
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 CityId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	float DefenceLost = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	float PopulationLost = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	ECataclysmCityHitKind Kind = ECataclysmCityHitKind::Ordinary;

	/** Whether this hit felled the city: it stood before and had fallen after. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bFelledTheCity = false;

	/** The Void stacks this hit added: a Void dungeon's, which takes no defence and no people. Since 2026-12-30. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 VoidStacksAdded = 0;
};

/** What one city lost over the days a walk was away: every hit's losses there, summed. Issue #2733 slice 3. */
USTRUCT(BlueprintType)
struct CATACLYSMEMPIRE_API FCataclysmCityLosses
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 CityId = INDEX_NONE;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Cataclysm|Empire")
	float DefenceLost = 0.0f;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Cataclysm|Empire")
	float PopulationLost = 0.0f;

	/** The Void stacks its hits added. 0 in a record from before 2026-12-30, whose line then says nothing of them. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 VoidStacksAdded = 0;
};

/**
 * What the empire's days did while the player was away on its last walk: the days, the cities hit and what each lost,
 * the cities that fell, and the surges. Issue #2733 slice 3, ruled by the coordinating session on 2026-11-17 (Q6), from
 * the owner's aim: to see, back on the empire map, that time has passed and other dungeons have resolved.
 *
 * BUILT FROM THE DAYS' OWN REPORTS (`UCataclysmEmpireRun::NoteDaysAway`) and nothing worked out again: the walk's
 * settled days, and on a death the resolve's report and the death's own days. `UCataclysmEmpireMapLayout::DaysAwayLine`
 * turns it into the map's line. SAVED in the run record since version 6, because the return to the capital is a load.
 */
USTRUCT(BlueprintType)
struct CATACLYSMEMPIRE_API FCataclysmDaysAway
{
	GENERATED_BODY()

	/** The run's day when the player left for the walk; `INDEX_NONE` while no walk has ended this run. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 FromDay = INDEX_NONE;

	/** The run's day when the player came back, after every day the walk and a death cost had run. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 ToDay = INDEX_NONE;

	/** Whether the walk ended in a clear rather than a death, which decides whether the map shows the clear's line. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bEndedInAClear = false;

	/** Every city a hit took something from, or felled, once each, in the order each was first hit. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<FCataclysmCityLosses> Cities;

	/** The cities that fell in those days, in the order they fell. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<int32> Fallen;

	/**
	 * How many surges fired in those days. A day can hold more than one since issue #2865, when every city's fall
	 * began to fire its own (the owner's ruling of 2026-11-24); until then this counted the days a surge fired on,
	 * which was the same number, because a fall's surge waited 25 days on the last. Totalled from
	 * `FCataclysmDayReport::Surges`.
	 */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 Surges = 0;

	/** How many dungeons those surges landed. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 SurgeDungeons = 0;

	/** Whether a walk has ended this run, so there is something to say. */
	bool HasEnded() const { return ToDay != INDEX_NONE; }
};

/**
 * One dungeon whose timer runs out within days about to be spent, and the city it would hit:
 * `UCataclysmEmpireRun::TimersRunningOutWithin`. Issue #2857. NOT SAVED: worked out when it is asked for.
 */
struct FCataclysmTimerForecast
{
	int32 DungeonId = INDEX_NONE;

	/** The run's day its timer runs out on. */
	int32 Day = INDEX_NONE;

	/** The city it would hit: the one an ordinary dungeon stands on, or a Quest dungeon's host. */
	int32 CityId = INDEX_NONE;
};

/**
 * What one day did to the empire.
 *
 * WHY A REPORT AND NOT A SET OF DELEGATES. Everything that reads this is above
 * the empire layer -- a screen, a save, a console command -- and this module
 * must not know about any of them. A caller that advances several days at once
 * gets one of these per day, in order, so nothing is collapsed into a summary
 * that loses which day a city was lost on.
 */
USTRUCT(BlueprintType)
struct CATACLYSMEMPIRE_API FCataclysmDayReport
{
	GENERATED_BODY()

	/** Which day this is a report about. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 Day = 0;

	/** Whether a surge fired today, from the clock or from a city falling. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bSurged = false;

	/**
	 * Whether a surge fired today because the board was empty.
	 *
	 * `bSurged` IS TRUE AS WELL. This says which of the three causes it was for
	 * the one cause a caller cannot work out from the rest of the report: a
	 * city falling is in `Fallen`, and the clock is what is left.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bSurgedOnEmptyBoard = false;

	/** The dungeons that arrived today. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<int32> Spawned;

	/**
	 * The dungeons whose timers ran out today.
	 *
	 * AN ORDINARY DUNGEON IN THIS LIST IS USUALLY GONE BY THE TIME THE REPORT IS
	 * READ. Since 2026-10-13 it hits its city once and leaves the map, or is
	 * absorbed when its hit fells the city. `HitAndLeft` and `Absorbed` below
	 * say which. Until then it stayed with its timer full and bit the same city
	 * again.
	 *
	 * **A DUNGEON IN THIS LIST DID NOT NECESSARILY BITE ANYTHING.** It is the
	 * list of timers that ran out. An ordinary dungeon on a city already fallen
	 * takes nothing, and a Fallen City stands on a city whose damage is already
	 * done. (The Cataclysm boss dungeon is never here: it stands on no city and
	 * its timer never runs out, since 2026-11-02.) A caller counting how often the empire was hurt
	 * reads `UCataclysmEmpireRun::DungeonsDetonated` and
	 * `UCataclysmEmpireRun::QuestHits` rather than the length of this list.
	 *
	 * A QUEST DUNGEON'S TIMER APPEARS HERE TOO. It hits its host city, which is
	 * in `QuestHits` below, and then refreshes and may move; `Relocated` is
	 * which ones actually moved.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<int32> Resolved;

	/**
	 * The dungeons that moved to another city today, for either of the two
	 * reasons a dungeon moves.
	 *
	 * ONLY A QUEST DUNGEON MOVES, AND IT MOVES FOR TWO REASONS:
	 *
	 *   - **ITS TIMER RAN OUT**, and it is in `Resolved` too.
	 *     `docs/Cataclysm_GDD_v2.md` section VIII says its timer "refreshes
	 *     and it may move to an adjacent city". Issue #1324 slice 4.
	 *   - **ITS CITY FELL UNDER IT**, since 2026-10-21, and it is in
	 *     `MovedByAFall` too. A fall does not absorb a Quest dungeon; it moves
	 *     at once to the city `UCataclysmSurgeScheduler::PickRefuge` answers.
	 *     Such a dungeon need not be in `Resolved` at all.
	 *
	 * **SO IT IS NO LONGER A SUBSET OF `Resolved`**, which this comment said
	 * until 2026-10-21. A timer's moves are this list less `MovedByAFall`.
	 *
	 * A DUNGEON CAN BE HERE TWICE. A Quest dungeon a fall moved can have its
	 * own timer run out later the same day and move again; the coordinating
	 * session ruled on 2026-10-21 that both moves stand. A dungeon moved by
	 * two falls in one day is here twice as well.
	 *
	 * **OF THE TIMER'S MOVES, THERE ARE FEWER THAN QUEST DUNGEONS IN
	 * `Resolved`, AND THAT IS THE RULE RATHER THAN A LOSS.** The design's "MAY
	 * move" has two halves and a
	 * dungeon that stays may be either. It had nowhere adjacent to go -- every
	 * neighbour sealed, fallen, the Pillar, or already besieged if it carries a
	 * Siege itself -- which is about one quest timer in four; or it had
	 * somewhere and the coin said no. The project owner ruled the coin on
	 * 2026-09-06, verbatim "A chance each time", and chose 0.5. Together they
	 * leave a Quest dungeon actually moving on roughly 38% of its timers. See
	 * `UCataclysmSurgeScheduler::PickRelocation` and
	 * `UCataclysmSurgeScheduler::QuestMoveChance`.
	 *
	 * NOTHING HERE SAYS WHICH OF THE TWO IT WAS, deliberately. A dungeon that
	 * stayed is simply absent from this list either way.
	 *
	 * WHERE A TIMER'S MOVE WENT IS READ OFF THE DUNGEON.
	 * `FCataclysmDungeon::CityId` is already the new city by the time this
	 * report is returned. A FALL'S MOVE IS RECORDED WITH ITS CITIES, in
	 * `MovedByAFallFrom` and `MovedByAFallTo`, because a dungeon that moves
	 * twice in a day is no longer where the first move put it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<int32> Relocated;

	/**
	 * The Quest dungeons that moved today because the city they stood on fell,
	 * one entry a move. Each is in `Relocated` as well.
	 *
	 * The owner, 2026-10-16, verbatim: "Quest dungeons don't go away when a
	 * city falls. They just move to an adjacent city. So eventually they
	 * should be hitting something." Built in the game on 2026-10-21; see
	 * `UCataclysmEmpireRun::CityFell` and
	 * `UCataclysmSurgeScheduler::PickRefuge`.
	 *
	 * A QUEST DUNGEON THAT FOUND NOWHERE TO GO IS NOT HERE. It stays on the
	 * fallen city, which happens only once no exposed city but the Pillar is
	 * left; it is not in `Absorbed` either, since nothing absorbed it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<int32> MovedByAFall;

	/** The city each move in `MovedByAFall` left, index for index: the city
	 *  that fell. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<int32> MovedByAFallFrom;

	/** The city each move in `MovedByAFall` went to, index for index. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<int32> MovedByAFallTo;

	/**
	 * The cities an ordinary dungeon hit today and then left, one entry a hit.
	 *
	 * A CITY NUMBER AND NOT A DUNGEON NUMBER, because the dungeon is off the
	 * map by the time anybody reads this and what a player is told is which
	 * city was hit. A city hit by two dungeons on one day is here twice.
	 *
	 * THE DUNGEON WHOSE HIT FELLED ITS CITY IS NOT HERE. The fall absorbed it;
	 * it is in `Absorbed` and its city is in `Fallen`.
	 *
	 * Since 2026-10-13. The owner's rule of 2026-10-08, verbatim: "Ordinary
	 * dungeons will do their city/population damage, and then despawn."
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<int32> HitAndLeft;

	/**
	 * The cities a Quest dungeon's timer hit today, one entry a hit.
	 *
	 * THE HIT IS AN ORDINARY DUNGEON'S FOR THAT CITY'S TIER, whatever the Quest
	 * dungeon's depth. A city this hit felled is here and in `Fallen` both.
	 * The Quest dungeon itself is in `Resolved`, and in `Relocated` when it
	 * then moved. Since 2026-10-13.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<int32> QuestHits;

	/**
	 * The cities a Siege took its daily share of today.
	 *
	 * A SIEGE BITES EVERY DAY AND NOT ONLY WHEN ITS TIMER RUNS OUT, which is
	 * what makes it different from every other dungeon. A city appears here once
	 * per Siege standing on it, and the design allows only one, so at most once.
	 *
	 * IT IS NOT THE SAME LIST AS `Resolved`. A Siege that also ran out of time
	 * today bites twice: once here for the day, and once there for the timer.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<int32> Besieged;

	/** The cities that fell today. Usually empty. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<int32> Fallen;

	/**
	 * The dungeons that were on a city that fell today and are gone with it.
	 *
	 * THEY ARE ABSORBED RATHER THAN CLEARED. In the design they become part of
	 * the Dungeon City the fallen city turns into, and its floor count is how
	 * many were absorbed when it fell. `CityFell` builds that dungeon through
	 * `AddFallenCityDungeon`, since issue #1324 slice 2, so these are removed
	 * from the map and counted into the one that replaces them. This comment
	 * said nothing built it and that stopped being true at `c7e11f7`.
	 *
	 * **NO QUEST DUNGEON IS HERE**, since 2026-10-21. A Quest dungeon on a
	 * falling city moves, and is in `MovedByAFall`, or finds nowhere to go and
	 * stays; either way it is not absorbed and not counted into the Dungeon
	 * City. Until then every dungeon on the city was here, Quest dungeons
	 * included.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<int32> Absorbed;

	/**
	 * Whether the Cataclysm can now reach the Pillar.
	 *
	 * TRUE ON EVERY DAY AFTER IT HAPPENS, not only the day it happened, because
	 * it is a state and not an event. The day it began is the first report with
	 * both this and a Sanctuary in `Fallen`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bPillarExposed = false;

	/**
	 * Every hit dealt to a city today, one entry a hit, with what it actually took: an ordinary dungeon's, a Quest
	 * dungeon's timer and a Siege's daily share, each where `UCataclysmEmpireMap::Damage` is called. Issue #2733 slice
	 * 3, ruled by the coordinating session on 2026-11-17 (Q6). See `FCataclysmCityHit`.
	 *
	 * ADDITIVE ONLY, by that ruling: recorded beside the lists above, which are unchanged, and nothing the day loop
	 * computes reads it. THE MODEL HAS NO MATCHING FIELD: `sim/cataclysm_sim` reports no per-hit losses.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<FCataclysmCityHit> Hits;

	/**
	 * How many of `Spawned` a surge landed today. The rest are the Dungeon Cities a city's fall built, which `Spawned`
	 * lists as well. Issue #2733 slice 3: the map's summary of the days away counts what the surges brought. Additive
	 * only, as `Hits` is; the model has no matching field.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 SurgeDungeons = 0;

	/**
	 * How many surges fired today. `bSurged` says only whether one did.
	 *
	 * MORE THAN ONE A DAY SINCE ISSUE #2865: the owner ruled on 2026-11-24 that "surges from cities falling should
	 * happen regardless", so each city that falls fires its own, and on a day the clock also surged that is one more.
	 * Until then a fall's surge waited 25 days on the last, and a day held at most one. The days-away summary and the
	 * play loop's log count surges from this.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 Surges = 0;

	/**
	 * The dungeons an unsealed Rift sent today, in the order they were made; `Spawned` lists them too, and
	 * `SurgeDungeons` does not, because no surge brought them. Issue #51 slice B2: the owner, 2026-11-24, "every 5
	 * days an unsealed Rift sends an ordinary Basic Demonic dungeon to an adjacent city a surge could target, with no
	 * limit on how many it has sent". `UCataclysmEmpireRun::SendFromRifts` fills it. Additive only, as `Hits` is; the
	 * model counts the same dungeons in `Simulation.rift_spawns`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<int32> RiftSent;

	/**
	 * The War Quest Sieges a city's fall to War made today, in the order they were made; `Spawned` lists them too, and
	 * `SurgeDungeons` does not, because no surge brought them. `UCataclysmEmpireRun::MakeWarQuestSiegeOnAFall` fills
	 * it. Additive only. Issue #51 slice B4.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<int32> WarSiegeOnAFall;

	/**
	 * The Abomination lairs a city's fall made today while Death was active, in the order they were made; `Spawned`
	 * lists them too, and `SurgeDungeons` does not. `UCataclysmEmpireRun::MakeLairOnAFall` fills it. Additive only.
	 * Issue #51 slice B5.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<int32> LairOnAFall;

	/**
	 * Whether a death in a Rift brought a surge in this report. `bSurged` and `Surges` say so too. Issue #51 slice B2:
	 * the owner, 2026-11-24, "Every death, no gap (Recommended)". Only the report
	 * `UCataclysmEmpireRun::SurgeForADeathInARift` answers sets it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bSurgedForARiftDeath = false;

	/**
	 * The cities on which a city upgrade was finished today, one entry per upgrade. Issue #2825: the capital's account
	 * of the days away names them. Additive only, as `Hits` is; the model has no city upgrades.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<int32> UpgradesFinishedOn;

	/**
	 * The cities Economic Bailout saved from falling today, in order (issue #2741 slice 9). Additive only, as `Hits` is;
	 * the model has no gold. The play-loop log and the city screen say so.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<int32> BailedOut;
};

/**
 * The empire's day loop: the map, the clock and the surge schedule, joined.
 *
 * WHY THIS EXISTS. The three pieces below were each built with a note saying
 * that joining them was somebody else's work, and until this nothing did. The
 * clock reported a dungeon resolving to a caller that did not exist; the map's
 * cities could be bitten by a caller that did not exist; the surge scheduler
 * could roll a wave that nobody put anywhere. Issue #1084.
 *
 * WHAT IT OWNS:
 *
 *   - `UCataclysmEmpireMap` -- 25 cities, the lanes between them, and the loss
 *     condition.
 *   - `UCataclysmDayClock` -- what a day costs and which timers it moves.
 *   - `UCataclysmSurgeScheduler` -- when the next wave comes and where it lands.
 *   - The dungeons standing on the map, which nothing else holds.
 *
 * WHAT ONE DAY DOES, in this order, which is `Simulation.step`'s order in
 * `sim/cataclysm_sim/engine.py`:
 *
 *   1. The day advances.
 *   2. If a surge is due, a wave lands: dungeons are rolled onto exposed cities
 *      and their timers start.
 *   3. Every city repairs whatever its upgrades repair on a schedule. Before
 *      the day's assaults, not after -- see `AdvanceDay` for why.
 *   4. Every timer moves down one day. A dungeon that arrived today loses a day
 *      immediately, which is what the model does.
 *   5. Every Siege takes its daily share of the city it stands on, whether or
 *      not anything resolved. It is the one dungeon that costs something every
 *      day rather than only when its timer runs out.
 *   6. Any timer that reached zero resolves. An ordinary dungeon takes points
 *      of its host city's defence and population and then leaves the map. A
 *      Quest dungeon takes an ordinary dungeon's hit for its host's tier, and
 *      then its timer is full again and it may move to an adjacent city.
 *   7. A city whose defence reached zero falls. Every ordinary dungeon
 *      standing on it is absorbed; a Quest dungeon moves to the nearest city
 *      that will take it, an adjacent one first, since 2026-10-21. Its fall
 *      fires a surge of its own when the last surge is at least 25 days
 *      behind. A fall sooner than that fires none.
 *   8. If a Sanctuary has fallen, the Cataclysm can reach the Pillar.
 *   9. If nothing at all stands on the map, the Pillar cannot be reached and
 *      the last surge is at least 25 days behind, the next wave lands now.
 *      Its dungeons do not lose a day today, because the timers have already
 *      moved. Issue #1414.
 *
 * STEPS 3 AND 5 ARE NOT IN `Simulation.step`. The model has neither city
 * upgrades nor sub-type behaviour, so its order is the order of what both have
 * in common rather than of everything here.
 *
 * THE RUN IS DETERMINISTIC FROM ITS SEED. Everything random goes through one
 * `FRandomStream`, so the same seed gives the same run: the same waves on the
 * same cities with the same depths, and therefore the same cities lost on the
 * same days.
 *
 * WHAT IT DELIBERATELY DOES NOT DO, named so the scope is not argued later:
 *
 *   - **Choosing for the player.** The model's day loop also asks a policy which
 *     dungeon to walk into, spends days at the forge, and kills the player. None
 *     of that belongs here: in the game the player is a character in a world,
 *     and what this owns is the empire's side of the clock.
 *   - **Winning, though no longer the dungeon a win is earned in.** Since
 *     issue #1357 this answers whether the player has earned the right to face
 *     the Cataclysm -- `IsCataclysmDungeonUnlocked`, half the active Cataclysms
 *     finished, rounded up -- and since issue #1324 slice 6b (2026-11-02) it
 *     ACTS on the answer: the quest clear that meets it opens the Cataclysm boss
 *     dungeon, on no city (`OpenCataclysmDungeonIfEarned`), and since slice 6e
 *     clearing it sets a won state (`bWon`). What it does not do is the
 *     character's half of a win -- the passive points, the tier, the next run --
 *     which `UCataclysmGameInstance::BeginTheRunAfterAWin` does in the
 *     `Cataclysm` module. **Until slice 6e this said it did not set a won
 *     state when that dungeon was defeated.**
 *     **This paragraph used to say the enemy capital did not exist and neither
 *     did the loss condition, as two open design gaps.** The project owner
 *     answered both on 2026-09-06 (issue #1324): the enemy capital "is just the
 *     boss dungeon becoming enterable", which is what this opens, and "Losing
 *     the Pillar ends the run", with a path opening starting the Last Stand
 *     rather than losing it.
 *   - **The Last Stand.** `bPillarExposed` is the condition; the Cataclysm boss
 *     dungeon moving to the Pillar and absorbing everything still standing is
 *     issue #43.
 *   - **Saving any of it.** `UCataclysmRunSave` carries an `int32 Day` that
 *     nothing computes. Joining that record to this is separate work.
 *
 * THREE THINGS THIS LIST CLAIMED WERE MISSING WERE ALREADY BUILT, and each had
 * been for at least a slice before anybody re-read the list. They are recorded
 * here rather than quietly deleted, because a comment that says a feature is
 * absent is read as evidence that it is:
 *
 *   - It said nothing called `EnterDungeon` or `LeaveDungeon` on the clock.
 *     `ACataclysmDungeonGameMode` calls both.
 *   - It said no dungeon run reaches `ClearDungeon`. Walking to the bottom floor
 *     of an empire dungeon calls it, through
 *     `ACataclysmDungeonGameMode::ClearEmpireDungeon`, and that is the live path
 *     the counters below are raised on.
 *   - It said a fallen city becoming a retakeable dungeon was still issue #41.
 *     `AddFallenCityDungeon`, in this class, has done it since `c7e11f7`.
 */
UCLASS(BlueprintType)
class CATACLYSMEMPIRE_API UCataclysmEmpireRun : public UObject
{
	GENERATED_BODY()

public:
	// ----------------------------------------------------------------------
	// What a Siege costs its host, every day
	// ----------------------------------------------------------------------

	/**
	 * The share of a city's maximum defence a Siege takes each day it stands.
	 *
	 * ONE PER CENT, WHICH THE DESIGN DOCUMENT STATES: "Deals 1% damage to city
	 * defenses and population per day while active." A hundred days would empty
	 * an untouched city on its own, and a Siege's timer runs out several times
	 * inside that, so the two together are what make it the dungeon a player
	 * cannot postpone.
	 *
	 * THIS WAS WRITTEN FIRST AND THE MODEL FOLLOWED IT, which is the reverse of
	 * this project's usual direction. The design document was the only source for
	 * the number when this was built, because the simulation gave a sub-type no
	 * behaviour at all. That changed on 2026-09-06: the project owner ruled that
	 * the Siege be added to the model, and `sim/cataclysm_sim/engine.py` now
	 * carries `_apply_siege_damage` with `TuningConfig.siege_defence_bite_per_day`
	 * beside it. Issue #1329. The two must now be kept in step like every other
	 * ported number.
	 *
	 * IT IS THE LAST SHARE-OF-THE-MAXIMUM IN THE GAME AND THAT IS ON PURPOSE.
	 * Issue #1331 turned every dungeon resolve into flat points; the owner ruled
	 * on 2026-09-05, verbatim, "Keep it as a deliberate exception
	 * (Recommended)". See `ApplySiegeDamage`.
	 */
	static constexpr float SiegeDefenceBitePerDay = 0.01f;

	/** The same share of the city's maximum population. See above. */
	static constexpr float SiegePopulationBitePerDay = 0.01f;

	/**
	 * How much more damage a Siege deals for each day it has stood.
	 *
	 * THE DESIGN DOCUMENT SAYS "Increases in power by 2.5 points per day", and
	 * the project owner settled on 2026-09-05 what its power is: "That's in
	 * regards to the damage it does to the city/population". So this is 2.5
	 * points of city defence and 2.5 points of city population, added to the
	 * day's damage for every day the Siege has already stood.
	 *
	 * IT WAS 10 UNTIL 2026-09-06, AND THE OWNER CUT IT ON ISSUE #1349, verbatim
	 * "Halve the rate and cut the growth". The dose-response curves in
	 * `sim/analyse_siege_dose.py` showed a Siege at the old numbers taking the
	 * earned Cataclysm dungeon -- the route the design treats as the ordinary
	 * way to win -- from 84% of campaigns to 8%. `SpawnWeightSiege` in
	 * `CataclysmSurge.h` carries the other half of the ruling, 15 down to 7.5.
	 * The 1% share above was left exactly where the owner put it.
	 *
	 * POINTS AND NOT A SHARE, WHICH IS WHY SMALL CITIES SUFFER MOST. Two and a
	 * half points is a quarter of a per cent of an Outpost's thousand defence
	 * and an eightieth of that of a Pillar's twenty thousand, so the growth
	 * bites hardest where the empire is thinnest. An unattended Siege empties an
	 * Outpost's defence in 25 days, a Bulwark's in 39, a Sanctuary's in 55 and
	 * the Pillar's in 70. Without the growth every city would take exactly 100
	 * days whatever its size, because the flat part is a share of that city's
	 * own maximum.
	 *
	 * THOSE FOUR DAY-COUNTS ARE DERIVED AND NOT CHOSEN. A city falls on the
	 * first day D where `D * 0.01 * MaxDefence + 2.5 * D * (D - 1) / 2` reaches
	 * its maximum defence, which for an Outpost is `1.25*D*D + 8.75*D >= 1000`.
	 * `sim/tests/test_siege_subtype.py::TestItMatchesTheGamesOwnStatedFigures`
	 * runs the model's day loop against all four and fails by name if this
	 * constant and this comment part company.
	 *
	 * IT COUNTS FROM THE DAY THE SIEGE ARRIVED, so its first day deals the flat
	 * share alone and each later day adds another 2.5 points.
	 * `FCataclysmDungeon::SpawnedDay` is the day it arrived.
	 *
	 * IT IS ADDED TO BOTH THE DEFENCE AND THE POPULATION DAMAGE, which is the
	 * plain reading of a sentence whose subject is the damage it does and whose
	 * previous sentence names both. That reading is recorded in
	 * `docs/DECISIONS.md` as a reading rather than a ruling, because the owner's
	 * answer settled what "power" means and not which of the two it grows.
	 */
	static constexpr float SiegeDamageGrowthPerDay = 2.5f;

	/**
	 * Whether a list of dungeons and a list of timers describe the same board.
	 *
	 * THE ONE DEFINITION OF "THESE AGREE", AND IT IS STATIC ON PURPOSE. The two
	 * lists are kept in step by this class and by nothing else, so a save that
	 * wrote them and a load that read them back would each be a second writer of
	 * that relationship. Both sides call this rather than each deciding for
	 * itself what agreement means, because two definitions drift.
	 *
	 * WHAT DISAGREEMENT COSTS, WHICH IS WHY IT IS WORTH A CHECK AT ALL. A
	 * dungeon with no timer never resolves and sits on its city for ever. A
	 * timer with no dungeon runs out and bites a city on behalf of a dungeon
	 * that is not there. Neither announces itself.
	 *
	 * IT IS CALLED ON THE WAY OUT, BY THE SAVE. Refusing to write a pair that
	 * disagrees means a corrupt pair cannot reach a file at all, so whoever
	 * builds the restore inherits a guarantee rather than a hope, and the
	 * load-side check becomes a second line rather than the only one. It also
	 * names the run that produced the fault, where a check on the way in could
	 * only say the file was bad.
	 *
	 * @param OutWhy  set to what is wrong, for a log or a test message. Untouched
	 *                when they agree.
	 * @return whether every dungeon has exactly one timer and every timer has a
	 *         dungeon
	 */
	static bool DungeonsAgreeWithTimers(
		const TArray<FCataclysmDungeon>& Dungeons,
		const TArray<FCataclysmDungeonTimer>& Timers,
		FString& OutWhy);

	/**
	 * Whether a Siege stands on that city.
	 *
	 * WHAT IT IS FOR. A besieged city cannot buy an upgrade. See
	 * `ECataclysmCityUpgradeResult::CityIsBesieged`. AND IT COUNTS NO DAY OF THE
	 * UPGRADE IT IS BUILDING, since issue #2825 (`AdvanceCityBuilds`).
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	bool IsBesieged(int32 CityId) const;

	/**
	 * The upgrade that city is building, or null when it is building none. Issue #2825. A city builds one at a time.
	 */
	const FCataclysmCityUpgrade* BuildOn(int32 CityId) const;

	/**
	 * Whether the build on that city counts no days now: the city has fallen, or a Siege stands on it. False when it is
	 * building nothing. Issue #2825, ruled 2026-11-21 (the Siege by the owner's ruling of 2026-09-05).
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	bool IsBuildPaused(int32 CityId) const;

	/**
	 * The day the build on that city will be finished if nothing pauses it: today plus its days left. INDEX_NONE when
	 * it is building nothing or the build is paused, since a paused build has no finishing day to give. Issue #2825.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	int32 BuildReadyDay(int32 CityId) const;

	/** The 25 cities and their lanes. Null until `Begin` runs. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TObjectPtr<UCataclysmEmpireMap> Map;

	/** What a day costs, and every dungeon's timer. Null until `Begin` runs. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TObjectPtr<UCataclysmDayClock> Clock;

	/** When the next wave comes. Null until `Begin` runs. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TObjectPtr<UCataclysmSurgeScheduler> Surges;

	// ----------------------------------------------------------------------
	// The empire upgrade tree's city nodes -- issue #2741 slice 3a
	// ----------------------------------------------------------------------

	/**
	 * What the empire upgrade tree's city nodes add up to, for this run.
	 *
	 * NOT SAVED, so the saved run holds the base of every number the tree changes: see `FCataclysmEmpireTreeBonuses`.
	 * The game instance sets it through `SetTreeBonuses` when a run begins -- BEFORE `Begin`, so the map is built full at
	 * the raised maxima -- and after a run loads; and through `ChangeTreeBonuses` after every point bought, option chosen
	 * or respec, since issue #2859. A run nobody hands a tree to, which is every run a test makes by hand, has none.
	 */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Cataclysm|Empire")
	FCataclysmEmpireTreeBonuses TreeBonuses;

	/**
	 * Hands the run the tree's bonuses, and its map and surge scheduler with it; the day clock asks
	 * `ResolveBonusDaysFor`. Nothing is written into the cities, the timers or the next surge day (S1).
	 *
	 * THE DOOR FOR A RUN BEING HANDED ITS TREE, NOT FOR A TREE CHANGED IN PLAY: a run about to begin, whose cities are
	 * then built full at the raised maxima, and a run just loaded, whose cities were saved holding what they held under
	 * the tree. A point bought, an option chosen or a respec goes through `ChangeTreeBonuses`, which keeps every city's
	 * share. Issue #2859.
	 */
	void SetTreeBonuses(const FCataclysmEmpireTreeBonuses& Bonuses);

	/**
	 * Hands the run the tree's bonuses as `SetTreeBonuses` does, AND PUTS EVERY STANDING CITY BACK AT THE SHARE OF ITS
	 * MAXIMA IT HELD UNDER THE TREE BEFORE (`UCataclysmEmpireMap::KeepShares`): the door for a tree changed in play -- a
	 * point bought, an option chosen, a respec -- which `UCataclysmGameInstance::RefreshEmpireTreeBonuses` uses. Issue
	 * #2859, the owner's ruling of 2026-11-23, verbatim: "When increasing city defenses through the empire tree, it
	 * actually lowers the total % each city is at. It should maintain the % they were at before buying the upgrades."
	 *
	 * So an Outpost at 800 of 1000 holds 840 of 1050 after a point of Foundation, and 800 of 1000 again after a respec;
	 * its people likewise under a population node. A fallen city is left as it is. With no map, it is `SetTreeBonuses`.
	 *
	 * A STANDING DUNGEON'S WALK FOLLOWS BY ITSELF, because it is worked out when it is read (`EffectiveWalkDaysFor`).
	 */
	void ChangeTreeBonuses(const FCataclysmEmpireTreeBonuses& Bonuses);

	/**
	 * What a hit by a dungeon `Sender` sent on this city is reduced to by the tree: at every place a dungeon damages a
	 * city -- an ordinary resolve, a Quest dungeon's timer and a Siege's daily share -- as the simulation applies its
	 * `damage_taken` at the same three. Whole hits with no map or no such city.
	 */
	FCataclysmTreeDamageFactors TreeDamageFactorsFor(int32 CityId, ECataclysmType Sender) const;

	/**
	 * Whether `Sender` is a Cataclysm type with the most dungeons standing on this city, a tie counting every type in
	 * it (S5): The Sentinel's "the Cataclysm type with the most dungeons in that city".
	 */
	bool IsTheCommonestTypeOn(int32 CityId, ECataclysmType Sender) const;

	/** The tree's days on a dungeon's resolve timer, by its city's tier and share of defence. 0 on no city. */
	float ResolveBonusDaysFor(int32 DungeonId) const;

	// ----------------------------------------------------------------------
	// The empire upgrade tree's rules that act at an event -- issue #2741 slice 3b
	// ----------------------------------------------------------------------

	/**
	 * Dungeons of every kind cleared since the last surge, which Global Vigilance reads: "for each dungeon cleared in the
	 * current Surge cycle ... Resets on new Surge." Raised in `ClearDungeon` beside `DungeonsCleared`; set to 0 by every
	 * surge, in `FireSurge`, the one way a surge fires (Q1).
	 *
	 * SAVED, RUN RECORD VERSION 9, because no other count can say it: the run keeps totals and not a history of clears.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 ClearsSinceLastSurge = 0;

	/**
	 * Cities reclaimed in this run, which Reclaimer's Resolve reads: "Each reclaimed city permanently grants" -- for the
	 * rest of the run, and no surge resets it (Q2). Raised when `ClearDungeon` retakes a fallen city. SAVED, version 9.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 CitiesReclaimed = 0;

	/**
	 * The ids of the cities reclaimed in this run, so that `CitiesReclaimed` counts each once: "Only once per unique
	 * city reclaimed", the owner's text of 2026-12-17. SAVED, with no version bump: a save from before has none, and
	 * keeps the count it had (R5).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<int32> ReclaimedCityIds;

	/**
	 * Whether Last Stand Protocols has held a Sanctuary in this run: once per run, across the empire (Q3). "Resets every
	 * tier" is this field being the run's, because a run's difficulty tier is fixed and every tier is a new run. SAVED,
	 * version 9.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bSanctuaryLastStandSpent = false;

	/**
	 * Whether Bribery has reset a dungeon's timer since the last surge: "Once per Surge", one bribe for the whole run
	 * until the next surge fires (V12). Set by `BribeDungeon`; cleared by every surge, in `FireSurge`. Issue #2741
	 * slice 9. SAVED, RUN RECORD VERSION 15.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bBribedThisSurge = false;

	/**
	 * Whether the cleanse has been bought in this run, on any city: "Can only purchase once", ruled once a run,
	 * empire-wide, by the coordinating session on 2026-11-22. SET WHEN IT IS BOUGHT, not when its build finishes, so
	 * a second city cannot buy it while the first builds it. Cleared by `BeginForCharacter`. Issue #2838. SAVED, RUN
	 * RECORD VERSION 16.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bCleanseBoughtThisRun = false;

	/**
	 * Why `BribeDungeon` would refuse this dungeon, or empty when it would not (V13): no run, no such dungeon, the
	 * Cataclysm's own dungeon, a dungeon whose timer does not resolve, a bribe already made this surge, or a timer
	 * already at its start (the start includes the empire tree's bonus days, which the clock adds when it is read).
	 * The node held and the fee are the game module's (`FCataclysmDungeonBribe`). Issue #2741 slice 9.
	 */
	FString RefusalForBribing(int32 DungeonId) const;

	/** Resets the dungeon's timer to its start and spends this surge's bribe, when `RefusalForBribing` is empty. */
	bool BribeDungeon(int32 DungeonId);

	/**
	 * The dungeons standing that threaten a city: every dungeon but a Scout Parties bonus one, which "leaves with no
	 * consequence". The empty-board surge counts these (V16). Issue #2741 slice 9.
	 */
	int32 ThreateningDungeonCount() const;

	/**
	 * The ORDINARY dungeons standing, which are what keep the board from being empty: a Basic dungeon that is not a
	 * Scout Parties bonus one. A Quest dungeon, the Cataclysm's own dungeon and a Fallen City are not counted. The
	 * owner's ruling of 2026-11-23 on issue #2865: "The board counts as empty when no ordinary dungeon stands. Quest
	 * dungeons, the Cataclysm boss dungeon and Fallen City dungeons do not count." `Simulation.board_is_empty` counts
	 * `DungeonType.BASIC`. A bonus dungeon was already left out of the empty-board count (V16), and still is.
	 */
	int32 OrdinaryDungeonCount() const;

	/**
	 * Removes a Scout Parties bonus dungeon whose timer ran out, or in which the player died, with no damage, no
	 * detonation and nothing reported as resolved, and answers true; answers false and does nothing for any other
	 * dungeon. Called before `ResolveDungeon` by the day and by a death (V16). Issue #2741 slice 9.
	 */
	bool LetABonusDungeonLeave(int32 DungeonId);

	/**
	 * Dungeons of every kind cleared since the character last died in this run, which Relentless Pursuit reads: "+5% Loot
	 * Quantity for each dungeon cleared without dying". Issue #2741 slice 5b, the coordinating session's D5 of
	 * 2026-11-19: a death ends the walk it happened on, so every clear is "without dying" and only a run of clears in a
	 * row gives the words a meaning. Raised in `ClearDungeon` beside `DungeonsCleared`; set to 0 by `NoteDeath`, which
	 * every death the run hears of goes through, and by `BeginForCharacter`.
	 *
	 * A DEATH IN THE CATACLYSM BOSS DUNGEON DOES NOT SET IT TO 0 HERE (E3): the run does not note that death. Since issue
	 * #3034 such a death loses the run (`LoseTheRun`), and the next run begins at once and starts it again, as clearing
	 * the boss does.
	 *
	 * SAVED, RUN RECORD VERSION 11, because no other count can say it: the run keeps its last death, not a history.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 ClearsSinceLastDeath = 0;

	/**
	 * WHETHER THE EMPIRE'S POPULATION HAS FALLEN BELOW HALF ITS MAXIMUM SINCE A CITY WAS LAST RECLAIMED, which Stimulus
	 * Package's "Gold drops doubled until you reclaim a city" reads. Issue #2741 slice 6b, the coordinating session's B2
	 * of 2026-11-20: set after each day's resolutions and after a death's, whenever `UCataclysmEmpireMap::
	 * TotalPopulation` is below half of `TotalMaxPopulation` (`NotePopulationAgainstHalf`); cleared when `ClearDungeon`
	 * reclaims a city, and set again at the next check if the population is still below half. A fact of the run, kept
	 * whether or not the node is bought, so a point bought later reads the run as it is.
	 *
	 * SAVED, RUN RECORD VERSION 12. The upgrade step to version 12 (removed 2026-11-27) wrote false: the effective maximum depends on the tree, which
	 * the record does not hold, so an older run is set by its next day's check.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bPopulationFellBelowHalf = false;

	/** Sets `bPopulationFellBelowHalf` when the population stands below half its maximum now. Never clears it. */
	void NotePopulationAgainstHalf();

	/**
	 * THE GOLD HELD, IN TIER 1 GOLD, which Imperial Reserve reads when a dungeon damages a city. Issue #2741 slice 6c, the
	 * coordinating session's B7 of 2026-11-20. The balance is the Cataclysm module's, which this module may not reach,
	 * so the game instance sets this as `UCataclysmEmpireMap::TodayIs` is set (`UCataclysmGameInstance::
	 * WireTheRunToTheBalance`). NOT SAVED: set again on every run begun and every load. Unset, the gold held is none.
	 */
	TFunction<double()> GoldHeldAtTierOne;

	/**
	 * CALLED ONCE FOR EVERY DAY THAT PASSES, with the day's number, after the day's resolutions: Pax Imperialis and
	 * Wealth Interest pay through it (B8). Days owed during a walk run at its end, and each calls this then. Set by the
	 * game instance beside `GoldHeldAtTierOne`; NOT SAVED. Unset, a day pays nothing.
	 */
	TFunction<void(UCataclysmEmpireRun& Run, int32 Day)> OnDayPassed;

	/**
	 * PAYS ECONOMIC BAILOUT'S FEE for a city of this tier, all or nothing, from the balance of the character playing,
	 * and says so in the log either way (V9). Answers whether it was paid. Set by the game instance beside
	 * `OnDayPassed`, because the balance is the Cataclysm module's; NOT SAVED. Unset, nothing is paid and nothing saved.
	 * Issue #2741 slice 9.
	 */
	TFunction<bool(UCataclysmEmpireRun& Run, int32 CityId, ECataclysmCityTier Tier)> PayTheBailout;

	/**
	 * PAYS TREASURY GUARD'S FEE, `FCataclysmEmpireTreeBonuses::TreasuryGuardFeeAtTierOne` tier 1 gold at the run's
	 * difficulty tier, all or nothing, from the balance of the character playing, and says so in the log either way.
	 * Answers whether it was paid. Set by the game instance beside `PayTheBailout`; NOT SAVED. Unset, nothing is paid and
	 * nothing restored. The owner's text of 2026-12-17 (F6, R4).
	 */
	TFunction<bool(UCataclysmEmpireRun& Run, int32 CityId)> PayTheTreasuryGuard;

	/** Economic Bailout's share of its maximum defence a saved city keeps: half, The Architect's Legacy or not (V8). */
	static constexpr float BailoutDefenceFraction = 0.5f;

	/**
	 * Whether a city whose defence a dungeon has just taken to 0 is saved from falling: Economic Bailout held, the city
	 * not the Pillar ("losing it is the designed end of a run") and not saved before this run, and the fee paid
	 * (`PayTheBailout`). When it is, the city keeps half its maximum defence and its population as it is (V8), and is
	 * marked saved; a fee the balance cannot pay leaves it unmarked and it falls (V9). The map asks
	 * (`UCataclysmEmpireMap::SaveFromFalling`). Issue #2741 slice 9.
	 */
	bool SaveCityFromFalling(int32 CityId);

	/** After a dungeon's hit: adds the cities Economic Bailout saved to the day's report. Issue #2741 slice 9. */
	void NoteTheBailouts(FCataclysmDayReport& OutReport);

	/**
	 * Arms Last Stand Protocols on the map for the next hit, when the tree holds it, it has not held this run, and the
	 * city is a living Sanctuary. Called before the two hits a dungeon's resolution deals and no other (Q3).
	 */
	void ArmTheLastStandFor(int32 CityId);

	/** After an armed hit: notes the Last Stand spent if it held. */
	void NoteTheLastStand();

	/**
	 * Civil Order, The Mason's Guild and Treasury Guard, on the run days that are multiples of their intervals from day
	 * 0 (Q4): called by `AdvanceDay` beside `RunCityUpgradeIntervals`, so a city repairs before the day's assaults.
	 */
	void RunTreeIntervals(int32 Today);

	/** Treasury Guard's restore, on a day that is a multiple of its 30 (R4). Called by `RunTreeIntervals`, last. */
	void RunTreasuryGuard(int32 Today);

	// ----------------------------------------------------------------------
	// The empire upgrade tree's walk -- issue #2741 slice 4
	// ----------------------------------------------------------------------

	/**
	 * The days a walk of this dungeon costs, with the empire upgrade tree: its stored walk days (or one day a floor where
	 * none is stored), less the share `RunTimeRemovedFrom` gives, and never below half its floors, rounded up
	 * (`FCataclysmDungeon::MinimumWalkDays`). A Cow Level is not reduced ("cannot be reduced"). The Last Stand option makes
	 * it one day, whatever else applies (W5).
	 *
	 * ALWAYS A WHOLE NUMBER OF DAYS, AND A PART LEFT OVER IS ROLLED ONCE FOR EACH DUNGEON (`LeftoverDayDrawOf`): a walk
	 * worked out as 4.75 days is 5 for three dungeons in four and 4 for the fourth. The owner, 2026-12-21: "you can't have
	 * .x of a day. It's either a day or it isn't", 2027-01-01: "days are whole numbers", and to the roll: "Yes, roll it". So
	 * every point of a run time node shortens some dungeons by a whole day, and the map shows which.
	 *
	 * READ WHERE IT IS CHARGED AND NOT STORED, so a bought node reaches a dungeon already standing and a respec takes it
	 * away at once (Q10); the tree cannot change during a walk, so a walk is charged one figure throughout.
	 */
	float EffectiveWalkDaysFor(const FCataclysmDungeon& Dungeon) const;

	/**
	 * The share of this dungeon's run time the empire tree takes off, before the walk is rounded to whole days: its run time
	 * nodes added up, half at the most (`UCataclysmDayClock::MostRunTimeRemoved`), the owner, 2027-01-01. None on a Cow
	 * Level. Where The Last Stand makes the walk one day it is the half. What pays for each percent of run time removed
	 * reads this, so every point of those nodes pays, whatever the rounding does with it.
	 */
	float RunTimeRemovedFrom(const FCataclysmDungeon& Dungeon) const;

	/** Whether The Last Stand option makes the walk of this dungeon one day: its city would fall within the days it gives. */
	bool IsWalkedInOneDay(const FCataclysmDungeon& Dungeon) const;

	/**
	 * This dungeon's own draw, 0 up to 1, for the part of a day its walk leaves over: the part costs the whole day when it
	 * and the draw come to 1 or more together. From the run's seed and the dungeon's number, so it is the same each time it
	 * is asked for, after a load too, and nothing is saved for it. It takes no draw from the run's streams.
	 */
	float LeftoverDayDrawOf(const FCataclysmDungeon& Dungeon) const;

	/**
	 * The whole days the game mode charges for arriving on floor `Floor` (1 is the first) of this dungeon: its share of
	 * `EffectiveWalkDaysFor`, spread over the floors walked (`FCataclysmDungeon::FloorsWalked`, a Horde's waves among them)
	 * so that every floor costs a whole number of days, some of them none, and the floors of a whole walk add up to exactly
	 * that figure. A floor past the last is charged as the last. A floor the player falls past (the dark floor) is charged
	 * nothing.
	 */
	int32 WalkDaysForFloor(const FCataclysmDungeon& Dungeon, int32 Floor) const;

	/**
	 * The defence the hits already scheduled on a city over the next `Days` days would take, as the run deals them: an
	 * ordinary dungeon or a Quest dungeon whose timer runs out inside those days, once each at its full hit after the
	 * tree's reductions and the city's resistance; and a Siege's daily share for each of those days. The Last Stand
	 * option's "within 7 days of falling" is this reaching what the city holds (W5).
	 */
	float ScheduledDefenceLossOn(int32 CityId, int32 Days) const;

	/** Whether the hits scheduled over the next `Days` days would fell this living city. */
	bool IsWithinDaysOfFalling(int32 CityId, int32 Days) const;

	/**
	 * The dungeon The Warlord removes from a city when a clear's roll lands: the one there that resolves soonest, never
	 * a Fallen City dungeon (W6). `INDEX_NONE` when there is none.
	 */
	int32 TheWarlordsDungeonOn(int32 CityId) const;

	/**
	 * Every dungeon standing on the map, in the order they arrived.
	 *
	 * THE CLOCK HOLDS A TIMER FOR EACH OF THESE AND NOTHING ELSE ABOUT IT. The
	 * two lists are kept in step by this object and by nothing else; see
	 * `FCataclysmDungeon` for why the split exists.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<FCataclysmDungeon> Dungeons;

	/**
	 * The source of chance for everything the run does.
	 *
	 * IT IS NO LONGER THE ONLY ONE. `CataclysmStream` below draws which
	 * Cataclysm sends each dungeon, deliberately away from this one; its comment
	 * says why.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	FRandomStream Stream;

	/**
	 * The chance that decides which Cataclysm sends a dungeon, and nothing else.
	 *
	 * **SEPARATE FROM `Stream` SO THAT ADDING CATACLYSM IDENTITY DID NOT RE-ROLL
	 * EVERY RUN IN THE PROJECT.** Drawing this from `Stream` would consume one
	 * number per dungeon and shift every later draw, so the same seed would land
	 * different waves on different cities at different depths than it did before
	 * issue #1357 -- and every fixed-seed test measuring something else would
	 * have started failing for a reason that had nothing to do with what it
	 * measures. `cataclysm_order_for` in `sim/cataclysm_sim/engine.py` keeps its
	 * own generator for exactly this reason and states it.
	 *
	 * **IT WILL HAVE TO MOVE INTO `Stream` WHEN THE ATTACK PATTERNS ARE
	 * PORTED**, and this is where that is recorded. Today the draw is uniform
	 * and independent of everything else a wave rolls, so where it comes from
	 * cannot affect anything but itself. Issue #53 gives each Cataclysm its own
	 * pattern, at which point which one sends a dungeon decides where the
	 * dungeon lands and how deep it is -- and then it is part of the wave's own
	 * chance and belongs in the same stream. `Simulation.trigger_surge` already
	 * draws it from the main stream for that reason.
	 *
	 * STILL DETERMINISTIC FROM THE RUN'S SEED, so the same seed still gives the
	 * same run in every respect. `Begin` initialises both.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	FRandomStream CataclysmStream;

	/**
	 * Which Cataclysms this run faces.
	 *
	 * HOW MANY comes from the difficulty tier and WHICH ONES from the
	 * character's Cataclysm order seed. The design says a character faces one
	 * Cataclysm at first and gains one per boss defeated until it faces all
	 * eight; the project owner ruled on 2026-09-06 that the ORDER they are added
	 * in belongs to the character, so replaying meets the same ones.
	 * `UCataclysmRoster::ActiveFor` draws it and its comment carries the
	 * argument. **THE SEED IS THE CHARACTER'S AND NOT THE RUN'S** since issue
	 * #1324 slice 6a: `BeginForCharacter` takes it from the character record,
	 * and `Begin`, which names no character, uses the run's own seed.
	 *
	 * THE CATACLYSMS THE RUN BEGAN WITH, AND IT NEVER SHRINKS: a Cataclysm whose
	 * boss has died is in `StoppedCataclysms` as well, and `LivingCataclysms`
	 * is this list without them. Quest counts, the empire upgrade tree, the
	 * report and the next run read this list; what sends dungeons, draws
	 * modifiers or adds a Death lair reads `LivingCataclysms`. Per-Cataclysm
	 * bosses, slice S3, 2026-12-09.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<ECataclysmType> ActiveCataclysms;

	/**
	 * The Cataclysms whose boss has died this run, in the order they died. Empty until the first boss dies; `Begin`
	 * clears it.
	 *
	 * EACH CATACLYSM HAS ITS OWN BOSS, the project owner's ruling of 2026-12-06 (`docs/DECISIONS.md`, #3186 and
	 * #3189): a Cataclysm whose quest count is met opens its own boss dungeon, and that boss's death stops it -- it
	 * sends no more dungeons, every standing dungeon it sent is removed, and its modifiers leave the pool. The run is
	 * won when none is left. The model's equivalent is `Simulation.stopped`.
	 *
	 * SAVED, beside `ActiveCataclysms`. A file written before it reads it as empty, which is what every such file
	 * held: no boss had died in a run that had not been won.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<ECataclysmType> StoppedCataclysms;

	/** `ActiveCataclysms` less `StoppedCataclysms`, in the run's order. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	TArray<ECataclysmType> LivingCataclysms() const;

	/**
	 * The living Cataclysms whose objectives are not complete, so whose Quest dungeons still count: the one with the
	 * smallest share of its objectives done first, a tie in the run's order. `FireSurge` hands them to `RollWave`, which
	 * gives every wave at least one Quest dungeon of theirs. The owner, 2026-12-27: "make it so at least one comes with
	 * every surge".
	 */
	TArray<ECataclysmType> CataclysmsStillNeedingQuests() const;

	/**
	 * Whether `Cataclysm` has had its boss dungeon this run: one stands with it among its `Arenas`, or its boss has
	 * died. Derived rather than saved, so nothing can disagree with the board.
	 */
	bool HasHadItsBoss(ECataclysmType Cataclysm) const;

	/**
	 * The floors a Cataclysm-type dungeon's clear pays, read before the clear: one boss dungeon's pay,
	 * `FCataclysmDungeon::ArenaScoredAsFloors`, divided between the Cataclysms faced. Each Cataclysm the clear stops
	 * pays floor(125 / faced), and the clear that wins the run -- the one that stops the last Cataclysm still active
	 * -- pays the remainder too, so a run that kills every boss is paid exactly 125. The coordinating session's ruling
	 * of 2026-12-07, approving this session's proposal for slices S3 and S4, confirmed on 2026-12-09. Whole floors,
	 * because `UCataclysmEmpireTree::ClearPayFor` takes them so. An old save's dungeon of every faced Cataclysm's arenas
	 * pays the whole 125. `Floors` for any other dungeon. The model's `Simulation.floors_paid`.
	 */
	int32 FloorsPaidByTheClearOf(const FCataclysmDungeon& Dungeon) const;

	/**
	 * Whether a dungeon's clear, read before it, wins the run: a Cataclysm-type dungeon whose clear stops every
	 * Cataclysm still active. False for any other dungeon, and for a run with nothing left living. The clear that is
	 * paid the remainder of `FloorsPaidByTheClearOf`, whose boss is at the Cataclysm Boss rung and drops the hoard
	 * (`ACataclysmDungeonGameMode::CataclysmBossRungHere`, per-Cataclysm bosses slice S4).
	 */
	bool ClearWinsTheRun(const FCataclysmDungeon& Dungeon) const;

	/**
	 * The share of its kind's empire upgrade points a dungeon's clear earns, read before the clear. Each boss clear
	 * pays 25 x (Cataclysms THIS clear stops) / faced, which is 25/faced for a per-Cataclysm boss: this answers the
	 * Cataclysms this clear stops divided by the Cataclysms faced, exactly, since the points are not whole. 1 for any
	 * other dungeon.
	 */
	double EmpirePointsShareOf(const FCataclysmDungeon& Dungeon) const;

	/** What the next dungeon will be numbered. Only ever counts up. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 NextDungeonId = 0;

	// ----------------------------------------------------------------------
	// Dungeon modifiers -- issue #41
	// ----------------------------------------------------------------------

	/**
	 * Which difficulty tier this run is played at, 1 to 8.
	 *
	 * TWO THINGS READ IT AND BOTH ARE COUNTS. `Begin` asks
	 * `UCataclysmRoster::ActiveCountFor` how many Cataclysms are active, and
	 * `GiveModifiers` asks `UCataclysmDungeonModifierRules::CountFor` how many
	 * modifiers a dungeon carries. It was a parameter of `Begin` and nothing
	 * else until issue #41's modifier slice needed it after the run had started.
	 *
	 * WHERE IT COMES FROM, IN THE GAME. `UCataclysmGameInstance::BeginEmpireRun`
	 * reads `ACataclysmGameMode::DifficultyTierIn` when its caller does not name
	 * a tier, and every path that starts a run goes through it. **Nothing passed
	 * a real one until issue
	 * [#1444](https://github.com/sdubois777/Cataclysm/issues/1444)**: every run
	 * the game started was tier 1 -- one active Cataclysm and one modifier a
	 * dungeon -- whatever tier the player was fighting at. That was a gap in the
	 * join between the game and the empire layer rather than in either of them,
	 * and it predated this field: it already decided how many Cataclysms a run
	 * faced.
	 *
	 * IT IS SET ONCE, BY `Begin`, AND NOTHING RAISES IT.
	 * `docs/Cataclysm_GDD_v2.md` section XII: "A run is played at a fixed tier,
	 * so a player does not move up the tiers inside a run; they finish a
	 * campaign and start the next one higher." The design has the tier rising
	 * BETWEEN runs, on defeating the Cataclysm boss dungeon, and a failed run
	 * replaying the same tier. Neither half can be built here yet: nothing in
	 * the game sets a won state -- see the class comment above -- and a
	 * character has no tier of its own to carry between runs. Issue
	 * [#1472](https://github.com/sdubois777/Cataclysm/issues/1472).
	 *
	 * **SAVED, WITH `ActiveCataclysms`**, by `FCataclysmSaveGather::IdentityFrom`,
	 * since issue [#1471](https://github.com/sdubois777/Cataclysm/issues/1471).
	 * `FCataclysmSaveApply::RunInto` puts it back; nothing in the game calls it yet
	 * ([#753](https://github.com/sdubois777/Cataclysm/issues/753)).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 DifficultyTier = 1;

	// ----------------------------------------------------------------------
	// What the run has open: `OpenTier`. The owner's yes of 2026-12-30.
	// ----------------------------------------------------------------------

	/** The open tier at which everything is open. A run at tier 4 or higher has it, and so has a run that does not open with its tier. */
	static constexpr int32 EverythingOpenTier = 4;

	/** The open tier where there is no run: the front end, and a world nobody plays a run in. As a run at tier 1. */
	static constexpr int32 OpenTierWithoutARun = 1;

	/**
	 * WHETHER WHAT THE PLAYER OWNS OPENS WITH THIS RUN'S TIER: the empire upgrade tree's circles, the gold of earlier
	 * runs and the levels of the city upgrades. The owner, 2026-12-30: "On a fresh start such as ssf, the game is pretty
	 * difficult. ... However, if I play on a character with my gold and full empire tree... it's way too easy."
	 *
	 * FALSE IN A RUN SAVED BEFORE 2026-12-30, so the character being played keeps the whole tree, all its gold and every
	 * city upgrade level until it finishes its present tier: `OpenTier` then answers `EverythingOpenTier`. TRUE IN EVERY
	 * RUN THE GAME BEGINS (`UCataclysmGameInstance::BeginACharactersEmpireRunFacing`), the run after a win among them,
	 * which is how a run enters its next tier. THE RUN AFTER A LOSS KEEPS THE LOST RUN'S VALUE: it replays the same
	 * tier, which the character has not finished (`UCataclysmGameInstance::BeginTheRunAfterALoss`).
	 *
	 * `Begin` DOES NOT TOUCH IT. It says which run this is and not what happened in it, and whoever makes the run says
	 * so: the game instance for a new run, `FCataclysmSaveApply::RunInto` for a loaded one. A run built bare, as most
	 * tests build one, has everything open, as every run had before.
	 *
	 * SAVED, `UCataclysmRunSave::bOpensWithTheTier`, by `FCataclysmSaveGather::IdentityFrom`. Not a schema version bump:
	 * a file without it reads false, which is what it meant.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bOpensWithTheTier = false;

	/**
	 * A PRACTICE FIGHT'S RUN OPENS WHAT THE CAMPAIGN'S RUN OPENS, whatever tier its boss has: a practice is fought with
	 * the character as it stands in its campaign (ruled 2026-12-30). This is the campaign run's `OpenTier`, 1 to
	 * `EverythingOpenTier`, which answers for its tier and its `bOpensWithTheTier` both; 0 in every other run, which
	 * answers for itself. Set by `UCataclysmGameInstance::BeginAPracticeRun`. NOT SAVED: nothing of a practice fight is.
	 */
	int32 OpenTierOfTheCampaign = 0;

	/**
	 * THE ONE ANSWER TO "WHICH TIER IS OPEN", 1 to `EverythingOpenTier`: the tier of a run that opens with its tier, at
	 * most 4, and 4 for a run that does not. The tree's circles, the gold of earlier runs and the city upgrade levels all
	 * ask it, so they open together.
	 */
	static int32 OpenTierFor(int32 InDifficultyTier, bool bInOpensWithTheTier);

	/** `OpenTierOfTheCampaign` in a practice fight's run; `OpenTierFor` of this run's tier and its `bOpensWithTheTier` in any other. */
	int32 OpenTier() const;

	/** `OpenTier` of the run given, or `OpenTierWithoutARun` for none. */
	static int32 OpenTierOf(const UCataclysmEmpireRun* Run);

	// ----------------------------------------------------------------------
	// The gold of earlier runs. The owner's yes of 2026-12-30.
	// ----------------------------------------------------------------------

	/** How much gold of earlier runs a run may use, in total over the run, at open tier 1, 2 and 3. At 4, all of it. */
	static constexpr int64 EarlierGoldAtOpenTierOne = 50000;
	static constexpr int64 EarlierGoldAtOpenTierTwo = 150000;
	static constexpr int64 EarlierGoldAtOpenTierThree = 400000;

	/** `EarlierGoldLimitFor` where everything is open: no limit. */
	static constexpr int64 AllEarlierGold = MAX_int64;

	/**
	 * THE GOLD EARNED IN THIS RUN AND NOT YET SPENT. The rest of the balance is the gold of earlier runs: what the
	 * account, or a Solo Self-Found character, held when the run began, and what another character of the same account
	 * has earned since. EVERYTHING ADDED TO THE BALANCE WHILE THIS RUN IS PLAYED COUNTS, whatever `bOpensWithTheTier`
	 * says: a sale, a clear's pay, the day's income, a pile picked up, and a price given back.
	 *
	 * THE BALANCE ITSELF IS THE `Cataclysm` MODULE'S, which this module may not reach, so the run is told it:
	 * `UCataclysmGameInstance`'s gold functions are the one place that does (`NoteGoldEarned`, `NoteGoldSpent`).
	 * SAVED, `UCataclysmRunSave::GoldOfThisRun`. A record written before 2026-12-30 holds none and reads 0.
	 *
	 * A WIN AND A LOSS HAND BOTH COUNTS TO THE NEXT RUN (`UCataclysmGameInstance::BeginTheRunAfterAWin`, `...ALoss`),
	 * so "this run" is the character's whole climb through the tiers: what it earned in tier 1 is still its own in
	 * tier 2, the limit is one total (150,000 in tier 2 includes what tier 1 used), and a loss gives no new limit. A
	 * character's first run starts both at 0.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int64 GoldOfThisRun = 0;

	/** How much of the gold of earlier runs this run has used: what `EarlierGoldLimitFor` is counted against. Counted
	 *  only while a limit stands (`NoteGoldSpent`), and handed to the next run as `GoldOfThisRun` is. SAVED,
	 *  `UCataclysmRunSave::EarlierGoldUsed`. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int64 EarlierGoldUsed = 0;

	/** 50,000 at open tier 1, 150,000 at 2, 400,000 at 3, and `AllEarlierGold` from 4. */
	static int64 EarlierGoldLimitFor(int32 InOpenTier);

	/**
	 * THE GOLD THAT CAN BE USED OF A BALANCE: this run's gold, and of the rest what the open tier's limit leaves after
	 * what was used; never more than the balance. Every price check and every effect that counts held gold reads this,
	 * through `UCataclysmGameInstance::GoldHeldBy`. A run that does not open with its tier has all of it.
	 */
	int64 UsableGoldOf(int64 Balance) const;

	/** `Gold` was added to a balance that held `BalanceBefore`: it is this run's. */
	void NoteGoldEarned(int64 Gold, int64 BalanceBefore);

	/** `Gold` was paid from a balance that held `BalanceBefore`: THIS RUN'S GOLD FIRST, and the rest counts as gold of
	 *  earlier runs used, unless everything is open. The caller has checked it against `UsableGoldOf`. */
	void NoteGoldSpent(int64 Gold, int64 BalanceBefore);

	/**
	 * Every dungeon modifier the table holds, or empty.
	 *
	 * **HANDED IN RATHER THAN LOADED, BECAUSE THIS MODULE MAY NOT READ THE
	 * TABLE.** `DT_DungeonModifiers` has a row type declared in the `Cataclysm`
	 * module and `CataclysmEmpire` must not depend on it.
	 * `UCataclysmDungeonModifierTable::PoolFromTable` over there builds this list
	 * and `UCataclysmGameInstance::BeginEmpireRun` hands it over. It is the same
	 * arrangement `Begin` already uses for the lethality rung, and the reason
	 * given there is the reason here: the caller that has both modules is the one
	 * that joins them.
	 *
	 * EMPTY IS A REAL STATE AND EVERY HEADLESS TEST IS IN IT. A run whose pool
	 * was never filled gives every dungeon no modifiers and a modifier score of
	 * zero, which is exactly what the game did before this existed. Nothing
	 * refuses to run without it.
	 *
	 * IT IS NOT FILTERED. `GiveModifiers` narrows it to the run's active
	 * Cataclysms on every draw rather than storing a narrowed copy, so a run
	 * whose active set changes -- which nothing does today -- cannot be left
	 * drawing from a stale pool.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<FCataclysmDungeonModifier> ModifierPool;

	/**
	 * The chance that decides which modifiers a dungeon carries, and nothing
	 * else.
	 *
	 * SEPARATE FROM `Stream` FOR THE REASON `CataclysmStream` IS, and separate
	 * from `CataclysmStream` so that a dungeon's Cataclysm and its modifiers are
	 * not one sequence read twice. `UCataclysmRoster::ModifierSalt` is what
	 * keeps the three apart.
	 *
	 * IT IS DRAWN ON ONCE PER MODIFIER AND NOT ONCE PER DUNGEON, so a tier 8
	 * Sacrificial dungeon consumes sixteen numbers where a tier 1 plain one
	 * consumes one. Nothing else reads this stream, so that costs nothing.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	FRandomStream ModifierStream;

	/**
	 * The run's seed for the Corrupted Stalker's roll, mixed with each dungeon's walk seed by
	 * `UCataclysmDungeonModifierRules::CarriesTheCorruptedStalker`.
	 *
	 * NOT A DRAW ON `ModifierStream`, ruled by the coordinating session on 2026-10-25: a roll there would move every
	 * later modifier draw of the campaign. Issue #1308.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 CorruptedStalkerSeed = 0;

	/**
	 * The run's mask on every dungeon's walk seed: `FCataclysmDungeon::WalkSeed` XORs it with the dungeon's identifier
	 * plus one, so two runs' dungeon N carve different floors. Issue #2749 (B10), ruled by the coordinating session on
	 * 2026-11-18: "two runs' dungeons must differ, because the design's dungeons are procedurally generated".
	 *
	 * DRAWN BY `Begin` FROM THE RUN'S SEED, as `CorruptedStalkerSeed` is, and never below 0. Saved on the run record
	 * since its version 8. 0, THE DEFAULT, IS THE SEED EVERY DUNGEON HAD BEFORE: the upgrade step to version 8 (removed 2026-11-27) wrote it into a run
	 * saved at version 7, so that run's dungeons keep their floors, their Edicts and their Corrupted Stalker roll.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 WalkSeedMask = 0;

	/** The salt `Begin` mixes into the run's seed for `WalkSeedMask`: "walk". Issue #2749 (B10). */
	static constexpr int32 WalkSeedSalt = 0x77616C6B;

	/**
	 * The salt The Warlord's roll mixes with `WalkSeedMask` and the cleared dungeon's id: "warl". A roll of its own, so it
	 * takes no draw from `Stream` and moves no later wave (W6). Issue #2741 slice 4.
	 */
	static constexpr int32 WarlordSalt = 0x7761726C;

	/**
	 * SCOUT PARTIES' SALT, beside The Warlord's: its roll, and the bonus dungeon's placement, take no draw from the run's
	 * streams, so the waves and every seeded test are as they were, and a reload rolls the same (V15). "scou".
	 * Issue #2741 slice 9.
	 */
	static constexpr int32 ScoutSalt = 0x73636F75;

	/** The salt of a dungeon's roll for the part of a day its walk leaves over: "days". `LeftoverDayDrawOf`. 2027-01-01. */
	static constexpr int32 LeftoverDaySalt = 0x64617973;

	/**
	 * Adds a Scout Parties bonus dungeon on a standing city: rolled as an ordinary dungeon of its tier with no Siege,
	 * always `Basic` (V18), its sender and modifiers drawn from `Roll` and not the run's streams (V15). Answers its id,
	 * or `INDEX_NONE` when nothing was added. Issue #2741 slice 9.
	 */
	int32 AddBonusDungeon(int32 CityId, FRandomStream& Roll);

	/**
	 * The dungeon The Warlord removed at the last `ClearDungeon`, or `INDEX_NONE`: what a test reads to see the roll
	 * land. Not saved; the removal itself is the run's state.
	 */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 LastDungeonTheWarlordRemoved = INDEX_NONE;

	/**
	 * Gives one dungeon its modifiers and its modifier score.
	 *
	 * DOES NOTHING WHEN THE POOL IS EMPTY, which leaves the dungeon exactly as it
	 * was rather than clearing what it had. A dungeon built by hand in a test
	 * keeps whatever the test put on it.
	 *
	 * CALLED WHERE `Cataclysm` IS STAMPED AND FOR THE SAME REASON: the scheduler
	 * does not know which Cataclysms this campaign faces or what tier it is
	 * played at, and it must stay able to roll a wave against a bare map in a
	 * test. The run knows both.
	 */
	void GiveModifiers(FCataclysmDungeon& Dungeon);

	/** `GiveModifiers` drawing from the stream it is handed: `ModifierStream` for a surge's dungeon, and a Scout Parties
	 *  bonus dungeon's own roll for one of those (V15). Not named `Stream`, which is the run's wave stream. */
	void GiveModifiersFrom(FCataclysmDungeon& Dungeon, FRandomStream& Draws);

	/**
	 * Takes from every standing dungeon the modifiers that cannot work in it (`UCataclysmDungeonModifierRules::PoolThatWorksIn`)
	 * and what they added to its score. Called by a load, whose dungeons were drawn before a row was left out of their kind,
	 * so such a dungeon can be finished. Answers how many it took.
	 */
	int32 DropModifiersThatCannotWork();

	// ----------------------------------------------------------------------
	// What the run has come to -- issue #1324 slice 5
	// ----------------------------------------------------------------------

	/**
	 * How many dungeons of any kind the player has beaten this run.
	 *
	 * A PORT OF `Simulation.cleared` in `sim/cataclysm_sim/engine.py`, which
	 * counts every kind the same way. `ClearDungeon` is the only thing that
	 * raises it, so a dungeon a falling city absorbed is not counted: nobody
	 * walked it. `RemoveDungeon` is that path and it deliberately counts
	 * nothing.
	 *
	 * IT IS NOT THE NUMBER THE BOSS DUNGEON GROWS BY. That is
	 * `BasicDungeonsCleared` below, and reading this one instead would let
	 * clearing quest dungeons deepen the fight they exist to unlock. The design
	 * document is explicit about the difference; see there.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 DungeonsCleared = 0;

	/**
	 * How many ORDINARY dungeons the player has beaten this run.
	 *
	 * "ORDINARY" IS THE DESIGN'S WORD FOR `ECataclysmDungeonType::Basic`.
	 * `docs/Cataclysm_GDD_v2.md` section VIII: "Every **ordinary** dungeon
	 * defeated adds one floor to the Cataclysm boss dungeon. Quest dungeons and
	 * retaken Dungeon Cities do not: a Quest dungeon is the win condition itself,
	 * and retaking your own city is recovery rather than progress." Settled with
	 * the project owner on 2026-09-06.
	 *
	 * SO THIS IS A SEPARATE COUNTER AND NOT A CONVENIENCE. `DungeonsCleared`
	 * above is the wrong number for the boss's depth, and the model says so in
	 * as many words beside `Simulation.basic_cleared`, which this ports.
	 *
	 * THE CATACLYSM BOSS DUNGEON'S DEPTH READS IT, since issue #1324 slice 6b
	 * (2026-11-02): `CataclysmDungeonFloorsNow` is its rolled floors plus this,
	 * so the ordinary dungeons defeated before it opened and after it opened
	 * both count -- the rule of
	 * [#1315](https://github.com/sdubois777/Cataclysm/issues/1315). This said
	 * nothing read it until then. It is counted from the day the player starts
	 * rather than reconstructed afterwards from a board that no longer holds
	 * what was cleared.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 BasicDungeonsCleared = 0;

	/**
	 * Scout Parties' bonus dungeons cleared in this run (V17): counted in `DungeonsCleared` and never in
	 * `BasicDungeonsCleared`, so the kinds a player has defeated subtract them and a bonus clear never reads as a
	 * Fallen City clear, and never adds a kind (V19). Issue #2741 slice 9. SAVED, RUN RECORD VERSION 15.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 BonusDungeonsCleared = 0;

	/** The bonus dungeon the last clear discovered, or `INDEX_NONE`; what a clear's caller reads to say so. Slice 9. */
	int32 LastBonusDungeonAdded = INDEX_NONE;

	/**
	 * How many quest objectives the player has earned this run.
	 *
	 * ONE CLEARED QUEST DUNGEON IS ONE OBJECTIVE, which the project owner ruled
	 * on 2026-09-06, verbatim "Yes -- one dungeon, one objective".
	 * `docs/Cataclysm_GDD_v2.md` section XI states it: the seals, seeds,
	 * essences, cores and rituals the eight Cataclysms name are flavour for one
	 * mechanic. A port of `Simulation.objectives`.
	 *
	 * **IT IS THE RUN'S TOTAL AND IT IS NOT WHAT THE UNLOCK RULE READS.** That
	 * is `QuestObjectivesByCataclysm` below, and the two are kept apart on
	 * purpose. A total cannot express the owner's rule: a player facing four
	 * Cataclysms who clears eight quest dungeons all belonging to one of them
	 * has eight objectives and has finished at most one Cataclysm, where the
	 * rule asks for two. This is what the empire screen shows and what a
	 * player's sense of progress reads; the map below is what the gate reads.
	 *
	 * IT IS STILL THE SUM OF THE MAP, and the two are raised together in
	 * `ClearDungeon`. A dungeon that names no Cataclysm -- one built by hand in
	 * a test -- raises this and nothing in the map, which is the one case where
	 * they come apart and is why the sum is not simply computed.
	 *
	 * Issue #1324 slice 5, and issue #1357 for the split.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 QuestObjectives = 0;

	/**
	 * Quest objectives earned FOR EACH CATACLYSM, which is what the unlock rule
	 * reads.
	 *
	 * A PORT OF `Simulation.objectives_by_type`. Every active Cataclysm is a key
	 * from the moment `Begin` runs, so one that has never sent a quest dungeon
	 * reads as 0 rather than as absent, and a caller iterating this sees the
	 * whole campaign rather than only the parts of it that have happened.
	 *
	 * SAVED, with `QuestObjectives`, by `FCataclysmSaveGather::ProgressFrom`,
	 * since issue [#1374](https://github.com/sdubois777/Cataclysm/issues/1374).
	 * `FCataclysmSaveApply::RunInto` puts it back; nothing in the game calls it yet (#753).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TMap<ECataclysmType, int32> QuestObjectivesByCataclysm;

	/**
	 * How many times a dungeon's timer ran out and the empire actually paid.
	 *
	 * WHAT `FCataclysmDayReport::Resolved` CANNOT ANSWER, which is why this
	 * exists. That list is every timer that ran out, and not every timer
	 * running out costs a city anything: a Fallen City stands on a city whose
	 * damage is already done, and the Cataclysm boss dungeon on none, with a
	 * timer that never runs out. A caller counting how often the
	 * empire was hurt had no number to read and the report's own comment said
	 * so.
	 *
	 * ORDINARY DUNGEONS ONLY. A Quest dungeon's timer has hit its host since
	 * 2026-10-13, and that hit is counted in `QuestHits` below and not here.
	 *
	 * **IT IS DELIBERATELY NOT A PORT OF `Simulation.resolved` AS THAT STOOD,
	 * AND THE MODEL HAS SINCE BEEN CORRECTED TO MATCH.** The model used to
	 * raise its tally before asking whether the dungeon detonates, so a Fallen
	 * City dungeon's timer running out counted there and not here --
	 * `RunResult.dungeons_resolved` is documented in the model as "times a
	 * dungeon detonated undefeated", which stopped being true of it when slice
	 * 2 gave the model a kind that does not detonate. Copying that arithmetic
	 * would have carried the defect across rather than the meaning, so this
	 * counted the bite;
	 * [#1373](https://github.com/sdubois777/Cataclysm/issues/1373) then moved
	 * the model's line below its own guard and **the two are now one number**.
	 * `docs/DECISIONS.md` records both halves, and
	 * `test_both_halves_count_a_detonation_where_the_city_pays` in
	 * `tools/tests/test_surge_port.py` fails if either drifts back.
	 *
	 * A CITY THAT HAS ALREADY FALLEN IS NOT A BITE EITHER. `ResolveDungeon`
	 * returns before touching anything when its host is gone, and this is raised
	 * where the damage is dealt rather than at the top of that function, so the
	 * two cannot part company.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 DungeonsDetonated = 0;

	/**
	 * How many times a Quest dungeon's timer ran out and hit its host city.
	 *
	 * A PORT OF `Simulation.quest_hits`, AND COUNTED APART FROM
	 * `DungeonsDetonated` AS THE MODEL COUNTS IT APART FROM `resolved`. Raised
	 * where the hit lands in `ResolveDungeon`, so a Quest timer that ran out on
	 * a city already fallen is not counted. Since 2026-10-13.
	 *
	 * SAVED, like the tallies above it, since issue
	 * [#1374](https://github.com/sdubois777/Cataclysm/issues/1374).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 QuestHits = 0;

	/**
	 * The day of the last hit the empire screen has a line for, or 0 when
	 * there has been none this run.
	 *
	 * TWO KINDS OF HIT SET IT: an ordinary dungeon that hit its city and left,
	 * and a Quest dungeon's timer hitting its host. An ordinary dungeon whose
	 * hit felled its city does not: the screen already shows a city lost.
	 * `UCataclysmEmpireMapLayout::LastHitLine` turns the three fields into the
	 * line, and turns `LastMoveDay` and the two beside it into a line about a
	 * fall's move instead when that is as recent. ALL SIX ARE SAVED since issue
	 * #1374, and `FCataclysmSaveApply::RunInto` puts them back, so a restored run
	 * shows its line; nothing in the game calls it yet (#753).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 LastHitDay = 0;

	/** The city that hit landed on. `INDEX_NONE` when there has been none. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 LastHitCityId = INDEX_NONE;

	/** Whether that hit was a Quest dungeon's timer. False: an ordinary
	 *  dungeon that hit and left. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bLastHitWasAQuestTimer = false;

	/**
	 * The day a city's fall last moved a Quest dungeon, or 0 when none has
	 * this run. Since 2026-10-21.
	 *
	 * FOR THE EMPIRE SCREEN'S ONE LINE, like `LastHitDay`, and set by
	 * `CityFell` where the move is made. A move made by a Quest dungeon's own
	 * timer does not set it: that one is in the day's report and the console's
	 * account, and the screen's line is for the move a player would otherwise
	 * not see coming, a dungeon leaving a city that has just been lost.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 LastMoveDay = 0;

	/** The city that move left, which is the city that fell. `INDEX_NONE`
	 *  when there has been none. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 LastMoveFromCityId = INDEX_NONE;

	/** The city that move went to. `INDEX_NONE` when there has been none. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 LastMoveToCityId = INDEX_NONE;

	/**
	 * The day of the player's last death in a dungeon of the empire, or 0 when there has been none this run. Issue
	 * #41, ruled by the coordinating session on 2026-11-02.
	 *
	 * KEPT THE WAY THE LAST HIT IS KEPT, and for the same reason: until this nothing on screen said what a death
	 * cost, and `ACataclysmDungeonGameMode::EndTheDungeonForADeath` worked out every figure and only logged it.
	 * `NoteDeath` writes all six fields at once, with what that function computed and nothing else.
	 * `UCataclysmEmpireMapLayout::LastDeathLine` turns them into a line, which the empire screen shows while the
	 * death is the most recent thing it has a line for and the heads-up display shows when the player stands up.
	 *
	 * THE DAY IS THE DAY THE WALK HAD REACHED: the run's day and the days the walk owed, since the run's own day does
	 * not move while the player is inside (2026-10-24).
	 *
	 * SAVED, all five, since run record version 3, because the last hit is saved.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 LastDeathDay = 0;

	/**
	 * What the dungeon the player died in was called when it was died in, from `NameOfDungeon`, or empty when the
	 * death was in a dungeon number with no dungeon behind it.
	 *
	 * A NAME AND NOT A NUMBER, because an ordinary dungeon leaves the map at the death it resolves on, so by the time
	 * the line is read there is nothing left to look its number up in.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	FString LastDeathDungeonName;

	/** The whole days the walk had spent, which ran when the death ended it. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 LastDeathWalkDays = 0;

	/** The days the death itself cost on top of them: `DeathDayCost` when it happened. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 LastDeathDaysCost = 0;

	/**
	 * The cities the death's resolve felled, in the order the resolve reported them: `FCataclysmDayReport::Fallen`
	 * of `ResolveDungeonOnDeath`. Empty when none fell, which is every death in a Dungeon City.
	 *
	 * NOT A CITY THE DAYS AFTERWARDS FELLED. Those are each day's own report's, and the last hit's line if a hit
	 * felled nothing; the ruling counts the cities that fell as a result of the death.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<int32> LastDeathFallenCityIds;

	/**
	 * What the death's resolve took from the dungeon's city, as the line says it: "Outpost (-3,0) lost 45 defence and 30
	 * people", or "Outpost (-3,0) took 2 Void stacks". Empty when it took nothing. Since 2026-12-23.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	FString LastDeathCityTook;

	/**
	 * The day of the player's last clear of a dungeon of the empire, or `INDEX_NONE` when there has been none this run.
	 * Issue #2733 slice 3, ruled by the coordinating session on 2026-11-17 (Q6): the map a walk's end returns to says
	 * what the walk did, as the death's line says what a death cost.
	 *
	 * KEPT AS THE LAST DEATH IS KEPT, by `NoteClear`, with what `ACataclysmDungeonGameMode::ClearEmpireDungeon` worked
	 * out before the clear took the dungeon off the map. THE DAY IS THE DAY THE WALK HAD REACHED: the run's day and the
	 * days the walk owed. `INDEX_NONE` AND NOT 0 FOR "NONE", because a walk made shorter than its floors can clear on
	 * day 0, and a day of 0 must not read as no clear. `UCataclysmEmpireMapLayout::LastClearLine` turns the three into
	 * a line. SAVED, all three, since run record version 6.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 LastClearDay = INDEX_NONE;

	/** What the dungeon cleared was called, from `NameOfDungeon`, read before the clear took it off the map. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	FString LastClearDungeonName;

	/** The whole days the walk had spent, which ran when the clear ended it. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 LastClearWalkDays = 0;

	/**
	 * The Cataclysm whose boss the last clear took the strength of one ordinary dungeon off, now or from the next one
	 * (`ContributionsOwedToQuests`), or `None` after any clear but a Quest dungeon's. Set by `ClearDungeon` and not by `NoteClear`. For `UCataclysmEmpireMapLayout::LastClearLine`. SAVED, because the return
	 * to the map is a load; no version was raised, and a file without it loads as `None`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	ECataclysmType LastClearWeakenedTheBossOf = ECataclysmType::None;

	/**
	 * Of `UCataclysmSurgeScheduler::SurgesFired`, how many fired because the
	 * board was empty rather than because the clock or a city's fall sent them.
	 *
	 * A PORT OF `RunResult.surges_from_empty_board`. Under this rule the number
	 * of surges in a run is no longer set by the clock alone, and this is how a
	 * caller tells an early wave from a scheduled one. Issue #1414.
	 *
	 * SAVED, like the four tallies above it, since issue
	 * [#1374](https://github.com/sdubois777/Cataclysm/issues/1374).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 SurgesFromEmptyBoard = 0;

	/**
	 * The whole days the walk under way has spent and the empire has not yet run. Read it through `DaysOwed`.
	 *
	 * NOTHING RESOLVES WHILE THE PLAYER IS INSIDE A DUNGEON, by the owner's decision of 2026-10-24, verbatim: "all
	 * of the resolutions and day/timer updates happen once a player leaves a dungeon". A floor still costs its
	 * days, one a floor to begin with; `SpendFloorTime` adds them here rather than running them, and
	 * `SettleDaysOwed` runs them in order when the player leaves. The part of a day stays on
	 * `UCataclysmDayClock::PartialDay`, as before; only whole days are owed.
	 *
	 * SAVED with the run's clock, `UCataclysmRunSave::DaysOwed`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 OwedDays = 0;

	/**
	 * Starts a run: an intact empire, a clock at day 0, and a surge due
	 * immediately.
	 *
	 * DUE, NOT FIRED. `FireOpeningSurge` fires it on day 0, and the game calls
	 * that for every run it begins; a run begun here and nothing else has its
	 * opening wave on day 1, from `AdvanceDay`, as the model does. Issue #2733.
	 *
	 * A SECOND CALL IS A FRESH RUN rather than a continuation, so a caller that
	 * wants to keep a run has to keep this object.
	 *
	 * A RUN THAT NAMES NO CHARACTER DRAWS ITS CATACLYSMS FROM ITS OWN SEED: this is
	 * `BeginForCharacter` with the run's seed as the order seed, which is what
	 * every run did before issue #1324 slice 6a. A console command and a test name
	 * no character; a character's run goes through `BeginForCharacter`.
	 *
	 * @param InSeed         what to seed the run's chance with. The same seed
	 *                       gives the same run, AND the same set of Cataclysms:
	 *                       see `ActiveCataclysms`.
	 * @param Mode           how surges escalate. An open tuning question; see
	 *                       `ECataclysmSurgeMode`.
	 * @param LethalityRung  0 Standard, 1 Hardcore, 2 Heretic.
	 * @param InDifficultyTier which tier this run is played at, 1 to 8. It
	 *                       decides HOW MANY CATACLYSMS ARE ACTIVE and, since
	 *                       issue #41's modifier slice, HOW MANY MODIFIERS a
	 *                       dungeon carries. It is kept, in `DifficultyTier`,
	 *                       because the second of those is asked long after this
	 *                       returns. It is passed in rather than read off the
	 *                       game mode because `ACataclysmGameMode` is in the
	 *                       `Cataclysm` module and this one must not depend on
	 *                       it; the caller that has both is the one that joins
	 *                       them.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Empire")
	void Begin(int32 InSeed = 0,
			   ECataclysmSurgeMode Mode = ECataclysmSurgeMode::Static,
			   int32 LethalityRung = 0,
			   int32 InDifficultyTier = 1);

	/**
	 * Starts a character's run: as `Begin`, except that WHICH CATACLYSMS IT FACES
	 * COMES FROM THE CHARACTER and not from the run's seed. Issue #1324 slice 6a.
	 *
	 * `docs/Cataclysm_GDD_v2.md`, section II, Ending a Run: "The same tier means
	 * the same Cataclysms, by name and not only by count." and "Only defeating the
	 * boss dungeon adds a Cataclysm to the next run." So the list is the first
	 * `UCataclysmRoster::ActiveCountFor(InDifficultyTier)` of
	 * `UCataclysmRoster::OrderFor(InCataclysmOrderSeed)`: two runs of one
	 * character at one tier face the same list in the same order, and a run one
	 * tier higher faces that list with one more at its end -- whatever each run's
	 * own seed is. Ruled by the coordinating session on 2026-11-02 from that
	 * sentence.
	 *
	 * THAT HOLDS WHILE THE BUILT LIST DOES NOT CHANGE: `OrderFor` reads it each time
	 * (`UCataclysmRoster::Built`). So the run after a win and the run after a loss
	 * do not draw here: they keep the Cataclysms the character already faced, and
	 * begin through `BeginForCharacterFacing`. Ruled 2026-12-05.
	 *
	 * THE TWO SEEDS ARE SEPARATE ON PURPOSE. `InSeed` is the run's chance -- its
	 * waves, its depths, its cities lost -- and a replay is a new run, so it is
	 * drawn afresh. `InCataclysmOrderSeed` is the character's and never changes:
	 * the character record keeps it (`UCataclysmCharacterSave::CataclysmOrderSeed`).
	 *
	 * @param InCataclysmOrderSeed the character's Cataclysm order seed.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Empire")
	void BeginForCharacter(int32 InSeed, int32 InCataclysmOrderSeed,
						   ECataclysmSurgeMode Mode = ECataclysmSurgeMode::Static,
						   int32 LethalityRung = 0,
						   int32 InDifficultyTier = 1);

	/**
	 * As `BeginForCharacter`, facing `InFacing` in its order rather than the character's draw at the tier: the run
	 * after a win (`UCataclysmRoster::ActiveAfterAWin`) and the run after a loss (the lost run's list), which keep the
	 * Cataclysms the character already faced whatever the built list says by then. Ruled 2026-12-05. AN EMPTY
	 * `InFacing` DRAWS as `BeginForCharacter` does, which is how `BeginForCharacter` calls it. Not a `UFUNCTION`:
	 * `UCataclysmGameInstance` is its one caller outside this class.
	 */
	void BeginForCharacterFacing(int32 InSeed, int32 InCataclysmOrderSeed, const TArray<ECataclysmType>& InFacing,
								 ECataclysmSurgeMode Mode, int32 LethalityRung, int32 InDifficultyTier);

	/**
	 * Fires the run's first surge on day 0, before any day has passed, and
	 * answers what landed. Issue #2733.
	 *
	 * THE DESIGN: "A Surge is triggered at run start" and "The first Surge, at
	 * run start, brings 12 dungeons" (`docs/Cataclysm_GDD_v2.md`, the Surge
	 * section). Without this a new run's empire map is empty until the first day
	 * passes, because `AdvanceDay` asks `IsDue` of the day that is ABOUT TO BEGIN,
	 * day 1. The coordinating session ruled on 2026-11-17, under the owner's
	 * delegation, that the game follows the design here.
	 *
	 * THE MODEL DOES NOT, YET. `Simulation._empire_day` moves the day on before it
	 * asks `self.day >= self.next_surge_day`, so its opening wave lands on day 1,
	 * as `Begin` followed by `AdvanceDay` does here. `Begin` and
	 * `BeginForCharacter` are left that way on purpose: they are also how
	 * `FCataclysmSaveApply::RunInto` builds the objects of a run it restores, and
	 * a wave fired there would be rolled on every load and written over. The
	 * game's one door into a new run, `UCataclysmGameInstance::BeginACharactersEmpireRun`,
	 * calls this straight after `BeginForCharacter`.
	 *
	 * IT FIRES AT MOST ONCE A RUN AND ONLY ON DAY 0: only while the clock is on
	 * day 0, no surge has fired (`SurgesFired` is 0) and one is due. Asked again,
	 * asked of a run restored from a save, or asked after a day has passed, it
	 * does nothing and answers a report with `bSurged` false. So the surge cannot
	 * fire twice, and a run whose opening wave already landed on day 1 is left as
	 * it is.
	 *
	 * THE WAVE IS THE ONE DAY 1 WOULD HAVE BROUGHT. It goes through `FireSurge`
	 * with the same streams in the same order, so the same seed lands the same
	 * dungeons on the same cities with the same modifiers; only `SpawnedDay` is
	 * 0 rather than 1. The clock does not move, so every timer starts full and
	 * loses its first day on day 1 -- which resolves each dungeon on the same day
	 * as before, because a wave that lands during `AdvanceDay` loses a day as it
	 * lands. The next surge is due `IntervalDays` after day 0 rather than day 1.
	 *
	 * @return the day-0 report: `Day` 0, and `Spawned` and `bSurged` as the wave
	 *         left them, or empty when nothing fired.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Empire")
	FCataclysmDayReport FireOpeningSurge();

	/** Which day the run is on. Counted from 0, before any day has passed. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	int32 Day() const;

	/** Whether the Cataclysm can reach the Pillar. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	bool IsLost() const;

	// ----------------------------------------------------------------------
	// The Cataclysm dungeon's unlock -- issue #1357
	// ----------------------------------------------------------------------

	/**
	 * How many quest objectives this Cataclysm has earned so far.
	 *
	 * ZERO FOR ONE THAT IS NOT ACTIVE, and zero for `None`. Reading a Cataclysm
	 * the run does not face is a caller's mistake and the honest answer is that
	 * the player has done nothing towards it.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	int32 QuestObjectivesFor(ECataclysmType Cataclysm) const;

	/**
	 * How many Cursed Abominations the player has killed in this run: Death's cleared Quest dungeons, since each is a lair
	 * and none is cleared while its Abomination lives. NO COUNT OF ITS OWN: it is `QuestObjectivesFor` Death, which is
	 * saved. `OpenTheBossForPractice` raises that count too, so after a practice boss the lairs answer as if five were dead.
	 */
	int32 AbominationsKilled() const { return QuestObjectivesFor(ECataclysmType::Death); }

	/**
	 * What the health, damage and gear drops of the Cursed Abomination of the lair `DungeonId` are multiplied by NOW: a
	 * lair that stands already grows with every kill. 1 for a dungeon that is no lair or is not there.
	 */
	float AbominationMultiplierFor(int32 DungeonId) const;

	/**
	 * How many quest objectives finish this Cataclysm in this run: its design count shrunk by the number of
	 * Cataclysms the run faces. `UCataclysmRoster::QuestObjectivesNeededFor` with `ActiveCataclysms.Num()`.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	int32 QuestObjectivesToFinish(ECataclysmType Cataclysm) const;

	/**
	 * Whether this Cataclysm's own objective count has been met.
	 *
	 * THE COUNTS DIFFER: Death asks for 5 quest dungeons and Demonic for 10. See
	 * `UCataclysmRoster::QuestObjectivesFor`. A run facing more than one asks for fewer of each, see
	 * `QuestObjectivesToFinish`.
	 *
	 * FALSE FOR A CATACLYSM THE RUN DOES NOT FACE. `None` asks for 0, which
	 * would otherwise read as complete the moment the run began; the active list
	 * is what this is asked about and `None` is never in it, but a caller can
	 * ask anything, so this refuses rather than relying on that.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	bool IsCataclysmComplete(ECataclysmType Cataclysm) const;

	/** How many of the active Cataclysms have had their own count met. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	int32 CataclysmsComplete() const;

	/**
	 * How many have to be, for the run to be won: EVERY ONE FACED, since 2026-12-09. Each finished Cataclysm opens its
	 * own boss, and the run is won when the last boss dies (the project owner's ruling of 2026-12-06). It was half,
	 * rounded up, under the ruling of 2026-09-06 that this replaced.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	int32 CataclysmDungeonRequirement() const;

	/**
	 * Whether the player has earned the right to face the Cataclysm: since 2026-12-09, whether any faced Cataclysm's
	 * count is met, which is when the first boss opens. Each Cataclysm then opens its own boss when its own count is
	 * met (`OpenCataclysmDungeonIfEarned`).
	 *
	 * **IT ANSWERS AND `OpenCataclysmDungeonIfEarned` ACTS.** The quest clear
	 * that makes this true opens the Cataclysm boss dungeon, since issue
	 * [#1324](https://github.com/sdubois777/Cataclysm/issues/1324) slice 6b
	 * (2026-11-02). **This said nothing created that dungeon and that two
	 * blockers were left -- the enemy capital did not exist, and neither did
	 * the loss condition.** The project owner answered both on 2026-09-06: the
	 * enemy capital "is just the boss dungeon becoming enterable", and "Losing
	 * the Pillar ends the run". What issue #1357 removed was the third: the
	 * module could not tell which Cataclysm a quest dungeon belonged to, so
	 * the requirement could not be checked at all.
	 *
	 * IT CAN GO FROM TRUE BACK TO FALSE ONLY IF THE ACTIVE COUNT RISES, and it
	 * cannot: `ActiveCataclysms` is set once, by `Begin`, from a difficulty tier
	 * a run is played at from beginning to end. The owner's ruling did not say
	 * whether an unlocked Cataclysm dungeon should re-lock if a ninth Cataclysm
	 * could arrive mid-run, and it does not have to, because it cannot.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	bool IsCataclysmDungeonUnlocked() const;

	/**
	 * Opens `Cataclysm`'s boss dungeon now, for a practice fight (`UCataclysmGameInstance::BeginAPracticeRun`): its
	 * objective count is met, and the opening every boss comes through does the rest, so the dungeon has the arena, the
	 * depth and the modifiers a campaign's would.
	 *
	 * @return the dungeon's number, or INDEX_NONE when the run does not face `Cataclysm` or its boss has died
	 */
	int32 OpenTheBossForPractice(ECataclysmType Cataclysm);

	// ----------------------------------------------------------------------
	// The Cataclysm boss dungeon, once earned -- issue #1324 slice 6b
	// ----------------------------------------------------------------------

	/**
	 * Whether this run has opened its Cataclysm boss dungeon.
	 *
	 * ONCE A RUN, AND IT STAYS TRUE after the dungeon leaves the board, which is
	 * what stops a later quest clear opening a second one. `Begin` clears it.
	 * The model's equivalent is `Simulation.cataclysm` not being None.
	 *
	 * SAVED, with the two below, since run record version 4.
	 */
	//
	// SINCE 2026-12-09 IT SAYS THE RUN'S FIRST BOSS HAS OPENED; each Cataclysm opens its own, and `HasHadItsBoss`
	// answers for one. It and `CataclysmDungeonOpenedDay` stay saved for every file written before.
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bCataclysmDungeonOpened = false;

	/**
	 * The day it opened: the run's day when the quest clear that met the
	 * requirement was credited, `Day()`, which does not include the days the
	 * walk that cleared it still owes (they run after the clear, by the owner's
	 * decision of 2026-10-24). 0 until it opens. It is also the dungeon's
	 * `SpawnedDay`, and the model's `spawned_day` is the same day.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 CataclysmDungeonOpenedDay = 0;

	/**
	 * SINCE 2026-12-09 THE FIRST BOSS'S DEPTH, 125, the floors its arena is paid as; 0 until one opens. The model's
	 * per-Cataclysm opener sets `cataclysm_base_floors` the same. Until then it was what follows.
	 *
	 * The floors it rolled when it opened, 100 to 150, before any ordinary
	 * dungeon's floor was added; 0 until it opens.
	 *
	 * KEPT AND NOT THE DEPTH, so the depth is worked out from the count rather
	 * than added to: see `CataclysmDungeonFloorsNow`. The model's field is
	 * `Simulation.cataclysm_base_floors`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 CataclysmDungeonBaseFloors = 0;

	/**
	 * Every ordinary dungeon defeated this run, with its sender and sub-type, in the order defeated: one entry each time
	 * `BasicDungeonsCleared` rises, before the boss opens and after, LESS THOSE QUEST DUNGEONS TOOK OFF AGAIN: since
	 * 2026-12-23 every Quest dungeon defeated removes the newest one its own Cataclysm sent, or the next. Issue #3037, slice S2; the model's
	 * `Simulation.contributions`.
	 *
	 * ON THE RUN AND NOT ON THE BOSS DUNGEON, because most of them are earned before it exists. A Scout Parties bonus
	 * dungeon, a Quest dungeon and a Fallen City add none, exactly as they add no floor.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TArray<FCataclysmContribution> CataclysmContributions;

	/**
	 * How many contributions this run's Quest dungeons have taken off `CataclysmContributions`, for all Cataclysms
	 * together. KEPT FOR THE LOAD, which gives an old file one contribution for each ordinary dungeon defeated that it
	 * does not name (`FCataclysmSaveApply::RunInto`) and would otherwise give back every one taken.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 ContributionsTakenByQuests = 0;

	/**
	 * For each Cataclysm, how many of its next ordinary dungeons will not strengthen its boss: one for every Quest dungeon
	 * cleared while it held no contribution of its own. `ClearDungeon` counts it down, so the order of clearing does not
	 * matter. ABOVE NOUGHT ONLY WHILE THAT CATACLYSM HOLDS NONE. SAVED; no version was raised, and a file without it
	 * loads as empty. Not `QuestObjectivesByCataclysm`, which `FinishTheCataclysm` also writes.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TMap<ECataclysmType, int32> ContributionsOwedToQuests;

	/**
	 * What the arena of `Arena` holds out of `Contributions`, in a boss dungeon whose arenas are `Arenas`. Issue #3037,
	 * slice S4. A PORT OF `Simulation.arena_contributions` in `sim/cataclysm_sim/engine.py`, by sub-type:
	 * - a contribution whose sender has an arena joins that arena whole;
	 * - one with no sender, or whose sender has no arena, is spread evenly over every arena, a share of one over the
	 *   arena count to each (the coordinating session's judgement of 2026-12-04);
	 * - with no arenas at all, a boss dungeon built by hand, there is one arena and it holds everything, as the model's
	 *   `order = list(self.active_types) or [""]` does.
	 * An `Arena` that is not one of `Arenas` holds only the shares.
	 */
	static FCataclysmArenaContributions ContributionsToTheArenaOf(
		ECataclysmType Arena, const TArray<ECataclysmType>& Arenas, const TArray<FCataclysmContribution>& Contributions);

	// ----------------------------------------------------------------------
	// Winning the run -- issue #1324 slice 6e
	// ----------------------------------------------------------------------

	/**
	 * Whether the player has won this run: a dungeon of the Cataclysm kind was cleared through `ClearDungeon`, the
	 * one way every dungeon is cleared. Issue #1324 slice 6e, ruled by the coordinating session on 2026-11-02.
	 *
	 * `docs/Cataclysm_GDD_v2.md`, Game Start: "The run ends when the player defeats the Cataclysm boss dungeon or
	 * loses the capital." A port of `Simulation.won`, which `_finish_current` sets on the same clear and for every
	 * dungeon of the kind, so a Last Stand cleared (issue #43) will win here as it does there.
	 *
	 * WHAT A WIN DOES TO THE CHARACTER IS NOT THIS MODULE'S. The first-kill passive points, the tier raised and the
	 * next run begun belong to the character, which this module may not reach:
	 * `UCataclysmGameInstance::BeginTheRunAfterAWin` reads this flag and does them, called by
	 * `ACataclysmDungeonGameMode::ClearEmpireDungeon` after the walk is left. This module does the one part that is
	 * the run's: the walk's owed days are dropped, not run (`ClearDungeon`).
	 *
	 * NOT SAVED, a judgement of the session that built it: in play the won run is replaced by the next one before
	 * anything is written, so no record of a won run is ever written. `Begin` clears it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bWon = false;

	/**
	 * The day the run was won: the day the walk that won it had reached, the run's day and the days that walk owed,
	 * counted the way `LastDeathDay` counts a death's day. 0 until it is won. Not saved, with `bWon`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 WonDay = 0;

	/**
	 * The run before this one, when it was won: the day it was won, the tier it was played at, the Cataclysm whose
	 * boss the win was paid for, and the passive points that paid -- 10, or 0 when the character had defeated that
	 * boss before. All four are 0 or `None` when the run before this one was not won, or there was none: `Begin`
	 * clears them and only `NoteLastRunWon` sets them.
	 *
	 * WHY THE NEW RUN CARRIES THEM. The coordinating session ruled on 2026-11-02 (R7) that the next run begins at once,
	 * one tier higher, "with a win line", and the won run is gone by then. `UCataclysmEmpireMapLayout::LastRunWonLine`
	 * turns them into that line on the new run's map.
	 *
	 * SAVED, all four, since run record version 5, so a player who quits after the win still reads the line.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 LastRunWonDay = 0;

	/** The tier the won run was played at, 1 to 8; 0 when the run before this one was not won. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 LastRunWonTier = 0;

	/** The Cataclysm whose boss the win was paid for: the character's draw at that tier. `None` when not won. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	ECataclysmType LastRunWonCataclysm = ECataclysmType::None;

	/** The passive points the win paid: 10 for that boss's first defeat, 0 for a boss defeated before. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 LastRunWonPassivePoints = 0;

	/**
	 * Keeps the four figures above, all at once, replacing whatever they held. `UCataclysmGameInstance::
	 * BeginTheRunAfterAWin` is the caller, on the run it has just begun, with what it worked out; nothing here works
	 * any of them out again. Issue #1324 slice 6e.
	 */
	void NoteLastRunWon(int32 Day, int32 Tier, ECataclysmType Cataclysm, int32 PassivePoints);

	/**
	 * Whether the run was lost: the player died in an arena of the Cataclysm boss dungeon (issue #3034, slice S5 of
	 * `docs/Proposal_Cataclysm_Boss_Room.md`), or was killed by their corrupted double in any dungeon (issue #2693). Set
	 * only by `LoseTheRun`.
	 *
	 * NOT SAVED, as `bWon` is not, for its reason: in play the lost run is replaced by the next one before anything is
	 * written (`UCataclysmGameInstance::BeginTheRunAfterALoss`), so no record of a lost run is ever written. `Begin`
	 * clears it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bLost = false;

	/** The day the run was lost, counted as `WonDay` is: the run's day and the days the walk owed. 0 until lost. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 LostDay = 0;

	/**
	 * Ends the run as lost, the empire's half of a death that loses it (`bLost` lists them): marks it lost on the
	 * day the walk had reached, and DROPS THE WALK'S OWED DAYS, as a win does, so `SettleDaysOwed` (which leaving the
	 * dungeon runs next) finds none. The empire is discarded and the next run begins at once, so a day run here would
	 * only let surges and resolves act on an empire nobody will play. Issue #3034, the coordinating session's ruling R6
	 * of 2026-12-04.
	 *
	 * WHAT A LOSS DOES TO THE CHARACTER IS NOT THIS MODULE'S, as a win's is not: `UCataclysmGameInstance::
	 * BeginTheRunAfterALoss` begins the next run at the same tier.
	 */
	void LoseTheRun();

	/**
	 * The run before this one, when it was lost: the day it was lost, the tier it was played at, the arena the player
	 * died in, and how many arenas its Cataclysm dungeon had. All four are 0 when the run before this one was not lost,
	 * or there was none: `Begin` clears them and only `NoteLastRunLost` sets them.
	 *
	 * WHY THE NEW RUN CARRIES THEM: the coordinating session's ruling R1 of 2026-12-04 on issue #3034, the next run's
	 * map says the last run was lost, and the lost run is gone by then. `UCataclysmEmpireMapLayout::LastRunLostLine`
	 * turns them into that line.
	 *
	 * SAVED, all four, in the run record WITH NO VERSION RAISED (the same ruling): a field missing from an older file
	 * keeps its default, 0, which is "the run before was not lost".
	 *
	 * AND, SINCE ISSUE #2693, WHETHER THE PLAYER'S CORRUPTED DOUBLE KILLED THEM AND THE DUNGEON'S NAME, saved the same
	 * way. A loss to the double can come on any floor of any dungeon, so for one in a dungeon with no arenas the name is
	 * set and the arena and the arenas below are the floor and how many floors the dungeon has.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 LastRunLostDay = 0;

	/** The tier the lost run was played at, 1 to 8, which is also this run's; 0 when the run before was not lost. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 LastRunLostTier = 0;

	/** Whether the lost run ended because the player's corrupted double killed them. Issue #2693. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	bool bLastRunLostToTheDouble = false;

	/** The dungeon the player died in, or empty for the Cataclysm dungeon, whose arenas are counted instead. #2693. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	FString LastRunLostDungeon;

	/** The arena the player died in, 1 for the first; 0 when the run before was not lost. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 LastRunLostArena = 0;

	/** How many arenas the lost run's Cataclysm dungeon had; 0 when the run before was not lost. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	int32 LastRunLostArenas = 0;

	/**
	 * Keeps the figures above, all at once, replacing whatever they held. `UCataclysmGameInstance::
	 * BeginTheRunAfterALoss` is the caller, on the run it has just begun. Issue #3034.
	 *
	 * @param bToTheDouble whether the player's corrupted double killed them. Issue #2693.
	 * @param Dungeon the dungeon's name, or empty for the Cataclysm dungeon
	 */
	void NoteLastRunLost(int32 Day, int32 Tier, int32 Arena, int32 Arenas, bool bToTheDouble = false,
						 const FString& Dungeon = FString());

	/**
	 * How deep the Cataclysm boss dungeon is: its rolled floors plus one for
	 * every ordinary dungeon defeated this run, those before it opened and those
	 * after, with no cap. 0 while it has not opened.
	 *
	 * THE DESIGN, `docs/Cataclysm_GDD_v2.md` section VIII, Dungeon Basics:
	 * "Every **ordinary** dungeon defeated adds one floor to the Cataclysm boss
	 * dungeon. Quest dungeons and retaken Dungeon Cities do not", and the
	 * Dungeon Types row, "Grows by one floor for every ordinary dungeon the
	 * player defeats". Before and after it opens and with no cap, ruled by the
	 * coordinating session on 2026-11-02.
	 *
	 * COMPUTED FROM `BasicDungeonsCleared` AND NOT INCREMENTED, a judgement of
	 * the session that built it: one counter is the only record of the growth,
	 * so the depth cannot drift from it -- a restored run that puts the count
	 * and the base back has its depth back, and a clear reaching the count by a
	 * path nobody thought to deepen from still deepens it. The standing
	 * dungeon's `Floors` is set to this whenever the count moves
	 * (`DeepenCataclysmDungeon`), because every reader of a dungeon's depth --
	 * the dungeon game mode, the enemy score, the clock, the save -- reads
	 * `FCataclysmDungeon::Floors` and none should need to know it grows.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	int32 CataclysmDungeonFloorsNow() const;

	/**
	 * The Cataclysm boss dungeon standing on the board, or null: before it
	 * opens, and after it leaves the board.
	 *
	 * BY ITS KIND, because it is the only Cataclysm dungeon the game builds. A
	 * Last Stand is issue #43's and will be the same kind, and this is where the
	 * two will have to be told apart.
	 */
	const FCataclysmDungeon* FindCataclysmDungeon() const;

	/**
	 * One day passes.
	 *
	 * IT KEEPS GOING AFTER THE RUN IS LOST, and that is deliberate rather than
	 * an oversight: losing the path to the Pillar opens the Last Stand rather
	 * than ending the run, and until that exists the honest behaviour is to let
	 * the empire keep crumbling and let the caller decide what to do about it.
	 * `IsLost` and `FCataclysmDayReport::bPillarExposed` are how a caller
	 * notices.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Empire")
	FCataclysmDayReport AdvanceDay();

	/**
	 * Several days pass, one at a time.
	 *
	 * @param Days how many. Zero or fewer passes no time at all.
	 * @return one report per day, oldest first.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Empire")
	TArray<FCataclysmDayReport> AdvanceDays(int32 Days);

	/**
	 * One floor's worth of time passes, which can be no day at all: a floor is a day to begin with, and once the empire tree
	 * has shortened a walk some floors of it cost none (`WalkDaysForFloor`). The game passes whole days.
	 *
	 * IT SPENDS WHOLE DAYS THROUGH `AdvanceDay` AND NOTHING ELSE, so a day that
	 * accumulates out of twenty-five floors fires its surge, repairs its cities
	 * and resolves its dungeons exactly as a day spent in one go would. The part
	 * of a day left over is kept on `UCataclysmDayClock::PartialDay`.
	 *
	 * WHILE THE PLAYER IS INSIDE A DUNGEON IT RUNS NONE OF THEM. Each whole day is added to `OwedDays` instead, and
	 * `SettleDaysOwed` runs them when the player leaves; inside means `UCataclysmDayClock::CurrentDungeonId` names
	 * a dungeon. The owner's decision of 2026-10-24, `docs/DECISIONS.md`.
	 *
	 * @param Days the floor's cost. Zero or less passes no time.
	 * @return one report per whole day that passed, in order. **Usually empty**,
	 *         which is the difference between this and `AdvanceDay`, and
	 *         **always empty while the player is inside a dungeon**.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Empire")
	TArray<FCataclysmDayReport> SpendFloorTime(float Days);

	/** The whole days the walk under way has spent and not yet run; see `OwedDays`. 0 outside a walk. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	int32 DaysOwed() const;

	/**
	 * Runs the days the walk owes, one at a time and in order, and owes none afterwards.
	 *
	 * CALLED WHEN THE PLAYER LEAVES, by `ACataclysmDungeonGameMode::LeaveEmpireDungeon`, which every way out of a
	 * dungeon goes through. That call comes AFTER a clear has been credited, so the clear counts first and the
	 * days run second, as the owner ruled on 2026-10-24: "Clear counts, city still falls". On a death it comes
	 * after the death's resolve and before the death's own days.
	 *
	 * A WIN OWES NONE. Clearing a dungeon of the Cataclysm kind drops the days its walk owed (`ClearDungeon`), so
	 * this runs nothing after a win: the walk's owed days are not run, the coordinating session's ruling R6 of
	 * 2026-11-02 (issue #1324 slice 6e).
	 *
	 * CALLED BEFORE THE CLOCK IS TOLD THE PLAYER HAS LEFT, so the dungeon walked keeps its timer paused through
	 * these days, which were spent inside it. A cleared dungeon is off the clock
	 * already.
	 *
	 * @return one report per day run, oldest first. Empty when nothing was owed.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Empire")
	TArray<FCataclysmDayReport> SettleDaysOwed();

	/**
	 * Whether the player is inside a dungeon of this run: the clock names one.
	 *
	 * `Cataclysm.EmpireAdvance` refuses while this is true, since days passed by hand in the middle of a walk would
	 * resolve what the owner ruled waits for the player to leave.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	bool IsAWalkUnderWay() const;

	/**
	 * The dungeons whose timers run out within the next `Days` days, as the board stands now, and the city each would
	 * hit: what a press that spends days in the capital -- a craft at the forge, the empire upgrade tree's respec --
	 * says before it is made. Issue #2857, the owner's ruling of 2026-11-22. Soonest first, and on one day in the
	 * clock's order, which is the order `UCataclysmDayClock::AdvanceDay` resolves a day's timers in.
	 *
	 * A TIMER RUNS OUT ON THE FIRST DAY THAT TAKES IT TO NOUGHT, with the empire upgrade tree's days on it
	 * (`UCataclysmDayClock::DaysUntilResolveFor`): a day comes off before it is asked, so one at 3 runs out on the third
	 * day passed, and one at nought or below on the next.
	 *
	 * ONLY A TIMER THAT COSTS A CITY SOMETHING: an ordinary dungeon's, which hits the city it stands on and leaves, and a
	 * Quest dungeon's, which hits its host (`ResolveDungeon`). Not a Fallen City's or the Cataclysm's dungeon, which hit
	 * nothing; not a Scout Parties bonus dungeon, which leaves with no consequence (`LetABonusDungeonLeave`); not one on
	 * a city already fallen, which has nothing left to bite; and not the dungeon the player stands in, whose timer does
	 * not move.
	 *
	 * A FORECAST FROM THE TIMERS AND NOTHING ELSE. The days themselves can change what happens: a surge inside them lands
	 * dungeons, a fall takes the ordinary dungeons on its city and moves its Quest dungeons, and a Quest dungeon whose
	 * timer runs out twice in them hits twice. Each dungeon is named once, on the first day its timer runs out.
	 *
	 * @param Days how many days. Zero or fewer forecasts nothing.
	 */
	TArray<FCataclysmTimerForecast> TimersRunningOutWithin(int32 Days) const;

	/**
	 * The same, when the run is first given another tree, which the standing dungeons follow: a respec drops the tree and
	 * then passes its days, and a shallower dungeon's timer is shorter. Nothing is changed when it answers.
	 */
	TArray<FCataclysmTimerForecast> TimersRunningOutUnder(const FCataclysmEmpireTreeBonuses& Bonuses, int32 Days);

	// ----------------------------------------------------------------------
	// The dungeons standing on the map
	// ----------------------------------------------------------------------

	/** One dungeon by its identifier, or null. */
	const FCataclysmDungeon* FindDungeon(int32 DungeonId) const;

	/**
	 * Every dungeon standing on one city.
	 *
	 * THE CATACLYSM BOSS DUNGEON IS ON NO CITY, so it is never among them for a
	 * city's number; asked for `INDEX_NONE`, this answers the dungeons on no
	 * city, which is that one. Since 2026-11-02.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	TArray<int32> DungeonsOn(int32 CityId) const;

	/**
	 * Puts dungeons in the order they resolve, soonest first, and dungeons with
	 * the same days left in the order they arrived on the map.
	 *
	 * THE CITY SCREEN AND THE TWO CITY UPGRADES THAT REMOVE DUNGEONS ALL READ
	 * THIS ONE, so the first dungeon on the screen is the first an upgrade
	 * removes, unless it is of a kind that upgrade leaves alone. Timers are whole
	 * days since 2026-12-21, so ties are common.
	 */
	void SortSoonestFirst(TArray<int32>& DungeonIds) const;

	/**
	 * The Divine Edict this dungeon carries today because an Ascendant left it
	 * on the dungeon's city, or none.
	 *
	 * EVERY DUNGEON ON THAT CITY, STANDING OR ARRIVING, while the 30 days run,
	 * the design's rule since 2026-10-22: what is asked is the city the
	 * dungeon stands on now and the run's day now, so a dungeon that arrives
	 * after the hit carries it and one that moves away stops. The day is
	 * `Day()`, the clock's; `ACataclysmDungeonGameMode::EnterEmpireDungeon`
	 * asks on entry, so a walk carries what its city held the day it began.
	 */
	FName LeftEdictCarriedBy(int32 DungeonId) const;

	/**
	 * The modifiers The Collector's Decree gives this dungeon beyond its count, one with the option chosen and none
	 * without: of the rows a dungeon of its kind and place may draw, never one it carries. The same each time it is
	 * asked. The owner's new passives, 2027-01-01.
	 */
	TArray<FCataclysmDungeonModifier> DecreeModifiersOf(const FCataclysmDungeon& Dungeon) const;

	/** How many dungeons the last clear made wait longer, through Opportunist: what the line at a clear says. */
	int32 LastClearMadeWait = 0;

	/**
	 * The modifiers a walk of this dungeon carries: its own, the Decree's, and
	 * then, beyond its count, the Edict left on its city while it carries one. One already
	 * among its own is not added twice. Ruled 2026-10-22.
	 */
	TArray<FName> ModifiersCarriedBy(int32 DungeonId) const;

	/**
	 * Its modifier score as a walk carries it: its own `ModifierScore`, the
	 * danger of what `DecreeModifiersOf` adds, plus
	 * the left Edict's danger score when `ModifiersCarriedBy` added it. The
	 * danger is read from `ModifierPool`; a run whose pool was never filled
	 * adds nought, as it gives every dungeon nought. Ruled 2026-10-22: the
	 * left Edict adds to the modifier score of every dungeon on its city.
	 */
	float ModifierScoreCarriedBy(int32 DungeonId) const;

	/** How many dungeons are on the map. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	int32 DungeonCount() const { return Dungeons.Num(); }

	/**
	 * The PLAYER cleared a dungeon, and it leaves the map.
	 *
	 * A DUNGEON RUN DOES CALL THIS. `ACataclysmDungeonGameMode::GoDownOneFloor`
	 * reaches the bottom floor of an empire dungeon and calls
	 * `ClearEmpireDungeon`, which calls this. It is also here because the
	 * alternative -- a caller reaching into `Dungeons` and the clock's `Timers`
	 * separately -- is how the two lists come apart.
	 *
	 * IT IS NOT WHAT A CITY FALLING USES. A city that falls absorbs the dungeons
	 * standing on it, and that goes through `RemoveDungeon` below instead. The
	 * two are separate because clearing a dungeon can now restore a city's
	 * defence, and a city that has just fallen must not be healed by the
	 * dungeons that killed it.
	 *
	 * **AND IT IS THE ONLY THING THAT COUNTS PROGRESS**, which is the second
	 * reason that split matters. `DungeonsCleared`, `BasicDungeonsCleared` and
	 * `QuestObjectives` are all raised here and nowhere else, so a dungeon a
	 * falling city swallowed earns the player nothing -- nobody walked it. Issue
	 * #1324 slice 5.
	 *
	 * NOTHING IS COUNTED FOR A DUNGEON THAT WAS NOT THERE. The counters are
	 * raised after the removal succeeds, so clearing the same identifier twice,
	 * or one that never existed, adds nothing.
	 *
	 * **AND SINCE 2026-12-21 A DUNGEON THE VOID SENT TAKES VOID STACKS OFF ITS
	 * CITY**, 1 for an ordinary one and 3 for a Hollow, while the city stands:
	 * the owner's decision. `FCataclysmDungeon::VoidStacksItsClearRemoves` and
	 * `UCataclysmEmpireMap::RemoveVoidStacks`.
	 *
	 * **AND SINCE 2026-12-23 A QUEST DUNGEON TAKES THE STRENGTH OF ONE
	 * ORDINARY DUNGEON OFF ITS CATACLYSM'S BOSS**, the owner's decision:
	 * `ContributionsTakenByQuests`.
	 *
	 * **AND SINCE 2026-11-02 IT IS WHERE THE CATACLYSM BOSS DUNGEON OPENS AND
	 * GROWS.** A Quest clear that meets the requirement opens it
	 * (`OpenCataclysmDungeonIfEarned`, last in the Quest branch), and an
	 * ordinary clear deepens a boss already standing by a floor
	 * (`DeepenCataclysmDungeon`). Issue #1324 slice 6b.
	 *
	 * **AND CLEARING A DUNGEON OF THE CATACLYSM KIND WINS THE RUN**, since slice
	 * 6e (2026-11-03): last, after everything above, as `Simulation._finish_current`
	 * sets `won` last, it sets `bWon` and `WonDay` and drops the days the walk
	 * owed, which a win does not run (the coordinating session's ruling R6).
	 * **This said clearing the boss counted as a dungeon cleared and nothing
	 * else, and that winning by it was slice 6e.** It still counts as a dungeon
	 * cleared, and nothing else here changes for it.
	 *
	 * @return whether it was there to clear.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Empire")
	bool ClearDungeon(int32 DungeonId);

	/**
	 * Turns every Hollow of a run saved before 2026-12-23 (`FCataclysmDungeon::HollowFrom` above nought) into one of
	 * `UCataclysmSurgeScheduler::HollowFloors` floors. Called once, by a load.
	 *
	 * ITS TIMER keeps the days it has left, but no more than a dungeon of four floors is given, and refills to no more
	 * than that. HOW OFTEN IT HAS HIT is the timer's own count and stays, so its next hit is worked out from it.
	 *
	 * THE ONE THE PLAYER WAS INSIDE goes on at the matching floor, `FloorOfAnOldHollow`, which the load asks. The days
	 * the walk owes are not touched.
	 *
	 * @return the identifiers of those it changed.
	 */
	TArray<int32> GiveOldHollowsFourFloors();

	/**
	 * The same for War's Quest dungeons of a run saved before 2027-01-01, which were carved and had any Quest dungeon's
	 * floors: each becomes the siege, on the battlefield, with `UCataclysmSurgeScheduler::SiegeFloors` floors. THEY ARE KNOWN
	 * BY THEIR PLACE: every one made since is on the battlefield. `DropModifiersThatCannotWork` comes after it.
	 */
	TArray<int32> GiveOldSiegesEightFloors();

	/** Whether a dungeon is such a one, as a record wrote it. */
	static bool IsAnOldSiege(const FCataclysmDungeon& Dungeon);

	/** The floor of the siege where a walk saved on floor `FloorWalked` of its old `FloorsItHad` goes on, by the same sum as
	 *  a Hollow's. NEVER THE LAST, which is its commander's: the player has not broken the siege that lies before him. */
	static int32 FloorOfAnOldSiege(int32 FloorWalked, int32 FloorsItHad);

	/**
	 * Gives every dungeon of a run saved before 2027-01-01 (`FCataclysmDungeon::bShortDepth` false) the depth of today: as
	 * far along today's range as it was along the old one, its timer at the share it had left, its walk and its hit those
	 * of a dungeon made now. A Dungeon City has one floor for each dungeon it absorbed, within today's limits, and War's
	 * Siege its eight.
	 *
	 * NOT THE ONE BEING WALKED, which stays what it is until the walk ends. Called by a load, and when a walk ends. A death in
	 * it gives it today's depth first (`ResolveDungeonOnDeath`), so what its city loses is a dungeon of today's hit.
	 *
	 * @return the identifiers of those it changed.
	 */
	TArray<int32> GiveOldDungeonsTodaysDepth();

	/** The floor of four that matches floor `FloorWalked` of an old Hollow's `FloorsItHad`: four times the floors done over
	 *  the floors it had, rounded down, and one more. */
	static int32 FloorOfAnOldHollow(int32 FloorWalked, int32 FloorsItHad);

	// ----------------------------------------------------------------------
	// Empire upgrade points a defeat earns -- issue #52, the first slice
	// ----------------------------------------------------------------------

	/**
	 * The base empire upgrade points each kind of dungeon is worth when defeated, before the population scales them.
	 *
	 * THE SIMULATION'S TUNED VALUES, `TuningConfig.empire_points_per_dungeon` in `sim/cataclysm_sim/config.py`: an
	 * ordinary dungeon 1, a Quest dungeon 3, a Fallen City 5 and the Cataclysm boss dungeon 25. The design leaves them
	 * open -- `docs/Cataclysm_GDD_v2.md`, Empire-Wide Upgrades: "The base points per dungeon type are tuning values and
	 * are not fixed here" -- and the coordinating session ruled on 2026-11-03, under the owner's delegation of unstated
	 * numbers, that the game takes the model's. `tools/tests/test_empire_points_port.py` holds the two copies equal.
	 *
	 * DOUBLES, because the award they make is a fraction and the bank it goes into keeps the fraction.
	 */
	static constexpr double BasicDungeonEmpirePoints = 1.0;
	static constexpr double QuestDungeonEmpirePoints = 3.0;
	static constexpr double FallenCityEmpirePoints = 5.0;
	static constexpr double CataclysmDungeonEmpirePoints = 25.0;

	/** The base points of one kind of dungeon: one of the four constants above. */
	static double EmpirePointsBaseFor(ECataclysmDungeonType Type);

	/**
	 * What defeating a dungeon of this kind is worth with this much of the empire's population living.
	 *
	 * THE OWNER'S RULING OF 2026-09-06, `docs/Cataclysm_GDD_v2.md`, Empire-Wide Upgrades: "points awarded = base points
	 * for the dungeon type x (living population / total maximum population)". Linear, no floor and no cap, every kind
	 * of dungeon, the Cataclysm boss included. A port of `Simulation._finish_current`'s
	 * `base * self.empire.population_frac()`.
	 *
	 * THE DENOMINATOR IS AT LEAST ONE, as `World.population_frac` holds it (`max(1.0, max_population())`), so an empire
	 * with no population at all is worth nothing rather than a division by zero.
	 *
	 * @param LivingPopulation the people in every city still standing, `UCataclysmEmpireMap::TotalPopulation`
	 * @param MaxPopulation    what every city would hold intact, fallen or not, `UCataclysmEmpireMap::TotalMaxPopulation`
	 */
	static double EmpirePointsFor(ECataclysmDungeonType Type, double LivingPopulation, double MaxPopulation);

	/**
	 * The share of the empire's population living now: every standing city's people over what every city, fallen or
	 * not, would hold intact. 0 with no map.
	 *
	 * THE DENOMINATOR COUNTS EVERY CITY, FALLEN OR NOT, so losing a city moves the share down instead of quietly
	 * rebasing it -- the design's words, and `UCataclysmEmpireMap::TotalMaxPopulation`'s.
	 */
	double LivingPopulationShare() const;

	/**
	 * What the last call to `ClearDungeon` awarded in empire upgrade points: 0 when that call cleared nothing, and 0
	 * before any.
	 *
	 * MEASURED AT THE DEFEAT, in `ClearDungeon`, after the dungeon leaves the map and before a Fallen City retaken by
	 * it gives its city back half its people -- the order `Simulation._finish_current` awards in, and the design's:
	 * "The multiplier is measured at the instant each dungeon is defeated". A dungeon that RESOLVES -- hits its city --
	 * never reaches `ClearDungeon`, so it awards nothing and leaves this as it was.
	 *
	 * THE RUN DOES NOT BANK IT. The points belong to the account, across runs, and this module may not reach the save
	 * records; `ACataclysmDungeonGameMode::ClearEmpireDungeon` reads this straight after the clear and banks it into
	 * the account record (`UCataclysmGameInstance::BankEmpirePoints`). SAVED with the run since run record version 6
	 * (issue #2733 slice 3, ruled 2026-11-17): a walk's end returns to the capital by a save and a load, and until then
	 * a loaded run read 0 here, so the screen showed the bank without the last award.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	double LastEmpirePointsAwarded = 0.0;

	// ----------------------------------------------------------------------
	// A death inside a dungeon -- issue #41
	// ----------------------------------------------------------------------

	/**
	 * The player died inside this dungeon: if it is the kind that resolves, it
	 * resolves now, and then it leaves the map as any ordinary dungeon that hit
	 * its city does.
	 *
	 * THE PROJECT OWNER RULED IT ON 2026-09-10, verbatim: "Yes, dying in a
	 * dungeon causes it to resolve, regardless of the remaining time you would
	 * have had. The logic is, the forces arrayed against you in that dungeon are
	 * inspired from your death and surge forth, attacking this city while you're
	 * busy reviving." `docs/Cataclysm_GDD_v2.md`, Dungeon Basics, states it.
	 *
	 * **THE ONE PLACE A DEATH RESOLVES A DUNGEON**, and public for that reason.
	 * `ACataclysmDungeonGameMode::EndTheDungeonForADeath` is the caller: this
	 * module must not depend on the `Cataclysm` module, so the call comes from
	 * the game mode into here. The owner has also decided that an ordinary
	 * dungeon is removed after it hits its city -- on 2026-10-08, verbatim
	 * "Ordinary dungeons will do their city/population damage, and then
	 * despawn." THAT IS BUILT IN `ResolveDungeon` SINCE 2026-10-13, which both
	 * resolve paths reach, this one and the timer's.
	 *
	 * WHAT IT DOES FOR AN ORDINARY DUNGEON:
	 *
	 *   1. Its consequence lands on its city through `ResolveDungeon`, the same
	 *      function a timer running out reaches, so the points, the count in
	 *      `DungeonsDetonated`, and a city falling are all exactly what they are
	 *      there.
	 *   2. It leaves the map and the clock, inside `ResolveDungeon`. So the
	 *      days a death costs find no timer of its to run out.
	 *   3. ONLY WHEN ITS CITY HAD ALREADY FALLEN, nothing is taken, it stays,
	 *      and its timer is set back to full with its count of resolves raised
	 *      by one, which is what `UCataclysmDayClock::AdvanceDay` does to a
	 *      timer that ran out. Without that the days a death costs would be
	 *      counted against whatever the timer had left.
	 *
	 * IT DOES NOT STAY ON THE MAP, except in case 3.
	 *
	 * A QUEST DUNGEON TOO, since 2026-12-23: the owner, "also, dying causes the
	 * dungeon to resolve. You don't get progress points if you die". Exactly
	 * its timer running out: its count of resolves goes up by one, its timer is
	 * full again, its city is hit (a Hollow adds its Void stacks), and it may
	 * move. `Resolved` names it, as a day's report names a Quest timer. Until
	 * then, by a judgement of 2026-10-09, a death touched none.
	 *
	 * WHAT IT DOES FOR EVERY OTHER KIND: NOTHING. A Dungeon City and the
	 * Cataclysm's own dungeon have no timer that resolves them.
	 *
	 * NO DAY PASSES. The days a death costs are charged by the caller, after it
	 * has left the dungeon, through `AdvanceDays` and `DeathDayCost` below.
	 *
	 * THE CLOCK NO LONGER HOLDS THE PLAYER INSIDE WHEN THIS RETURNS, for an
	 * ordinary dungeon on a standing city. The dungeon is removed, by leaving
	 * or by its city's fall absorbing it, and `RemoveDungeon` clears the
	 * clock's record of which dungeon is being stood in. The caller still
	 * leaves the dungeon itself; for every other case that call is the one
	 * that tells the clock.
	 *
	 * @return what happened, in the shape a day's report has. `Day` is the
	 *         clock's day, which did not move. `Resolved` holds this dungeon when
	 *         it resolved and is empty otherwise. `Fallen`, `Absorbed` and
	 *         `Spawned` are filled when the resolve felled the city, and
	 *         `bSurged` is true when that fall also fired its surge. Empty
	 *         when the run has not begun or no dungeon has that number.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Empire")
	FCataclysmDayReport ResolveDungeonOnDeath(int32 DungeonId);

	/**
	 * A death in a Rift brings an ordinary surge at once: the owner, 2026-11-24, issue #51, "Every death, no gap
	 * (Recommended)", matching their ruling of the same day that every city's fall brings its own surge. Issue #51
	 * slice B2.
	 *
	 * FIRES WHATEVER THE GAP SINCE THE LAST SURGE, on the clock's day, through the same wave a scheduled surge rolls,
	 * so it moves the next scheduled surge on and advances the escalation. The caller decides it was a Rift:
	 * `ACataclysmDungeonGameMode::EndTheDungeonForADeath` asks `FCataclysmDungeon::IsARift` of the dungeon the player
	 * died in before its resolve, and calls this after the walk's days have run and before the death's own days, which
	 * is the day of the death. A judgement of slice B2; the ruling says "at once". The model:
	 * `Simulation._surge_for_a_rift_death`.
	 *
	 * @return the surge's report: `bSurged`, `Surges` 1, `bSurgedForARiftDeath`, what it landed. Empty when the run
	 *         has not begun.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Empire")
	FCataclysmDayReport SurgeForADeathInARift();

	/**
	 * Days until the Rift `DungeonId` next sends its dungeon, 1 to `UCataclysmSurgeScheduler::RiftSendEveryDays`,
	 * counted from its `SpawnedDay`; 0 when that dungeon is not a Rift on the map. What the capital map shows beside
	 * each Rift (issue #51 slice B2, "the map shows each Rift and its next spawn day").
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	int32 DaysUntilRiftSends(int32 DungeonId) const;

	/** How many Rifts stand on this city: the capital map marks a city holding one. Issue #51 slice B2. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	int32 RiftsOn(int32 CityId) const;

	/**
	 * How many days a death costs in this run: 5 Standard, 10 Hardcore, 15
	 * Heretic.
	 *
	 * `UCataclysmDayClock::DeathDayCostFor` OF THE RUNG `Begin` WAS GIVEN, which
	 * is kept on `UCataclysmSurgeScheduler::LethalityRung`. A run that has not
	 * begun answers Standard's 5, for the reason that function gives for a rung
	 * nobody chose.
	 *
	 * IT ANSWERS AND DOES NOT CHARGE. `AdvanceDays` is what spends them.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	int32 DeathDayCost() const;

	/**
	 * What to call a dungeon standing on the map when a person reads it: "the Hollow dungeon on Outpost (-3,0)",
	 * "the dungeon on Bulwark (1,2)", "the Horde Quest dungeon on ...". Empty when no dungeon has that number.
	 *
	 * A DUNGEON HAS NO NAME OF ITS OWN IN THIS BUILD -- `ACataclysmDungeonGameMode::DungeonName` is a placeholder
	 * that reads "Dungeon" -- so it is named the way the empire screen and `Describe` tell one dungeon from another:
	 * its sub-type, its kind, and the city it stands on. The words are `UCataclysmSurgeScheduler::SubTypeName` and
	 * `KindName`, which answer nothing for `None` and `Basic`, and the city's own name. A judgement of the session
	 * that built the death's line, 2026-11-02.
	 */
	FString NameOfDungeon(int32 DungeonId) const;

	/**
	 * Keeps what a death cost, for the line that says so: the five `LastDeath` fields, all of them, replacing the last
	 * death's. Issue #41, 2026-11-02. `ACataclysmDungeonGameMode::EndTheDungeonForADeath` is the caller, with the
	 * figures it has just computed; nothing here works any of them out again.
	 */
	/**
	 * Keeps what the days of the walk just ended did, for the map's summary of them: `LastDaysAway`, replacing the last
	 * walk's, totalled from the days' own reports. Issue #2733 slice 3 (Q6). `ACataclysmDungeonGameMode` is the caller,
	 * at a clear and at a death that ended a walk, with the reports those days produced.
	 *
	 * @param FromDay        the run's day when the player left for the walk
	 * @param ToDay          the run's day once every day the walk, and a death, cost has run
	 * @param Reports        every report those days produced, the walk's and, on a death, the resolve's and its own days'
	 * @param bEndedInAClear whether the walk ended in a clear
	 */
	void NoteDaysAway(int32 FromDay, int32 ToDay, const TArray<FCataclysmDayReport>& Reports, bool bEndedInAClear);

	/**
	 * What the days of the last walk did, while the player was away. Issue #2733 slice 3 (Q6). See
	 * `FCataclysmDaysAway`. SAVED since run record version 6.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	FCataclysmDaysAway LastDaysAway;

	/**
	 * Keeps what a clear did, for the map's clear line: the three `LastClear` fields, replacing the last clear's.
	 * Issue #2733 slice 3 (Q6). `ACataclysmDungeonGameMode::ClearEmpireDungeon` is the caller, with the figures it read
	 * before the clear; nothing here works any of them out again.
	 */
	void NoteClear(int32 Day, const FString& DungeonName, int32 WalkDays);

	void NoteDeath(int32 Day, const FString& DungeonName, int32 WalkDays, int32 DaysCost,
				   const TArray<int32>& FallenCityIds, const FString& CityTook = FString());

	// ----------------------------------------------------------------------
	// City upgrades
	// ----------------------------------------------------------------------

	/**
	 * Spends one of a city's upgrade slots.
	 *
	 * WHY BUYING IS HERE AND THE STATE IS ON THE MAP. Three of the ten built
	 * effects need something the map does not own: the dungeons standing on a
	 * city, and the current day. This has both.
	 *
	 * WHAT IT REFUSES, each with its own reason so a screen can say which:
	 * a run that has not begun, no such city, a fallen city, no slots left, an
	 * upgrade the city already has, and an upgrade whose effect is not built.
	 * See `ECataclysmCityUpgradeResult`.
	 *
	 * IT COSTS GOLD. The price and the gold the character holds are passed in,
	 * since both belong to the `Cataclysm` module, and a character holding less
	 * than the price is refused with `NotEnoughGold`. THIS DOES NOT TAKE THE
	 * GOLD: the balance is not this module's to change.
	 * `UCataclysmCityUpgradePurchase::Buy` takes it once this answers `Bought`,
	 * and that is the only caller that charges. Issue #2742's second slice.
	 *
	 * AND IT TAKES DAYS TO BUILD, since issue #2825. With `BuildDays` above
	 * nought the upgrade goes on the city's build list: its slot is taken now
	 * and it does nothing until `AdvanceCityBuilds` has counted its days. With
	 * nought it is finished at once, as every purchase was before issue #2825.
	 * `UCataclysmCityUpgradePurchase::Buy` passes the tier's days
	 * (`UCataclysmCityUpgradePurchase::BuildDaysIn`).
	 *
	 * @param Upgrade   what to buy. `UCataclysmCityUpgradeMapping::Make` in the
	 *                  `Cataclysm` module builds one from a row of
	 *                  `game/Data/CityUpgrades.csv`.
	 * @param GoldCost  its price at the run's difficulty tier. Nought for a free
	 *                  one, which is what the empire layer's own tests buy.
	 * @param GoldHeld  the gold the character buying it holds.
	 * @param BuildDays the days it takes to build. Nought for one finished at
	 *                  once, which is what the empire layer's own tests buy, as
	 *                  they buy free; the empire layer's build tests pass days.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Empire")
	ECataclysmCityUpgradeResult BuyCityUpgrade(
		int32 CityId, const FCataclysmCityUpgrade& Upgrade, int64 GoldCost = 0,
		int64 GoldHeld = 0, int32 BuildDays = 0);

	/**
	 * What `BuyCityUpgrade` would answer, without buying anything.
	 *
	 * WHY IT IS SEPARATE. A screen has to grey out the upgrades a city cannot
	 * buy and say why, and the only way for it to be right is to ask the same
	 * question the purchase asks. A screen that decided for itself would be a
	 * second opinion about a question already answered here, and the two would
	 * drift the first time a rule changed.
	 *
	 * `BuyCityUpgrade` CALLS THIS AND REFUSES ON ANYTHING BUT `Bought`, so there
	 * is one list of checks rather than two. The price and the gold held are
	 * `BuyCityUpgrade`'s.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	ECataclysmCityUpgradeResult WouldBuyCityUpgrade(
		int32 CityId, const FCataclysmCityUpgrade& Upgrade, int64 GoldCost = 0,
		int64 GoldHeld = 0) const;

	/**
	 * Raises an upgrade the city holds by one tier, in place. Issue #1265, the coordinating session's rulings of
	 * 2026-11-22: in the same slot, for the next tier's gold, which the caller has taken, and its build days. The raise
	 * waits on the city's build list as the upgrade at its new tier and is the city's one build at a time; the upgrade
	 * goes on acting at its old tier meanwhile (Q7) and acts at the new one from the day the raise is finished, through
	 * `CompleteCityUpgrade`. A Siege or a fall pauses it, as it does any build.
	 *
	 * @param Raised    the upgrade at the tier it is raised to, one above the tier held, from
	 *                  `UCataclysmCityUpgradeMapping::MakeFromTable` in the `Cataclysm` module.
	 * @param BuildDays its days, with the empire tree's three build nodes; nought finishes it at once, as the empire
	 *                  layer's own tests ask.
	 */
	ECataclysmCityUpgradeResult RaiseCityUpgrade(int32 CityId, const FCataclysmCityUpgrade& Raised, int64 GoldCost = 0,
												 int64 GoldHeld = 0, int32 BuildDays = 0);

	/**
	 * What `RaiseCityUpgrade` would answer, without raising anything, for the screen as `WouldBuyCityUpgrade` is.
	 * In order: no run, not an upgrade, not built, the cleanse (which has no ladder), no such city, a fallen city, a
	 * besieged one, not held (or being built, not yet held), already at tier 3, a tier other than the next, a level
	 * the run's tier has not opened (`OpenTier`, 2026-12-30), another build under way, and last the gold.
	 */
	ECataclysmCityUpgradeResult WouldRaiseCityUpgrade(int32 CityId, const FCataclysmCityUpgrade& Raised,
													  int64 GoldCost = 0, int64 GoldHeld = 0) const;

	// ----------------------------------------------------------------------
	// Seeing it
	// ----------------------------------------------------------------------

	/**
	 * The state of the run in a few lines: the day, the map, how far the
	 * Cataclysm has to go, and what is standing where.
	 *
	 * WHAT IT IS FOR IS EVIDENCE AND A CONSOLE COMMAND, not the interface.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	FString Describe() const;

private:
	/**
	 * Rolls a wave onto the map and starts its timers.
	 *
	 * @param Today         the day it lands on
	 * @param bFromCityFall whether a city falling caused it
	 * @param OutReport     the day's report, to record what arrived
	 * @param bFromEmptyBoard whether an empty board fired it, which brings `ExtraDungeonsOnEmptyBoard` more (#2865)
	 */
	void FireSurge(int32 Today, bool bFromCityFall, FCataclysmDayReport& OutReport, bool bFromEmptyBoard = false);

	/**
	 * Each unsealed Rift whose day it is sends its dungeon: every `UCataclysmSurgeScheduler::RiftSendEveryDays` days
	 * from its `SpawnedDay`, an ordinary Basic Demonic dungeon, made as a surge makes one for that city, to an
	 * adjacent city a surge could target (`PickRiftTarget`), with no limit on how many of its dungeons stand. Nothing
	 * when no neighbour qualifies. The owner, 2026-11-24, issue #51: "Anywhere but the Pillar (Recommended)" and "No
	 * limit". Called by `AdvanceDay` after the day's resolves. Issue #51 slice B2; the model's `_rift_spawns`.
	 *
	 * NOTHING ABOUT THE CLOCK IS SAVED, AND NOTHING NEEDS TO BE: `SpawnedDay` is saved on the dungeon and set only
	 * when the dungeon is made, so a Rift's days come back with it from a save, and a Rift that leaves the map takes
	 * its clock with it. Each send draws from a stream of its own (`RiftSeedFor`), so no shared stream moves.
	 *
	 * @param Today     the day being run
	 * @param OutReport the day's report: each sent dungeon goes into `Spawned` and `RiftSent`
	 */
	void SendFromRifts(int32 Today, FCataclysmDayReport& OutReport);

	/**
	 * A city's fall to War starts the next Siege: one War Quest Siege, a Quest dungeon that counts toward War's
	 * objectives when cleared, made as a surge makes one for an adjacent city a surge could target that holds no Siege
	 * (`UCataclysmSurgeScheduler::PickWarSiegeCity`), unless `QuestSiegesPerDay` are already made today or no
	 * neighbour qualifies. Its draws come from a stream of its own (`WarSiegeSeedFor`), so no shared stream moves.
	 * The plan's reading of section XI, accepted by the owner on 2026-11-24; W1 to W3 ruled by the coordinating session
	 * on 2026-11-25. `CityFell` calls it after the Dungeon City is made and before the fall's own surge, which then
	 * counts it toward the day's two. The model's `Simulation._war_siege_on_a_fall`. Issue #51 slice B4.
	 */
	void MakeWarQuestSiegeOnAFall(int32 FallenCityId, FCataclysmDayReport& OutReport);

	/** Gives a standing dungeon a new length, its walk with it and a timer no longer than that length's. */
	void GiveFixedFloors(FCataclysmDungeon& Dungeon, int32 NewFloors);

	/** `GiveOldDungeonsTodaysDepth` for one dungeon. False for one that has it, and for a Rift, a Hollow and the last boss's. */
	bool GiveTodaysDepth(FCataclysmDungeon& Dungeon);

	/**
	 * A city's fall while Death is active makes one Abomination lair: a Quest dungeon Death sends, made as a surge
	 * makes one for the city `UCataclysmSurgeScheduler::PickRefuge` answers from the fallen city -- an adjacent exposed
	 * city first, else the nearest that qualifies -- with no cap (L2). It counts the cities fallen, this one included
	 * (L1), and toward Death's 5 objectives when cleared. Its draws come from a stream of its own (`LairSeedFor`).
	 * `CityFell` calls it after War's Siege and before the fall's own surge. The owner, 2026-11-24, Q6; the
	 * coordinating session, 2026-11-25, L1 and L2. The model's `Simulation._lair_on_a_fall`. Issue #51 slice B5.
	 */
	void MakeLairOnAFall(int32 FallenCityId, FCataclysmDayReport& OutReport);

	/**
	 * The War Quest Sieges made on `Day` that still stand: the Quest dungeons on the map whose sub-type is Siege and
	 * whose `SpawnedDay` is `Day`. What `QuestSiegesPerDay` counts against. One cleared the day it was made is not
	 * counted, as in the model, which counts the same way.
	 */
	int32 QuestSiegesMadeOn(int32 Day) const;

	/**
	 * The Cataclysm whose hit is being dealt, set by each of the three hits that can fell a city just before its
	 * `Map->Damage` and read and cleared by `CityFell`, which records it on the city (`FCataclysmCity::FellTo`).
	 * Not saved: it lives only across one hit. A MEMBER AND NOT A PARAMETER of `CityFell`, so every call keeps the one
	 * shape the port tests read (`CityFell(X, OutReport);`), the way `ArmTheLastStandFor` arms Last Stand Protocols
	 * for the next hit. Issue #51 slice B4.
	 */
	ECataclysmType HitBy = ECataclysmType::None;

	/**
	 * Which active Cataclysm sent one dungeon of a wave.
	 *
	 * UNIFORM OVER THE ACTIVE SET, which is a statement about what is NOT built
	 * rather than a design decision. `Simulation.trigger_surge` weights the draw
	 * by each Cataclysm's `count_mult`, so a Death wave really is a swarm and a
	 * Celestial one really is a handful -- and this module has no patterns at
	 * all. Weighting by something that does not exist would be inventing it.
	 * Issue #53 ports them, and then this is where the weights go.
	 *
	 * PER DUNGEON AND NOT PER WAVE, which is also the model's shape: a single
	 * surge is a wave from every active Cataclysm at once rather than from one
	 * of them in turn, which is what makes three active Cataclysms three
	 * different problems instead of one problem three times over.
	 *
	 * `None` WHEN NOTHING IS ACTIVE, which `Begin` makes impossible -- the
	 * active count is clamped to at least one -- but a run whose `Begin` never
	 * ran has an empty list and reaches nothing else here anyway.
	 */
	ECataclysmType RollCataclysm();

	/**
	 * A dungeon's timer ran out: an ordinary dungeon takes a NUMBER OF POINTS
	 * off its host city and leaves the map, a Quest dungeon takes an ordinary
	 * dungeon's points for its host's tier and stays on the map, and either
	 * city may fall.
	 *
	 * POINTS AND NOT A SHARE. Issue #1331 and `UCataclysmEmpireMap::Damage`.
	 *
	 * AN ORDINARY DUNGEON HITS ONCE AND IS GONE, since 2026-10-13. When its hit
	 * fells the city the fall absorbs it; otherwise this removes it and names
	 * the city in `FCataclysmDayReport::HitAndLeft`. One standing on a city
	 * already fallen takes nothing and stays.
	 *
	 * AN ORDINARY DUNGEON THE VOID SENT ADDS VOID STACKS INSTEAD OF POINTS, since
	 * 2026-10-22: `FCataclysmDungeon::VoidStacksItAdds` of them, through
	 * `UCataclysmEmpireMap::AddVoidStacks`, and the tenth erases the city.
	 * Everything else is the same -- it is counted in `DungeonsDetonated`, it
	 * leaves and is named in `HitAndLeft`, or its city's fall absorbs it.
	 *
	 * `FCataclysmDungeon::Resolves` STILL ANSWERS TRUE FOR AN ORDINARY DUNGEON
	 * AND NOTHING ELSE. A Quest dungeon answers false and is handled in the
	 * block that asks: its host takes the ordinary row of the host's tier, the
	 * hit is counted in `QuestHits`, and unless the city fell the move follows
	 * in `RelocateQuestDungeon` below. When its hit fells the city, `CityFell`
	 * moves it -- or, with nowhere to go, leaves it -- and it does not take the
	 * timer's move as well that day, which is the model's rule; until
	 * 2026-10-21 the fall absorbed it. The clock has already put its timer back
	 * to full by the time this is called. A Fallen City takes nothing, and the
	 * Cataclysm boss dungeon never gets here: its timer never runs out
	 * (`UCataclysmSurgeScheduler::NeverResolveDays`), and were it to, it would
	 * take nothing either.
	 *
	 * IT HAS TWO CALLERS SINCE ISSUE #41. `AdvanceDay`, for every timer that ran
	 * out, which is what the paragraphs above describe. And
	 * `ResolveDungeonOnDeath`, for an ordinary dungeon the player died in. It
	 * never calls this for a kind whose `Resolves` answers false, so a death
	 * neither hits a Quest dungeon's city nor relocates the dungeon.
	 */
	void ResolveDungeon(int32 DungeonId, FCataclysmDayReport& OutReport);

	/**
	 * A Quest dungeon whose timer ran out picks up and may move to an adjacent
	 * city.
	 *
	 * `docs/Cataclysm_GDD_v2.md` section VIII, as it read until 2026-10-13: a
	 * Quest dungeon "does not resolve -- refreshes and **may move to adjacent
	 * city**". It now reads that the timer hits the host city first; the
	 * refresh and the move are as they were, and a Quest dungeon whose hit
	 * felled its host does not reach this function that day: the fall has
	 * already moved it, or found it nowhere to go. The project owner ruled on
	 * 2026-09-06, verbatim "Adjacent, and fix the simulation". Issue #1324
	 * slice 4.
	 *
	 * **THE "MAY" IS A COIN AS WELL AS A MAP, AND THIS IS WHERE THE COIN IS
	 * FLIPPED.** The owner ruled on 2026-09-06, verbatim "A chance each time",
	 * and chose 0.5; `UCataclysmSurgeScheduler::QuestMoveChance` carries the
	 * number. The target is asked for FIRST and the coin flipped SECOND, which
	 * is the order `Simulation._resolve` uses and is what keeps the two streams
	 * in step: both draws happen whenever there is somewhere to go, neither when
	 * there is not.
	 *
	 * **AND A DUNGEON CARRYING A SIEGE REFUSES A BESIEGED DESTINATION.** "Max 1
	 * per city" was a spawn rule only until the owner ruled on 2026-09-06,
	 * verbatim "Check the limit on arrival too". This counts the standing Sieges
	 * and hands them to `PickRelocation`, the way `FireSurge` hands them to
	 * `RollWave`. Issue #1371.
	 *
	 * `UCataclysmSurgeScheduler::PickRelocation` DECIDES AND THIS ACTS, which
	 * is the division every other rule in this module keeps: the scheduler owns
	 * what a dungeon is and where it may be, this owns the dungeons actually
	 * standing on the map.
	 *
	 * **IT IS ONE OF THE TWO THINGS IN THIS CLASS THAT MOVE A DUNGEON**, and it
	 * is separate from `ResolveDungeon` for that reason rather than for length.
	 * `ResolveDungeon` holds its dungeon by const pointer, so a reader can see
	 * at a glance that the biting path cannot move anything. The other is
	 * `CityFell`, since 2026-10-21, which moves a Quest dungeon off a city that
	 * has just fallen; until then this comment said it was the only one.
	 *
	 * **A QUEST DUNGEON ON A CITY THAT HAS ALREADY FALLEN STILL MOVES BY ITS
	 * TIMER**, since 2026-10-21. One whose fall found it nowhere to go stays
	 * on the ruin, and when its timer next runs out it hits nothing and then
	 * tries this move from there, as `Simulation._resolve` does. Until then
	 * this returned at once for a fallen city, which could not happen while
	 * a fall absorbed every dungeon on it. Ruled by the coordinating session,
	 * 2026-10-21.
	 *
	 * IT MOVES ONLY A QUEST DUNGEON. A Fallen City also refuses to resolve and
	 * also reaches here, and *is* its city and cannot leave it. The Cataclysm
	 * boss dungeon would refuse as well, and since 2026-11-02 does not reach
	 * here: it stands on no city with a timer that never runs out, and its one
	 * move is the Last Stand, issue #43.
	 */
	void RelocateQuestDungeon(int32 DungeonId, FCataclysmDayReport& OutReport);

	/**
	 * Every Siege takes its daily share of the city it stands on.
	 *
	 * THE ONE DUNGEON THAT COSTS SOMETHING EVERY DAY. The design document:
	 * "Deals 1% damage to city defenses and population per day while active."
	 * Every other dungeon is free until its timer runs out, which is what makes
	 * a Siege the one you cannot leave for later.
	 *
	 * A FRACTION OF THE CITY'S MAXIMUM, not of what it has left, and that is
	 * what the sentence has to mean. A percentage of the remainder never reaches
	 * zero, so a city could be besieged for ever and never fall; a percentage of
	 * the maximum takes a hundred days to empty an untouched city, which is a
	 * real threat on the empire's timescale.
	 *
	 * AND IT IS NOW THE ONLY CITY DAMAGE IN THIS LAYER THAT IS A SHARE. It used
	 * to be one of many. Issue #1331 turned every dungeon resolve into points,
	 * because a share of the maximum divided out of how long a city survived and
	 * made every city-health upgrade worthless; the project owner ruled on
	 * 2026-09-05, verbatim, "Keep it as a deliberate exception (Recommended)"
	 * for the Siege, on the grounds that a siege does not care how thick your
	 * walls are. So this is the one threat city-health investment does not
	 * protect against, and the percentage in the implementation is the ruling
	 * rather than an oversight.
	 *
	 * IT GOES THROUGH `UCataclysmEmpireMap::Damage`, so a city that bought
	 * damage resistance resists this too. The upgrade says it resists damage and
	 * does not name a source. A siege ignores how much a city can ABSORB and is
	 * still blunted by what REDUCES damage; the owner confirmed that separately
	 * on 2026-09-06, verbatim: "Yes -- damage reduction still applies
	 * (Recommended)".
	 */
	void ApplySiegeDamage(FCataclysmDayReport& OutReport);

	/**
	 * A city fell: its ordinary dungeons are absorbed into the one it becomes,
	 * its Quest dungeons move, and its fall fires a surge when
	 * `UCataclysmSurgeScheduler::IsDueOnCityFall` says one is due, which since
	 * the owner's ruling of 2026-11-24 (issue #2865) is every fall. From issue
	 * #2380 until then a fall inside the least interval fired none.
	 *
	 * **A QUEST DUNGEON IS NOT ABSORBED**, since 2026-10-21, following the
	 * simulation's rule of 2026-10-16. Each one standing on the city moves at
	 * once, with no coin, to the city `UCataclysmSurgeScheduler::PickRefuge`
	 * answers, keeping its floors, its remaining timer and its sub-type, and
	 * is named in `FCataclysmDayReport::Relocated` and `MovedByAFall`. With
	 * nowhere to go it stays on the fallen city.
	 *
	 * **NO CITY FALLS WHILE THE PLAYER IS INSIDE A DUNGEON**, since 2026-10-24: the days a walk spends are run when
	 * the player leaves, `SettleDaysOwed`. So this never meets a dungeon the player is still walking in play. A
	 * Quest dungeon that a death resolved stays on the map and moves like any other in the days settled after the death.
	 *
	 * THE MOVES' DRAWS COME BEFORE THE DUNGEON CITY AND THE FALL'S SURGE, the
	 * order `Simulation._fall` takes them in.
	 */
	void CityFell(int32 CityId, FCataclysmDayReport& OutReport);

	/**
	 * The city that just fell becomes a dungeon standing on itself.
	 *
	 * IT IS THE ONLY DUNGEON NOT PUT THERE BY A SURGE, and the only one whose
	 * depth is decided rather than rolled. See
	 * `UCataclysmSurgeScheduler::MakeFallenCityDungeon`.
	 *
	 * AN ERASED CITY GETS NONE. The Void erases rather than takes, and an erased
	 * city cannot be retaken, so a dungeon on one would be a reward the map
	 * refuses to pay.
	 *
	 * @param DungeonsAbsorbed how many it absorbed when it fell. A Quest
	 *        dungeon that stood on it moved away and is not counted, since
	 *        2026-10-21, so this can be nought.
	 */
	void AddFallenCityDungeon(int32 CityId, int32 DungeonsAbsorbed,
							  FCataclysmDayReport& OutReport);

	/**
	 * EACH CATACLYSM STILL ACTIVE WHOSE COUNT IS MET AND THAT HAS NOT HAD ITS BOSS OPENS ITS OWN BOSS DUNGEON, since
	 * 2026-12-09 (the project owner's ruling of 2026-12-06): sent by that Cataclysm, one arena, its own
	 * (`Arenas` = {it}), walked as one floor and as deep as `CataclysmDungeonFloorsNow`, the 125 floors its arena is
	 * scored and paid as. In `ActiveCataclysms` order, as the model's `_maybe_open_cataclysm` takes them.
	 * `bCataclysmDungeonOpened`, `CataclysmDungeonOpenedDay` and `CataclysmDungeonBaseFloors` record the first.
	 *
	 * WHAT FOLLOWS DESCRIBED THE ONE BOSS DUNGEON OF THE RULE THIS REPLACED. The quest clear that meets the requirement opens the Cataclysm boss
	 * dungeon: built by `UCataclysmSurgeScheduler::MakeCataclysmDungeon`, given
	 * its modifiers, put on the board and on the clock with a timer that never
	 * runs out, and made as deep as `CataclysmDungeonFloorsNow` says.
	 *
	 * CALLED AT THE END OF `ClearDungeon`'S QUEST BRANCH, which is where
	 * `Simulation._finish_current` calls `_maybe_open_cataclysm`, and nowhere
	 * else. Nothing when `IsCataclysmDungeonUnlocked` answers false, when it
	 * has opened before this run (`bCataclysmDungeonOpened`), or when the run
	 * has not begun.
	 *
	 * ON NO CITY: the project owner, 2026-11-02, verbatim "On no city
	 * (Recommended)". ITS CATACLYSM IS THE NEWEST ACTIVE ONE, the last of
	 * `ActiveCataclysms`, ruled by the coordinating session for the slice.
	 *
	 * IT DRAWS TWO NUMBERS FROM `Stream` -- the depth and the sub-type -- and
	 * its modifiers from `ModifierStream`, so every later wave in the run is
	 * rolled from a different place than it would have been. The model's open
	 * draws from its stream too.
	 */
	void OpenCataclysmDungeonIfEarned();

	/**
	 * SINCE 2026-12-09 NO BOSS GROWS: the coordinating session's ruling for slice S2 puts a boss dungeon's depth at the
	 * 125 floors its arena is paid as. This sets each standing Cataclysm boss dungeon's walk to one floor per arena --
	 * one, for a per-Cataclysm boss -- and leaves its floors. The rest describes the rule it replaced.
	 *
	 * Sets the standing Cataclysm boss dungeon's floors to
	 * `CataclysmDungeonFloorsNow`, its walk to one day a floor, and the clock's
	 * copy of its floors; its timer is not touched. Nothing when none stands.
	 *
	 * CALLED WHERE THE COUNT MOVES: by `ClearDungeon` for an ordinary dungeon,
	 * after `BasicDungeonsCleared` is raised, and by
	 * `OpenCataclysmDungeonIfEarned` for the ones defeated before it opened.
	 * The model's `_deepen_cataclysm` is called from the same two places.
	 */
	void DeepenCataclysmDungeon();

	/**
	 * `Stopping`'s Cataclysms stop: each goes into `StoppedCataclysms`, and every standing dungeon one of them sent
	 * is taken off the board through `RemoveDungeon`, so it pays nothing and is not a clear. Nothing is removed when
	 * the last Cataclysm stops, since that clear wins the run. Called by `ClearDungeon` for a Cataclysm boss's clear.
	 * The model's `Simulation._stop_cataclysm`.
	 */
	void StopCataclysms(const TArray<ECataclysmType>& Stopping);

	/**
	 * Takes a dungeon off the map and off the clock, and nothing else.
	 *
	 * THE HALF OF `ClearDungeon` THAT IS ONLY BOOKKEEPING. A city absorbing its
	 * dungeons as it falls uses this, and so does an ordinary dungeon leaving
	 * after it hit its city, so neither triggers what a player clearing a
	 * dungeon triggers.
	 */
	bool RemoveDungeon(int32 DungeonId);

	/**
	 * Fires the two "every N days" city upgrades that are due today.
	 *
	 * EACH UPGRADE CARRIES ITS OWN NEXT TRIGGER DAY rather than the day being
	 * divided by the interval, because an upgrade bought on day 37 should first
	 * fire a full interval later and not on whichever day happens to divide
	 * evenly.
	 */
	void RunCityUpgradeIntervals(int32 Today);

	/**
	 * Counts a day of every city upgrade being built, and finishes each whose days are counted. Issue #2825.
	 *
	 * A FALLEN OR BESIEGED CITY COUNTS NO DAY, the coordinating session's ruling of 2026-11-21 (a Siege's by the
	 * owner's ruling of 2026-09-05 that a Siege "stops any upgrade part way through being built"): the build waits and
	 * goes on when the city is retaken or the Siege is gone. CALLED BESIDE `RunCityUpgradeIntervals`, BEFORE THE DAY'S
	 * ASSAULTS, for that function's reason: an upgrade finished today stands against today's bites.
	 */
	void AdvanceCityBuilds(int32 Today, FCataclysmDayReport& Report);

	/**
	 * Finishes a city upgrade on that day: stamps the day, sets an interval's first trigger a full interval later, has
	 * the map record and apply it, and acts on the dungeons standing on the city for the one effect that does. What a
	 * purchase did at once before issue #2825; now a purchase with no build days, and the day a build's days run out.
	 */
	void CompleteCityUpgrade(int32 CityId, FCataclysmCityUpgrade Upgrade, int32 Day);

	/**
	 * The cleanse, when its build is finished. Issue #2838, the coordinating session's rulings of 2026-11-22: on every
	 * city that has not fallen, the buying city included, half of the dungeons counted (Quest, Fallen City and
	 * Cataclysm dungeons neither counted nor removed) are removed, soonest to resolve first and rounded as
	 * `RemoveDungeons` rounds; then half of the city's remaining defence and half of its remaining population are
	 * taken. The dungeons are removed, not cleared: nobody walked them, so they pay nothing.
	 */
	void CleanseEveryCity();

	/**
	 * Removes that share of the dungeons standing on the city, soonest to resolve first, rounded rather than floored:
	 * "Remove 25% of dungeons on this city" at its tier's figure, when a purchase or a raise of it is finished. Removed,
	 * not cleared: nobody walked them, so they pay nothing.
	 */
	void RemoveShareOfDungeonsOn(int32 CityId, float Share);
};
