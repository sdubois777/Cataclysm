"""The simulation and the game leave the same floor modifiers out of a Horde dungeon, and all out of a Cataclysm one."""
from __future__ import annotations

import csv
import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "sim"))

EMPIRE = REPO_ROOT / "game" / "Source" / "CataclysmEmpire" / "Empire"
MODIFIERS_CSV = REPO_ROOT / "game" / "Data" / "DungeonModifiers.csv"


def code_of(path: pathlib.Path, signature: str) -> str:
    """One C++ function's code, comment lines left out, whitespace collapsed."""
    if not path.is_file():
        pytest.skip(f"{path.name} is not present")
    text = path.read_text(encoding="utf-8").replace("\r\n", "\n")
    assert text.count(signature) == 1, f"the source holds {signature!r} {text.count(signature)} times"
    start = text.index(signature)
    lines = text[start:text.index("\n}\n", start)].splitlines()
    return re.sub(r"\s+", " ", "\n".join(line for line in lines if not line.strip().startswith("//")))


def test_the_rows_a_horde_never_draws_are_the_same() -> None:
    from cataclysm_sim.modifiers import HORDE_NEVER_DRAWS

    modifier = EMPIRE / "CataclysmDungeonModifier.cpp"
    keys = re.findall(r'FName\(TEXT\("(\w+)"\)\)', code_of(modifier, "UCataclysmDungeonModifierRules::RowsThatNeedHalls()\n{")
                      + code_of(modifier, "UCataclysmDungeonModifierRules::RowsAHordeNeverHas()\n{"))
    with MODIFIERS_CSV.open(encoding="cp1252", newline="") as handle:
        names = {row["Name"].lstrip("\ufeff"): row["ModifierName"] for row in csv.DictReader(handle)}
    assert [names[key] for key in keys] == list(HORDE_NEVER_DRAWS)
    left_out = code_of(modifier, "UCataclysmDungeonModifierRules::LeftOutOf(const FCataclysmDungeon& Dungeon)")
    assert "Dungeon.SubType == ECataclysmDungeonSubType::Horde ? RowsAHordeNeverHas()" in left_out
    works = code_of(modifier, "UCataclysmDungeonModifierRules::PoolThatWorksIn(")
    assert "if (Dungeon.Type == ECataclysmDungeonType::Cataclysm) { return {}; }" in works
    assert "LeftOutOf(Dungeon)" in works


def test_the_game_asks_with_the_whole_dungeon_where_a_dungeons_own_rows_are_drawn() -> None:
    draw = code_of(EMPIRE / "CataclysmEmpireRun.cpp", "void UCataclysmEmpireRun::GiveModifiersFrom(")
    assert "PoolThatWorksIn(Dungeon, Pool, DifficultyTier)" in draw
