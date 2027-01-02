"""The list of the Void's film, `tools/skill_films/void_*.json`, against the game's scenes. No game is started."""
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

SCENES = (ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmVoidFilm.cpp").read_text(encoding="utf-8")
LISTS = sorted((ROOT / "tools" / "skill_films").glob("void_*.json"))
#: The skills whose skill enchantments the scenes show worn, one scene for each.
SKILLS = ("Beckon", "Rip Away", "Appetite", "Pounce", "Swallow", "Crack Together", "Snatch", "Dragged Under", "Grasping Dark", "Many Arms", "Feeding Dark",
          "Gravity Well", "(?<!Molten )Crush", "No Way Out", "Fold Space", "Shard Rain", "A shard that kills",
          "Swallowed Light", "Erasure", "Collapse", "Fall Inward", "Dark Star")


def scenes_of(what: str) -> dict[str, float]:
    """The scenes added by one function, and how long each lasts."""
    body = SCENES[SCENES.index(f"void {what}("):]
    body = body[:min(at for at in (body.find("\n\t}\n"), body.find("\n\t\t}\n")) if at > 0)]
    return {name: float(seconds) for name, seconds in re.findall(r'Add(?:Run)?\(TEXT\("(\w+)"\), ([\d.]+)f', body)}


@pytest.mark.parametrize("file", LISTS, ids=lambda file: file.stem)
def test_every_part_of_the_film_is_in_its_scene_and_the_film_is_short_enough(file):
    film = json.loads(file.read_text(encoding="utf-8"))
    # THE OWNER SEES ONE FILM for the Fist and the Whip, of at most 40 seconds (the work order of 2026-12-23).
    assert film["at_most"] <= 40
    assert sum(skill_film.seconds_shown(part) for part in film["parts"]) <= film["at_most"]
    for part in film["parts"]:
        lasts = {**scenes_of(part["weapon"]), **scenes_of("AddAura"), **(scenes_of("AddAuraSwims") if part["weapon"] == "Whip" else {}), **scenes_of("AddWalking")}
        assert 0 <= part["from"] < part["to"] <= lasts[part["take"]], part
        assert part["mode"] in skill_film.SHOWN


def test_every_skill_enchantment_of_these_skills_is_worn_in_a_scene_of_its_own():
    with (ROOT / "game" / "Data" / "EnchantmentsPositive.csv").open(encoding="utf-8-sig") as rows:
        there = {next(iter(row.values())): row["Effect"] for row in csv.DictReader(rows)}
    worn = re.findall(r'TEXT\("(Positive_\w+)"\)', SCENES)
    assert len(worn) == len(set(worn)) and set(worn) <= set(there)
    theirs = {name for name, effect in there.items() if any(re.search(rf"\b{skill}\b", effect) for skill in SKILLS)}
    assert len(theirs) == 32 and theirs == {name for name in worn if "converted_into" not in name}


def test_the_film_shows_every_skill_of_both_weapons_and_the_aura():
    film = json.loads((ROOT / "tools" / "skill_films" / "void_fist_and_whip.json").read_text(encoding="utf-8"))
    with (ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig") as rows:
        named = {row["SkillName"] for row in csv.DictReader(rows)
                 if next(iter(row.values())).startswith(("Void_Fist_", "Void_Whip_", "Void_All_Aura"))}
    assert {part["says"] for part in film["parts"]} == named | {"Fist: basic attack", "Whip: basic attack"}


def test_the_film_shows_every_skill_of_the_staff_standing_and_running():
    films = {name: json.loads((ROOT / "tools" / "skill_films" / f"{name}.json").read_text(encoding="utf-8")) for name in ("void_staff", "void_staff_running")}
    with (ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig") as rows:
        named = {row["SkillName"] for row in csv.DictReader(rows) if next(iter(row.values())).startswith("Void_Staff_")}
    assert len(named) == 5
    assert {part["says"] for part in films["void_staff"]["parts"]} >= named | {"Staff: basic attack"}
    assert {part["says"] for part in films["void_staff_running"]["parts"]} >= {f"Running: {name}" for name in named | {"basic attack"}}
