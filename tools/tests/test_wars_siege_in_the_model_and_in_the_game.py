"""The siege, War's Quest dungeon: what the model and the game both say about it is the same."""
from __future__ import annotations

import csv
import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
EMPIRE = REPO_ROOT / "game" / "Source" / "CataclysmEmpire" / "Empire"
SURGE_H = EMPIRE / "CataclysmSurge.h"
SURGE_CPP = EMPIRE / "CataclysmSurge.cpp"
MODIFIER_CPP = EMPIRE / "CataclysmDungeonModifier.cpp"
SIEGE_H = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmSiege.h"
SIEGE_CPP = SIEGE_H.with_suffix(".cpp")
MODIFIERS_CSV = REPO_ROOT / "game" / "Data" / "DungeonModifiers.csv"


def read(path: pathlib.Path) -> str:
    return path.read_text(encoding="utf-8").replace("\r\n", "\n")


def constant(text: str, name: str) -> int:
    found = re.findall(rf"constexpr int32 {name} = (\d+);", text)
    assert len(found) == 1, f"{name}: {found}"
    return int(found[0])


def code_of(text: str) -> str:
    return re.sub(r"\s+", " ", re.sub(r"//[^\n]*", "", text))


def test_it_has_as_many_floors_in_both_and_its_parts_fill_them() -> None:
    from cataclysm_sim.config import TuningConfig

    header = read(SURGE_H)
    floors = constant(header, "SiegeFloors")
    assert floors == TuningConfig().siege_floors == 8
    # THE OWNER'S EIGHT: three of the army, four of the weapons, one of the commander.
    assert (constant(header, "SiegeArmyFloors"), constant(header, "SiegeWeaponFloors")) == (3, 4)


def test_the_game_makes_it_exactly_that_deep() -> None:
    code = code_of(read(SURGE_CPP))
    code = code[code.index("FCataclysmDungeon UCataclysmSurgeScheduler::MakeDungeon("):]
    parts = ["const bool bTheSiege = Kind == ECataclysmDungeonType::Quest && Cataclysm == ECataclysmType::War;",
             "if (bTheSiege) { Spec.LeastFloors = SiegeFloors; Spec.MostFloors = SiegeFloors; }",
             "Stream.RandRange(Spec.LeastFloors, Spec.MostFloors)"]
    at = [code.find(part) for part in parts]
    assert -1 not in at, parts[at.index(-1)]
    assert at == sorted(at)


def numbers(text: str) -> list[float]:
    return [float(one.rstrip("f")) for one in re.findall(r"-?\d+(?:\.\d+)?f?", text)]


def test_its_weapons_are_as_strong_in_both() -> None:
    from cataclysm_sim import siege

    code = read(SIEGE_CPP)
    for name, ours in (("SiegeHealthFirst", siege.HEALTH_SHARES_FIRST), ("SiegeHealthLast", siege.HEALTH_SHARES_LAST)):
        row = re.search(rf"constexpr float {name}\[\] = \{{(.*?)\}};", code).group(1)
        assert numbers(row) == list(ours), name


def test_their_shots_are_the_same_in_both() -> None:
    from cataclysm_sim import siege

    code = read(SIEGE_CPP)
    for shot in siege.SHOTS:
        row = re.search(rf"FCataclysmSiegeShotRow {shot.weapon.capitalize()} = \{{(.*?)\}};", code).group(1)
        # THE LAST TWO ARE HOW IT FLIES, which only the game knows.
        assert numbers(row)[:7] == [shot.radius_m * 100.0, shot.warning_s, shot.pause_s, shot.damage,
                                    float(shot.pieces), shot.burns_s, shot.burn_a_second], shot.weapon
    between = re.search(r"SecondsBetweenStones = (.*?);", read(SIEGE_H)).group(1)
    assert numbers(between) == [siege.SECONDS_BETWEEN_STONES]


def test_the_rows_it_never_draws_are_the_same() -> None:
    from cataclysm_sim.modifiers import SIEGE_NEVER_DRAWS

    code = code_of(read(MODIFIER_CPP))
    of_its_place = re.search(r"TArray<FName> Field = \{(.*?)\};", code).group(1)
    of_its_own = re.search(r"::SiegePoolFor\(.*?TArray<FName> Never = \{(.*?)\};", code).group(1)
    keys = re.findall(r'TEXT\("(\w+)"\)', of_its_place + of_its_own)
    with MODIFIERS_CSV.open(encoding="cp1252", newline="") as handle:
        names = {row["Name"].lstrip("\ufeff"): row["ModifierName"] for row in csv.DictReader(handle)}
    assert [names[key] for key in keys] == list(SIEGE_NEVER_DRAWS)
