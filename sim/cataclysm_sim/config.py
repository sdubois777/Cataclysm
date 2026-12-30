"""All tunable numbers in one place.

Anything tagged UNKNOWN is a number the design documents do not currently
specify. Deriving good values for these is the entire point of the rig.

Naming follows the canonical scheme: Outpost / Bulwark / Sanctuary / Pillar.
(GDD v0.3 still calls these Village / City / Metropolis / Capital. The JSON
trees use the newer names, and the newer names win.)
"""

from __future__ import annotations

import math
from dataclasses import dataclass, field, replace
from enum import Enum


class CityTier(str, Enum):
    OUTPOST = "Outpost"
    BULWARK = "Bulwark"
    SANCTUARY = "Sanctuary"
    PILLAR = "Pillar"


class DungeonType(str, Enum):
    BASIC = "Basic"
    QUEST = "Quest"
    FALLEN_CITY = "FallenCity"
    CATACLYSM = "Cataclysm"


class SurgeMode(str, Enum):
    """How the Cataclysm escalates surge over surge.

    STATIC       fixed gap, fixed dungeon count (no escalation)
    ACCELERATING gap shrinks each surge, count fixed
    SWELLING     gap fixed, count grows each surge
    BOTH         gap shrinks and count grows
    """
    STATIC = "static"
    ACCELERATING = "accelerating"
    SWELLING = "swelling"
    BOTH = "both"


class LethalityMode(str, Enum):
    """Which of the three difficulty modes a character was created in.

    From the Difficulty Options section of `docs/Cataclysm_GDD_v2.md`. Locked at
    character creation and never changed, so one campaign is one mode throughout.
    Issue #289 asked for this, because the empire upgrade tree is partitioned by
    lethality mode (issue #277) and nothing here represented the modes at all.
    """
    STANDARD = "standard"
    HARDCORE = "hardcore"
    HERETIC = "heretic"


@dataclass(frozen=True)
class LethalityRules:
    """What one lethality mode changes about the strategy layer.

    ONLY THE PARTS THIS SIMULATION CAN REPRESENT. The design document gives each
    mode four columns and two of them have no model here:

      * Equipment lost on death -- 10% of 18 equipped pieces on Hardcore, 20%
        with a floor of 2 on Heretic. Player power in this simulation is one
        scalar accumulated from floors cleared and crafts, with no per-item
        model, so losing 1.8 of 18 pieces has no representation that would not be
        an invented conversion into a power fraction.
      * Heads-up display -- Hardcore shows the map overlay only and Heretic hides
        it. This simulation has no player perception model; its policies see the
        true state.

    AND ONE HERETIC RULE THAT DOES MATTER HERE IS STILL MISSING: cities get 2
    upgrade slots instead of 3. `world.City.upgrades` exists as a field and is
    read by nothing, so there is no city upgrade system to reduce. That is the
    half of issue #289 that cannot be measured, and it is issue #318.
    """

    #: Days lost when the player dies. Standard 5, Hardcore 10, Heretic 15.
    death_day_cost: int

    #: Multiplies the number of dungeons a surge spawns. Heretic is the only
    #: mode that changes it: "Surges spawn 25% more dungeons".
    surge_dungeon_multiplier: float

    #: City upgrade slots. Carried because the design gives it and a reader will
    #: look for it; NOTHING READS IT, because no city upgrade system exists.
    #: Issue #318.
    city_upgrade_slots: int


LETHALITY_RULES: dict[LethalityMode, LethalityRules] = {
    LethalityMode.STANDARD: LethalityRules(
        death_day_cost=5, surge_dungeon_multiplier=1.0, city_upgrade_slots=3),
    LethalityMode.HARDCORE: LethalityRules(
        death_day_cost=10, surge_dungeon_multiplier=1.0, city_upgrade_slots=3),
    LethalityMode.HERETIC: LethalityRules(
        death_day_cost=15, surge_dungeon_multiplier=1.25, city_upgrade_slots=2),
}


# Ordered weakest -> strongest. Used for "distance to the Pillar" reasoning.
TIER_ORDER = [CityTier.OUTPOST, CityTier.BULWARK, CityTier.SANCTUARY, CityTier.PILLAR]


@dataclass(frozen=True)
class TierStats:
    count: int
    max_defense: float
    max_population: float
    # UNKNOWN #4 -- base city defense / population per tier.
    # Anchored loosely to the Bulwark class tree, which gates nodes at
    # 5k/8k/10k/15k/20k/25k player Max HP, implying a 5-digit HP scale.


@dataclass(frozen=True)
class DungeonSpec:
    """The floor range and the damage for one (DungeonType, CityTier) pair.

    NO TIMER RANGE, since 2026-10-16. The field `resolve_days` was removed: an
    ordinary dungeon's timer and a Quest dungeon's come from
    `resolve_base_days + floors * resolve_floor_ratio` (see `_make_dungeon`),
    and a Fallen City's and the Cataclysm's from `fallen_city_resolve_days`.
    The ordinary and Quest rows' ranges were read by nothing.
    """
    floors: tuple[int, int]

    #: Defence POINTS and PEOPLE destroyed each time this dungeon resolves
    #: undefeated, before scaling by relative floor count.
    #:
    #: ABSOLUTE, NOT A FRACTION OF THE CITY, and issue #1327 is why. These were
    #: fractions of the host city's own maximum, which meant the maximum divided
    #: out of "how many resolves does this city survive": a Pillar holding twenty
    #: times an Outpost's defence lasted 17 resolves against 10, and every
    #: upgrade in the game that raises a city's health was worth nothing. The
    #: project owner ruled on 2026-09-05, verbatim: "damage to cities shouldn't
    #: be a % of their hp. Instead, dungeons should have damage ranges that
    #: aren't % based, but should be flat damage numbers."
    #:
    #: The same shape is still in the game, at
    #: `UCataclysmEmpireMap::Bite`. Issue #1331 tracks porting this across.
    defense_damage: float
    population_damage: float


@dataclass
class EmpireTree:
    """The empire passive tree, collapsed to the handful of effects that
    actually touch the strategy layer.

    Every field is the *net* effect of a whole investment pattern, so we can
    compare "no tree" against "Explorer maxed" against a proposed fix without
    simulating 1,248 individual nodes.
    """
    name: str = "None"

    # --- dungeon run time -------------------------------------------------
    run_days_flat: float = 0.0      # flat days removed, at every tier alike
    run_days_mult: float = 1.0      # multiplicative scalar

    #: Days removed PER ACTIVE CATACLYSM TYPE, on top of `run_days_flat`, and
    #: the most the per-type part may reach. `Sovereign's Haste` is the node:
    #: "-1 day from dungeon run time per point for each active Cataclysm type in
    #: your empire. (Max of -30 floors)" -- the cap says floors and means days,
    #: which is the design document's wording and not this model's.
    #:
    #: A CAP OF 0 MEANS NO CAP, so a tree that has no such node leaves both at
    #: zero and behaves exactly as it did before issue #1397.
    run_days_flat_per_type: float = 0.0
    run_days_flat_per_type_cap: float = 0.0

    # Floors added/removed. This model charges one day a floor, so this lever
    # changes run time AND reward together: it cannot buy speed without paying
    # loot. `run_days_flat` above is the lever that can, and
    # TREE_EXPLORER_VIA_FLOORS exists to contrast the two. In the game a city
    # upgrade shortens the walk without touching the floor count at all.
    floor_delta: float = 0.0

    #: Floors added PER ACTIVE CATACLYSM TYPE. `Infinite Depths` is the node,
    #: "+2 floors per active Cataclysm type per point" across 10 points.
    floor_delta_per_type: float = 0.0

    # --- city survivability ----------------------------------------------
    city_damage_mult: float = 1.0   # product of every damage-reduction node

    #: Multiplied in ONCE PER ACTIVE CATACLYSM TYPE, on top of
    #: `city_damage_mult`. `Unyielding Defense` is the node: "-0.5% damage taken
    #: by cities per active Cataclysm type per point (multiplicative). Stacks
    #: once per active type", across 5 points, so the factor is 0.995^5 per
    #: type. 1.0 means no such node and no change.
    city_damage_mult_per_type: float = 1.0

    #: How much damage a city can absorb, as a multiple of its tier's base.
    #: The sum of every city-health increase in the tree, because increases are
    #: summed into one bucket in this project rather than multiplied.
    #:
    #: A SEPARATE LEVER FROM `city_damage_mult` AND NOT INTERCHANGEABLE WITH IT,
    #: which is why issue #1288 refused to fold the two together and issue #1319
    #: built this instead. Halving the damage and doubling the health look the
    #: same on a full-health city and diverge immediately afterwards:
    #:
    #:   * `engine._resolve` takes a bite of `max_defense * bite * mult`, so
    #:     raising `max_defense` raises the absolute size of every bite as well
    #:     as the pool it comes out of. The two do not cancel for a city that
    #:     has already taken damage.
    #:   * `engine._retake` restores a fraction of `max_defense`, so a larger
    #:     pool means a larger restore. Damage reduction does nothing for a city
    #:     that has already fallen.
    #:
    #: IT SCALES DEFENCE AND NOT POPULATION. Four of the seven nodes say
    #: "Defense" or "Max Health" and not population, and `Imperial Decree`
    #: explicitly trades "-10% to population" for its +20% health, so the tree
    #: treats the two apart. `world.build_empire` applies it to `max_defense`
    #: only.
    city_health_mult: float = 1.0

    # --- timers -----------------------------------------------------------
    resolve_bonus_days: float = 0.0
    surge_bonus_days: float = 0.0

    # ---------------------------------------------------------------------
    # What the tree is worth AT A GIVEN NUMBER OF ACTIVE CATACLYSM TYPES
    # ---------------------------------------------------------------------
    #
    # **READ THE TREE THROUGH THESE AND NOT OFF THE FIELDS.** Three nodes in
    # `docs/Empire_Development_Tree_Final.json` pay per active Cataclysm type,
    # so three of the fields above are only half of an answer: the other half
    # depends on the difficulty tier the campaign is played at, which
    # `TuningConfig.active_cataclysm_count` decides.
    #
    # A CALLER THAT READS `floor_delta` DIRECTLY GETS THE TIER-INDEPENDENT PART
    # AND NO WARNING, which is the same shape of defect issue #1386 repaired --
    # a number that looks complete and is not.
    # `tools/tests/test_the_tree_is_read_per_tier.py` fails if a production file
    # reads one of the three outside this class.
    #
    # THE OWNER RULED THIS RATHER THAN EITHER CONSTANT-LEVEL OPTION, on
    # 2026-09-06, verbatim: "Make the presets hold per-tier values". Folding all
    # three in at one active type and labelling every preset a tier 1 figure was
    # offered and rejected, as was excluding all three. Issue #1397.

    def days_removed(self, active_types: int) -> float:
        """Flat days this tree takes off a dungeon's walk at this tier.

        THE CAP APPLIES TO THE PER-TYPE PART ALONE and not to the total, because
        it is one node's cap and not a rule about the tree.
        """
        per_type = self.run_days_flat_per_type * max(0, active_types)
        if self.run_days_flat_per_type_cap:
            per_type = min(per_type, self.run_days_flat_per_type_cap)
        return self.run_days_flat + per_type

    def floors_added(self, active_types: int) -> float:
        """Floors this tree adds to a dungeon at this tier. May be negative."""
        return self.floor_delta + self.floor_delta_per_type * max(0, active_types)

    def damage_taken(self, active_types: int) -> float:
        """The share of a dungeon's damage a city actually takes at this tier.

        MULTIPLIED ONCE PER ACTIVE TYPE, which is what `Unyielding Defense`
        says. `0.995^5` per type over eight types is `0.995^40`, not `0.995^5`
        applied once.
        """
        return self.city_damage_mult * self.city_damage_mult_per_type ** max(0, active_types)

    def describe(self, active_types: int = 1) -> str:
        """One line, AT A STATED NUMBER OF ACTIVE TYPES.

        The default of 1 is difficulty tier 1 and is stated in the output, so a
        line copied out of a report carries the tier it was true at. Every
        figure this project ever quoted from a preset was a tier 1 figure
        without saying so; that is what issue #1397 is about.
        """
        return (f"{self.name} @{active_types} active: "
                f"run -{self.days_removed(active_types):g}d "
                f"x{self.run_days_mult:.2f}, "
                f"floors {self.floors_added(active_types):+g}, "
                f"city dmg x{self.damage_taken(active_types):.3f}, "
                f"city hp x{self.city_health_mult:.2f}, "
                f"resolve +{self.resolve_bonus_days:g}d, "
                f"surge +{self.surge_bonus_days:g}d")


