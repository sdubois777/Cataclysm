"""War's squads: the C++ table, the populator's War branch and the game mode's rung must agree with the model.

War creature squads slice S1 (2026-12-12), from the owner's rulings of 2026-12-06 and the coordinating session's Q1 to
Q15 of 2026-12-12 (`docs/DECISIONS.md`). `WAR_SQUADS` in `sim/cataclysm_sim/enemy_abilities.py` is authoritative for
the table; `FCataclysmFloorPopulator::WarSquadShapeFor` in `CataclysmFloorPopulation.cpp` hard-codes it.

WHY A SOURCE-TEXT TEST: continuous integration never builds the C++, so an automation test cannot run on a pull
request. The `Cataclysm.WarSquad.` automation tests check the same rules in the built game.
"""
from __future__ import annotations

import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SIM = REPO_ROOT / "sim"
if str(SIM) not in sys.path:
    sys.path.insert(0, str(SIM))

from cataclysm_sim.enemy_abilities import WAR_SQUADS  # noqa: E402

POPULATION_CPP = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmFloorPopulation.cpp"
GAME_MODE_CPP = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmDungeonGameMode.cpp"
ORDER = ("Shieldbearer", "Archer", "Gunner", "Legionary", "Diver")


def body(text: str, signature: str) -> str:
    start = text.index(signature)
    open_brace = text.index("{", start)
    depth = 0
    for index in range(open_brace, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[open_brace:index + 1]
    raise AssertionError(f"no end to {signature}")


def test_the_cpp_squad_table_is_the_models() -> None:
    shape = body(POPULATION_CPP.read_text(encoding="utf-8"),
                 "FCataclysmFloorPopulator::FWarSquadShape FCataclysmFloorPopulator::WarSquadShapeFor(")
    rows = re.findall(r"case (\d):\s*Shape = \{ ([\d, ]+) \};|default:\s*Shape = \{ ([\d, ]+) \};", shape)
    table = {}
    for case, numbers, default in rows:
        rung = int(case) if case else 3
        table[rung] = dict(zip(ORDER, (int(n) for n in (numbers or default).split(",")), strict=True))
    assert table == WAR_SQUADS


def test_the_sizes_are_the_owners_and_shrink_as_the_rarity_rises() -> None:
    # "Common 9, Elite 6, Legendary 5, Herald 4 members, not counting the leader" (the owner, 2026-12-06).
    assert [sum(WAR_SQUADS[rung].values()) for rung in range(4)] == [9, 6, 5, 4]


def test_the_leader_and_the_trim_order_are_the_rulings() -> None:
    text = POPULATION_CPP.read_text(encoding="utf-8")
    members = body(text, "TArray<ECataclysmDungeonCreature> FCataclysmFloorPopulator::WarSquadMembers(")
    added = re.findall(r"ECataclysmDungeonCreature::(\w+)", members)
    # LEADER FIRST, THEN SHIELDBEARERS, ARCHERS, GUNNER, LEGIONARIES, DIVER (ruling Q7).
    assert added == ["Centurion", *ORDER]
    leader = body(text, "int32 FCataclysmFloorPopulator::WarSquadLeaderRung(")
    assert "FMath::Min(SquadRung + 1, HighestWarSquadRung())" in leader
    wave = body(text, "int32 FCataclysmFloorPopulator::WarSquadInAWave(")
    assert "1 + FMath::DivideAndRoundUp(FullHere - 1, 2)" in wave


def test_only_a_war_floor_places_squads_and_the_game_mode_keeps_their_rung() -> None:
    populate = body(POPULATION_CPP.read_text(encoding="utf-8"), "FCataclysmFloorPopulation FCataclysmFloorPopulator::Populate(")
    assert "if (Brief.Cataclysm == ECataclysmType::War)" in populate
    assert "Placement.Rung = Member == 0 ? WarSquadLeaderRung(SquadRung) : SquadRung;" in populate
    rung = body(GAME_MODE_CPP.read_text(encoding="utf-8"),
                "int32 ACataclysmDungeonGameMode::PopulationRungFor(")
    assert "if (Placement.Rung != INDEX_NONE)" in rung
    assert rung.rstrip("}\n\t ").endswith("return UCataclysmEnemyRarity::RollTheRarity;")
