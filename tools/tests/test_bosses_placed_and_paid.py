"""Every boss floor's Boss is placed at the Boss rung, and always pays. Issue #3047.

THE OWNER, 2026-12-02: "Bosses should only appear at the end of every dungeon, or in the case of Elite dungeons, in a
boss room at the end of every floor guarding the stairs", and on what they drop, "Yes, as proposed (Rec.)". So the Boss
rung's spawn weight is 0, the Gatekeeper at the exit of every floor whose brief puts a boss there stands at that rung,
and its death drops guaranteed items on top of its ordinary drop (`loot.guaranteed_boss_drops`).

WHY IT IS A PYTHON TEST. Continuous integration does not build the C++. The automation tests in
`game/Source/Cataclysm/Tests/CataclysmBossFloorTests.cpp` (group `Cataclysm.PlacedBoss.`) check it when the game is
built; this reads the source on every pull request and holds what would drift silently: the game's counts against the
model's, the rung branch, every place the floor's boss is recorded, and the workbook edit the gem rate needed.

WHAT IT CANNOT CHECK. Anything about a built game. It reads code with its comments removed, so a sentence in a comment
cannot satisfy it.
"""

from __future__ import annotations

import pathlib
import re
import subprocess
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "sim"))

from cataclysm_sim import loot  # noqa: E402

SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
SPAWNER = SOURCE / "Items" / "CataclysmDroppedItem.cpp"
GAME_MODE = SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp"
BOSS_TESTS = SOURCE / "Tests" / "CataclysmBossFloorTests.cpp"
REAPPLY = REPO_ROOT / "tools" / "reapply_gem_rate_workbook.py"


def code(path: pathlib.Path) -> str:
    """The file with its comments removed, so only code is read."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", "", text)


def squeezed(text: str) -> str:
    return re.sub(r"\s+", "", text)


def body(path: pathlib.Path, signature: str) -> str:
    """A function's body, comments removed: from its signature to the first closing brace at its margin."""
    text = code(path)
    start = text.find(signature)
    if start < 0:
        pytest.fail(f"{signature!r} is not in {path.name}")
    line_start = text.rfind("\n", 0, start) + 1
    end = text.find("\n" + text[line_start:start] + "}", start)
    return text[start:end]


