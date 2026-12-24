"""The script that builds the five general effects. The editor is not started: what they look like is judged in pictures."""
import math
import re

import pytest
from test_enemy_effects import MATERIALS, ROOT, SKILLS, SOURCE, tables

GENERAL = tables("generate_general_effects", generate_skill_effects=SKILLS)
EFFECTS = {name: emitters for systems in GENERAL.SYSTEMS.values() for name, (_, emitters) in systems.items()}
EMITTERS = [pytest.param(spec, id=f"{system} {name}") for system, emitters in EFFECTS.items() for name, spec in emitters.items()]


@pytest.mark.parametrize("spec", EMITTERS)
def test_an_emitter_is_one_the_builder_can_make(spec):
    assert spec["material"] in MATERIALS.INSTANCES
    assert ("burst" in spec) != ("rate" in spec)
    assert "{age}" in spec["alpha"]
    words = [text for text in spec.values() if isinstance(text, str)]
    assert not [text for text in words if re.search(r"rand\(\d+\)", text)], "rand(25) is another function than rand(25.0)"
    assert not [text for text in words if re.search(r"pow\((?!\{age\},|1\.0 - \{age\},|User\.Scale,)", text)], "pow of a number below nought is no number"


def test_the_game_loads_each_of_them():
    loaded = {}
    for shape in ("Impact", "Ground", "Projectile", "Cast", "Strike"):
        text = (SOURCE / f"Cataclysm{shape}Effect.cpp").read_text(encoding="utf-8")
        loaded[shape] = re.search(r'SystemAssetPath\s*=\s*TEXT\(\s*"(/Game/[\w/]+)\.\w+"', text)[1]
    assert sorted(loaded.values()) == sorted(f"{folder}/{name}" for folder, systems in GENERAL.SYSTEMS.items() for name in systems)


def test_each_is_left_out_by_the_rule_of_its_kind():
    assert {name: kind for systems in GENERAL.SYSTEMS.values() for name, (kind, _) in systems.items()} == {
        "NS_Impact_Point": "FXT_Enemy", "NS_Impact_Ground": "FXT_Ambient", "NS_Proj_Body": "FXT_Enemy",
        "NS_Cast_Windup": "FXT_PlayerSkill", "NS_Strike_Arc": "FXT_Enemy"}


def test_each_exposes_what_the_game_sets():
    """Niagara says nothing when the game sets a name an effect does not have. The two colours come from the shared builder."""
    text = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmElementVisuals.h").read_text(encoding="utf-8")
    named = set(re.findall(r'TEXT\("(\w+)"\)', text))
    assert named <= {name for name, *_ in GENERAL.BLOCK} | {"ElementColour", "ElementColourDark"}


def test_none_carries_a_light():
    """Seventy blows were counted at once in one fight, 2026-08-22."""
    assert not [name for name, emitters in EFFECTS.items() for spec in emitters.values() if "light" in spec]


def most(text):
    """The largest a place or a speed gets to one side: every `rand` at its most, every direction the same one, and nothing upward."""
    text = re.sub(r" \+ float3\(0, 0, .*\)$", "", text.replace(GENERAL.ON, "1.0").replace(GENERAL.AROUND, "1.0"))
    return eval(text.replace("rand", ""))  # noqa: S307 -- our own script's numbers


def reach(spec):
    """Where the outer side of a piece is at its end, in centimetres: the air slows it as Niagara does."""
    life, drag = spec["life"][1], spec["drag"]
    return most(spec["at"]) + most(spec["speed"]) * (1.0 - math.exp(-drag * life)) / drag + (spec["wide"][1] / 2.0 if spec["material"] == "MI_FX_Dust" else 0.0)


def test_a_blow_is_small_and_soon_over_and_lays_nothing_on_the_floor():
    blow = EFFECTS["NS_Impact_Point"]
    assert max(spec["life"][1] for spec in blow.values()) <= 0.35 and blow["Heart"]["life"] == (0.1, 0.1)
    assert 8 <= blow["Chips"]["burst"] <= 14
    assert not [name for name, spec in blow.items() if spec.get("floor")]
    assert min(spec["toward"] for spec in blow.values()) >= 50.0, "most blows are placed in the middle of a body, which would hide them"
    for name in ("Chips", "Dust"):
        assert reach(blow[name]) <= 45.0, (name, reach(blow[name]))


def test_an_area_is_as_wide_as_it_is_told_and_gone_in_half_a_second():
    area = EFFECTS["NS_Impact_Ground"]
    assert max(spec["life"][1] for spec in area.values()) == 0.5
    assert area["Cracks"]["floor"] and "User.Floor" in area["Cracks"]["at"], "it starts on the floor, not at a body's middle"
    # The picture of the cracks reaches 0.85 of its half width, which is written at MI_FX_Scorch's own picture.
    assert 0.9 <= 0.85 * area["Cracks"]["wide"][1] / 200.0 <= 1.0


def test_an_arc_ends_where_the_blow_stops_reaching():
    """At every size: the outer side of its edge is the radius, and what lies behind it stays inside."""
    arc = EFFECTS["NS_Strike_Arc"]
    assert arc["Edge"]["life"][1] <= 0.13 and arc["Edge"]["wide"][1] <= 8
    assert "100.0 * User.Scale - 3.0 * pow(User.Scale, 0.4)" in arc["Edge"]["at"]
    for name in ("Dust", "Torn"):
        near, spread = map(float, re.search(r"\((\d+\.\d) \+ rand\((\d+\.\d)\)\) \* User\.Scale", arc[name]["at"]).groups())
        assert near + spread + arc[name]["wide"][1] / 2 <= 111.0, name
    # A third of a turn, as wide as one of the three in which the game draws a blow all round.
    assert GENERAL.HALF * 2 == pytest.approx(2.094, abs=0.02)


def test_a_quick_casts_trail_is_denser_and_only_its_trail():
    """`UCataclysmProjectileEffect` multiplies `User.Intensity`'s default, so nought would leave no trail at all."""
    assert [name for name, spec in EFFECTS["NS_Proj_Body"].items() if spec.get("denser")] == ["Smoke", "Frayed"]
    assert dict((name, value) for name, _, value, _ in GENERAL.BLOCK)["Intensity"] == {"value": 1.0}


def test_what_follows_is_sized_in_its_own_words():
    """The builder multiplies a place and a speed by the size only where an emitter does not follow what it is fastened to."""
    for system in ("NS_Proj_Body", "NS_Strike_Arc"):
        for name, spec in EFFECTS[system].items():
            assert not spec.get("follows") or "User.Scale" in spec["at"], (system, name)


def test_a_beginning_is_seen_from_its_first_moment():
    begins = EFFECTS["NS_Cast_Windup"]
    assert begins["Smoke"]["alpha"].startswith("min(1.0, 0.5 +") and begins["Heart"]["grow"].startswith("0.35 +")
    assert max(spec["life"][1] for spec in begins.values()) <= 0.45
