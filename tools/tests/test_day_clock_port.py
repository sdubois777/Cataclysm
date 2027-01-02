"""The Unreal day clock's constants must match the simulation's.

WHY THIS EXISTS AT ALL. `UCataclysmDayClock` in the `CataclysmEmpire` module is a
port of `sim/cataclysm_sim/engine.py` and `config.py`. Two copies of a number are
two numbers, and this repository has already learned what happens next: the power
model in `sim/cataclysm_sim/scoring.py` silently drifted from its own source
twice, which is why `CLAUDE.md` carries a rule about it and why
`sim/verify_scoring_port.py` exists.

WHY IT READS THE C++ RATHER THAN A GENERATED TABLE. The same reason
`test_power_score_port.py` does: these numbers have an authoritative home in
`sim/cataclysm_sim/config.py` and putting them in the design workbook as well
would make a third copy. Parsing source is cruder than reading a table, and the
alternative is no guard at all.

WHAT IT DOES NOT CHECK. That the clock behaves -- that a day moves every timer
but one, that a resolve happens once. Those are Unreal automation tests under the
`Cataclysm.DayClock` prefix. A test written against a constant cannot notice that
the constant is wrong, and a test that reads the constant out of the source
cannot notice that the code ignores it, so both halves are needed.
"""

from __future__ import annotations

import math
import pathlib
import re
import struct

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]

CLOCK_HEADER = (REPO_ROOT / "game" / "Source" / "CataclysmEmpire" / "DayClock"
                / "CataclysmDayClock.h")

LETHALITY_HEADER = (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character"
                    / "CataclysmLethality.h")


def read(path: pathlib.Path) -> str:
    if not path.is_file():
        pytest.skip(f"{path.name} is not present")
    return path.read_text(encoding="utf-8")


def constant(text: str, name: str, pattern: str) -> str:
    """One `static constexpr` value out of a header, by name."""
    match = re.search(
        rf"static\s+constexpr\s+\w+\s+{name}\s*=\s*({pattern})\s*;", text)
    if not match:
        pytest.fail(f"could not find {name} in {CLOCK_HEADER.name}; "
                    "has it been renamed?")
    return match.group(1)


@pytest.fixture(scope="module")
def clock_source() -> str:
    return read(CLOCK_HEADER)


@pytest.fixture(scope="module")
def model():
    from cataclysm_sim.config import TuningConfig
    return TuningConfig()


