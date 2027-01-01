"""A dungeon keeps half its starting floors, and Hunting Grounds raises Commons where Charted Shortcuts took floors.

THE OWNER, 2026-12-30, of a character with gold and a full empire tree: "it's way too easy", and "I think the solution
might be a mix of giving less dungeon passive points and moving some of the more powerful crafting nodes further up the
tree, as well as limiting how many floors you can reduce dungeons to." And of the floor nodes: "what do you think about
changing those to something like increasing enemy rarities? So the player could "juice" their dungeons by ramping the
number of stronger enemies". `docs/DECISIONS.md`, 2026-12-30.

WHY FROM PYTHON. Continuous integration compiles no C++, so `Cataclysm.Surge.`, `Cataclysm.EmpireTreeWalk.` and
`Cataclysm.EnemyRarity.` never run on a pull request. These read where the rules sit: a source read shows that BOTH
makers of a dungeon ask the one rule, and that every place that rolls a rank in a dungeon is handed the floor's share.

WHAT IS CHECKED:
  1. `FewestFloorsFor` is half, rounded up, never below one, and `MakeDungeon` and `MakeFallenCityDungeon` both hold
     the floors to it against the starting depth `MinimumWalkDays` reads; neither still holds them at one;
  2. the model's `fewest_floors` gives the same numbers;
  3. the three texts the player reads say the new minimum;
  4. Hunting Grounds is a new row with Charted Shortcuts' place, lines and points, and Charted Shortcuts' row is gone;
  5. its effect is 2.5% a point, and the share goes from the tree to the floor's brief and from there to the three
     places a rank is rolled;
  6. the roll moves weight from Common to the higher ranks in their own proportion and still draws once.
"""

from __future__ import annotations

import csv
import json
import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source"
DATA = REPO_ROOT / "game" / "Data"
TREE = REPO_ROOT / "docs" / "Empire_Development_Tree_Final.json"
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "sim"))

import generate_datatables as gen  # noqa: E402
from cataclysm_sim.config import TuningConfig  # noqa: E402

HUNTING_GROUNDS = "basic_expl_t3h"
CHARTED_SHORTCUTS = "basic_expl_t3g"
COLLAPSED_PASSAGES = "basic_expl_t4f"
HUNTING_TEXT = "2.5% of a dungeon's ordinary enemies per point become Elites, Legendaries or Heralds instead."
COLLAPSED_TEXT = "-1 floors to dungeons per point, to a minimum of half the dungeon's starting floors."
UPGRADE_TEXT = "Dungeons here have 5 fewer floors, to a minimum of half the dungeon's starting floors."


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
    raise AssertionError(f"{signature!r} never closes")


