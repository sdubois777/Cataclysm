"""The list of Death's film, `tools/skill_films/death_*.json`, against the game's scenes. No game is started."""
from __future__ import annotations

import csv
import json
import pathlib
import re
import sys

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import skill_film  # noqa: E402

SCENES = (ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmDeathFilm.cpp").read_text(encoding="utf-8")
LISTS = sorted((ROOT / "tools" / "skill_films").glob("death_*.json"))


def scenes_of(what: str) -> dict[str, float]:
    """The scenes added by one function, and how long each lasts."""
    body = SCENES[SCENES.index(f"void {what}("):]
    body = body[:min(at for at in (body.find("\n\t}\n"), body.find("\n\t\t}\n")) if at > 0)]
    return {name: float(seconds) for name, seconds in re.findall(r'Add\(TEXT\("(\w+)"\), ([\d.]+)f', body)}


@pytest.mark.parametrize("file", LISTS, ids=lambda file: file.stem)
def test_every_part_of_the_film_is_in_its_scene_and_the_film_is_short_enough(file):
    film = json.loads(file.read_text(encoding="utf-8"))
    assert film["at_most"] <= 30
    assert sum(skill_film.seconds_shown(part) for part in film["parts"]) <= film["at_most"]
    for part in film["parts"]:
        lasts = {**scenes_of(part["weapon"]), **scenes_of("AddAura"), **scenes_of("AddWalking")}
        assert 0 <= part["from"] < part["to"] <= lasts[part["take"]], part
        assert part["mode"] in skill_film.SHOWN


def test_what_the_player_wears_in_a_scene_is_a_row():
    with (ROOT / "game" / "Data" / "EnchantmentsPositive.csv").open(encoding="utf-8-sig") as rows:
        there = {next(iter(row.values())) for row in csv.DictReader(rows)}
    worn = re.findall(r'TEXT\("(Positive_\w+)"\)', SCENES)
    assert len(worn) == 59
    assert set(worn) <= there


@pytest.mark.parametrize("weapons, more", [(("Dagger", "Greataxe"), ("Death_All_Aura",)), (("Greatsword", "Wand"), ()), (("Staff", "Sword"), ())])
def test_the_film_shows_every_skill_of_both_weapons_and_the_aura(weapons, more):
    file = "death_" + "_and_".join(weapons).lower() + ".json"
    film = json.loads((ROOT / "tools" / "skill_films" / file).read_text(encoding="utf-8"))
    with (ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig") as rows:
        named = {row["SkillName"] for row in csv.DictReader(rows)
                 if next(iter(row.values())).startswith((*(f"Death_{one}_" for one in weapons), *more))}
    said = {part["says"].removesuffix(", near") for part in film["parts"]}
    assert said == named | {f"{one}: basic attack" for one in weapons}
