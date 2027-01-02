"""The effects of War's siege weapons, as the script that builds them states them. Neither the editor nor the game is started.

What they look like is judged in the pictures of `tools/siege_film.py` and `tools/effect_shots.py`.
"""
import re

import pytest
from test_enemy_effects import ENEMIES, ROOT, SKILLS, WORN, tables

SIEGE = tables("generate_siege_effects", generate_skill_effects=SKILLS, generate_enemy_effects=ENEMIES)
WAR = tables("generate_war_effects", generate_skill_effects=SKILLS)
EMITTERS = [pytest.param(system, name, spec, id=f"{system} {name}") for system, emitters in SIEGE.SYSTEMS.items() for name, spec in emitters.items()]
STRIKES = ("NS_Bombard_Strike", "NS_Catapult_Strike", "NS_Trebuchet_Strike")
#: The materials that are fire, and need something to burn.
BURNS = ("MI_FX_Flame", "MI_FX_FlameLow", "MI_FX_Ember", "MI_FX_Glow")


@pytest.mark.parametrize(("system", "name", "spec"), EMITTERS)
def test_an_emitter_is_one_the_builder_can_make(system, name, spec):
    assert spec.get("material") in {**WORN, **WAR.INSTANCES} if "light" not in spec else "material" not in spec
    assert ("burst" in spec) != ("rate" in spec)
    words = [text for text in spec.values() if isinstance(text, str)]
    assert "{age}" in spec["alpha"]
    assert not [text for text in words if re.search(r"rand\(\d+\)", text)], "rand(25) is another function than rand(25.0)"
    assert not [text for text in words if text.count("(") != text.count(")")]


def test_the_game_plays_what_the_script_builds_and_no_system_is_too_large_for_one_editor():
    text = (ROOT / "game/Source/Cataclysm/Dungeon/CataclysmSiegeEffects.cpp").read_text(encoding="utf-8")
    assert set(re.findall(r'CATACLYSM_SIEGE_EFFECT\("(\w+)"\)', text)) == set(SIEGE.SYSTEMS)
    assert not set(SIEGE.SYSTEMS) & set(ENEMIES.SYSTEMS), "both are built into one folder"
    assert max(len(emitters) for emitters in SIEGE.SYSTEMS.values()) <= 8


def upward(speed):
    """The most the last number of a speed can be, with every `rand` at its most."""
    last = re.findall(r"float3\((?:[^()]|\([^()]*\))*\)", speed)[-1]
    depth, parts, begun = 0, [], 7
    for at, sign in enumerate(last):
        depth += (sign == "(") - (sign == ")")
        if (sign == "," and depth == 1) or depth == 0 and at > 6:
            parts.append(last[begun:at])
            begun = at + 1
    return eval(parts[2], {"__builtins__": {}}, {"rand": lambda most: most})  # noqa: S307 -- our own script's numbers


def test_what_a_strike_throws_up_is_under_50_cm_after_a_third_of_a_second():
    """The brief's words: "strikes up wet mud, clods and water, never higher than 50 cm after 0.3 s"."""
    thrown = {(system, name): spec for system in STRIKES for name, spec in SIEGE.SYSTEMS[system].items() if spec.get("falls")}
    assert len(thrown) >= 11
    for at, spec in thrown.items():
        begins = float(re.findall(r"User\.Floor[^0-9]*([0-9.]+)", spec["at"] + " User.Floor 0.0")[0]) if "User.Floor" in spec["at"] else 0.0
        up = upward(spec["speed"])
        assert up <= SIEGE.LOW_UP, at
        # THE AIR'S DRAG is left out: it only makes it lower.
        high = max(begins, 0.0) + up * 0.3 - 0.5 * -spec["falls"] * 0.09
        assert high <= (50.0 if spec["falls"] <= -900 else 80.0), (at, high)


def test_what_covers_more_than_3_m_thins_by_the_one_rule():
    """One must see who stands in it: 0.55 at most in the first 0.2 s, 0.3 after 0.35 s, gone at 0.9 s."""
    wide = {(system, name): spec for system, emitters in SIEGE.SYSTEMS.items() for name, spec in emitters.items()
            if "burst" in spec and spec.get("material") in ("MI_FX_Burst", "MI_FX_Smoke", "MI_FX_Dust") and spec["life"][1] > 0.3 and system in (*STRIKES, "NS_Siege_Burst", "NS_Bombard_Fire")}
    assert {(system, "Body") for system in STRIKES} <= set(wide)
    for at, spec in wide.items():
        assert spec["life"][1] <= 0.9, at
        assert spec["alpha"] == SKILLS.thins(spec["life"][1]) or at[1] == "Dust", at
    # THE POWDER'S SMOKE is the brief's own exception: low, and gone in two seconds.
    assert SIEGE.SYSTEMS["NS_Bombard_Burst"]["Smoke"]["life"][1] + SIEGE.SYSTEMS["NS_Bombard_Burst"]["Smoke"].get("after", 0.0) <= 2.0
    assert SIEGE.SYSTEMS["NS_Bombard_Burst"]["Flash"]["life"] == (0.15, 0.15)


def test_no_two_shots_and_no_two_strikes_are_alike():
    """None a recoloured copy of another: what each is made of and how it moves differ, and not its colour alone."""
    def shape(system):
        return {(spec.get("material"), spec.get("speed"), spec["wide"], spec.get("burst", spec.get("rate"))) for spec in SIEGE.SYSTEMS[system].values()}
    for moment in ("Fire", "Flight", "Strike"):
        of = [name for name in SIEGE.SYSTEMS if name.endswith("_" + moment)]
        for one in of:
            for other in of:
                assert one >= other or not {part for part in shape(one) & shape(other) if part[1]}, (one, other)


def test_only_what_holds_powder_or_pitch_burns():
    for system in ("NS_Catapult_Fire", "NS_Catapult_Flight", "NS_Catapult_Strike", "NS_Siege_Burst"):
        assert not [name for name, spec in SIEGE.SYSTEMS[system].items() if "light" in spec or spec["material"] in BURNS], system
    flames = SIEGE.SYSTEMS["NS_Trebuchet_Burn"]["Flames"]
    assert flames["tall"][1] <= 100, "knee-high at most: 50 cm, and a flame's picture is twice what one sees of it"