def game_guaranteed_boss_drops(floors: int, last: bool) -> tuple[int, int]:
    """`UCataclysmDropSpawner::GuaranteedBossDrops`, evaluated from its source: the two figures it writes, read as the
    three statements that compute them. Fails rather than guesses if the function is no longer written that way."""
    got = squeezed(body(SPAWNER, "void UCataclysmDropSpawner::GuaranteedBossDrops("))
    shape = re.search(
        r"constint32Deep=FMath::Max\(0,Floors\);"
        r"if\(!bLastFloor\)\{OutAtTheBest=(\d+);OutOneRungBelow=(\d+);return;\}"
        r"constint32Total=(\d+)\+Deep/(\d+);"
        r"OutAtTheBest=FMath::Min\(Total,(\d+)\+Deep/(\d+)\);"
        r"OutOneRungBelow=Total-OutAtTheBest;", got)
    if shape is None:
        pytest.fail("GuaranteedBossDrops is no longer written in the shape this test reads; read it and update both")
    not_last_best, not_last_below, base, per, best_base, best_per = (int(g) for g in shape.groups())
    if not last:
        return not_last_best, not_last_below
    deep = max(0, floors)
    total = base + deep // per
    at_best = min(total, best_base + deep // best_per)
    return at_best, total - at_best


def model(tier: int, floors: int, last: bool) -> tuple[int, int]:
    got = loot.guaranteed_boss_drops(tier, floors, last)
    best = loot.tier_best_rarity(tier)
    return got.get(best, 0), sum(got.values()) - got.get(best, 0)


@pytest.mark.parametrize("last", [True, False])
def test_the_game_counts_what_the_model_counts(last):
    for floors in range(-2, 151):
        assert game_guaranteed_boss_drops(floors, last) == model(8, floors, last), floors


def test_the_unreal_test_rows_are_the_models():
    """The rows `Cataclysm.PlacedBoss.TheGuaranteedCountsAreTheRuledOnes` asserts, read out of the test, are the model's
    answers too, so the two tests cannot hold different rulings."""
    rows_block = body(BOSS_TESTS, "bool FCataclysmPlacedBossCountsTest::RunTest(")
    rows = re.findall(r"\{\s*(-?\d+)\s*,\s*(true|false)\s*,\s*(\d+)\s*,\s*(\d+)\s*\}", rows_block)
    assert len(rows) >= 10, f"read {len(rows)} rows; the test is no longer written as this reads it"
    for floors, last, at_best, below in rows:
        assert model(8, int(floors), last == "true") == (int(at_best), int(below)), (floors, last)


def test_every_floor_whose_brief_has_a_boss_places_it_at_the_boss_rung_unless_set_by_hand():
    rung = squeezed(body(GAME_MODE, "int32 ACataclysmDungeonGameMode::PopulationRungFor("))
    # BY THE POPULATION'S FLAG since War creature squads slice S2 (2026-12-12); War's boss, the Champion, carries its
    # Boss rung in the placement's own `Rung`, which the next branch returns.
    branch = ("if(Placement.Creature==ECataclysmDungeonCreature::Gatekeeper&&Placement.bFloorBoss"
              "&&FloorBrief.bBossAtTheExit&&GatekeeperRarityStep<0){returnACataclysmEnemyCharacter::FirstBossRarityStep;}")
    assert branch in rung
    assert rung.index("IsTheCataclysmBossFloor()") < rung.index(branch), (
        "the Cataclysm Boss's floor would put its boss at the Boss rung rather than its own")


def test_the_floor_boss_is_recorded_wherever_a_boss_is_placed_or_restored():
    mode = squeezed(code(GAME_MODE))
    # BY THE POPULATION'S FLAG, `bFloorBoss`, since War creature squads slice S2 (2026-12-12): a War floor's boss is a
    # Centurion in its guard's pack, so neither its kind nor its pack names it.
    # AND PUT TO SLEEP AT ONCE on a Hollow's last floor, `SettleTheHollowsBoss`, 2026-12-23.
    recorded = "elseif(Placement.bFloorBoss&&FloorBrief.bBossAtTheExit){FloorBoss=Enemy;SettleTheHollowsBoss();}"
    assert recorded in mode, "a floor put down at once does not record its boss"
    assert "elseif(WaveStillToArrive[Index].bFloorBoss&&FloorBrief.bBossAtTheExit){FloorBoss=Enemy;}" in mode, (
        "a wave that arrives does not record its boss")
    assert ("if(FloorBrief.bBossAtTheExit&&!IsTheCataclysmBossFloor()&&CouldBeTheFloorsBoss(Creature)"
            "&&!Saved.bRisenFromTheDead&&Saved.RaisedBy==NAME_None){FloorBoss=&Creature;SettleTheHollowsBoss();}") in mode, (
        "a load does not find the floor's boss again, so it would die unpaid")
    fan_out = squeezed(body(GAME_MODE, "void ACataclysmDungeonGameMode::OnSomethingDied("))
    assert "NoteDeathForTheFloorBoss(Notice);" in fan_out


def test_a_floor_boss_pays_once_and_only_if_its_death_pays():
    death = squeezed(body(GAME_MODE, "void ACataclysmDungeonGameMode::NoteDeathForTheFloorBoss("))
    forget = death.index("FloorBoss=nullptr;")
    assert forget < death.index("if(!Boss->PaysForItsDeath()){return;}") < death.index(
        "SpawnTheBossesGuaranteedDropsFor("), "forgotten before it pays, and nothing for a death that pays nothing"


def test_a_boss_floors_boss_seals_its_stairs_where_the_owner_ruled_and_nowhere_else():
    """Issue #3047 B-2. THE OWNER, 2026-12-02: "in Elite dungeons the stairs should be disabled until the boss is beaten
    on each floor, and same for normal dungeons for the final floor. This rule obviously doesn't apply to horde
    dungeons." So the seal is on a floor whose brief puts a boss at the exit, never a Horde floor (`bWaveWalksIn`), and
    not on the two floors whose boss already seals under its own key, the Cataclysm boss floor and a Rift's last floor
    (the coordinating session's ruling of 2026-12-09: one key per boss). It holds only while the boss stands."""
    guards = squeezed(body(GAME_MODE, "bool ACataclysmDungeonGameMode::FloorBossGuardsTheStairsHere("))
    for term in ("FloorBrief.bBossAtTheExit", "!FloorBrief.bWaveWalksIn", "!bOnTheDarkFloor",
                 "!IsTheCataclysmBossFloor()", "!(IsARift()&&IsOnTheLastFloor())"):
        assert term in guards, f"the floor boss's seal is missing {term!r}: {guards}"
    seals = squeezed(body(GAME_MODE, "bool ACataclysmDungeonGameMode::FloorBossSealsTheStairs("))
    assert "returnFloorBossGuardsTheStairsHere()&&FloorBossNow()!=nullptr;" in seals, seals
    listed = squeezed(body(GAME_MODE, "TArray<FName> ACataclysmDungeonGameMode::StairsSealedBy("))
    assert "if(FloorBossSealsTheStairs()){Sealing.Add(FName(FloorBossSealKey));}" in listed, (
        "`HandleStairsTaken` asks only `StairsSealedBy`, so a seal it does not list seals nothing")


def test_a_cataclysm_boss_that_does_not_win_the_run_takes_the_guaranteed_items_and_the_winner_the_hoard_alone():
    """The coordinating session's ruling of 2026-12-09 on #3047: an earlier per-Cataclysm boss takes a dungeon's
    last-floor guaranteed items, for the floors walked; the boss that wins the run takes the hoard and not them. Paid
    once, on the hoard's flag, and nothing for a death that pays nothing."""
    death = squeezed(body(GAME_MODE, "void ACataclysmDungeonGameMode::NoteDeathForTheCataclysmBoss("))
    pays = "if(bCataclysmHoardDropped||!IsOnTheLastFloor()||CurrentFloor==nullptr||!Boss->PaysForItsDeath()){return;}"
    assert pays in death, death
    earlier = death.index("if(!bWinsTheRun){")
    assert death.index(pays) < death.index("bCataclysmHoardDropped=true;") < earlier
    branch = death[earlier:death.index("return;}", earlier)]
    # TIMES WHAT THE HIGH ROLLER AND THE COLLECTOR'S DECREE MAKE OF THEM, 2027-01-01: once with neither.
    assert ("SpawnTheBossesGuaranteedDropsFor(GetWorld(),Floors,true,Boss->GetActorLocation(),BossStream,false,0,"
            "BossPayOf(*Boss).Times*BossPayOf(*Boss).ItemsTimes);" in branch), branch
    assert "constint32Floors=ChooseTotalFloors();" in branch, "the floors walked, as the ruling's figure (a) says"
    assert death.index("return;}", earlier) < death.index("SpawnTheHoardFor("), "the winner alone takes the hoard"


def test_each_guaranteed_item_is_rolled_at_exactly_its_rarity_and_marked():
    """The batch's rarity is both the lowest and the highest the roll may give, with no materials, and each item is
    marked as a placed Boss's guaranteed item."""
    spawn = squeezed(body(SPAWNER, "int32 UCataclysmDropSpawner::SpawnTheBossesGuaranteedDropsFor("))
    assert "Batch.Value,0,0.0f,Batch.Key,1.0f,false,1.0f,Batch.Key,true);" in spawn, spawn


def test_the_workbook_carries_the_gem_rate_and_the_re_apply_script_finds_nothing_to_do():
    """The script's positive control: run against the shipped workbook, it reports all six cells already set."""
    done = subprocess.run([sys.executable, str(REAPPLY), "--check"], cwd=REPO_ROOT, capture_output=True, text=True,
                          timeout=120)
    assert done.returncode == 0, done.stdout + done.stderr
    assert "0 of 6 cells to change; nothing written" in done.stdout, done.stdout
    assert done.stdout.count("already set") == 6, done.stdout
