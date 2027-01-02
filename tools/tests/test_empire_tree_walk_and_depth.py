"""The empire upgrade tree's run time nodes are the simulation's, and the game reads them where the rulings put them.

WHY THIS EXISTS. Issue #2741 slice 4, ruled by the coordinating session on 2026-11-19 (W1 to W9). The game's effect
table (`EMPIRE_TREE_EFFECTS` in `tools/generate_datatables.py`) states what each node does; the simulation's
`TREE_EXPLORER_AS_DESIGNED` states what the full Explorer branch does to a walk. They are two copies of the
same nodes, and this project has recorded copies drifting (`CLAUDE.md`).
`tools/tests/test_the_explorer_preset_matches_the_tree.py` holds the simulation's copy to the tree file; this holds the
game's to the simulation's.

WHY THE PLACES ARE CHECKED FROM PYTHON. Continuous integration compiles no C++, so the `Cataclysm.EmpireTreeWalk.`
automation tests never run on a pull request. And a few rules are about where a number is read, which a source read
shows and a test of one call cannot: that the game mode charges the run's effective walk and not the dungeon's stored
one; that nothing moves a dungeon's floors; that The Warlord takes no draw from the run's streams.

WHAT IS CHECKED:
  1. the run time shares add up to `run_time_removed`, and with The Delver to exactly half, the most the clock allows;
  2. the game mode charges `Run->WalkDaysForFloor(...)`, whole days, and the walk is the stored days less the added
     share, made whole in `EffectiveWalkDaysFor` by one roll for each dungeon;
  3. no code of the empire adds or takes a dungeon's floors, and no effect kind is one in floors;
  4. Veteran's Edge multiplies the award on the line after `EmpirePointsFor`;
  5. The Warlord's roll is a stream of its own and it removes through `RemoveDungeon`.
"""

from __future__ import annotations

import csv
import math
import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source"
EMPIRE = SOURCE / "CataclysmEmpire" / "Empire"
GAME_MODE = SOURCE / "Cataclysm" / "Dungeon" / "CataclysmDungeonGameMode.cpp"
NODES_CSV = REPO_ROOT / "game" / "Data" / "EmpireTreeNodes.csv"
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "sim"))

import generate_datatables as gen  # noqa: E402
from cataclysm_sim.config import TREE_EXPLORER_AS_DESIGNED, TuningConfig  # noqa: E402


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def body(text: str, signature: str) -> str:
    start = text.find(signature)
    assert start != -1, f"no {signature!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[opening:index + 1]
    raise AssertionError(f"{signature!r} is not closed")


def max_points() -> dict[str, int]:
    with NODES_CSV.open(encoding="utf-8", newline="") as handle:
        return {row["NodeName"]: int(row["MaxPoints"]) for row in csv.DictReader(handle) if row["MaxPoints"]}


def effects_of(kind: str) -> list[tuple[str, tuple]]:
    return [(name, effect) for name, effects in gen.EMPIRE_TREE_EFFECTS.items() for effect in effects
            if effect[0] == kind]


def test_the_tables_run_time_nodes_are_the_simulations_explorer_preset() -> None:
    """THE OWNER, 2027-01-01: "keep the runtime ones up to however many get you to the 50% cap". The Explorer branch's three are the preset's; The Delver, a capstone option
    in no branch, is the rest; the limit is the same in the model and the game."""
    points = max_points()
    shares = {name: effect[1] * points.get(name, 1) for name, effect in effects_of("RunTimeRemoved")}
    assert set(shares) == {"Pacing", "Rapid Descent", "Fleet Footed", "The Delver"}, shares
    branch = sum(share for name, share in shares.items() if name != "The Delver")
    assert math.isclose(branch, TREE_EXPLORER_AS_DESIGNED.run_time_removed), (branch, TREE_EXPLORER_AS_DESIGNED)
    assert math.isclose(sum(shares.values()), TuningConfig().run_time_removed_most), shares
    header = code(SOURCE / "CataclysmEmpire" / "DayClock" / "CataclysmDayClock.h")
    limit = re.search(r"static constexpr float MostRunTimeRemoved = ([0-9.]+)f;", header)
    assert limit and float(limit.group(1)) == TuningConfig().run_time_removed_most == 0.5

    # IMPERIAL ROADS, FOR FALLEN CITIES ALONE, at 2% a point, inside the same half.
    assert [(name, effect[1]) for name, effect in effects_of("RunTimeRemovedOnFallenCities")] == [("Imperial Roads", 0.02)]


def test_nothing_adds_or_takes_a_dungeons_floors() -> None:
    """THE OWNER, 2027-01-01, to the plan that nothing adds or
    takes floors: "Yes, build it". A dungeon's floors are what it rolled."""
    assert not [kind for kind in gen.EMPIRE_TREE_EFFECT_KINDS if kind.startswith("Floors")]
    for name in ("CataclysmSurge.cpp", "CataclysmEmpireRun.cpp", "CataclysmEmpireTreeBonuses.cpp", "CataclysmCityUpgrade.cpp"):
        # A SAVE'S OLD MARK, taken off a dungeon that is given fixed floors, adds nothing.
        text = code(EMPIRE / name).replace("Dungeon.UpgradeFloors = 0;", "")
        for gone in ("UpgradedFloors", "HalvedByTacticalEntry", "FloorsAddedTo", "FloorsTheTreeAdds", "Dungeon.UpgradeFloors ="):
            assert gone not in text, f"{name} still has {gone}"