def rows(name: str) -> list[dict]:
    with (DATA / name).open(encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


def squeezed(text: str) -> str:
    return re.sub(r"\s+", " ", text)


# 1 --------------------------------------------------------------------------------------------------------------------

def test_both_makers_of_a_dungeon_hold_its_floors_at_half_its_starting_depth() -> None:
    surge = code(SOURCE / "CataclysmEmpire" / "Empire" / "CataclysmSurge.cpp")
    rule = body(surge, "int32 UCataclysmSurgeScheduler::FewestFloorsFor(int32 StartingDepth)")
    assert "FMath::Max(1, FMath::DivideAndRoundUp(StartingDepth, 2))" in rule, rule

    make = body(surge, "FCataclysmDungeon UCataclysmSurgeScheduler::MakeDungeon(")
    rolled = make.find("const int32 Rolled = Dungeon.Floors;")
    held = make.find("Dungeon.Floors = UpgradedFloors(Rolled, ECataclysmDungeonSubType::None, &City);")
    halved = make.find("HalvedByTacticalEntry(Dungeon.Floors, HalveFloorsFrom)")
    # THE STARTING DEPTH IS THE ROLL AFTER TACTICAL ENTRY'S HALVING, the one `MinimumWalkDays` reads.
    assert 0 <= halved < rolled < held, (halved, rolled, held)
    # A COW LEVEL STAYS AS IT WAS: asked of what it rolled before the halving, and never below that.
    assert "UpgradedFloors(BeforeTheHalving, Dungeon.SubType, &City)" in make

    # ONE RULE FOR A DUNGEON BEING MADE AND FOR ONE THAT STANDS, since 2026-12-31.
    moved = body(surge, "int32 UCataclysmSurgeScheduler::UpgradedFloors(")
    assert ("SubType == ECataclysmDungeonSubType::CowLevel ? StartingDepth : FewestFloorsFor(StartingDepth)") in moved, moved
    assert "return FMath::Max(Fewest, StartingDepth + Moved);" in moved, moved
    run = code(SOURCE / "CataclysmEmpire" / "Empire" / "CataclysmEmpireRun.cpp")
    each = body(run, "TArray<int32> UCataclysmEmpireRun::StandingDungeonsFollowTheUpgrades()")
    assert "FollowTheUpgrades(Dungeon)" in each, each
    standing = body(run, "bool UCataclysmEmpireRun::FollowTheUpgrades(FCataclysmDungeon& Dungeon)")
    assert "Surges->UpgradedFloors(Starting, Dungeon.SubType, City)" in standing, standing
    assert "if (Dungeon.Floors < (bCowLevel ? Had : UCataclysmSurgeScheduler::FewestFloorsFor(Had)))" in standing, (
        "a dungeon made before the limit no longer keeps its floors")

    fallen = body(surge, "FCataclysmDungeon UCataclysmSurgeScheduler::MakeFallenCityDungeon(")
    assert "Dungeon.Floors = FMath::Max(FewestFloorsFor(Natural), Natural + FloorsAdded);" in fallen, fallen
    assert "FMath::Max(1, Natural + FloorsAdded)" not in fallen, "MakeFallenCityDungeon still stops at one floor"

    # AND THE BOSS DUNGEON'S MAKER DOES NOT ASK IT.
    boss = body(surge, "FCataclysmDungeon UCataclysmSurgeScheduler::MakeCataclysmDungeon(")
    assert "FewestFloorsFor" not in boss


# 2 --------------------------------------------------------------------------------------------------------------------

def test_the_model_and_the_game_keep_the_same_floors() -> None:
    cfg = TuningConfig()
    for depth in range(1, 151):
        # `FMath::Max(1, FMath::DivideAndRoundUp(StartingDepth, 2))`, in whole numbers.
        assert cfg.fewest_floors(depth) == max(1, (depth + 1) // 2), depth


# 3 --------------------------------------------------------------------------------------------------------------------

def test_the_three_texts_the_player_reads_say_the_new_minimum() -> None:
    upgrade, = [row for row in rows("CityUpgrades.csv") if "fewer floors" in row["Effect"]]
    assert upgrade["Effect"] == UPGRADE_TEXT
    # THE ROW KEEPS ITS NAME, so a save that holds the upgrade still finds it.
    assert upgrade["Name"] == "Explorer_Dungeons_here_have_5_fewer_floors_to_a"
    node, = [row for row in rows("EmpireTreeNodes.csv") if row["Name"] == COLLAPSED_PASSAGES]
    assert node["Description"] == COLLAPSED_TEXT and node["MaxPoints"] == "25"
    layout = squeezed(code(SOURCE / "Cataclysm" / "Interface" / "CataclysmCityScreenLayout.cpp")).replace('" "', "")
    assert ("dungeons here have %d fewer floors, to a minimum of half the dungeon's starting floors; a Cow Level keeps "
            "its floors") in layout
    assert "fewer floors, to a minimum of 1" not in layout


# 4 --------------------------------------------------------------------------------------------------------------------

def test_hunting_grounds_is_a_new_row_in_charted_shortcuts_place() -> None:
    nodes = {row["Name"]: row for row in rows("EmpireTreeNodes.csv")}
    assert CHARTED_SHORTCUTS not in nodes, "Charted Shortcuts' row is still in the table: its points would not return"
    assert "Charted Shortcuts" not in {row["NodeName"] for row in nodes.values()}
    node = nodes[HUNTING_GROUNDS]
    assert (node["NodeName"], node["Description"], node["MaxPoints"], node["Branch"], node["Kind"]) == (
        "Hunting Grounds", HUNTING_TEXT, "20", "Explorer", "basic")
    # THE PLACE Charted Shortcuts stood on until 2026-12-30, and its three lines with their points.
    assert (float(node["PositionX"]), float(node["PositionY"])) == (332.38509656688126, 251.13559549363106)
    edges = {(row["Source"], row["Target"]): row["RequiredPoints"] for row in rows("EmpireTreeEdges.csv")
             if HUNTING_GROUNDS in (row["Source"], row["Target"])}
    assert edges == {("basic_expl_t2e", HUNTING_GROUNDS): "6", (HUNTING_GROUNDS, "basic_expl_t3e"): "4",
                     (HUNTING_GROUNDS, "basic_expl_t3c"): "16"}
    assert not [row for row in rows("EmpireTreeEdges.csv") if CHARTED_SHORTCUTS in (row["Source"], row["Target"])]
    # AND THE TREE FILE ITSELF, which the tables are generated from.
    tree = json.loads(TREE.read_text(encoding="utf-8"))
    ids = {entry["id"]: entry["data"] for entry in tree["nodes"]}
    assert CHARTED_SHORTCUTS not in ids
    assert ids[HUNTING_GROUNDS]["name"] == "Hunting Grounds" and ids[HUNTING_GROUNDS]["maxPoints"] == 20
    assert ids[COLLAPSED_PASSAGES]["description"] == COLLAPSED_TEXT


def test_the_empire_tree_returns_the_points_of_a_row_the_table_no_longer_has() -> None:
    """What gives Charted Shortcuts' points back, free: a saved node with no row leaves the allocation for the bank."""
    tree = code(SOURCE / "Cataclysm" / "Player" / "CataclysmEmpireTree.cpp")
    returns = body(tree, "int32 UCataclysmEmpireTree::ReturnPointsOfRetiredNodes(")
    assert "FindNode(NodeTable, Spent.Node) != nullptr" in returns and "Returned += Spent.Points;" in returns
    assert "Bank += static_cast<double>(Returned) * PointCost;" in returns
    for reader in ("Player/CataclysmGameInstance.cpp", "Save/CataclysmSaveApply.cpp"):
        assert "ReturnPointsOfRetiredNodes(" in code(SOURCE / "Cataclysm" / reader), reader


# 5 --------------------------------------------------------------------------------------------------------------------

def test_hunting_grounds_is_two_and_a_half_percent_a_point_and_reaches_every_rank_rolled_in_a_dungeon() -> None:
    assert gen.EMPIRE_TREE_EFFECTS["Hunting Grounds"] == [("CommonEnemiesRaised", 0.025)]
    assert "Charted Shortcuts" not in gen.EMPIRE_TREE_EFFECTS
    assert gen.EMPIRE_TREE_EFFECTS["Collapsed Passages"] == [("FloorsAdded", -1.0)]
    effect, = [row for row in rows("EmpireTreeEffects.csv") if row["Node"] == HUNTING_GROUNDS]
    assert (effect["Effect"], float(effect["PerPoint"])) == ("CommonEnemiesRaised", 0.025)
    assert not [row for row in rows("EmpireTreeEffects.csv") if row["Node"] == CHARTED_SHORTCUTS]
    # THE TEXT'S OWN NUMBER, AND ITS 20 POINTS ARE HALF THE COMMONS.
    assert HUNTING_TEXT.startswith("2.5%") and 0.025 * 20 == 0.5

    # THE ENUM'S LAST VALUE, so no earlier effect's number moves in a table already made.
    rows_h = code(SOURCE / "Cataclysm" / "Data" / "CataclysmDataRows.h")
    enum = body(rows_h, "enum class ECataclysmEmpireTreeEffect : uint8")
    assert enum.rstrip("} \t\r\n").rstrip().endswith("CommonEnemiesRaised,"), enum[-200:]
    assert gen.EMPIRE_TREE_EFFECT_KINDS[-1] == "CommonEnemiesRaised"

    # THE TREE TO THE PLAYER'S BONUSES ...
    tree = code(SOURCE / "Cataclysm" / "Player" / "CataclysmEmpireTree.cpp")
    player = body(tree, "FCataclysmEmpireTreePlayerBonuses UCataclysmEmpireTree::PlayerBonusesFor(")
    assert squeezed("case ECataclysmEmpireTreeEffect::CommonEnemiesRaised: Bonuses.CommonEnemiesRaised += Total;") \
        in squeezed(player)
    # ... TO THE DUNGEON'S IDENTITY, IN A DUNGEON OF THE EMPIRE ONLY ...
    mode = code(SOURCE / "Cataclysm" / "Dungeon" / "CataclysmDungeonGameMode.cpp")
    identity = squeezed(body(mode, "FCataclysmDungeonIdentity ACataclysmDungeonGameMode::DungeonIdentity() const"))
    assert ("Dungeon.CommonEnemiesRaised = (EmpireRun() != nullptr && BoundDungeon() != nullptr) ? "
            "FMath::Clamp(EmpireTreePlayerBonusesHere().CommonEnemiesRaised, 0.0f, 1.0f) : 0.0f;") in identity
    # ... TO THE FLOOR'S BRIEF ...
    brief = code(SOURCE / "Cataclysm" / "Dungeon" / "CataclysmFloorBrief.cpp")
    assert "Brief.CommonEnemiesRaised = FMath::Clamp(Dungeon.CommonEnemiesRaised, 0.0f, 1.0f);" in body(
        brief, "FCataclysmFloorBrief FCataclysmDungeonFloorRules::BriefFor(")
    # ... AND FROM THERE TO THE THREE PLACES A RANK IS ROLLED: a creature without a set rank (the floor's, a wave's, an
    # ambush's), a Hollow seal's waves, and a War squad's rung.
    header = code(SOURCE / "Cataclysm" / "Dungeon" / "CataclysmDungeonGameMode.h")
    assert "virtual float CommonEnemiesRaised() const override { return FloorBrief.CommonEnemiesRaised; }" in header
    base = code(SOURCE / "Cataclysm" / "Player" / "CataclysmGameMode.h")
    assert "virtual float CommonEnemiesRaised() const { return 0.0f; }" in base, "the sandbox must roll unraised"
    step = body(code(SOURCE / "Cataclysm" / "Player" / "CataclysmGameMode.cpp"),
                "int32 ACataclysmGameMode::RarityStepFor(int32 Setting,")
    assert "UCataclysmEnemyRarity::RollRarityStep(Table, Stream, CommonEnemiesRaised())" in step
    # A RANK THAT WAS ASKED FOR IS RETURNED BEFORE ANY ROLL: a creature with a set rank is not touched.
    assert step.find("return Setting;") < step.find("RollRarityStep(")
    assert "RollRarityStep(Rarities, Rarity, Brief.CommonEnemiesRaised)" in mode
    population = code(SOURCE / "Cataclysm" / "Dungeon" / "CataclysmFloorPopulation.cpp")
    assert population.count("DrawWarSquadRung(Plan.Seed, Out.PackCount, Brief.CommonEnemiesRaised)") == 2
    assert "DrawWarSquadRung(Plan.Seed, Out.PackCount)" not in population
    # NO ROLL OF A RANK IN THE GAME IS LEFT WITHOUT THE SHARE.
    bare = re.compile(r"RollRarityStep\([^;]*?Stream\)|RollRarityStep\(Rarities, Rarity\)")
    for path in sorted((SOURCE / "Cataclysm").rglob("*.cpp")):
        if "Tests" in path.parts:
            continue
        assert not bare.search(code(path)), f"{path.name} rolls a rank without the floor's share"


# 6 --------------------------------------------------------------------------------------------------------------------

def test_the_roll_moves_weight_from_common_to_the_higher_ranks_and_draws_once() -> None:
    rarity = code(SOURCE / "Cataclysm" / "Character" / "CataclysmEnemyRarity.cpp")
    weights = body(rarity, "void UCataclysmEnemyRarity::SpawnWeightsWithCommonsRaised(")
    assert "const float Moved = OutWeights[0] * Share;" in weights
    assert "OutWeights[Index] += Moved * OutWeights[Index] / Higher;" in weights
    # NO SHARE, NO CHANGE: the weights are returned before anything is moved.
    assert weights.find("Share <= 0.0f") < weights.find("const float Moved") and "OutSteps[0] != 0" in weights
    roll = body(rarity, "int32 UCataclysmEnemyRarity::RollRarityStep(")
    assert roll.count("Stream.") == 1 and "Stream.FRandRange(0.0f, Total)" in roll, "the roll must draw exactly once"
    # THE TOTAL IS THE TABLE'S OWN, so the one draw asks the stream for the same number whatever is raised.
    assert "Total += SpawnWeightForStep(EnemyRarityTable, Step);" in roll

    # THE SAME ARITHMETIC ON THE TABLE THE GAME READS: 20 points turn 59 / 20 / 15 / 6 into 29.5 / 34.4 / 25.8 / 10.3.
    table = {int(row["Step"]): float(row["SpawnWeight"]) for row in rows("EnemyRarities.csv")}
    common, higher = table[0], {step: weight for step, weight in table.items() if step > 0 and weight > 0}
    assert sorted(higher) == [1, 2, 3], "Elite, Legendary and Herald are the ranks a Common can become"
    moved = common * 0.5
    raised = {0: common - moved, **{step: weight + moved * weight / sum(higher.values())
                                    for step, weight in higher.items()}}
    assert abs(sum(raised.values()) - (common + sum(higher.values()))) < 1e-9
    assert [round(raised[step], 3) for step in (0, 1, 2, 3)] == [0.295, 0.344, 0.258, 0.103]