class TestWhatAFloorCosts:
    def test_a_floor_costs_the_same_number_of_days_in_both(
            self, clock_source, model):
        """What a floor costs before anybody has invested. One day is the
        starting rate on both sides, and neither side lowers it: the game's
        reductions live on a city, and the model has no upgrades at all."""
        unreal = float(constant(clock_source, "DaysPerFloor", r"[0-9.]+f?")
                       .rstrip("f"))
        assert unreal == pytest.approx(model.days_per_floor), (
            f"Unreal has {unreal}, the model has {model.days_per_floor}")

    def test_the_tree_takes_half_at_the_most_and_a_walk_is_the_same_whole_days_in_both(
            self, clock_source, model):
        """The game's walk ends in `EffectiveWalkDaysFor` and its least in `MinimumWalkDays`; both are worked out here as
        they stand there, in the game's 32 bits, and every share on every depth gives the model's whole days, whatever the
        dungeon drew for the part of a day left over. The model's ceiling of 400 days has no half in the game: no dungeon
        there is as deep."""
        from cataclysm_sim.config import EmpireTree, TuningConfig
        from cataclysm_sim.engine import Simulation

        most = float(constant(clock_source, "MostRunTimeRemoved", r"[0-9.]+f?").rstrip("f"))
        assert most == model.run_time_removed_most
        empire = REPO_ROOT / "game" / "Source" / "CataclysmEmpire" / "Empire"
        run = read(empire / "CataclysmEmpireRun.cpp")
        assert "return FMath::Max(Dungeon.MinimumWalkDays(), Whole);" in run
        assert "const float Nearest = FMath::RoundToFloat(Days);" in run
        assert re.search(r"Whole = FMath::IsNearlyEqual\(Days, Nearest, Thousandth\) \? Nearest\s+: FMath::FloorToFloat\(Days "
                         r"\+ LeftoverDayDrawOf\(Dungeon\)\);", run)
        assert "const float Days = Stored * (1.0f - RunTimeRemovedFrom(Dungeon));" in run
        slack = re.search(r"constexpr float Thousandth = ([0-9.]+)f;", run)
        least = re.search(r"return FMath::Max\(([0-9.]+)f, FMath::CeilToFloat\(\(1\.0f - UCataclysmDayClock::MostRunTimeRemoved\) "
                          r"\* Counted \* UCataclysmDayClock::DaysPerFloor\)\);", read(empire / "CataclysmSurge.cpp"))
        assert slack and least and float(least.group(1)) == model.run_days_min

        def f32(value: float) -> float:
            return struct.unpack("f", struct.pack("f", value))[0]

        for percent in range(51):
            share = percent / 100
            sim = Simulation(TuningConfig().with_tree(EmpireTree(name="r", run_time_removed=share)), seed=0)
            for floors in range(1, 31):
                days = f32(floors * f32(1.0 - f32(share)))
                nearest = math.floor(f32(days + 0.5))
                whole = abs(f32(days - nearest)) <= f32(float(slack.group(1)))
                # NO DRAW AT A PART'S OWN EDGE: a share has two decimals here and a depth none, so no part is .125 or .875.
                for draw in (0.0, 0.125, 0.375, 0.625, 0.875, 0.999):
                    walk = max(float(least.group(1)), math.ceil((1.0 - most) * floors),
                               nearest if whole else math.floor(f32(days + f32(draw))))
                    assert walk == sim.run_days_for(floors, draw), (percent, floors, draw, walk, sim.run_days_for(floors, draw))


class TestTheResolveTimer:
    def test_the_base_matches(self, clock_source, model):
        unreal = float(constant(clock_source, "ResolveBaseDays", r"[0-9.]+f?")
                       .rstrip("f"))
        assert unreal == pytest.approx(model.resolve_base_days), (
            f"Unreal has {unreal}, the model has {model.resolve_base_days}")

    def test_the_ratio_matches(self, clock_source, model):
        """The single most important number in the strategy layer, in the
        simulation's own words."""
        unreal = float(constant(clock_source, "ResolveFloorRatio", r"[0-9.]+f?")
                       .rstrip("f"))
        assert unreal == pytest.approx(model.resolve_floor_ratio), (
            f"Unreal has {unreal}, the model has {model.resolve_floor_ratio}")

    def test_the_ratio_is_above_one(self, clock_source):
        """At exactly 1.0 the timer and the walk are the same length, so every
        dungeon is barely savable and nothing else can be. The margin above 1 is
        where triage lives."""
        unreal = float(constant(clock_source, "ResolveFloorRatio", r"[0-9.]+f?")
                       .rstrip("f"))
        assert unreal > 1.0