@dataclass
class TuningConfig:
    # =====================================================================
    # THE FIVE UNKNOWNS
    # =====================================================================

    # RESOLVED (was UNKNOWN #1) -- one floor costs one day as a STARTING RATE.
    #
    # THIS MODEL NEVER CHANGES IT, and that is a fact about the model rather
    # than about the design. Nothing here has city upgrades or an empire tree,
    # so there is nothing to lower the rate with and no sweep moves it.
    # sim/README.md lists it among the rules fixed by design rather than swept
    # for exactly that reason.
    #
    # IT IS NOT AN INVARIANT OF THE GAME. In the game, city upgrades and the
    # empire tree lower the days a dungeon takes to walk WHILE ITS FLOOR COUNT
    # STAYS WHERE IT IS, so an invested player runs a fifty floor dungeon in
    # 25 days and it is still fifty floors deep and still worth that.
    # Depth and reward are the same axis; depth and time are not, once a player
    # has invested. docs/DECISIONS.md carries the 2026-09-05 correction, and an
    # earlier version of this comment stated the stronger rule as law.
    #
    # SO A FLOOR-COUNT NODE AND A WALK-TIME NODE ARE DIFFERENT UPGRADES. Here
    # they cannot be told apart because only one of them exists; in the game the
    # first gives up depth, reward and resolve time to buy speed and the second
    # gives up nothing.
    days_per_floor: float = 1.0
    run_days_min: int = 1
    run_days_max: int = 400

    # UNKNOWN #2 -- surge cadence, and how it escalates.
    surge_mode: SurgeMode = SurgeMode.STATIC
    #
    # 90 DAYS AND 5 DUNGEONS SINCE 2026-10-13. They were 120 and 4. The
    # owner accepted the coordinating session's recommendation that day,
    # in that session's words "surges every 90 days of 5 dungeons"; it is
    # part of the package that also has an ordinary dungeon leave after it
    # hits and a Quest dungeon's timer hit. `docs/DECISIONS.md`, 2026-10-13,
    # has the measurement. Nothing else was retuned for them.
    #
    # EVERY CAMPAIGN FIGURE RECORDED BEFORE 2026-10-13 THAT WAS TAKEN AT
    # THE RAW DEFAULTS WAS MEASURED AT 120 AND 4. That includes the figures
    # in the comments of this file and of `engine.py` that say "the raw
    # default of 4" or "`TuningConfig()` defaults". None was re-measured.
    # Set both by name to reproduce one.
    #
    # THE GAME HOLDS THE SAME TWO NUMBERS since its own layer of 2026-10-13:
    # `UCataclysmSurgeScheduler::IntervalDays` and `DungeonsPerSurge`.
    # `TestTheCadence` in `tools/tests/test_surge_port.py` holds them equal.
    # Until that layer the game kept 120 and 4.
    #
    # THREE ANALYSIS SCRIPTS READ THESE AS "WHAT SHIPS":
    # `analyse_surge_cadence.py`, `analyse_board_empty_surge.py` and
    # `analyse_tier_throughput.py`. They were built around 120 and 4 and held
    # those by name from 2026-10-13; since issue #2396 each reads these two
    # constants and the opening wave from here again, with no pin, and their
    # figures recorded at 120 and 4 say so where they stand.
    #
    # 8 A WAVE AND AN OPENING WAVE OF 12, SINCE 2026-10-16. The owner, that
    # day, verbatim: "I want surges to summon a lot more dungeons. Or maybe
    # the initial surge spawns more and then the first real surge is 6 to 10?
    # Idk, but 6 is boring." and "the obvious solution here is to adjust the
    # damage dungeons do." The coordinating session chose, under the owner's
    # delegation of numbers, an opening wave of 12, then 8 every 90 days, with
    # every ordinary row's damage times 0.7 (`DUNGEON_SPECS` below).
    # `docs/DECISIONS.md`, 2026-10-16, has the measurement.
    surge_interval_days: float = 90.0
    surge_dungeon_count: int = 8

    #: THE FIRST WAVE OF A RUN, the one the design's "A Surge is triggered at
    #: run start" fires. Since 2026-10-16 it has its own size; until then it
    #: was `surge_dungeon_count`. The ceiling `surge_count_max` and the
    #: lethality mode's multiplier apply to it as to any wave.
    surge_opening_count: int = 12

    # Heretic spawns 25% more dungeons per surge. Set by the lethality mode.
    surge_dungeon_multiplier: float = 1.0

    # ACCELERATING / BOTH: each surge multiplies the gap by this and floors it.
    surge_interval_decay: float = 0.88
    # THE SHORTEST GAP BETWEEN ANY TWO SURGES, AND SINCE THE BOARD-EMPTY RULE
    # BELOW IT IS THE ONLY BRAKE ON HOW FAST WAVES CAN COME. It used to be
    # consulted by the escalating modes alone, where it floors the decaying
    # gap; `surge_on_empty_board` now consults it as well, so moving it moves
    # both. That coupling is deliberate -- a second constant would be a second
    # answer to one question -- but it means this number is worth more than it
    # was. What it should be is a measurement; see
    # `sim/analyse_board_empty_surge.py`, which sweeps it.
    surge_interval_min: float = 25.0

    # SWELLING / BOTH: each surge adds this many dungeons, capped.
    surge_count_growth: float = 0.5
    surge_count_max: int = 14

    # Wave volume across multiple Cataclysms. Each one brings its own pattern's
    # count_mult, and the totals are SUMMED (not averaged -- averaging meant a
    # fourth Cataclysm could dilute the wave and make the run easier) then
    # raised to this exponent so eight simultaneous threats are brutal without
    # being arithmetically impossible.
    cataclysm_volume_exponent: float = 0.7

    # A surge also fires immediately when a city falls, every time. The owner
    # ruled on 2026-11-24, verbatim: "surges from cities falling should happen
    # regardless" (issue #2865). From issue #1432 (2026-09-14) until then a fall
    # fired none when the last surge landed less than `surge_interval_min` days
    # ago; `city_fall_surge_braked` below gives that rule back.
    surge_on_city_fall: bool = True
    #: Whether `surge_interval_min` brakes a city fall's surge. True was the rule
    #: of issue #1432, ruled 2026-09-14 under the owner's delegation and copied
    #: into the game by issue #2380. False is the owner's ruling of 2026-11-24,
    #: and ships. Kept so the earlier rule can still be measured.
    city_fall_surge_braked: bool = False
    #: How many dungeons a city fall's surge starts from, in place of
    #: `surge_dungeon_count` (or `surge_opening_count` at `surge_index` 0). Issue
    #: #3018, ruled 2026-12-03 by the coordinating session under the owner's
    #: delegation of numbers: every fall still brings a surge, but of 4 rather than
    #: the scheduled 8, because each fall's 8 hit more cities, which fell and
    #: brought 8 more. Growth, `surge_count_max` and the lethality multiplier then
    #: apply as to any wave, so Heretic makes it 5 (judgements of the same day,
    #: measured only under STATIC surges at Standard). `CataclysmSurge.h`,
    #: `DungeonsOnCityFall`, holds the game's figure.
    city_fall_surge_count: int = 4
    # Does a fall-triggered surge also advance the escalation counter? If it
    # does, losing a city permanently speeds the game up -- a death spiral.
    city_fall_advances_escalation: bool = True

    # A surge also fires the moment the board holds no dungeons at all.
    #
    # THE OWNER RULED THIS ON 2026-09-07, VERBATIM: "Anytime there are no
    # longer dungeons on the board, a surge happens." Issue #1406.
    #
    # ANY EMPTY BOARD, WHATEVER EMPTIED IT. A dungeon the player cleared and a
    # dungeon that detonated undefeated both count. A narrower rule -- fire only
    # on a clear -- was proposed and the owner overruled it.
    #
    # SINCE 2026-10-12 THE TWO RULES ARE DIFFERENT RULES, AND THAT IS A FACT
    # ABOUT `dungeon_persists_after_resolve` RATHER THAN ABOUT EITHER OF THEM.
    # It is False below, so an ordinary dungeon that hits its city undefeated
    # leaves the map, and the last one leaving empties the board. Until that
    # date it was True: the dungeon stayed with its timer full again, a hit
    # could not empty the board, and this comment said so. Measured then over
    # 20 campaigns on the `triage` policy: 126 empty-board surges fired and
    # every one of the 126 was the player clearing the last dungeon.
    #
    # SO THE STALLING TRADE IS REAL NOW AND THE BROAD RULE IS WHAT ANSWERS IT.
    # Let the last dungeon hit instead of clearing it and pay one city's
    # damage: under "only a clear fires" a quiet stretch would follow, and
    # under the rule built here the next wave follows, braked by
    # `surge_interval_min` alone. Measured on 2026-10-12, 300 campaigns on the
    # `triage` policy at these defaults, tier 1, no empire tree: 8.63
    # empty-board surges a campaign with the dungeon staying and 14.02 with it
    # leaving. How many of those follow a hit and how many a clear was not
    # counted.
    #
    # THE BROAD RULE IS THE ONE BUILT. It is what the owner ruled, and it is
    # simpler to read from inside the game, because there is always something
    # on the board and a player never has to work out why a wave did or did not
    # arrive. The game already fires a surge on a failure as well, because
    # `surge_on_city_fall` above defaults True.
    #
    # THE 120-DAY CLOCK STAYS AND WHICHEVER COMES FIRST WINS. A trigger that
    # REPLACED the timer would give the weakest player FEWER surges than today,
    # because a Quest dungeon and a Fallen City dungeon never leave the board on
    # their own -- `_resolve` relocates the first and refreshes the second -- so
    # a player who ignores one keeps the board permanently non-empty. Measured
    # on 2026-09-07, when an ordinary dungeon still stayed after it hit, over
    # 60 campaigns at the defaults of that day on the `triage` policy: 32 of them
    # held at least one day whose whole board was made of such dungeons, and the
    # longest unbroken stretch was 171 days, which is longer than the clock.
    # Firing early therefore ADDS surges and never removes one.
    #
    # `surge_interval_min` ABOVE IS THE ONLY BRAKE ON IT. The board can empty
    # again the day after a wave is cleared, so without a floor a fast player
    # would face a continuous surge. 25 days is what that constant already held
    # for the escalating modes.
    surge_on_empty_board: bool = True

    # THE OWNER'S RULING OF 2026-11-23 ON ISSUE #2865, VERBATIM "yes, your rec":
    #   1. the board counts as empty when no ORDINARY dungeon stands: Quest
    #      dungeons, the Cataclysm boss dungeon and Fallen City dungeons do not
    #      count. This fixes the rule of 2026-09-07 above: on day 416 of the
    #      owner's run a Quest dungeon, and later a Fallen City dungeon, kept the
    #      board from ever being empty;
    #   2. a surge fired by an empty board brings the previous surge's dungeon
    #      count plus 4, and `surge_count_max` does not cap it -- SUPERSEDED by the
    #      owner's ruling of 2026-11-24, chosen option verbatim "Flat +4, no
    #      stacking": an empty-board surge always brings the SCHEDULED count plus
    #      4 (8 + 4 = 12 today), never growing from the previous wave. Measured
    #      first: previous wave + 4 compounded to waves of 20 to 45 (issue #2865);
    #   3. `surge_interval_min` does not brake it;
    #   4. the +4 is checked in this model before the game changes.
    #
    # EACH PART IS ITS OWN SWITCH, AND ALL THREE SHIP ON, with the game's half
    # in the same change: `tools/tests/test_surge_port.py` holds this model's
    # rule equal to `UCataclysmSurgeScheduler::IsDueOnEmptyBoard` and
    # `ExtraDungeonsOnEmptyBoard`, and the design document, the model and the
    # game change together (the ruling's point 4). Off, each gives back the rule
    # of 2026-09-07, which the older tests in
    # `sim/tests/test_surge_when_the_board_empties.py` still hold.
    #
    # ORDINARY IS `DungeonType.BASIC`: the Last Stand and the Cataclysm boss
    # dungeon are both `DungeonType.CATACLYSM` here.
    empty_board_counts_ordinary_only: bool = True
    #: Whether an empty-board surge is the scheduled count plus
    #: `empty_board_surge_extra` (the ruling of 2026-11-24). The cap
    #: `surge_count_max` and the lethality multiplier then apply as to any wave:
    #: the coordinating session's judgement of the same day, "apply both after
    #: the +4, as for any wave". False keeps `surge_count()`.
    empty_board_surge_larger: bool = True
    empty_board_surge_extra: int = 4
    #: Whether `surge_interval_min` brakes an empty-board surge. True was the
    #: rule of 2026-09-07; the ruling of 2026-11-23 removed it.
    empty_board_surge_braked: bool = False

    # UNKNOWN #3 -- resolve timers.
    # A flat timer table cannot work at one day a floor: a 40-floor dungeon
    # with a 30-day timer is unsavable no matter how well the player plays.
    # The timer scales with depth, and with depth only -- in the game a
    # shortened walk does not move it.
    #
    #     resolve_days = resolve_base_days + floors * resolve_floor_ratio
    #
    # The ratio is the single most important number in the strategy layer. At
    # 1.0 every dungeon is exactly barely savable and nothing else can be. Above
    # roughly 1.5 the player can save any ONE dungeon comfortably but still
    # cannot save all of them -- which is where triage lives.
    resolve_base_days: float = 10.0
    resolve_floor_ratio: float = 1.6
    resolve_jitter: float = 0.15    # +/- fraction, rolled per dungeon

    #: A FALLEN CITY'S AND THE CATACLYSM'S TIMER: past the end of any run, so
    #: neither ever resolves. It was the `(999, 999)` on their `DUNGEON_SPECS`
    #: rows until 2026-10-16, when that field was removed; the game's
    #: `UCataclysmSurgeScheduler::FallenCityResolveDays` holds the same figure.
    fallen_city_resolve_days: float = 999.0

    # UNKNOWN #4 -- base city defense / population. Held in TIER_STATS.

    # UNKNOWN #5 -- empire points earned per dungeon cleared.
    # Not consumed by the strategy sim; recorded so the meta-progression
    # curve can be fitted from the same runs.
    empire_points_per_dungeon: dict[DungeonType, float] = field(default_factory=lambda: {
        DungeonType.BASIC: 1.0,
        DungeonType.QUEST: 3.0,
        DungeonType.FALLEN_CITY: 5.0,
        DungeonType.CATACLYSM: 25.0,
    })

    # =====================================================================
    # Structural rules
    # =====================================================================

    # The dungeon you are standing in has its timer PAUSED -- its residents are
    # busy fighting you rather than marching on the city. Every other dungeon
    # in the world keeps ticking.
    #
    # This makes entering a dungeon a guaranteed save rather than a gamble, so
    # the decision is pure opportunity cost: 30 days in here is 30 days the
    # other timers advance without you.
    timer_ticks_while_running: bool = False

    # After an ordinary dungeon hits its city undefeated, does it stay (with
    # its timer full again) or leave the map?
    #
    # IT LEAVES, SINCE 2026-10-12. The owner ruled on 2026-10-08, verbatim:
    # "Ordinary dungeons will do their city/population damage, and then
    # despawn. Quest dungeons will do their city/population damage, and either
    # refresh their timer and stay on that city, or potentially move to an
    # adjacent city. Fallen city dungeons don't have a resolution timer as
    # they're the enemies now."
    #
    # ONLY AN ORDINARY DUNGEON ON A STANDING CITY IS ASKED. This is read once,
    # as the last statement of `Simulation._resolve`, below the returns for a
    # Quest dungeon, a Fallen City dungeon and a city already fallen. A hit
    # that fells the city runs `_fall` first, and the fall absorbs the dungeon
    # as it always did. A death resolves through the same call, so the dungeon
    # the player died in leaves too. A dungeon carrying a Siege leaves like any
    # other and its daily damage stops with it. A dungeon that leaves is not a
    # clear: it adds nothing to the Cataclysm boss's floors.
    #
    # True IS THE MODEL AS IT WAS BEFORE 2026-10-12. What was written here
    # then was "Staying is what lets an ignored city actually die", and the
    # measurement agrees with it. EVERY CAMPAIGN FIGURE RECORDED BEFORE THAT
    # DATE WAS MEASURED WITH True, AND NO CONSTANT HAS BEEN RETUNED FOR False.
    # Measured on 2026-10-12 at these defaults with nobody entering any
    # dungeon, 500 campaigns a tier, 2,000 days: the path to the Pillar is
    # lost in 100.0% of campaigns at each of tiers 1 to 4 with True, and in
    # 15.0%, 37.6%, 81.0% and 95.8% of them with False. The `docs/DECISIONS.md`
    # entry of 2026-10-12 has the tables and what a first look at the surge
    # constants found.
    #
    # THE GAME HAS THIS RULE SINCE ITS LAYER OF 2026-10-13.
    # `tools/tests/test_an_ordinary_dungeon_leaves_in_the_model_and_in_the_game.py`
    # holds the two together.
    # `UCataclysmDayClock::bDungeonPersistsAfterResolve` is NOT
    # this setting and must not follow it: its false branch removes every
    # timer that ran out, whatever the kind of dungeon.
    dungeon_persists_after_resolve: bool = False

    # Does dying inside an ordinary dungeon resolve it at once? In the game it
    # does, since 2026-10-10 (issue #41): the dungeon's consequence lands on
    # its city exactly as when its timer runs out, the player leaves the
    # dungeon, and `death_day_cost` days are then charged. What becomes of the
    # dungeon is the setting above: it leaves the map, in this model since
    # 2026-10-12 and in the game since 2026-10-13. A Quest dungeon is the
    # setting below. A death in a Fallen City dungeon, which has no timer, costs
    # the days and takes nothing from any city. A death in
    # the Cataclysm dungeon ends the run whatever this is set to.
    #
    # False is the model as it was before 2026-10-12: a death cost days and
    # touched no city. EVERY CAMPAIGN FIGURE RECORDED BEFORE THAT DATE WAS
    # MEASURED THAT WAY, so set this False to reproduce one.
    #
    # Whether the resolved dungeon then stays is the setting above and not this
    # one. The two are separate so they can be measured apart.
    death_resolves_dungeon: bool = True

    # And does dying inside a Quest dungeon? THE OWNER, 2026-12-23, VERBATIM:
    # "also, dying causes the dungeon to resolve. You don't get progress points
    # if you die". What resolving means for one they said on 2026-10-08
    # (`Simulation._quest_hit`), so the death is exactly its timer running out:
    # its city is hit, its timer is full again and it may move. Read only with
    # the setting above on. False is the rule from 2026-10-09 until that day, a
    # judgement under the owner's delegation: such a death cost only the days.
    # EVERY CAMPAIGN FIGURE RECORDED BEFORE 2026-12-23 WAS MEASURED THAT WAY.
    death_resolves_quest_dungeon: bool = True

    # Do the days a walk spends run as the walk goes, or all at once when the
    # player leaves the dungeon?
    #
    # WHEN THE PLAYER LEAVES, SINCE 2026-10-24. The owner, verbatim: "all of
    # the resolutions and day/timer updates happen once a player leaves a
    # dungeon. So it's not like it will just end their run in the middle of a
    # dungeon if another dungeon was set to resolve in the middle of the run."
    # And on what comes first: "Clear counts, city still falls". So a walk
    # still costs its days, one a floor to begin with, but nothing happens in
    # the empire while it lasts; when it ends the clear is credited (or a death
    # resolves) and then the walk's days run in order, with the walked
    # dungeon's own timer still paused through them. A
    # death's own `death_day_cost` days come after. The game does the same:
    # `UCataclysmEmpireRun::SettleDaysOwed`.
    #
    # False is the model as it was before 2026-10-24, the days running as the
    # walk went. EVERY CAMPAIGN FIGURE RECORDED BEFORE THAT DATE WAS MEASURED
    # THAT WAY, so set this False to reproduce one.
    days_resolve_on_exit: bool = True

    # =====================================================================
    # Power and the forge
    # =====================================================================
    # Time and floors are separate currencies. A floor costs a day to begin
    # with, but a day can also be spent at the forge instead -- and the forge
    # does not defend anything. That is the decision the whole game is built on: make the item
    # and let a city burn, or keep slogging with the gear you have.

    # Which difficulty tier this run is played at. Sets the whole power scale
    # via scoring.PLAYER_MAX_SCORES.
    tier: int = 1
    # THE EIGHT CATACLYSMS. THIS IS A SET, NOT AN ORDER. Until issue #1338 the
    # engine took the first N entries of this tuple, so every campaign the model
    # ever ran faced Demonic, then Demonic and Death, and so on. The project
    # owner ruled on 2026-09-06 that the order is drawn per character, so
    # `engine.cataclysm_order_for` draws an order over this tuple and the
    # position of a name here means nothing.
    #
    # Moving up a tier adds a Cataclysm, and dungeons then draw from the
    # combined modifier pool of every ACTIVE Cataclysm. Two active types means
    # ~26 modifiers to roll from, which is what stops deep tiers running dry.
    # `active_cataclysm_count` is what implements the first half of that
    # sentence; before #1338 nothing did, and this comment described behaviour
    # the code did not have.
    CATACLYSM_ROSTER: tuple[str, ...] = ("Demonic", "Death", "War", "Pestilence",
                                         "Famine", "Celestial", "Chaos", "Void")
    # THE CATACLYSMS BUILT IN THE GAME, WHICH A CHARACTER DRAWS FIRST. The
    # project owner ruled on 2026-11-26, verbatim: "yeah only draw the ones that
    # are built. It's kinda pointless to test stuff that isn't even in the
    # game." So `engine.cataclysm_order_for` puts these before the rest, each
    # part in the order its shuffle gave it, and a tier no higher than this
    # many faces only built ones. Like the roster, a set and not an order.
    # Adding one when the game builds it is one line here and one in
    # `UCataclysmRoster::Built` (game/Source/CataclysmEmpire/Empire/
    # CataclysmRoster.cpp); `tools/tests/test_only_built_cataclysms_are_drawn_first.py`
    # holds the two equal. Set it to the whole roster to measure the draw from
    # before the ruling. DEMONIC, DEATH, WAR AND VOID: War was listed at first
    # and taken out the same day, the owner play-testing: "it put me in the war
    # cataclysm, which as far as i'm aware is not built yet", and put back on
    # 2026-12-03, when the owner chose "Count War as built now". The Void joined
    # on 2026-12-22, step 7b of the Void plan. The tests still hold the 2026-11-26 list unless they mark `real_built_list`
    # (the root `conftest.py`).
    BUILT_CATACLYSMS: tuple[str, ...] = ("Demonic", "Death", "War", "Void")

    # A dungeon carries one modifier per tier. Sacrificial dungeons start with
    # double that -- the player may sacrifice materials to shed the extra ones,
    # or keep them for bonus rewards.
    modifiers_per_tier: int = 1
    sacrificial_modifier_multiplier: int = 2

    # THE CORRUPTED STALKER IS GRANTED OUTSIDE THE SLOTS. Every dungeon has an
    # independent chance of carrying it, whatever its Cataclysm and sub-type,
    # Sacrificial and Cataclysm dungeons included; it is never drawn into a slot
    # and still adds its weight to the Modifier Score. The project owner decided
    # it on 2026-09-05 (`docs/DECISIONS.md`, "2026-09-05 (recorded 2026-10-24) --
    # The Corrupted Stalker is granted by a flat 5% chance on any dungeon,
    # outside the modifier slots"). The roll is on a stream of its own, ruled by
    # the coordinating session on 2026-10-25, so the shared `rng` does not move;
    # see `Simulation._carries_the_corrupted_stalker`. 0 turns it off.
    corrupted_stalker_chance: float = 0.05

    # Spawn distribution over dungeon subtypes. Every dungeon gets one: there
    # is deliberately no "None" entry here, because the owner ruled on
    # 2026-09-05 that every dungeon should have a sub-type. See
    # `scoring.SUBTYPE_WEIGHTS`, which is a DIFFERENT quantity -- how much
    # harder each sub-type makes a dungeon -- and which keeps its "None" entry,
    # because a dungeon entered outside a surge still has no sub-type.
    #
    # SIEGE IS 7.5 AND NOT 15 SINCE 2026-09-06, AND THE OTHER SIX ABSORBED THE
    # 7.5 IT GAVE UP. The owner ruled on issue #1349, verbatim, "Halve the rate
    # and cut the growth", after the dose-response curves in
    # `sim/analyse_siege_dose.py` showed a Siege at 15 in 100 taking the earned
    # Cataclysm dungeon -- the route this design treats as the ordinary way to
    # win -- from 84% of campaigns down to 8%. See `siege_damage_growth_per_day`
    # below for the other half of that ruling.
    #
    # COW LEVEL IS HELD AT 7 AND ONLY THE OTHER FIVE ABSORBED THE SLACK, SINCE
    # 2026-09-06. Applied literally, the rescale above lifted the Cow Level to
    # 7 * (100 - 7.5) / (100 - 15) = 7.617647, which rounds to 7.6 and lands
    # just ABOVE the Siege -- making the Siege the rarest thing a surge
    # produces and reversing an order the design gives a reason for. Nobody
    # chose that; it fell out of the arithmetic. Shown it, the owner delegated
    # the answer with one constraint, verbatim: "Your call, but the cow level
    # should be pretty rare" (issue #1369).
    #
    # SO THIS RESTORES A DECIDED NUMBER RATHER THAN INVENTING ONE. The 7 is the
    # value #1293 set when the table was rescaled to total 100, and it is what
    # "ridiculous amounts of loot" is paid for with. The Siege's 7.5 is the
    # owner's own ruling and is NOT touched here.
    #
    # THE FIVE ARE ROUNDED TO ONE DECIMAL RATHER THAN RESCALED EXACTLY, and that
    # follows the owner's own precedent: asked on 2026-09-05 which form a
    # rescale of this same table should take, they chose "clean round numbers"
    # over an exact proportional rescale (`docs/DECISIONS.md`, the #1293 entry).
    # Holding Siege at 7.5 and Cow Level at 7.0 leaves 85.5 for the other five,
    # whose old shares total 78, so the scale factor is 85.5 / 78 = 1.096154:
    # Timed and Horde 19.73, Elite and Volatile 16.44, Sacrificial 13.15.
    # Sacrificial takes the rounding remainder at 13.3 so the seven total
    # exactly 100.0, and the six that are not the Siege still total 92.5.
    SUBTYPE_SPAWN_WEIGHTS: dict[str, float] = field(default_factory=lambda: {
        "Timed": 19.7, "Horde": 19.7, "Elite": 16.4,
        "Volatile": 16.4, "Siege": 7.5, "Sacrificial": 13.3, "Cow Level": 7.0,
    })

    # WHICH SUB-TYPES A KIND OF DUNGEON MAY NOT ROLL. **TWO PAIRS, BOTH ON THE
    # CATACLYSM, AND THAT IS THE WHOLE RULE.** The project owner ruled the first
    # on 2026-09-06, verbatim: "Last stand is a cataclysm dungeon and should not
    # be allowed to roll as a cow level sub type." Asked how far to take it,
    # they answered "Only the one you ruled".
    #
    # THE SECOND, THE SIEGE, SINCE 2026-11-02: ruled by the coordinating session
    # under the owner's delegation for issue #1324 slice 6b, barred the same way
    # as the Cow Level. The earned boss stands on no city (the owner, that day,
    # verbatim "On no city (Recommended)"), and a Siege is the sub-type whose
    # whole effect is a daily bite on the city it stands on. Until then a
    # Cataclysm dungeon on the Pillar could roll one and bite the Pillar daily.
    # It bars the Last Stand too, which is the same kind of dungeon.
    #
    # SO THE OTHER 26 PAIRS STAY LEGAL AND NOTHING MAY BE INFERRED FROM THESE
    # ABOUT ANY OF THEM. Whether a Fallen City should be able to roll a
    # Sacrificial is unstated by omission rather than decided; issue #1333
    # raised it with a Quest Siege (now settled by `QUEST_SUBTYPE_BY_CATACLYSM`
    # below: a Quest dungeon does not roll at all), and #1342 asks the
    # related question about a Fallen City carrying a sub-type at all. A reader
    # adding a second row here is making a design decision, not a code one.
    #
    # A REFUSED SUB-TYPE IS REDISTRIBUTED ACROSS THE REST IN PROPORTION rather
    # than dropped, which is what `Simulation._roll_subtype` does with it: every
    # dungeon has a sub-type since issue #1293, so refusing one cannot mean
    # having none. It costs no extra draw either -- the roll is taken from the
    # shortened list, so the stream is left exactly where a full roll leaves it.
    #
    # THE GAME HOLDS THE SAME RULE in
    # `UCataclysmSurgeScheduler::CataclysmForbiddenSubType` and
    # `CataclysmAlsoForbiddenSubType`, read by `BarredSubTypeOn` and
    # `AlsoBarredSubTypeOn`; `tools/tests/test_dungeon_subtype_port.py` compares
    # the two and fails if either side moves.
    #
    # FROM 2026-10-16 TO THE NEXT COMMIT A SECOND ROW BARRED A QUEST DUNGEON
    # FROM THE SIEGE, as an interim rule; `QUEST_SUBTYPE_BY_CATACLYSM` below
    # replaced it the same day, and a Quest dungeon a surge makes no longer
    # rolls a sub-type at all.
    SUBTYPES_FORBIDDEN_ON: dict[DungeonType, tuple[str, ...]] = field(
        default_factory=lambda: {
            DungeonType.CATACLYSM: ("Cow Level", "Siege"),
        })

    # EACH CATACLYSM'S QUEST DUNGEONS ARE ONE SUB-TYPE, NOT ROLLED, since
    # 2026-10-16. The owner, that day, verbatim: "Oh I should be more clear.
    # War quest dungeons WILL be sieges. Each cataclysm's quest dungeons will
    # be one specific type." and "I really thought you would have picked horde
    # for dead rising... as the whole undead zombie swarm thing kinda makes
    # sense there. I assumed hell on earth would be Elite." Pestilence, Famine
    # and Chaos as the coordinating session proposed, confirmed by the owner;
    # Celestial and the Void take two NEW sub-types, Ascendant and Hollow, which
    # an ordinary dungeon never rolls (they are not in `SUBTYPE_SPAWN_WEIGHTS`)
    # and whose rules come in later commits; until then they are names only.
    # The model applies War's Siege now (it runs War as a Cataclysm); the game
    # follows in its own layer. A Quest dungeon made without a Cataclysm (a test,
    # or a sweep with none active) still rolls, as before.
    QUEST_SUBTYPE_BY_CATACLYSM: dict[str, str] = field(default_factory=lambda: {
        "War": "Siege",
        "Death": "Horde",
        "Demonic": "Sacrificial",  # Elite until issue #3028, below
        "Pestilence": "Timed",
        "Famine": "Sacrificial",
        "Chaos": "Volatile",
        "Celestial": "Ascendant",
        "Void": "Hollow",
    })

    # --- Demonic's Infernal Rifts (Hell on Earth, issue #51) ------------
    #
    # THE OWNER'S RULINGS OF 2026-11-24, on issue #51 (comment 7149391315), each
    # the option they chose, verbatim:
    #   Q1 "Rift = Quest dungeon (Recommended)": a Rift IS a Demonic Quest
    #      dungeon. Sealing one is one quest objective; it is Sacrificial
    #      (Elite until issue #3028), hits its
    #      city on its timer and moves when its city falls, as any Quest
    #      dungeon does.
    #   Q3/Q4 "Anywhere but the Pillar (Recommended)": it opens on any standing
    #      city but the Pillar, behind the front included, by the surge's tier
    #      weights (`SURGE_TARGET_WEIGHT`). Every 5 days from the day it opened,
    #      not reset when it moves, an unsealed Rift sends an ordinary Basic
    #      Demonic dungeon, made as a surge makes one, to an adjacent city a
    #      surge could target; nothing when no neighbour qualifies.
    #   Q5 "Every death, no gap (Recommended)": each death in a Rift brings an
    #      ordinary surge at once, with no least-interval brake.
    #
    # AND ON THE RIFT ITSELF, the same day, after the measurement of 4-floor
    # Rifts (issue #51, the newest comment), verbatim: "Rift are quest dungeons
    # yes, but we determined they have 4 pillars the player needs to destroy.
    # So... let's make them 4 floors?", "Keep the short timer for rifts. It's
    # only fair, it has 4 floors. If you keep on top of them it wont matter.",
    # and "No limit". So a Rift is exactly 4 floors, one altar on each, with the
    # quest timer of 4 floors and the enemies of an ordinary 4-floor dungeon; it
    # sends with no limit on how many of its dungeons stand.
    #
    # ITS MODIFIERS WERE ALWAYS EIGHT UNTIL ISSUE #3028. The owner, 2026-12-02,
    # verbatim: "I think instead they should just be sacrificial dungeons. Same
    # effect, less overwhelming on low tiers." So a Rift is a Sacrificial
    # dungeon and carries two modifiers a tier, as every Sacrificial one does.
    #
    # THE RIFTS SHIP ON, IN THE SAME CHANGE AS THE GAME'S (slice B2), ruled by
    # the coordinating session on 2026-11-24 "so the model and the game agree".
    # Off, nothing reads the switches below and a campaign is the one measured
    # before the Rifts existed. A campaign whose character never faces Demonic
    # is the same either way: the Rift code takes no draw unless Demonic sends a
    # Quest dungeon.
    demonic_rifts: bool = True
    #: Days between an unsealed Rift's dungeons, counted from the day it opened.
    #: The design's 5 (section XI). 0 sends none.
    rift_spawn_every_days: int = 5
    #: Whether a death in a Rift brings an ordinary surge at once.
    rift_death_brings_surge: bool = True
    #: A Rift is made as any Demonic Quest dungeon (depth rolled for its city)
    #: and then given exactly this many floors, whatever the empire tree adds;
    #: its walk and its reward are these floors. 4, ruled above. 0 keeps a Rift
    #: as deep as any Quest dungeon, the rule of comment 7149391315 before the
    #: owner chose 4.
    rift_floors: int = 4
    #: With `rift_floors` set, whether the Rift's quest timer is the one its
    #: rolled depth gives (True) or the one its own floors give (False, ruled:
    #: "Keep the short timer for rifts"). Quest timers scale with depth (the
    #: owner, 2026-10-16), so a short Rift's own timer runs out, and hits its
    #: city, far more often.
    rift_timer_from_quest_depth: bool = False
    #: With `rift_floors` set, whether the Rift's floors fight the enemies of
    #: its rolled depth (True: floor i fights floor ceil(i x depth / floors),
    #: kept as `Dungeon.strength_floors` for `combat.death_chance`) or their
    #: own, as an ordinary dungeon of that many floors (False, ruled: "(b) 8
    #: modifiers only").
    rift_strength_from_quest_depth: bool = False
    #: The highest difficulty tier at which a Rift never draws the Demonic
    #: Guide; above it a Rift draws it as any row. The owner, 2026-11-25,
    #: issue #51, verbatim: "Make demonic guide not spawn on the Rifts. It
    #: would be really annoying if you're trying to destroy a pillar and you
    #: can't because that guy will kill you if you let him get out of
    #: range.", and a moment later, "at least not on t1". 0 lets every Rift
    #: draw it. Ported to the game as
    #: `UCataclysmDungeonModifierRules::RiftWithoutTheGuideUpToTier`.
    rift_without_the_guide_up_to_tier: int = 1
    #: A Rift sends only while none of the dungeons it sent still stands.
    #: Recommended to the owner on 2026-11-24 against the board filling up
    #: under the 5-day spawn, and refused: "No limit". Kept so it can still be
    #: measured.
    rift_one_sent_at_a_time: bool = False

    # --- the Siege sub-type ----------------------------------------------
    #
    # THE ONE PLACE IN THIS MODEL WHERE DAMAGE IS STILL A SHARE OF A CITY'S
    # MAXIMUM, AND IT IS DELIBERATE. Issue #1327 turned every other city damage
    # number into points, because a share of the maximum divided out of how long
    # a city survived and made every city-health upgrade worthless. The project
    # owner was asked whether the Siege should follow and answered on
    # 2026-09-05, verbatim: "Keep it as a deliberate exception (Recommended)".
    #
    # THE REASON, AS IT WAS PUT TO THEM: a siege does not care how thick your
    # walls are. It makes the Siege the one threat that city-health investment
    # does not protect against, which gives the sub-type a situation of its own
    # rather than only a number of its own. The cost -- that a fully invested
    # city is still helpless against a siege -- was stated and accepted.
    #
    # SO A READER WHO FINDS A PERCENTAGE HERE HAS NOT FOUND AN OVERSIGHT.
    # `docs/DECISIONS.md` carries the same warning for the same reason.
    #
    # WHERE THESE NUMBERS COME FROM. The Siege row of the sub-type table in
    # `docs/Cataclysm_GDD_v2.md`: "Deals 1% damage to city defenses and
    # population per day while active. Increases in power by 2.5 points per day.
    # Pauses city upgrades. Max 1 per city." The game reads it the same way in
    # `CataclysmEmpireRun.h`; this model follows the game rather than the other
    # way round, which is the reverse of this project's usual direction.
    #
    # THE 1% IS UNTOUCHED BY THE RETUNE OF 2026-09-06 AND THAT IS DELIBERATE.
    # Issue #1349 moved the growth below and the spawn weight above; the owner's
    # ruling on it says outright that the 1% share of the maximum stays where
    # they put it on 2026-09-05.
    siege_defence_bite_per_day: float = 0.01
    siege_population_bite_per_day: float = 0.01

    # "Increases in power by 2.5 points per day", where the owner settled on
    # 2026-09-05 that its power is "the damage it does to the city/population".
    #
    # POINTS AND NOT A SHARE, so the growth bites hardest where the empire is
    # thinnest -- 2.5 points is 0.25% of an Outpost's defence and 0.0125% of the
    # Pillar's. It is also the half of a Siege that city health DOES protect
    # against, because a bigger pool absorbs the same points for longer.
    #
    # IT WAS 10 UNTIL 2026-09-06 AND THE OWNER CUT IT ON ISSUE #1349, verbatim
    # "Halve the rate and cut the growth". At 10 an unattended Siege emptied a
    # city in 14 / 23 / 34 / 47 days by size against a median walk of
    # 6 / 9 / 4 (the walk today, re-measured on 2026-12-30 with a Quest dungeon
    # in every surge; it was 6 / 15 / 4 from 2026-12-04, after issue #3037
    # made campaigns end at the boss fight, so that few surges reach a
    # Sanctuary and its median is Demonic's four-floor Rifts; `siege_urgency`
    # in `policies.py` has the measurement; it was 6 / 19 / 32 on 2026-11-26
    # after War left the built Cataclysms, and 8 / 23 / 37 on 2026-11-24, over 10,000
    # campaigns, seeds 0 to 9999, by the prose test's own method: its report
    # settings, no tree, `triage`, every dungeon recorded when it is made, with
    # an Outpost's ordinary dungeons 5 to 10 floors since issue #2749, Demonic
    # following the front line since the same issue, the surge rulings of issue
    # #2865 and Demonic's Rifts since issue #51; it was 9 / 25 / 40 on
    # 2026-11-19, and 9 / 23 / 35 earlier that day, with Demonic landing behind the line,
    # 14 / 23 / 35 on 2026-10-18 with an Outpost's dungeons 8 to 15,
    # 14 / 22 / 34 on 2026-10-12, 14 / 23 / 37 on the day of the cut and
    # 14 / 24 / 37 after issue #1432), so on the day of the cut the
    # player arrived on the day the city fell for the two
    # smaller sizes and after it had fallen for the third; at 2.5 it
    # takes 25 / 39 / 55 / 70. Damage dealt grows with the SQUARE of the days a
    # Siege has stood, so this number buys days back far more slowly than it
    # looks: halving it to 5 takes an Outpost only from 14 days to 19, while
    # quartering it reaches 25. That is why the ruling cut it to a quarter
    # rather than halving it, and why the damage scale was a poor lever on its
    # own AT THE OLD NUMBERS: halving all three constants there saved no cities
    # at all, 21.0 lost of 25 before and after. It is a better lever from here,
    # because the flat 1% share now carries relatively more of the damage --
    # re-measured after this change, halving all three gives 14.2 cities lost
    # against 16.3. Neither figure is a reason to move it; both are recorded so
    # the next reader does not carry the old one forward as a law.
    siege_damage_growth_per_day: float = 2.5

    #: "Max 1 per city". A refused roll is redistributed across the other
    #: sub-types, which is what makes the Siege share of dungeons that reach
    #: the map lower than its share of dungeons rolled.
    siege_max_per_city: int = 1

    # NOT MODELLED: "Pauses city upgrades." The model has no city upgrades to
    # pause. `LethalityRules.city_upgrade_slots` exists and nothing reads it,
    # which issue #318 already records. Stated here so the omission is a known
    # gap rather than a silent one.

    # Overwhelm -- see combat.py.
    overwhelm_rate: float = 0.25
    overwhelm_cap: float = 0.50
    # Per-floor death risk at 2x incoming damage. Small; it compounds by depth.
    per_floor_risk: float = 0.010
    boss_risk_multiplier: float = 6.0

    # Player power, expressed as fractions of the tier's power gap so the same
    # numbers work at every tier. Dungeon difficulty comes from scoring.py.
    power_start_frac: float = 0.35

    # CONTENT RELIEF AT TIER 2 AND UP: every enemy score is lowered by this many
    # tier widths in the comparison with the player's power, and nowhere else.
    # At tier t >= `content_relief_from_tier` it is
    #
    #     content_relief_tier_widths + content_relief_per_tier_widths x (t - 2)
    #
    # which is 0.19 and 0.32 at tiers 2 and 3, 0.45, 0.58, 0.71, 0.84 and 0.97 at
    # tiers 4 to 8, and 0 at tier 1. `Simulation.death_chance` and
    # `Simulation.dungeon_power` read it;
    # `scoring.py` is a copy of another repository's file and is not touched,
    # and the score a kill grants as experience is not lowered.
    #
    # WHY IT GROWS WITH THE TIER. The project owner, 2026-10-29, on issue #1425,
    # in three answers: "Check gear first", "Weaken tier content", "Relief grows
    # by tier". The Explorer tree as designed adds 20 floors a dungeon for each
    # active Cataclysm, and the active count is the tier, so its dungeons are
    # deeper at every tier; the relief a fully invested Explorer needs to have
    # one safe opening dungeon at the start of a tier rose by about 0.13 tier
    # widths a tier. The numbers are the coordinating session's, set above the
    # largest need measured at each tier. `docs/DECISIONS.md`, 2026-10-29.
    #
    # TIERS 2 AND 3 SINCE 2026-10-30. It began at tier 4 with 0.45, which left
    # tier 3 harder than tier 4: the project owner, "Wins fall every tier". The
    # same line continued down -- 0.45 - 0.13 at tier 3, 0.45 - 2 x 0.13 at tier
    # 2 -- was measured to give the fully invested Explorer wins that fall at
    # every step from tier 1 to tier 8; the coordinating session ruled it. Tier
    # 1 has none. `docs/DECISIONS.md`, 2026-10-30.
    #
    # THE GAME CARRIES THE SAME THREE NUMBERS in `UCataclysmEnemyScore`
    # (`ContentReliefTierWidths` and its neighbours) and does not apply them
    # yet: creature strength there does not follow the enemy score until issue
    # #1569. `tools/tests/test_content_relief_port.py` holds both.
    content_relief_tier_widths: float = 0.19
    content_relief_per_tier_widths: float = 0.13
    content_relief_from_tier: int = 2

    # The Cataclysm gets stronger as the run goes on. Without this, power is
    # never scarce, looting alone always suffices, and the forge is a trap that
    # only ever costs you cities. This is the treadmill that makes gear matter.
    #
    # Deliberately keyed to ELAPSED DAYS, not surge count. Keyed to surges, any
    # change to surge cadence silently rescales difficulty -- accelerating
    # surges would multiply the treadmill as well as the pressure, and the two
    # escalation modes stop being comparable.
    dungeon_power_escalation_per_100_days: float = 0.22

    # Power gained from equipping what drops, as a fraction of tier width per
    # floor. Deliberately NOT enough on its own to stay ahead of the treadmill.
    power_gain_per_floor_frac: float = 0.00032
    # Crafting materials banked per floor cleared.
    material_per_floor: float = 1.0

    # The forge. Far better power-per-day than looting, but it defends nothing
    # and it burns materials that only dungeon time can supply.
    #
    # 2 SINCE 2026-12-20: the 12 it was, times the game's
    # `UCataclysmForge::ForgeDaysFactor` of 0.2, rounded, at least 1 (the
    # game's `UCataclysmForge::RunDaysFor`). The owner, verbatim: "We should
    # lower the amount of days forge actions cost", then, from a list, "20% of
    # today, min 1 (Recommended)". The `analyse_*.py` scripts that pass 12
    # record the settings they were measured at and keep it.
    craft_days: int = 2
    craft_material_cost: float = 40.0
    craft_power_gain_frac: float = 0.05

    # Which difficulty mode this campaign is played in. A record of what the
    # numbers below were set to; `with_lethality` is what sets them together.
    # A test asserts the defaults here equal LETHALITY_RULES[STANDARD], so the
    # two cannot drift apart silently. Issue #289.
    lethality_mode: LethalityMode = LethalityMode.STANDARD

    # Dying costs days and the dungeon is not cleared. Set by the lethality
    # mode: Standard 5, Hardcore 10, Heretic 15.
    death_day_cost: int = 5
    # Policies refuse dungeons riskier than this.
    death_risk_tolerance: float = 0.35

    # Number of simultaneous Cataclysms this run. `None` means DERIVE IT FROM
    # THE DIFFICULTY TIER, which is what the design says and what this defaults
    # to: tier 1 faces one, tier 8 faces all eight.
    #
    # It defaulted to a flat 1 until issue #1338, with nothing anywhere deriving
    # it from the tier, so every figure the preset sweep ever produced -- at
    # every tier -- ran against a single Cataclysm. Read
    # `active_cataclysm_count` rather than this field; an integer here is an
    # override for a sweep that wants to vary the count on its own axis, which
    # `experiments.exp_surge_modes` does.
    active_cataclysms: int | None = None

    # The win condition, PER CATACLYSM. Every Cataclysm quest mechanic in GDD
    # XI reduces to "clear N quest dungeons, then the enemy capital opens", and
    # the design states a different N for each of the eight: 10 Rifts, 5 Seeds
    # of Undeath, 10 Essences of War, 5 vaccine steps, 5 Famine dungeons, 10
    # Heavenly Cores, 8 Pillars of Order, 5 Sealing Rituals.
    #
    # THE KEYS ARE `CATACLYSM_ROSTER`'S ENTRIES and every one of the eight is
    # present, which `quest_objectives_for` relies on rather than defaulting.
    # `docs/Cataclysm_GDD_v2.md` section XI states all eight and
    # `tools/tests/test_quest_objective_counts_are_stated.py` guards them there;
    # this is the model's copy and
    # `tools/tests/test_quest_counts_and_dungeon_senders.py` compares the
    # two.
    QUEST_OBJECTIVES: dict[str, int] = field(default_factory=lambda: {
        "Demonic": 10,
        "Death": 5,
        "War": 10,
        "Pestilence": 5,
        "Famine": 5,
        "Celestial": 10,
        "Chaos": 8,
        "Void": 5,
    })

    # SUPERSEDED BY `QUEST_OBJECTIVES` ABOVE AND KEPT ONLY AS A FALLBACK for a
    # Cataclysm the roster does not name. It was a flat 8 for every Cataclysm --
    # its own comment called that "the midpoint" of the stated numbers rather
    # than a ruling -- and every balance figure this project holds was measured
    # against it. The project owner ruled on 2026-09-06 that the counts differ
    # per Cataclysm and that the Cataclysm dungeon unlocks when HALF of the
    # active Cataclysms, rounded up, have had their own count met. See
    # `cataclysms_required` and `Simulation._maybe_open_cataclysm`.
    quest_objectives_required: int = 8
    # A quest dungeon that reaches the end of its timer may relocate (GDD
    # VIII: "refreshes and may move"). Since 2026-10-13 it hits its host
    # first; that is `quest_timer_hits_city` below and not this setting.
    quest_relocates: bool = True

    # Does a Quest dungeon's timer running out hit the city it stands on?
    #
    # IT DOES, SINCE 2026-10-13. The owner, 2026-10-08, verbatim: "Quest
    # dungeons will do their city/population damage, and either refresh
    # their timer and stay on that city, or potentially move to an adjacent
    # city." On 2026-10-09 the owner accepted a recommendation that a Quest
    # dungeon costs its city nothing, and the model kept that. On 2026-10-13
    # the owner accepted the coordinating session's recommendation, in that
    # session's words: a Quest dungeon HITS its city when its timer runs
    # out, at the size of an ordinary dungeon's hit for that city, then
    # refreshes or moves as before. That reverses the 2026-10-09 line.
    #
    # THE SIZE is the ordinary row of the host city's tier at a scale of
    # 1.0, times the tree's damage reduction. `Simulation._quest_hit` has
    # the readings taken. A city already fallen is hit by nothing. A death
    # inside a Quest dungeon still resolves nothing.
    #
    # False IS THE MODEL AS IT WAS BEFORE 2026-10-13: the timer refreshes,
    # the dungeon may move, and no city pays. With False no line of the hit
    # runs, so a campaign draws the stream it drew before.
    #
    # THE GAME HAS THIS RULE SINCE ITS LAYER OF 2026-10-13.
    # `tools/tests/test_a_quest_dungeons_timer_hits_in_the_model_and_in_the_game.py`.
    quest_timer_hits_city: bool = True

    # THE OTHER READING OF THE SIZE, FOR MEASUREMENT ONLY. True multiplies
    # a Quest dungeon's hit by its floors over the midpoint of the ordinary
    # row's floor range, which is how an ordinary dungeon's hit is scaled.
    # A Quest dungeon is deeper than an ordinary one of the same city, so
    # True makes its hit larger than an ordinary one: about 3.3 times on an
    # Outpost at the middle of both ranges (25 floors over 7.5) since the
    # Outpost's ordinary range became 5 to 10 (#2749), and 2.2 times (25 over
    # 11.5) when it was 8 to 15. The
    # accepted recommendation says "an ordinary dungeon's size" and False
    # is the reading taken: a labelled judgement, 2026-10-13.
    quest_hit_scales_with_depth: bool = False

    # Is a dungeon's hit sized by its natural floors, or by all its floors?
    #
    # BY ITS NATURAL FLOORS, SINCE 2026-10-13. The owner accepted the
    # coordinating session's recommendation that day, in that session's
    # words: a dungeon's hit is sized by its NATURAL floors, not the floors
    # the Explorer tree adds. Natural floors are the depth rolled from the
    # dungeon's row times its Cataclysm pattern's multiplier. The floors
    # the tree adds (`EmpireTree.floors_added`) are left out of the hit and
    # of nothing else: the walk, the timer, the power and the reward still
    # read the total.
    #
    # A TREE THAT REMOVES FLOORS NO LONGER SHRINKS THE HIT, by the same
    # sentence. That is a second change of behaviour the ruling's words
    # imply and did not spell out. It touches `Exclusionary Mapping` and
    # the presets with a negative `floor_delta`.
    #
    # False IS THE MODEL AS IT WAS: the hit is scaled by `floors`, tree
    # floors included. With no tree the two give the same campaign, bit for
    # bit. EVERY FIGURE RECORDED BEFORE 2026-10-13 FOR A TREE THAT MOVES
    # FLOORS WAS MEASURED WITH False.
    hit_scales_with_natural_floors: bool = True

    # NEVER BELOW HALF THE FLOORS A DUNGEON STARTED WITH. The owner, 2026-12-30,
    # of a character with a full tree walking tier 1 in 22 floors against 86:
    # "limiting how many floors you can reduce dungeons to". A dungeon's floors
    # after everything the tree takes off are at least this share of its
    # starting depth, rounded up (`fewest_floors`), and never less than one.
    # THE GAME: `UCataclysmSurgeScheduler::FewestFloorsFor`, where the city's
    # upgrades and the tree's floors are held to it together. The model has no
    # city upgrade that moves floors, so here it holds the tree alone. Until
    # that day the minimum was one floor: the owner, 2026-12-17, "So you can
    # lower it down to 1 floor and it would still take 25 days to run."
    #
    # NOT THE CATACLYSM BOSS DUNGEON, which stays as it was, and a Cow Level
    # was never lowered at all. 0.0 IS THE MODEL AS IT WAS: one floor.
    fewest_floors_share: float = 0.5

    #: The chance a Quest dungeon with somewhere adjacent to go actually goes.
    #:
    #: **THE DESIGN'S "MAY" IS A DIE ROLL AND NOT ONLY THE MAP.** Slice 4 of
    #: issue #1324 read "may move" as satisfied by adjacency: the dungeon moved
    #: whenever an exposed neighbour existed and stayed only when hemmed in. The
    #: project owner ruled otherwise on 2026-09-06, verbatim "A chance each
    #: time", and then chose the number, verbatim: "0.5".
    #:
    #: **BALANCE DID NOT CHOOSE IT AND NOTHING HERE SHOULD BE READ AS IF IT
    #: HAD.** `sim/analyse_quest_move_chance.py` measured 0, 0.25, 0.5, 0.75 and
    #: 1.0 over 10,000 campaigns in two disjoint seed blocks and every response
    #: variable was flat: the whole ladder spans 2.4 points of the earned win
    #: route in one block and 1.7 in the other, against a 2.7-point gap between
    #: the two blocks measuring the same thing. Paired seed by seed the largest
    #: split is z = 1.74, p = 0.08. The number came from the ruling. Do not
    #: re-derive the curve to justify it; issue #1324 records it.
    #:
    #: **HALF THE COIN IS NOT HALF THE TIMERS.** About a quarter of quest timers
    #: fire with nowhere adjacent to go whatever the coin says, so a Quest
    #: dungeon actually moves on roughly 38% of its timers rather than 50%.
    #: `docs/Cataclysm_GDD_v2.md` section VIII states both numbers for exactly
    #: that reason, with the conditions and the sample.
    #:
    #: **THAT FIGURE WAS 37% WHEN THE CHANCE WAS RULED AND THE GAME HAS SINCE
    #: CHANGED.** Tying the active Cataclysm count to the difficulty tier and
    #: opening the Cataclysm dungeon at half of them both shorten a campaign.
    #: Re-measured on the shipped code over four disjoint blocks of 1,000
    #: campaigns at the curve's own settings: 37.6% to 38.7% by block, 38.2%
    #: overall. The coin did not move -- take-up over the timers that had a
    #: choice is 49.8%.
    #:
    #: `UCataclysmSurgeScheduler::QuestMoveChance` is the game's copy and
    #: `tools/tests/test_surge_port.py` fails if the two drift.
    quest_move_chance: float = 0.5

    # The Last Stand. When a Sanctuary falls the Cataclysm can reach the Pillar
    # and comes to you: a stronger Cataclysm dungeon that absorbs every dungeon
    # still standing on the map as extra floors. There is no escaping it --
    # either you beat the Cataclysm or the run is over.
    last_stand_floor_bonus: int = 25
    last_stand_floors_per_absorbed: int = 5
    # The Last Stand is as strong as the ruin it grew out of. Arriving there
    # having thrown away sixteen cities should be a materially worse fight than
    # arriving having lost two -- otherwise the Last Stand launders bad play.
    last_stand_power_per_fallen_city: float = 0.05
    last_stand_floors_per_fallen_city: int = 4

    # THE LAST STAND'S DEPTH IS LIMITED FROM TIER 2, AND THE LIMIT GROWS WITH
    # THE TIER: at most 110 and 120 floors at tiers 2 and 3, then 125, 156, 188,
    # 219 and 250 at tiers 4 to 8 (125 + 31.25 x (tier - 4), rounded). Tier 1 has
    # no limit. `Simulation._open_last_stand` applies it after the three terms
    # above; the power increase per fallen city is not limited.
    #
    # WHY, TIERS 4 TO 8. At tiers 6 to 8 almost every run reaches the Last Stand,
    # and with 70 to 190 dungeons absorbed it was 500 to 1,100 floors deep and
    # never cleared, so those tiers could not be won at all. The project owner,
    # 2026-10-30, on the tiers 5-8 question: "Falling wins" -- the win rate falls
    # from about tier 4's down to a few percent at tier 8 -- which superseded
    # "about 1 in 7 at every tier" for the Last Stand. The coordinating session
    # set the shape: from tier 4, about 125 floors there to 250 at tier 8,
    # linear in the tier.
    #
    # WHY, TIERS 2 AND 3, the same day. Starting at tier 4 left tier 3 harder
    # than tier 4; the owner: "Wins fall every tier". 110 and 120 are not on the
    # tier 4-8 line (it would give 94 and 62, which measured too easy at tier 3);
    # they were measured with the relief at those tiers and keep the limit
    # growing with the tier. A table rather than a formula, because the values
    # below tier 4 are measured choices. `docs/DECISIONS.md`, 2026-10-30.
    last_stand_floor_cap_by_tier: dict[int, int] = field(default_factory=lambda: {
        2: 110, 3: 120, 4: 125, 5: 156, 6: 188, 7: 219, 8: 250,
    })

    # How much deeper the EARNED Cataclysm dungeon gets for each ordinary
    # dungeon the player has cleared. The design document: "Every dungeon
    # defeated adds one floor to the Cataclysm boss dungeon."
    #
    # ONLY ORDINARY DUNGEONS COUNT, which the owner settled on 2026-09-06:
    # "Only ordinary dungeons count (Recommended)". A Quest dungeon is the win
    # condition itself and retaking a fallen city is recovery rather than
    # progress, so neither makes the final fight harder. The consequence is
    # deliberate: PURSUING THE WIN CONDITION NEVER DEEPENS THE BOSS.
    #
    # IT DOES NOT APPLY TO THE LAST STAND. That fight is built from its own
    # bonuses above and nothing else; the owner settled that the same day: "No
    # -- the last stand replaces it". It is won 1 time in 54 on purpose, and
    # adding earned growth on top would have made a chosen number worse by
    # accident.
    cataclysm_floors_per_dungeon_cleared: int = 1

    # =====================================================================
    # THE CATACLYSM DUNGEON AS BOSS ARENAS, issue #3037 (ruled 2026-12-02 and
    # 2026-12-04; `docs/Proposal_Cataclysm_Boss_Room.md`). One arena per active
    # Cataclysm, the oldest's boss first and the newest's last. The earned boss
    # and the Last Stand both fight it; its walk is whatever `_walk_days` gives
    # for the arena count, because the owner ruled on 2026-12-04, verbatim:
    # "the day count for a cataclysm dungeon doesn't matter. Either you beat
    # it and move to the next tier, or you lose and have to restart that
    # tier". Its death chance is `combat.arena_death_chance`.
    #
    # THE FLOORS ABOVE STILL SET `Dungeon.floors`, which the game keeps until
    # slice S3 builds the arena room (ruled 2026-12-04, so no build between the
    # slices plays differently); in the model that number no longer reaches the
    # fight or the walk.
    #
    # An arena's death chance is min(0.95, per_floor_risk x M x (D - 1)), D the
    # Overwhelm damage multiplier against that arena's boss times
    # `contribution_growth` ** its contributions, M the last arena's or an
    # earlier arena's risk constant below. `per_floor_risk` is 0.010, so this is
    # the 0.01 x M of the 2026-12-04 measurement exactly, and a test that zeroes
    # it to make a fight safe makes this one safe too.
    #
    # THE LAST ARENA'S CONSTANT, 30, ruled by the coordinating session on
    # 2026-12-04 under the owner's "Keep today's win rate": measured on
    # development at ad2175131, 1,000 campaigns each, 30 kept the no-tree tier 1
    # win rate at 31.5% against today's 29.8%, and wins fell at every tier.
    final_arena_risk: float = 30.0
    # The earlier arenas' constant by tier: tier 2 needs its one earlier arena
    # harder for tier 2 to sit clearly below tier 1. A measured table.
    earlier_arena_risk_by_tier: dict[int, float] = field(default_factory=lambda: {
        2: 25.0, 3: 15.0, 4: 15.0, 5: 15.0, 6: 15.0, 7: 15.0, 8: 15.0,
    })
    # The danger one contribution adds to its boss: +2%. A proposal for tuning.
    contribution_growth: float = 1.02
    # Each arena's boss is scored as the last floor of a Cataclysm dungeon this
    # deep, whatever `Dungeon.floors` says. The middle of the old 100 to 150.
    arena_reference_floors: int = 125

    # HOW THE CATACLYSM BOSSES OPEN AND END THE RUN. "per_cataclysm", the
    # default since 2026-12-09: each Cataclysm opens its own boss dungeon when
    # its own quest count is met, that boss's death stops the Cataclysm and
    # removes its standing dungeons, and the run is won when the last one dies.
    # The project owner ruled it on 2026-12-06 (`docs/DECISIONS.md`, #3186 and
    # #3189). "half" is the rule it replaced -- one boss once half the faced
    # Cataclysms are finished, `cataclysms_required` -- kept so the comparison
    # in `analyse_per_cataclysm_bosses.py` and `experiments.py` can still run.
    boss_rule: str = "per_cataclysm"
    # A per-Cataclysm boss dungeon's depth. "scored", the default: the
    # `arena_reference_floors` its arena is scored and paid as, which is the
    # game's `FCataclysmDungeon::ArenaScoredAsFloors`, with no growth. The
    # coordinating session ruled it on 2026-12-09, revising "depth from today's
    # formula" because the game's boss depth drives neither its pay nor its
    # timer. "one_floor" is the 2026-12-06 measurement's judgement, kept for
    # the comparison. Read only under `boss_rule == "per_cataclysm"`; its walk
    # is one floor's under either.
    boss_depth: str = "scored"
    # WHAT A PER-CATACLYSM BOSS'S CLEAR PAYS. "split", the default: the one
    # boss dungeon's pay divided by the Cataclysms faced, so a run that kills
    # every boss is paid what one boss dungeon paid. The coordinating
    # session's ruling of 2026-12-07, approving this session's proposal for
    # slices S3 and S4 ("The empire points and the 125-floor pay are divided by
    # the number of Cataclysms faced"); confirmed 2026-12-09. The floors are
    # whole, as the game's `ClearPayFor` takes them: each boss pays
    # floor(`arena_reference_floors` / faced) and the boss whose death wins the
    # run pays the remainder too, so the floors sum to exactly 125. The empire
    # points are fractional in both halves and are divided exactly. "depth":
    # the floors are `floors` and the points whole, as the 2026-12-06
    # measurement paid them, for the comparison. Read only under `boss_rule`
    # "per_cataclysm".
    boss_pay: str = "split"
    # The Last Stand's contributions are its old floor terms at the same counts
    # (`last_stand_floor_bonus` and the two per-item terms above), set once when
    # it opens and limited by tier: the old floor limit less 100 at tiers 2 to 4,
    # half of that at tiers 5 to 8, measured to give the old ladder back. Tier 1
    # has no limit.
    last_stand_contribution_limit_by_tier: dict[int, int] = field(default_factory=lambda: {
        2: 10, 3: 20, 4: 25, 5: 28, 6: 44, 7: 60, 8: 75,
    })

    # EVERY QUEST DUNGEON CLEARED TAKES THE STRENGTH OF ONE ORDINARY DUNGEON OFF
    # THE LAST BOSS: the newest contribution its own Cataclysm sent, or the
    # next one it sends when it holds none. The project owner decided it on
    # 2026-12-23 for every Cataclysm alike (`docs/DECISIONS.md`). False is the
    # rule before it, for the comparison.
    quest_clear_weakens_boss: bool = True

    # Runs are long now that a 40-floor dungeon costs 40 days.
    max_days: int = 2500

    # =====================================================================
    # Tables
    # =====================================================================

    TIER_STATS: dict[CityTier, TierStats] = field(default_factory=lambda: {
        CityTier.OUTPOST:   TierStats(count=12, max_defense=1_000,  max_population=5_000),
        CityTier.BULWARK:   TierStats(count=8,  max_defense=3_000,  max_population=20_000),
        CityTier.SANCTUARY: TierStats(count=4,  max_defense=8_000,  max_population=60_000),
        CityTier.PILLAR:    TierStats(count=1,  max_defense=20_000, max_population=150_000),
    })

    # Floor ranges follow the stated intent: randomised within a range that
    # depends on both dungeon type and the tier of the host city.
    #
    # THE DAMAGE COLUMNS ARE POINTS AND PEOPLE, NOT FRACTIONS. Issue #1327. Each
    # one here is the fraction it replaced multiplied by that tier's base
    # maximum, so this table reproduces the old arithmetic exactly for a city at
    # its base size, and the change of shape can be measured on its own before
    # any number is chosen:
    #
    #   Outpost    10% of 1,000 =   100 defence,  5% of   5,000 =   250 people
    #   Bulwark     9% of 3,000 =   270 defence,  5% of  20,000 = 1,000 people
    #   Sanctuary   8% of 8,000 =   640 defence,  4% of  60,000 = 2,400 people
    #   Pillar      6% of 20,000 = 1,200 defence, 3% of 150,000 = 4,500 people
    #
    # TIMES 0.7 SINCE 2026-10-16, with the bigger waves above: 70 and 175 on an
    # Outpost, 189 and 700 on a Bulwark, 448 and 1,680 on a Sanctuary, 840 and
    # 3,150 on the Pillar. A Quest dungeon's hit reads these rows too.
    DUNGEON_SPECS: dict[tuple[DungeonType, CityTier], DungeonSpec] = field(
        default_factory=lambda: {
            # AN OUTPOST'S ORDINARY DUNGEON IS 5 TO 10 FLOORS SINCE ISSUE
            # #2749 (B9), ruled by the coordinating session on 2026-11-19; it
            # was 8 to 15. The owner found first-surge dungeons of 14 and 15
            # floors excessive on the weakest cities and asked for the
            # non-Quest ones to be lowered. `analyse_outpost_depth.py` is the
            # measurement the range was chosen from. The game's `SpecFor` holds
            # the same pair.
            (DungeonType.BASIC, CityTier.OUTPOST):
                DungeonSpec((5, 10),   70.0, 175.0),
            (DungeonType.BASIC, CityTier.BULWARK):
                DungeonSpec((15, 25),  189.0, 700.0),
            (DungeonType.BASIC, CityTier.SANCTUARY):
                DungeonSpec((25, 40),  448.0, 1_680.0),
            (DungeonType.BASIC, CityTier.PILLAR):
                DungeonSpec((40, 60),  840.0, 3_150.0),

            # A Quest dungeon's OWN rows carry no damage, and the game's
            # `SpecFor` holds the same zeros. Until 2026-10-13 this said
            # "Quest dungeons never resolve (GDD VIII) -- they refresh and
            # may move. Bites are zero; the timer is a relocation clock."
            # Since that date its timer running out hits its host with the
            # ORDINARY row of the host's tier, above, and these rows are not
            # read for it. `quest_timer_hits_city`. Since 2026-10-16 its timer
            # is rolled from its own depth as an ordinary dungeon's is; these
            # rows' deeper floor ranges are why a Quest dungeon waits longer.
            (DungeonType.QUEST, CityTier.OUTPOST):
                DungeonSpec((20, 30),  0.0, 0.0),
            (DungeonType.QUEST, CityTier.BULWARK):
                DungeonSpec((30, 45),  0.0, 0.0),
            (DungeonType.QUEST, CityTier.SANCTUARY):
                DungeonSpec((30, 50),  0.0, 0.0),
            (DungeonType.QUEST, CityTier.PILLAR):
                DungeonSpec((50, 70),  0.0, 0.0),

            # Fallen City floor minimums come straight from the GDD: 20/40/60.
            (DungeonType.FALLEN_CITY, CityTier.OUTPOST):
                DungeonSpec((20, 35),  0.0, 0.0),
            (DungeonType.FALLEN_CITY, CityTier.BULWARK):
                DungeonSpec((40, 60),  0.0, 0.0),
            (DungeonType.FALLEN_CITY, CityTier.SANCTUARY):
                DungeonSpec((60, 85),  0.0, 0.0),
            (DungeonType.FALLEN_CITY, CityTier.PILLAR):
                DungeonSpec((80, 120), 0.0, 0.0),

            (DungeonType.CATACLYSM, CityTier.PILLAR):
                DungeonSpec((100, 150), 0.0, 0.0),
        })

    # Which tier a surge prefers to hit. Higher weight = more likely.
    SURGE_TARGET_WEIGHT: dict[CityTier, float] = field(default_factory=lambda: {
        CityTier.OUTPOST: 5.0,
        CityTier.BULWARK: 3.0,
        CityTier.SANCTUARY: 1.5,
        CityTier.PILLAR: 0.0,   # the Pillar is only attacked in the Last Stand
    })

    # Chance a surge-spawned dungeon is a Quest rather than a Basic.
    quest_dungeon_chance: float = 0.12

    # EACH ACTIVE CATACLYSM SENDS QUEST DUNGEONS AT ITS TIER-1 RATE. A wave's
    # size grows with the active Cataclysms only as (sum of count_mult) to the
    # power `cataclysm_volume_exponent`, so a flat `quest_dungeon_chance` spread
    # over N of them gave each fewer quest dungeons as the tier rose: 0.99 per
    # later wave at tier 1, 0.53 at tier 8, against counts of 5 to 10 each.
    # When this is on, a surge's chance is
    #
    #     quest_dungeon_chance x max(1, N / that surge's volume)
    #
    # (`Simulation.quest_chance`), which leaves tier 1 where it was and is 0.22
    # at tier 8 with the average roster. Ruled by the coordinating session on
    # 2026-10-30 with the owner's "Falling wins"; `docs/DECISIONS.md`.
    quest_chance_per_cataclysm_held: bool = True

    # EVERY SURGE HOLDS AT LEAST ONE QUEST DUNGEON THAT STILL COUNTS: one sent by
    # an active Cataclysm whose objectives are not complete. The project owner,
    # 2026-12-27, verbatim: "Instead of making a guaranteed quest dungeon every 30
    # days, make it so at least one comes with every surge." When none before it
    # did, a surge's last dungeon is one: its own Cataclysm's when that one still
    # needs it, otherwise the one's furthest behind. Past
    # `quest_sieges_per_day_max` too, or a second surge on a day could bring none.
    # The game's `UCataclysmSurgeScheduler::RollWave`, `StillNeedingQuests`.
    surge_always_holds_a_quest: bool = True

    # A QUEST DUNGEON THAT CARRIES A SIEGE (War's, `QUEST_SUBTYPE_BY_CATACLYSM`)
    # NEVER LEAVES ON ITS OWN AND MOVES ON WHEN ITS CITY FALLS, so it bites
    # until the player clears it. Measured on 2026-10-16, about ten a War
    # campaign took the Explorer player at tier 1 from 49.8% won to 21.0% and
    # from 0.98 cities lost to 12.02. The owner chose, on 2026-10-17, verbatim:
    # "the first option, but make it up to 2 a wave. So they player isn't just stuck there forever waiting for the next surge to progress."
    # So: at most this many of them MADE ON ONE DAY (a further Quest roll for
    # that Cataclysm that day makes an ordinary dungeon instead), and each bites
    # this share of an ordinary Siege's daily damage, flat share and growth
    # alike. Its growth also counts only the days it has stood on the city it
    # stands on now (`Dungeon.days_on_its_city`), which is the third part of the
    # same choice.
    #
    # ONE DAY AND NOT ONE WAVE SINCE 2026-11-25 (issue #51 slice B4, the
    # coordinating session's W2): a city's fall to War makes one too
    # (`war_fall_makes_a_quest_siege`), and a fall is not a wave, so waves and
    # falls are counted together by the day. Named `quest_sieges_per_wave_max`
    # until then. Two waves on one day were already possible, a fall's and the
    # clock's, and could make four.
    quest_sieges_per_day_max: int = 2
    quest_siege_bite_scale: float = 0.25

    # A CITY'S FALL TO WAR STARTS THE NEXT SIEGE, since 2026-11-25 (issue #51
    # slice B4). The design's section XI: "Player cities become aggressive and
    # begin attacking each other", read as the War Quest Sieges being those
    # attacks, accepted by the owner on 2026-11-24 ("Your recommendations work
    # for all of those death/war questions"). When the hit that felled a city
    # was sent by War (W1), one War Quest Siege, a Quest dungeon counting toward
    # War's objectives (W3), is made for an adjacent exposed city that holds no
    # Siege, inside `quest_sieges_per_day_max` (W2). The game's
    # `UCataclysmEmpireRun::MakeWarQuestSiegeOnAFall`.
    war_fall_makes_a_quest_siege: bool = True

    # DEATH'S QUEST DUNGEONS ARE ABOMINATION LAIRS, since 2026-11-25 (issue #51
    # slice B5, with the simulation slice A2). The design's Dead Rising: "Cursed
    # Abominations spawn as cities fall, growing stronger with each subsequent
    # loss ... Each fallen city adds a more powerful Abomination." Accepted by the
    # owner on 2026-11-24 ("Your recommendations work for all of those death/war
    # questions"): Q6, a surge's Death Quest dungeon is a lair AND every city that
    # falls while Death is active adds one, placed as a fall moves a Quest
    # dungeon (`Simulation._quest_refuge`), with no cap (L2); Q7, its boss's
    # health and damage are multiplied by `abomination_step` once for every city
    # fallen when the lair appeared, the fall that made it included (L1), with no
    # cap. The coordinating session ruled L1 to L9 on 2026-11-25.
    death_lairs: bool = True

    # THE ABOMINATION'S STEP: the multiplier on a lair boss's health and damage
    # for each city fallen when the lair appeared. 1.10, A NUMBER FOR THE
    # OWNER'S PLAY TEST, set by the coordinating session on 2026-11-25: 2.6
    # times the base boss after ten falls, 6.7 after twenty. NOT SIZED BY THE
    # MODEL: the slice A2 sweep moved the tier 1 Death won share by at most 0.1
    # point between 1.00 and 1.25, so the L7 criterion (the largest step within 5
    # points) picked only the top of the range swept. Issue #2917.
    abomination_step: float = 1.10

    # AND ITS STEP FOR EACH ABOMINATION THE PLAYER HAS KILLED IN THIS RUN, on top
    # of the step above. The owner, 2026-12-24, verbatim: "Kinda feeds into the
    # idea that for each one you kill the next gets stronger." 1.10 is the
    # coordinating session's number. READ AS THE LAIR IS WALKED and not as it
    # appears, so a lair that stands already grows too: the count is
    # `Simulation.objectives_by_type["Death"]`. 1.0 switches it off.
    abomination_step_per_kill: float = 1.10

    # THE VOID ADDS STACKS AND DOES NO DAMAGE, since 2026-10-18. The owner,
    # 2026-10-16, verbatim: "All void dungeons when they resolve add 1-3 void stacks to a city instead of doing damage to the city or population and at 10 stacks the city is erased. So, maybe Hollow works, but we shouldn't just flat out erase a city if they player can't get to it in time."
    # Ruled by the coordinating session the same day: an ordinary Void dungeon
    # adds 1, 2 or 3 by the third of its row's depth its natural floors fall in;
    # a Void Siege's daily bite stays damage; a city that falls with fewer than
    # ten is not erased and can be retaken, and retaking it clears them.
    # False is the model as it was: a Void dungeon did ordinary damage and
    # marked its city to be erased by whatever felled it.
    void_dungeons_add_stacks: bool = True
    void_stacks_to_erase: int = 10

    # AND CLEARING ONE TAKES STACKS OFF, since 2026-12-21. The project owner
    # agreed that day to "Clearing a Void dungeon removes 1 stack from its
    # city. Clearing a Hollow removes 3.", verbatim: "I can agree with the how to
    # remove void stacks part, however once a city is lost to the void, it's gone
    # forever. It doesn't get the fallen city dungeon mechanic like the rest do."
    # Only from a city that still stands, and never below none
    # (`Simulation._remove_void_stacks`). 0 and 0 is the model as it was: nothing
    # but a retake took a stack off a city.
    #
    # AND THE SAME DAY THE OWNER RULED WHAT THE COORDINATING SESSION HAD ON
    # 2026-10-16, that a city felled with fewer than ten can be retaken,
    # verbatim: "They should be able to be retaken, as they weren't consumed by
    # the void. Otherwise you could have one void stack when the city falls and
    # lose it forever."
    void_stacks_a_clear_removes: int = 1
    void_stacks_a_hollows_clear_removes: int = 3

    # THE HOLLOW, THE VOID'S QUEST DUNGEON. The owner, 2026-12-23, "Your picks
    # work": `hollow_floors` floors, whatever the tree adds, as a Rift's; its
    # timer and its reward are those floors'. Its hit adds void stacks instead of
    # damage: 1 the first time its timer runs out, 2 the second,
    # `hollow_most_stacks_a_hit` from the third (`Simulation.hollow_hit_stacks`),
    # and it cannot take a city below `hollow_hit_cannot_erase_below` stacks to
    # the erase count in one hit. The owner, 2026-10-16, on the Void's Quest
    # dungeons: "So, maybe Hollow works, but we shouldn't just flat out erase a
    # city if they player can't get to it in time." NOT MODELLED: the
    # two seals the player holds on each of its floors. Until 2026-12-23 it had 20 to 50 floors and lost one a day.
    # THE ASCENDANT, CELESTIAL'S QUEST DUNGEON, APPROXIMATED, since 2026-10-19,
    # as the plan the coordinating session accepted on 2026-10-16 has it. Its
    # design is that each floor adds one more active Edict, up to 4; the model
    # has no Edicts, so each floor down to this many adds one average modifier's
    # score to the dungeon's modifier score, which is how the model makes a
    # dungeon more dangerous (a judgement standing in for the Edicts; the
    # Sacrificial's doubled modifiers are the precedent). Its Core on the last
    # floor, its Edicts growing 10% stronger a floor deeper, and the Edict it
    # leaves on its city after a hit are not modelled. 0 turns it off.
    ascendant_extra_modifiers_cap: int = 4

    hollow_floors: int = 4
    hollow_most_stacks_a_hit: int = 3
    hollow_hit_cannot_erase_below: int = 8

    tree: EmpireTree = field(default_factory=EmpireTree)

    # ---------------------------------------------------------------------

    def fewest_floors(self, starting_depth: int) -> int:
        """The fewest floors a dungeon of this starting depth can be made with.

        Half of it, rounded up, and never less than one: 5 keep 3, 10 keep 5,
        51 keep 26. `fewest_floors_share` has the ruling.
        """
        return max(1, math.ceil(starting_depth * self.fewest_floors_share - 1e-9))

    def spec(self, dtype: DungeonType, tier: CityTier) -> DungeonSpec:
        return self.DUNGEON_SPECS[(dtype, tier)]

    def last_stand_floor_cap(self, tier: int | None = None) -> int | None:
        """The most floors a Last Stand may have at `tier` (this campaign's when
        None), or None at a tier `last_stand_floor_cap_by_tier` does not name
        (tier 1). See the field."""
        tier = self.tier if tier is None else tier
        return self.last_stand_floor_cap_by_tier.get(tier)

    def last_stand_contribution_limit(self, tier: int | None = None) -> int | None:
        """The most contributions a Last Stand's bosses may take at `tier` (this
        campaign's when None), or None at tier 1, which has no limit."""
        tier = self.tier if tier is None else tier
        return self.last_stand_contribution_limit_by_tier.get(tier)

    def earlier_arena_risk(self, tier: int | None = None) -> float:
        """The risk constant of every arena but the last at `tier`; 0 at a tier
        the table does not name (tier 1, which has no earlier arena)."""
        tier = self.tier if tier is None else tier
        return self.earlier_arena_risk_by_tier.get(tier, 0.0)

    def content_relief(self, tier: int | None = None) -> float:
        """Tier widths taken off every enemy score at `tier` (this campaign's
        when None) in the comparison with the player's power. 0 below
        `content_relief_from_tier`; see the fields for the rule and its source."""
        tier = self.tier if tier is None else tier
        if tier < self.content_relief_from_tier:
            return 0.0
        return (self.content_relief_tier_widths
                + self.content_relief_per_tier_widths
                * (tier - self.content_relief_from_tier))

    def active_cataclysm_count(self) -> int:
        """How many Cataclysms are active at once in this campaign.

        THE DIFFICULTY TIER IS THE COUNT. `docs/Cataclysm_GDD_v2.md`, Game
        Start: a character faces one Cataclysm at first and every boss defeated
        adds one more, "so the player will eventually face all eight
        simultaneously". The tier is how many have been added, so tier N faces
        N. `sim/analyse_dungeons.py` has assumed exactly that since it was
        written; the engine was the one place that did not.

        `active_cataclysms` overrides it when it is set, for a sweep that wants
        the count as its own axis independent of the power scale.

        Clamped to at least 1 and at most the roster: `scoring` falls back to a
        tier width for anything outside 1..8, so a config can carry a tier this
        table has no ninth Cataclysm for.
        """
        count = self.tier if self.active_cataclysms is None else self.active_cataclysms
        return max(1, min(len(self.CATACLYSM_ROSTER), count))

    def quest_objectives_for(self, cataclysm: str) -> int:
        """How many quest dungeons THIS Cataclysm asks the player to clear.

        The design states a different count for each of the eight and
        `docs/Cataclysm_GDD_v2.md` section XI says the variation is deliberate:
        the project owner was asked whether to keep them or pick one number and
        answered "Keep the per-Cataclysm numbers".

        `quest_objectives_required` IS THE FALLBACK AND NOT THE RULE. It is the
        flat 8 every figure this project holds was measured against, and it is
        reached only for a name `QUEST_OBJECTIVES` does not carry -- which no
        entry of `CATACLYSM_ROSTER` is.
        """
        return self.QUEST_OBJECTIVES.get(cataclysm, self.quest_objectives_required)

    def quest_objectives_needed(self, cataclysm: str) -> int:
        """How many quest dungeons finish THIS Cataclysm in a run facing `active_cataclysm_count()` of them.

        THE DESIGN COUNT DIVIDED BY THE SQUARE ROOT OF THE CATACLYSMS FACED, ROUNDED UP. The project owner ruled it on
        2026-12-06 with the per-Cataclysm bosses (`docs/DECISIONS.md`, the entries of #3186 and #3189): a 10 asks for
        10, 8, 6, 5, 5, 5, 4, 4 at one to eight faced, an 8 for 8, 6, 5, 4, 4, 4, 4, 3, a 5 for 5, 4, 3, 3, 3, 3, 2, 2.

        FACED IS THE COUNT THE RUN BEGAN WITH, which `active_cataclysm_count` is: it reads the config and not the
        simulation's live list, so it does not change during a run. `quest_objectives_for` stays the design count.
        `UCataclysmRoster::QuestObjectivesNeededFor` is the game's copy.
        """
        full = self.quest_objectives_for(cataclysm)
        return math.ceil(full / math.sqrt(self.active_cataclysm_count()))

    def cataclysms_required(self) -> int:
        """How many of the active Cataclysms must be finished to open the boss.

        HALF, ROUNDED UP. The project owner ruled it on 2026-09-06, verbatim:

            "what if we did something a bit more creative. For instance
            something like, you have to meet the quest objectives for half of
            the cataclysms you're facing in order to unlock the cataclysm
            dungeon. So if you're facing 4, you have to complete 2 quests, 8
            would be 4. For odd numbers do something like 3 you need 2, 5 you
            need 3, 7 you need 4? Since what quest dungeons spawn during a
            surge, if any, is random, this might make it a bit more
            interesting."

        Every worked example is the ceiling of a half -- 3 to 2, 4 to 2, 5 to 3,
        7 to 4, 8 to 4 -- so that is what this computes. **THE ODD CASES ARE THE
        WHOLE POINT OF WRITING IT AS A CEILING**: floor and ceiling agree at 4
        and at 8 and disagree at 3, 5 and 7, so a test that exercises only even
        counts proves nothing about which of the two was implemented.

        AT ONE ACTIVE CATACLYSM IT IS ONE, so the rule reduces to the single
        count the design already describes rather than to zero, which a
        requirement of "half" taken literally would give and which would open
        the boss before the player had cleared anything.

        WHICH HALF IS NOT DECIDED HERE, and the ruling deliberately did not
        settle it. `Simulation._maybe_open_cataclysm` takes whichever ones the
        player happens to have finished, because the owner's reason for the rule
        was that what a surge lands is random; a player choosing a set in
        advance would need a commitment step the game has nowhere to put.
        """
        return -(-self.active_cataclysm_count() // 2)

    def cataclysms_to_win(self) -> int:
        """How many Cataclysms a run must finish to be won, at its start.

        EVERY ONE FACED under `boss_rule` "per_cataclysm", the default since
        2026-12-09: each finished Cataclysm opens its own boss, and the run is
        won when the last boss dies. Under the half rule, `cataclysms_required`.
        What a report labels `cats/N` with; a campaign's own live figure is
        `Simulation.cataclysms_to_finish`."""
        if self.boss_rule == "per_cataclysm":
            return self.active_cataclysm_count()
        return self.cataclysms_required()

    def with_tree(self, tree: EmpireTree) -> "TuningConfig":
        return replace(self, tree=tree)

    def with_lethality(self, mode: LethalityMode) -> "TuningConfig":
        """This config played in one of the three difficulty modes.

        Sets the mode AND every number the mode owns, together, because setting
        `lethality_mode` alone would label a config Heretic while it ran on
        Standard numbers. See `LethalityRules` for the two mode effects that
        have no model here and the one that is issue #318.
        """
        rules = LETHALITY_RULES[mode]
        return replace(self, lethality_mode=mode,
                       death_day_cost=rules.death_day_cost,
                       surge_dungeon_multiplier=rules.surge_dungeon_multiplier)


# =========================================================================
# Empire tree presets
# =========================================================================

TREE_NONE = EmpireTree(name="No tree")

# The Explorer branch of `docs/Empire_Development_Tree_Final.json` at full
# investment: every one of its 316 points spent. Issue #1386.
#
# HOW MUCH IT SPEEDS A DUNGEON UP. Every node in the Explorer branch that
# shortens every dungeon's walk with no condition on it. **ALL THREE ARE A
# PERCENTAGE OF THE DUNGEON'S RUN TIME AND NOT A NUMBER OF DAYS**, combined
# multiplicatively:
#
#   Pacing             10 points   -1% per point     0.99^10
#   Rapid Descent      10 points   -2.5% per point   0.975^10
#   Fleet Footed        1 point    -12%              0.88
#                                                    --------
#                              0.99^10 x 0.975^10 x 0.88 = x0.6178, 21 points
#
# **THE OWNER'S EDIT OF THE TREE, 2026-12-17, MOVED THIS FROM x0.5304.** Pacing
# went from -2.5% a point to "-1% Dungeon Run time per point (Min run time capped
# at half of the dungeons floors)", and every reduction is held to half the
# dungeon's base depth in the game (`FCataclysmDungeon::MinimumWalkDays`).
# Sovereign's Haste and Exclusionary Mapping became character experience nodes,
# which the game builds (slice 5 of that edit) and this simulation does not
# model, having no character experience, so this preset carries neither: no flat
# days per type, and 10 fewer floors removed. Tactical Entry
# became a floor rule -- a dungeon of 50 floors or more is made with half of them,
# before every other floor modifier -- and is still not modelled here, for the
# reason given below. `docs/DECISIONS.md`, 2026-12-17, has the entry.
#
# **OVERCLOCK (20 POINTS) AND TEMPORAL MASTERY (25 POINTS) WERE TWO MORE UNTIL
# 2026-12-06**, at 0.975^65 x 0.88 = x0.1697 over 66 points. The owner asked,
# "I think we need a few more floor reduction nodes in the explorer passive tree. Maybe replace a couple of
# the run time nodes." They became
# Charted Shortcuts and Collapsed Passages, floor nodes, below. `docs/DECISIONS.md`
# has the entry.
#
# **RAPID DESCENT IS THE FIFTH SINCE 2026-12-04.** Until then it took 0.1 days
# a point off the remaining walk for each floor cleared, which at its 10 points
# is the whole one-day-a-floor rate, so with it every dungeon walked in one day
# whatever its depth; this preset left it out as "neither a flat subtraction
# nor a scalar", so the simulation never had it while the game did. The owner
# ruled it "-2.5% per point" after a 20-floor dungeon walked in one day, and it
# joined the four above. `docs/DECISIONS.md`, 2026-12-04, has the entry.
#
# **THEY WERE A FLAT -60 DAYS UNTIL 2026-09-06 AND THE OWNER RULED THEM A
# PERCENTAGE**, verbatim "Change to a percentage", because a flat subtraction
# removes a fraction of the walk that depends on how deep the dungeon is: under
# the old numbers the shallowest ordinary dungeon was cut by 98% and the deepest
# by 67%, so every dungeon a surge could reach collapsed onto the one-day
# minimum and floor count stopped affecting pace at all. Issue #1383.
#
# **THE PER-POINT VALUES ARE NOT THE OWNER'S**; the owner ruled the shape only.
# They come from `sim/analyse_explorer_rate.py`, which computes the window they
# have to sit in -- a lower bound where the shallow end of the ordinary range
# falls back onto the one-day minimum, an upper bound from the ruling that a
# 50-floor dungeon reaches "a couple of days" with the whole stack -- and
# measures the campaigns. `docs/DECISIONS.md` carries the entry and the sources.
#
# **`run_days_flat` IS 0 AND `run_days_mult` CARRIES IT NOW.**
# `Simulation.run_days_for` subtracts the flat days first and multiplies second,
# which is the order Diablo 3's cooldown formula uses, so the two terms are not
# interchangeable: the flat part was `Sovereign's Haste` alone, and since
# 2026-12-17, when the game refused that node, there is none.
#
# TWO TERMS THIS USED TO COUNT AND SHOULD NOT HAVE. Before issue #1386 it
# removed 70 flat days rather than 60, and the two extra were:
#
#   * **Opportunist**, 5 points, whose own text is "Dungeons in cities with no
#     other active dungeons cost -1 day to run per point". That is a condition
#     on the board, and the list it sat in called itself unconditional.
#   * **The Delver**, -5 days, which is not in the Explorer branch at all. It is
#     one of three mutually exclusive options at the Tier 1 milestone capstone,
#     alongside The Aegis of Hope and The Hoarder, so a player who maxes this
#     branch does not have it unless they also spend that capstone on it.
#
# TWO FURTHER NODES CHANGE THE WALK AND ARE NOT FOLDED IN HERE, named so the
# omission is deliberate rather than missed:
#
#   * **Tactical Entry** (Explorer, 1 point) halved run days above 50 floors
#     until 2026-12-17, and since then halves the floors of a dungeon rolled
#     with 50 or more, before every floor modifier. Neither shape is one this
#     preset's two fields can hold: it applies to some dungeons and not others.
#   * **Imperial Roads** (Architect, 10 points) is Fallen City dungeons only,
#     and is in a different branch.
#
# THE FLOORS IT ADDS, which this preset credited the branch with none of:
#
#   Architect of Greed     20 points   +1 floor per point               +20
#   Deep Boring            10 points   +1 floor per point               +10
#   Infinite Depths        10 points   +2 per active Cataclysm type     +20
#   Architectural Insight  10 points   +1 per 10 Architect points        +0
#   Collapsed Passages     25 points   -1 floor per point               -25
#                                                                       ---
#                                                                       +25
#
# It was +40 until 2026-12-06, when Charted Shortcuts and Collapsed Passages
# replaced Overclock and Temporal Mastery, -5 until 2026-12-17, when
# Exclusionary Mapping's -10 became an experience node, which this simulation
# does not model, and +5 until 2026-12-30, when Charted Shortcuts (20 points,
# -1 floor a point) became Hunting Grounds, which raises the rank of a
# dungeon's Common enemies and takes no floor. THIS SIMULATION DOES NOT MODEL
# HUNTING GROUNDS: it has no enemy ranks, only a dungeon's power.
#
# **`Architectural Insight` IS ZERO BECAUSE THIS IS A PURE EXPLORER BUILD.** It
# pays +1 floor for every 10 points in the Architect branch, and this preset
# spends nothing there.
#
# **`Exclusionary Mapping` WAS COUNTED UNTIL 2026-12-17**, when the owner's edit
# made it "+1% character experience gain per point", which the game does not
# have. What follows is the reasoning for counting it while it removed floors. It was
# the one node that removes floors until 2026-12-06, when Charted Shortcuts and
# Collapsed Passages joined it; all three feed `Quality over Quantity`
# (+2% Magic Find per floor removed from the default depth), and a player with
# every point in the branch has it. `sim/analyse_explorer_shape.py` measures
# rows labelled `+50f` instead, which is the same three adding nodes with the
# three removing nodes left untaken; its printed output says so. **+50 is the
# added total and -5 is the net** (+40 until 2026-12-06), and the two are
# different builds rather than two answers to one question. Issue #1386 states +50 in a heading above a table that sums to
# +40, which is what asked the question.
#
# THIS IS THE TIER 1 FIGURE AND THE TIER IS NOT A DETAIL. `Infinite Depths`
# pays per ACTIVE CATACLYSM TYPE, and `TuningConfig.active_cataclysm_count` ties
# that to the difficulty tier, so the branch adds +25 floors at tier 1 and +165
# at tier 8 (+40 and +180 until 2026-12-06, -5 and +135 until 2026-12-17, 5 and 145
# until 2026-12-30). `EmpireTree` holds a float and `experiments.py` sweeps this preset
# across every tier, so it understates the branch everywhere above tier 1.
#
# **`Sovereign's Haste` IS NOT COUNTED SINCE 2026-12-17**, when the owner's edit
# made it a character experience node, which this simulation does not model;
# its per-type day fields
# are 0. What follows is the history of why this preset has per-type fields.
# **`Sovereign's Haste` WAS COUNTED, AND IT IS WHY THIS PRESET HAS PER-TYPE
# FIELDS.** The node (Explorer, 10 points) removes "-1 day from dungeon run time
# per point for each active Cataclysm type", capped at 30 -- so -10 days at one
# active type, -20 at two and -30 from three upwards. Issue #1386 left it out
# while counting `Infinite Depths`, which also pays per active type, and said so
# rather than hiding it. The project owner ruled on 2026-09-06, verbatim, "Make
# the presets hold per-tier values", rejecting both of the constant-level
# options; issue #1397 records what each cost.
#
# **SO THIS PRESET REMOVES 0 DAYS AT DIFFICULTY TIER 1 SINCE 2026-12-17.** Until
# then it removed 10, and all ten were `Sovereign's Haste`'s. Everything the
# branch does to a walk is the multiplier above. The flat total is 0 at tier 1,
# 0 at tier 2 and 0 from tier 3 upwards; it was 10, 20 and 30, where that node's
# own cap stopped it. Read `days_removed` and `floors_added` rather than the
# fields.
#
# A HISTORICAL NOTE, BECAUSE THE NUMBER 70 IS IN SEVERAL PLACES. Between issues
# #1386 and #1383 this preset removed 70 flat days at tier 1, and it had removed
# 70 before #1386 as well by a wrong route -- `Opportunist`, which is
# conditional on the board, plus `The Delver`, a Tier 1 capstone option in no
# branch at all. Two wrong terms had summed to the figure one missing right one
# would have given. Any campaign figure quoting 70 flat days is now stale
# whichever of the two 70s it came from.
TREE_EXPLORER_AS_DESIGNED = EmpireTree(
    name="Explorer maxed (as designed)",
    #: **NO UNCONDITIONAL FLAT DAYS AT ALL SINCE 2026-09-06.** Pacing, Rapid
    #: Descent and Fleet Footed are the multiplier below. Issue #1383. Temporal
    #: Mastery and Overclock were in it until 2026-12-06.
    run_days_flat=0.0,
    #: Pacing 10 at -1% a point, Rapid Descent 10 at -2.5% a point, and the
    #: Fleet Footed keystone at -12%. **WRITTEN AS THE PRODUCT RATHER THAN AS
    #: 0.6178**, so that changing a per-point value here cannot silently
    #: disagree with what the node descriptions in the design document say. It
    #: was 0.975^55 x 0.88 until Rapid Descent joined on 2026-12-04, 0.975^65 x
    #: 0.88 until Overclock and Temporal Mastery became floor nodes on
    #: 2026-12-06, and 0.975^20 x 0.88 = 0.5304 until Pacing became 1% a point
    #: on 2026-12-17.
    run_days_mult=0.99 ** 10 * 0.975 ** 10 * 0.88,
    #: NOTHING SINCE 2026-12-17: Sovereign's Haste, 10 points at -1 day per
    #: point per active type to 30, became a character experience node the game
    #: refuses. It was 10.0 and 30.0, the only conditional day node the model
    #: carried.
    run_days_flat_per_type=0.0,
    run_days_flat_per_type_cap=0.0,
    #: Architect of Greed +20, Deep Boring +10 and Collapsed Passages -25. It
    #: was +20 until 2026-12-06, -25 with Exclusionary Mapping's -10 until
    #: 2026-12-17, and -15 with Charted Shortcuts' -20 until 2026-12-30, when
    #: that node became Hunting Grounds.
    floor_delta=5.0,
    #: Infinite Depths, 10 points at +2 floors per point per active type.
    floor_delta_per_type=20.0,
)
# THE CHEAP HALF OF THE EXPLORER BRANCH: its three unconditional speed nodes and
# none of its five depth nodes. 21 of the branch's 316 points. Seven until the
# owner's edit of 2026-12-17 made Exclusionary Mapping an experience node, six
# until Charted Shortcuts became Hunting Grounds on 2026-12-30.
#
#   Pacing             10 points   -1% of dungeon run time per point
#   Rapid Descent      10 points   -2.5% of dungeon run time per point
#   Fleet Footed        1 point    -12% of dungeon run time, the keystone
#                      ---------
#                      21 points   0.99^10 x 0.975^10 x 0.88 = x0.6178
#
# **x0.5304 UNTIL THE OWNER'S EDIT OF 2026-12-17**, when Pacing became 1% a point.
#
# **UNTIL 2026-12-06 IT WAS 56 POINTS**: Temporal Mastery 25, Overclock 20,
# Pacing 10 and Fleet Footed, at 0.975^55 x 0.88 = x0.2186, without Rapid
# Descent. Temporal Mastery and Overclock became floor nodes that day (the
# owner's request for more floor reduction), and the coordinating session ruled
# the preset kept with the branch's remaining speed nodes, Rapid Descent
# included. Its multiplier is now the whole branch's.
#
# **A REAL PLAYER, AND THE ONE THE OWNER'S ORIGINAL COMPLAINT BELONGS TO.** Issue
# #1386 found that `TREE_EXPLORER_AS_DESIGNED` modelled exactly this sub-build
# while being named for the whole branch, and #1399 repaired that preset, which
# now carries the branch's depth nodes as well. What the repair left without a
# name is the sub-build itself: a player who buys the cheap speed nodes and
# stops. **Every "Explorer maxed" figure this project quoted before #1399
# describes this build rather than a fully invested player**, which is why it is
# kept rather than deleted.
#
# **IT REMOVES NO FLAT DAYS AT ALL AND ITS SPEED IS ENTIRELY `run_days_mult`.**
# The four nodes it is made of were fixed days until 2026-09-07. The project
# owner ruled them a percentage of run time on 2026-09-06, verbatim "Change to a
# percentage", and issue #1383 chose the values. The name is kept because the
# sub-build is still the branch's speed nodes and none of its depth nodes.
#
# WHY IT IS DEFINED HERE, FIELD BY FIELD, AND NOT COPIED FROM THE PRESET ABOVE.
# It lived in `sim/analyse_surge_cadence.py` as
# `replace(TREE_EXPLORER_AS_DESIGNED, ...)` until issue #1420 moved it here.
# `dataclasses.replace` carries across every field it is not told to change, so
# when issue #1397 gave the preset above a per-active-Cataclysm-type half for its
# days and its floors, the copy silently gained both:
#
#   * `Sovereign's Haste`, a fifth day-removal node worth ten more points, so no
#     longer 56 and no longer "the four";
#   * `Infinite Depths`, which puts **+20 floors on it at difficulty tier 1 and
#     +160 at tier 8** -- when having no depth nodes at all is its entire reason
#     for existing.
#
# Nothing failed. It kept running and kept producing figures under a comment that
# had become false, and a person reading the diff found it. Issue #1416 repaired
# the copy; issue #1420 removed the copy, which is this block.
#
# **+180 WAS THE WHOLE BRANCH'S FLOOR TOTAL AT TIER 8, NOT THAT NODE'S.** It
# was `Infinite Depths`'s 160 plus the tier-independent +20 the other four depth
# nodes gave. The comment this replaces stated the node as +180, which is issue
# #1427. From 2026-12-06 the total was +135: the 160 and the tier-independent
# -25 of the other six. From 2026-12-17 it was +145, Exclusionary Mapping's -10
# gone with the owner's edit, and since 2026-12-30 it is +165, Charted Shortcuts'
# -20 gone when it became Hunting Grounds.
#
# **EVERY FIELD IS WRITTEN OUT, INCLUDING THE TEN THAT SIT AT THEIR DATACLASS
# DEFAULT, AND THAT IS THE POINT RATHER THAN TIDINESS.** A field this build does
# not buy is stated as not bought, so the whole build is readable in one place
# and a field added to a NEIGHBOURING preset cannot reach it. The honest limit:
# a new field added to `EmpireTree` itself would still default here. This is a
# guard against inheritance from another preset, not against the dataclass
# growing, and `tools/tests/test_the_cheap_explorer_preset_matches_its_own_description.py`
# is what checks the build against the design document either way.
TREE_EXPLORER_DAY_NODES_ONLY = EmpireTree(
    name="Explorer day nodes only (#1386)",
    #: NO FLAT DAYS. `Sovereign's Haste` was the only flat-day node left in the
    #: branch since issue #1383, this build did not buy it, and since
    #: 2026-12-17 it is an experience node, which this simulation does not model.
    run_days_flat=0.0,
    #: Pacing 10 at -1% a point, Rapid Descent 10 at -2.5% a point, and the
    #: Fleet Footed keystone at -12%: **THE WHOLE BRANCH'S MULTIPLIER** since
    #: 2026-12-06. It was Temporal Mastery 25, Overclock 20 and Pacing 10 with
    #: Fleet Footed, 0.975^55 x 0.88, until those two became floor nodes, and
    #: 0.975^20 x 0.88 until Pacing became 1% a point on 2026-12-17. Written as
    #: the product rather than as 0.6178 for the same reason as the preset above.
    run_days_mult=0.99 ** 10 * 0.975 ** 10 * 0.88,
    #: `Sovereign's Haste` unbought, so there is no per-type day term and no cap
    #: to apply to one. A cap of 0 means no cap.
    run_days_flat_per_type=0.0,
    run_days_flat_per_type_cap=0.0,
    #: **NONE OF THE BRANCH'S SIX DEPTH NODES.** Architect of Greed, Deep
    #: Boring, Infinite Depths, Architectural Insight, Charted Shortcuts and
    #: Collapsed Passages are all unbought (and Exclusionary Mapping, a depth
    #: node until 2026-12-17, is an experience node this simulation does not
    #: model), so this
    #: build's dungeons are exactly the depth
    #: `DUNGEON_SPECS` gives them, at every tier alike.
    floor_delta=0.0,
    floor_delta_per_type=0.0,
    #: Nothing at all in the Architect branch, which is where every city node
    #: this model carries lives.
    city_damage_mult=1.0,
    city_damage_mult_per_type=1.0,
    city_health_mult=1.0,
    #: No timer nodes.
    resolve_bonus_days=0.0,
    surge_bonus_days=0.0,
)

# Every multiplicative city damage-reduction node in the Architect branch of
# `docs/Empire_Development_Tree_Final.json`, at full investment, for a Sanctuary
# next to the Pillar holding 2+ upgrades. THE NODE NAMES ARE HERE ON PURPOSE:
# the previous list was bare numbers, and checking it against the graph is what
# found that one factor matched no node at all. Issue #1288.
#
#   Urban Fortification    0.96^15    0.5421   -4% per point, 15 points
#   Sovereign's Might      0.99^25    0.7778   -1% per point, 25 points
#   Siege Resistance     0.9867^15    0.8180   -1.33% per point, 15 points
#   Fortified Pillar       0.98^10    0.8171   -2% population loss, within 2 rings
#   Global Vigilance       capped     0.8500   -1% per dungeon cleared, 15% cap
#   Civil Defense         0.985^10    0.8597   -1.5% per point, 15 points
#   Structural Integrity  0.985^10    0.8597   -1.5% per point, 10 points
#   Supply Lines          0.985^10    0.8597   -1.5% per point, adjacent to Pillar
#   Iron Will              0.99^15    0.8601   -1% per point, 15 points
#                                     ------
#                                     0.1309
#
# **IMPERIAL COMMAND LEFT THIS PRODUCT ON 2026-12-17**, at a flat 0.6000 ("40%
# less surge damage, 2+ upgrades"), when the owner's edit made it "Cities can now
# have up to 5 upgrades": two more upgrade slots on every city, which the game
# built the same day (slice 3 of that edit) and this model does not count, since
# it does not read city upgrade slots at all. The product was 0.0785 with it;
# 0.0785 / 0.6 = 0.1309 without. The 0.0766
# that the paragraphs below reconcile against is the product with it, at one
# active type.
#
# **`Unyielding Defense` IS NO LONGER IN THAT PRODUCT AND IS A PER-TYPE FIELD
# INSTEAD.** It is -0.5% per point across 5 points and it "Stacks once per
# active type", so it is 0.995^5 per type: 0.9752 at one, and 0.995^40 = 0.8183
# at all eight. It was folded in at 0.995^5 -- one active type -- and nothing
# said so, which is half of what issue #1397 is about. The product above is now
# the tier-independent part, and 0.0785 x 0.9752 reproduces the 0.0766 this
# constant carried, so no balance figure measured at tier 1 moves for this node.
#
# `Reclaimer's Resolve` is excluded: +1% per distinct city reclaimed has no value at full
# investment, because it depends on how the run went rather than on the tree.
#
# WHAT THIS DELIBERATELY DOES NOT INCLUDE. Seven further Architect nodes raise
# how much damage a city can ABSORB -- 6.54x for this same Sanctuary. The model
# has no field for that and this lever does not stand in for it: the project
# owner ruled on 2026-09-05, verbatim "Damage reduction only, 0.0766". Issue
# #1319 is the gap. The previous value of 0.023 carried an untraceable 0.25
# factor that may have been an attempt to fold that axis in here; folding two
# axes into one number is what made it untraceable.
# The city-health nodes, for the SAME scenario as the multiplier above -- a
# Sanctuary next to the Pillar. Issue #1319. Summed as increases, which is this
# project's convention for an increase.
#
#   Masonry Techniques    +150%   +10% per point x15, Bulwarks and Sanctuaries
#   Reinforced Walls      +120%   +8% per point x15, all cities
#   Monument Building     +100%   +10% per point x10, Sanctuaries
#   Beacon of Hope         +50%   within 2 rings of the Pillar; a Sanctuary is
#                                 in ring 1
#   Foundation             +50%   +5% per point x10, unrestricted
#   Imperial Decree        +20%   also -10% population, which is not modelled
#                          ----
#                          5.90x
#
# `Fortified Gates` is EXCLUDED and is the reason this number is not 6.54. It
# grants +8% per point across 8 points, but only "for Outposts", and this
# scenario is a Sanctuary. A first count of these nodes matched descriptions for
# a percentage without reading the tier they apply to and produced 6.54; the
# same class of mistake as the untraceable factor issue #1288 removed.
#
# ONE NUMBER WHERE THE TREE HAS PER-TIER RULES. Three of these six apply only to
# some tiers, and this lever multiplies every tier alike, so an Outpost is
# credited with Masonry, Monument Building and Beacon of Hope that it does not
# get, and is not credited with Fortified Gates that it does. `city_damage_mult`
# already makes the same simplification for the same reason. Making both levers
# per-tier is a larger change and is not part of #1319.
TREE_ARCHITECT_AS_DESIGNED = EmpireTree(
    name="Architect maxed (as designed)",
    #: Every damage-reduction node EXCEPT `Unyielding Defense`, which is below.
    #: `0.0785 x 0.995^5` is the 0.0766 this held before issue #1397. **DIVIDED
    #: BY 0.6 SINCE 2026-12-17**: Imperial Command's 40% less surge damage left
    #: the tree with the owner's edit that day.
    city_damage_mult=0.0766 / 0.995 ** 5 / 0.6,
    #: `Unyielding Defense`, multiplied in once per active Cataclysm type.
    city_damage_mult_per_type=0.995 ** 5,
    city_health_mult=5.90,
    #: `Strategic Reserve` alone: "+1 Day to all dungeon Resolution Timers per
    #: point", 10 points, and the only resolution-timer node in the Architect
    #: quadrant that applies to every city.
    #:
    #: THIS WAS 13.0 UNTIL ISSUE #1409, and 13.0 was neither scenario's answer.
    #: It was `Strategic Reserve` plus `Emergency Shelters`, whose own text says
    #: "+3 Days to Resolution Timers FOR OUTPOSTS" -- while `Border Patrol`, an
    #: Outposts-only node of the same shape worth 5, was left out. So the preset
    #: counted one Outposts-only node and excluded the other, for one city.
    #:
    #: THE SCENARIO DECIDES IT, AND THE PRESET ALREADY STATES ITS SCENARIO TWICE.
    #: A Sanctuary next to the Pillar. `city_health_mult` above says so in terms
    #: and excludes `Fortified Gates` for exactly this reason. Under that
    #: scenario the answer is 10.0; under an Outpost scenario it would be 18.0,
    #: which is `Strategic Reserve` 10 plus `Emergency Shelters` 3 plus `Border
    #: Patrol` 5. This is a consistency correction inside a scenario the project
    #: had already chosen, not a balance decision.
    #:
    #: THE OTHER THREE TIMER NODES ARE CORRECTLY ABSENT. `Bastion Spirit` scales
    #: with points spent in the Explorer tree and a pure Architect build spends
    #: none; `Martial Law` is conditional on city health during the run; and
    #: `Scorched Earth` is an action a player takes, not a passive.
    resolve_bonus_days=10.0,
)

# Alternative: delete every flat day-reduction node and move that power onto
# floor count instead. Because one floor is one day, this still speeds runs up
# -- but it costs reward, so it cannot be a free win.
TREE_EXPLORER_VIA_FLOORS = EmpireTree(
    name="Explorer via floors (-25 floors)",
    floor_delta=-25.0,
)

# The same branch pushed the other way: buy depth, pay time.
TREE_EXPLORER_DEEP = EmpireTree(
    name="Explorer via floors (+30 floors)",
    floor_delta=+30.0,
)

# A conservative whole-tree budget: modest multiplicative speed, clamped city
# damage reduction, small timer padding.
TREE_PROPOSED_FIX = EmpireTree(
    name="Proposed budget (x0.85 time, x0.55 dmg)",
    run_days_mult=0.85,
    city_damage_mult=0.55,
    resolve_bonus_days=5.0,
    surge_bonus_days=10.0,
)

#: EVERY SHIPPED PRESET, so a test can walk them all. NOT WHAT THE BALANCE
#: REPORT COMPARES: that is `experiments.PRESETS`, which chooses what section 7
#: pays campaigns for. Issue #1440 found the two lists read as one.
TREE_PRESETS = [
    TREE_NONE,
    TREE_EXPLORER_AS_DESIGNED,
    TREE_EXPLORER_DAY_NODES_ONLY,
    TREE_EXPLORER_VIA_FLOORS,
    TREE_EXPLORER_DEEP,
    TREE_ARCHITECT_AS_DESIGNED,
    TREE_PROPOSED_FIX,
]