def test_a_walk_is_the_stored_days_less_the_added_share_in_whole_days() -> None:
    """THE OWNER, 2026-12-21: "It's either a day or it isn't", and 2027-01-01: "days are whole numbers" and "Yes, roll
    it". The Cow Level, which cannot be reduced, and The Last Stand's one day come before the shares; half is the most they
    take together; what is left over of a day is rolled once for each dungeon, from the run's seed and the dungeon's number
    and with no draw from the run's streams; and the walk is never under the dungeon's least."""
    run = code(EMPIRE / "CataclysmEmpireRun.cpp")
    share = " ".join(body(run, "float UCataclysmEmpireRun::RunTimeRemovedFrom(const FCataclysmDungeon& Dungeon) const").split())
    assert "float Removed = TreeBonuses.RunTimeRemoved;" in share
    assert "Removed += TreeBonuses.RunTimeRemovedOnFallenCities;" in share
    assert "return FMath::Clamp(Removed, 0.0f, UCataclysmDayClock::MostRunTimeRemoved);" in share
    assert (share.index("ECataclysmDungeonSubType::CowLevel") < share.index("return 0.0f;")
            < share.index("IsWalkedInOneDay(Dungeon)") < share.index("float Removed")), share
    walk = " ".join(body(run, "float UCataclysmEmpireRun::EffectiveWalkDaysFor(const FCataclysmDungeon& Dungeon) const").split())
    assert walk.startswith("{ if (IsWalkedInOneDay(Dungeon)) { return 1.0f; }"), walk
    assert "const float Days = Stored * (1.0f - RunTimeRemovedFrom(Dungeon));" in walk, walk
    assert "FMath::FloorToFloat(Days + LeftoverDayDrawOf(Dungeon));" in walk, walk
    assert "return FMath::Max(Dungeon.MinimumWalkDays(), Whole);" in walk, walk
    draw = " ".join(body(run, "float UCataclysmEmpireRun::LeftoverDayDrawOf(const FCataclysmDungeon& Dungeon) const").split())
    assert draw == ("{ return FRandomStream(CataclysmSeedMix::Mix(Dungeon.WalkSeed(WalkSeedMask), LeftoverDaySalt, 0)).GetFraction(); "
                    "}"), draw


def test_the_game_mode_charges_the_runs_effective_walk() -> None:
    """EVERY FLOOR COSTS WHOLE DAYS, what the floors so far have cost less what the ones before it had, over the floors
    walked, so a Horde's wave is a floor here."""
    charge = " ".join(body(code(GAME_MODE), "void ACataclysmDungeonGameMode::SpendFloorTimeInTheEmpire()").split())
    assert "Run->SpendFloorTime(static_cast<float>(Run->WalkDaysForFloor(*Dungeon, ChooseFloorNumber())))" in charge, (
        "the game mode no longer charges a floor its whole days of the run's effective walk")
    floor = " ".join(body(code(EMPIRE / "CataclysmEmpireRun.cpp"),
                          "int32 UCataclysmEmpireRun::WalkDaysForFloor(const FCataclysmDungeon& Dungeon, int32 Floor) const").split())
    assert "const int64 Walked = FMath::Max(1, Dungeon.FloorsWalked());" in floor, floor
    assert "return static_cast<int32>(Reached * Whole / Walked - (Reached - 1) * Whole / Walked);" in floor, floor


def test_veterans_edge_multiplies_the_award_after_empire_points_for() -> None:
    clear = body(code(EMPIRE / "CataclysmEmpireRun.cpp"), "bool UCataclysmEmpireRun::ClearDungeon(int32 DungeonId)")
    awarded = clear.find("LastEmpirePointsAwarded = EmpirePointsFor(")
    # AND REINVESTMENT'S SHARE ADDED TO IT since issue #2741 slice 9 (V3), on the same line.
    raised = clear.find("LastEmpirePointsAwarded *= 1.0 + static_cast<double>(TreeBonuses.EmpirePointsIncrease)")
    assert 0 <= awarded < raised, "Veteran's Edge is not applied to the award after EmpirePointsFor"


def test_the_warlord_rolls_a_stream_of_its_own_and_removes_through_remove_dungeon() -> None:
    clear = body(code(EMPIRE / "CataclysmEmpireRun.cpp"), "bool UCataclysmEmpireRun::ClearDungeon(int32 DungeonId)")
    start = clear.find("TreeBonuses.RemoveAnotherDungeonChance > 0.0f")
    assert start != -1, "ClearDungeon no longer has The Warlord"
    warlord = body(clear[start:], "")
    # THROUGH THE SEED MIX since issue #2749's placement seeding slice (it was `MixedSeed`, which is linear, so one
    # run's dungeons drew related rolls); still a stream of its own, keyed on the dungeon and the rule's salt.
    assert "FRandomStream Roll(CataclysmSeedMix::Mix(WalkSeedMask ^ (DungeonId + 1), WarlordSalt, 0));" in warlord
    for stream in ("Stream.", "CataclysmStream.", "ModifierStream."):
        assert not re.search(rf"(?<![\w]){re.escape(stream)}", warlord), (
            f"The Warlord draws from the run's {stream.rstrip('.')}, which moves every later draw on it")
    assert "RemoveDungeon(Soonest);" in warlord and "ClearDungeon(" not in warlord
    assert "TheWarlordsDungeonOn(CityId)" in warlord
    target = body(code(EMPIRE / "CataclysmEmpireRun.cpp"), "int32 UCataclysmEmpireRun::TheWarlordsDungeonOn(int32 CityId) const")
    assert "ECataclysmDungeonType::FallenCity" in target, "The Warlord can remove a Fallen City dungeon"
    # THE BOSS STANDS ON NO CITY, so the rule's own guard keeps it out; naming its kind here would be a second mention
    # of the Cataclysm kind in `ClearDungeon`, which `test_surge_port.py` holds to one, the win.
    assert "CityId != INDEX_NONE" in clear[clear.rfind("if", 0, start):start + 80]