class TestTheTwoStructuralRules:
    def test_the_dungeon_being_walked_does_not_tick_in_either(
            self, clock_source, model):
        unreal = constant(clock_source, "bTimerTicksWhileRunning", r"true|false")
        assert (unreal == "true") == model.timer_ticks_while_running, (
            f"Unreal has {unreal}, the model has "
            f"{model.timer_ticks_while_running}")

    def test_the_clock_refills_every_timer_and_is_not_held_to_the_model(
            self, clock_source, model):
        """REPOINTED ON 2026-10-12. It was
        `test_a_resolved_dungeon_persists_in_both` and held the clock's
        constant equal to `TuningConfig.dungeon_persists_after_resolve`.

        THE TWO ARE NO LONGER THE SAME QUESTION. The model's setting is now
        False: an ordinary dungeon leaves after it hits its city, by the
        owner's ruling of 2026-10-08. It is read only for an ordinary dungeon
        on a standing city. The clock's constant is about every timer of every
        kind, and its false branch in `UCataclysmDayClock::AdvanceDay` removes
        each one that ran out. Flipping it to follow the model would take the
        timers of Quest dungeons and Dungeon Cities while those dungeons stay
        listed, so a Quest dungeon would never relocate again.

        THE GAME HAS THE RULE SINCE ITS LAYER OF 2026-10-13, AND NOT THROUGH
        THIS CONSTANT. It is at the end of
        `UCataclysmEmpireRun::ResolveDungeon` as one `RemoveDungeon(DungeonId)`
        call, which takes the dungeon and its timer off together.
        `test_an_ordinary_dungeon_leaves_in_the_model_and_in_the_game.py`
        holds the two halves together.
        """
        unreal = constant(clock_source, "bDungeonPersistsAfterResolve",
                          r"true|false")
        assert unreal == "true", (
            "UCataclysmDayClock::bDungeonPersistsAfterResolve is now false. "
            "Its false branch removes every timer that ran out whatever the "
            "kind of dungeon, so Quest dungeons and Dungeon Cities lose their "
            "timers while they stay on the map. The rule that an ordinary "
            "dungeon leaves after it hits its city belongs at the end of "
            "UCataclysmEmpireRun::ResolveDungeon as one "
            "RemoveDungeon(DungeonId) call. Put the constant back to true. If "
            "the constant and its branch were removed on purpose, delete this "
            "test.")
        assert model.dungeon_persists_after_resolve is False, (
            "The model keeps a resolved ordinary dungeon again. If that was "
            "done to make the model match the clock's constant, undo it: the "
            "two are different questions, and "
            "test_an_ordinary_dungeon_leaves_in_the_model_and_in_the_game.py "
            "holds the rule in both halves.")


class TestWhatDyingCosts:
    NAMES = {
        "DeathDayCostStandard": "STANDARD",
        "DeathDayCostHardcore": "HARDCORE",
        "DeathDayCostHeretic": "HERETIC",
    }

    def test_every_mode_costs_the_same_days_in_both(self, clock_source):
        from cataclysm_sim.config import LETHALITY_RULES, LethalityMode

        for unreal_name, model_name in self.NAMES.items():
            unreal = int(constant(clock_source, unreal_name, r"-?\d+"))
            expected = LETHALITY_RULES[LethalityMode[model_name]].death_day_cost

            assert unreal == expected, (
                f"{unreal_name}: Unreal has {unreal}, the model has {expected}")

    def test_a_harsher_mode_costs_more(self, clock_source):
        costs = [int(constant(clock_source, name, r"-?\d+"))
                 for name in self.NAMES]
        assert costs == sorted(costs), costs
        assert costs[0] > 0, "dying is never free in any mode"


class TestTheLethalityRungs:
    """The day clock takes a mode as a number rather than as
    `ECataclysmLethality`, because that enum lives in the `Cataclysm` module and
    the empire layer must not depend on it -- its build file says the dependency
    runs one way.

    THAT LEAVES A NUMBERING TO KEEP IN STEP, AND NOTHING ELSE WOULD NOTICE. The
    enum is explicitly numbered because it is persisted in a character record, so
    it is safe to rely on; this is what proves the reliance stays true.
    """

    def test_the_enum_numbers_the_three_modes_the_clock_expects(self):
        text = read(LETHALITY_HEADER)

        block = re.search(
            r"enum\s+class\s+ECataclysmLethality\s*:\s*uint8\s*\{([^}]*)\}", text)
        if not block:
            pytest.fail("could not find ECataclysmLethality in "
                        f"{LETHALITY_HEADER.name}; has it been renamed?")

        rungs = dict(
            (name, int(value))
            for name, value in re.findall(r"(\w+)\s*=\s*(\d+)", block.group(1)))

        assert rungs == {"Standard": 0, "Hardcore": 1, "Heretic": 2}, rungs

    def test_the_clock_reads_those_rungs_in_that_order(self, clock_source):
        """`DeathDayCostFor` documents 0, 1 and 2. If the enum is renumbered, the
        test above fails; this one fails if the clock's own note stops matching
        what it is told."""
        assert "0 Standard, 1 Hardcore, 2 Heretic" in clock_source, (
            "the clock's note about which number means which mode has changed; "
            "check DeathDayCostFor against ECataclysmLethality")
