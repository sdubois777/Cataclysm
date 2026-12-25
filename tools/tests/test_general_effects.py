"""The script that builds the general effects. The editor is not started: what they look like is judged in pictures."""
import math
import re

import pytest
from test_enemy_effects import MATTER, ROOT, SKILLS, SOURCE, WORN, at_number, tables
from test_skill_effect_generators import DEATH, VOID

GENERAL = tables("generate_general_effects", generate_skill_effects=SKILLS)
EFFECTS = {name: emitters for systems in GENERAL.SYSTEMS.values() for name, (_, emitters) in systems.items()}
EMITTERS = [pytest.param(spec, id=f"{system} {name}") for system, emitters in EFFECTS.items() for name, spec in emitters.items()]


@pytest.mark.parametrize("spec", EMITTERS)
def test_an_emitter_is_one_the_builder_can_make(spec):
    assert spec["material"] in {**WORN, **VOID.INSTANCES, **DEATH.INSTANCES}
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
    enemies = re.findall(r'\{TEXT\("\w+"\), TEXT\("(/Game/[\w/]+)\.\w+"\)\}', (SOURCE / "CataclysmCastEffect.cpp").read_text(encoding="utf-8"))
    assert sorted([*loaded.values(), *enemies]) == sorted(f"{folder}/{name}" for folder, systems in GENERAL.SYSTEMS.items() for name in systems)


def test_each_is_left_out_by_the_rule_of_its_kind():
    assert {name: kind for systems in GENERAL.SYSTEMS.values() for name, (kind, _) in systems.items()} == {
        "NS_Impact_Point": "FXT_Enemy", "NS_Impact_Ground": "FXT_Ambient", "NS_Proj_Body": "FXT_Enemy",
        "NS_Cast_Windup": "FXT_PlayerSkill", "NS_Strike_Arc": "FXT_Enemy",
        "NS_Cast_Void": "FXT_Enemy", "NS_Cast_Death": "FXT_Enemy", "NS_Cast_War": "FXT_Enemy"}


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
    return most(spec["at"]) + most(spec["speed"]) * (1.0 - math.exp(-drag * life)) / drag + spec["wide"][1] / 2.0


def test_a_blow_is_found_at_once_and_its_pieces_fly_away_from_whoever_struck():
    """The coordinating session's measures of 2026-12-24: 60 to 90 cm wide, a bright core for 0.15 s, 8 to 12 pieces, dust for 0.4 s."""
    blow = EFFECTS["NS_Impact_Point"]
    assert blow["Heart"]["life"] == (0.15, 0.15) and 60 <= blow["Heart"]["tall"][1] <= 90
    assert 8 <= blow["Chips"]["burst"] <= 12 and 0.4 <= blow["Dust"]["life"][1] <= 0.45
    assert max(spec["life"][1] for spec in blow.values()) <= 0.45
    assert not [name for name, spec in blow.items() if spec.get("floor")]
    assert min(spec["toward"] for spec in blow.values()) >= 50.0, "most blows are placed in the middle of a body, which would hide them"
    assert reach(blow["Dust"]) <= 45.0
    on, all_round = (float(re.search(rf"{re.escape(way)} \* \((\d+\.\d)", blow["Chips"]["speed"])[1]) for way in (GENERAL.ON, GENERAL.AROUND))
    assert on >= 2.0 * all_round, "the pieces fly all round and not away"


def test_the_pieces_of_a_blow_are_dark_and_no_two_alike():
    """The coordinating session, 2026-12-24: pale and pink they were petals. At most about 55 of 255, a third smaller, each of its own size."""
    chips = EFFECTS["NS_Impact_Point"]["Chips"]
    assert chips["colour"] == GENERAL.SHARD and "ElementColourDark" not in chips["colour"], "a type's dark colour made them pink"
    parts = [tuple(map(float, one.split(", "))) for one in re.findall(r"float3\((0\.\d+, 0\.\d+, 0\.\d+)\)", GENERAL.SHARD)]
    assert len(parts) == 2 and all(max(one) <= 0.24 and one[0] >= one[1] >= one[2] for one in parts)
    sizes = {(round(n * 0.618034 % 1, 2), round((n * 0.7548777 + 0.3) % 1, 2)) for n in range(chips["burst"])}
    assert len(sizes) == chips["burst"] and "0.618034" in chips["size"] and "0.7548777" in chips["size"]
    assert chips["wide"][1] * 1.5 <= 10.5 and chips["tall"][1] * 1.7 <= 17.0


def test_every_general_effect_is_drawn_before_the_warnings_on_the_floor():
    """Seen in the pictures of 2026-12-24: a crack lay over a red warning. Each place in the game that starts one says it, before it starts it."""
    folder = ROOT / "game/Source/Cataclysm/AbilitySystem"
    for name, places in {"Impact": 1, "Ground": 2, "Strike": 1, "Cast": 1, "Projectile": 1}.items():
        text = (folder / f"Cataclysm{name}Effect.cpp").read_text(encoding="utf-8")
        starts = re.split(r"UNiagaraFunctionLibrary::SpawnSystem\w+\(", text)[1:]
        assert len(starts) == places, name
        for start in starts:
            assert "SetTranslucentSortPriority(FCataclysmEnemyVisuals::DrawnBeforeWarnings);" in start.split("Component->Activate(")[0], name


def test_an_area_shows_how_far_it_reached_within_a_quarter_of_a_second():
    area = EFFECTS["NS_Impact_Ground"]
    assert max(spec["life"][1] for spec in area.values()) <= 0.8
    assert area["Cracks"]["floor"] and "User.Floor" in area["Cracks"]["at"], "it starts on the floor, not at a body's middle"
    # The radius of the cracks' picture is the area's, and the shader reads the time that is left out of the alpha.
    assert MATTER.REACHES * area["Cracks"]["wide"][1] / 200.0 == pytest.approx(1.0)
    assert area["Cracks"]["life"] == (MATTER.CRACK_LASTS, MATTER.CRACK_LASTS) and area["Cracks"]["alpha"] == "1.0 - {age}"
    assert "tilt" not in area["Cracks"], "the shader turns the picture, so that the sun stays where it is"
    begins, runs, seconds, bent = map(float, re.search(r"Come = ([\d.]+) \+ ([\d.]+) \* pow\(saturate\(T / ([\d.]+)\), ([\d.]+)\)",
                                                       MATTER.WORDS["M_FX_Crack"][1]).groups())
    assert begins + runs >= 1.0 and seconds <= 0.25 and bent < 1.0
    # The dust runs with them, in six banks of three or four clouds that stop 65 to 110% of the way out, and none is as large as the next.
    dust, slowed = area["Dust"], (1.0 - math.exp(-area["Dust"]["drag"] * 0.25)) / area["Dust"]["drag"]
    base, more, rest = map(float, re.search(r"\(([\d.]+) \+ ([\d.]+) \* frac\(.*?0\.4\) \+ rand\(([\d.]+)\)", dust["speed"]).groups())
    assert 0.6 * 100.0 <= 12.0 + base * slowed and 100.0 <= 20.0 + (base + more + rest) * slowed <= 110.0
    assert dust["size"] == "User.Scale * (0.6 + rand(1.0))" and dust["tilt"] == 180
    banks = [math.floor((n + 0.5) * 0.3) for n in range(dust["burst"])]
    assert sorted({banks.count(bank) for bank in banks}) == [3, 4] and len(set(banks)) == 6


def test_dust_is_never_lighter_than_the_sunlit_floor():
    """At most 90 of 255 (2026-12-24): twice this colour was measured at 130 in the first moment of a swing. One colour for all of it, and no ring of dust."""
    dust = {name: emitters["Dust"] for name, emitters in EFFECTS.items() if "Dust" in emitters and not name.startswith("NS_Cast_")}
    assert {name: spec["burst"] for name, spec in dust.items()} == {"NS_Impact_Point": 3, "NS_Strike_Arc": 11, "NS_Impact_Ground": 20}
    assert {spec["colour"] for spec in dust.values()} == {MATTER.DUST} and {spec["material"] for spec in dust.values()} == {"MI_FX_Billow"}
    lightest = max(at_number(MATTER.DUST.replace("rand(0.4)", "0.4"), 0))
    assert lightest * (0.5 + MATTER.INSTANCES["MI_FX_Billow"][2]["Heat"]) * 0.6 <= 0.06, "0.122 was 130 of 255, and half as much light is 90"


def test_a_swings_light_is_a_thin_line_in_its_outer_fifteen_centimetres():
    """At every size: the outer side of its edge is the radius, and what lies behind it stays inside."""
    arc = EFFECTS["NS_Strike_Arc"]
    assert arc["Edge"]["wide"] == (15, 15) and "100.0 * User.Scale - 7.5 * pow(User.Scale, 0.4)" in arc["Edge"]["at"]
    assert arc["Edge"]["life"][1] == pytest.approx(0.1 + GENERAL.RUN)
    assert [name for name, spec in arc.items() if spec["material"] != "MI_FX_Billow"] == ["Edge"]
    # NO DASHES: a stroke that shrinks goes out while it still touches the next one.
    goes_out = float(re.search(r"step\((0\.\d+), " + re.escape(GENERAL.LEFT), arc["Edge"]["alpha"])[1])
    assert arc["Edge"]["grow"].startswith(GENERAL.LEFT)
    assert goes_out * arc["Edge"]["tall"][0] >= 2.0 * 100.0 * 2 * GENERAL.HALF / (GENERAL.STROKES - 1)
    near, spread = map(float, re.search(r"\((\d+\.\d) \+ rand\((\d+\.\d)\)\) \* User\.Scale", arc["Dust"]["at"]).groups())
    assert near + spread + arc["Dust"]["wide"][1] / 2 <= 111.0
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
    # NO PLAIN BALL OF LIGHT: of a soft light a little less than half its width is seen, which is a fist's.
    assert begins["Heart"]["wide"][1] <= 24
    # DRAWN INTO THE HAND: flames in a warm colour's, splinters in a cold one's, and never both.
    assert begins["Flames"]["alpha"].startswith(GENERAL.WARM) and begins["Splinters"]["alpha"].startswith(f"(1.0 - {GENERAL.WARM})")
    assert f"{GENERAL.AROUND} * (-" in begins["Smoke"]["speed"]
    # NO FLOWER, 2026-12-24: 9 to 14 tongues of 8 to 40 cm from uneven sides, that start at different times and end in the hand.
    for name in ("Flames", "Splinters"):
        many = range(begins[name]["burst"])
        assert 9 <= len(many) <= 14 and begins[name]["speed"].startswith(f"{GENERAL.FROM} * -")
        long = [at_number(GENERAL.LONG, n) for n in many]
        assert 8.0 <= min(long) <= 14.0 and 32.0 <= max(long) <= 40.0
        sides = sorted(math.degrees(at_number(GENERAL.SIDE, n)) % 360.0 for n in many)
        between = [after - before for before, after in zip(sides, [*sides[1:], sides[0] + 360.0], strict=True)]
        assert max(between) >= 4.0 * min(between), "they stand as evenly as petals"
        starts = [at_number(GENERAL.STARTS, n) for n in many]
        assert min(starts) == 0.0 and max(starts) >= 0.12 and len(set(starts)) == len(starts)
        for number in many:
            # Seen from its start on, and not after it has come to the hand.
            seen = [at_number(GENERAL.SEEN, number, age / 100.0) for age in range(45)]
            assert not any(seen[:int(starts[number] * 100.0)]) and max(seen) > 0.9 and seen[-1] == 0.0
    assert begins["Smoke"]["alpha"].startswith("min(1.0, 0.5 +") and begins["Heart"]["grow"].startswith("0.35 +")
    assert max(spec["life"][1] for spec in begins.values()) <= 0.45


def test_the_casters_of_the_void_of_death_and_of_war_have_neither_flames_nor_sparks():
    """`docs/Enemy_Looks.md`, and the coordinating session on 2026-12-24: black drops with a little violet; cold breath and dust; earth and dull iron."""
    begins = {name: emitters for name, emitters in EFFECTS.items() if name in ("NS_Cast_Void", "NS_Cast_Death", "NS_Cast_War")}
    assert len(begins) == 3
    for name, emitters in begins.items():
        assert not [part for part, spec in emitters.items() if re.search("Ember|Flame", spec["material"])], name
        # NOT THE DAMAGE TYPE'S COLOUR, which is the player's too.
        assert not [part for part, spec in emitters.items() if "ElementColour" in str(spec)], name
        assert max(spec["life"][1] for spec in emitters.values()) <= 0.8 and 3 <= len(emitters) <= 5, name
    assert not [part for part, spec in {**begins["NS_Cast_Death"], **begins["NS_Cast_War"]}.items() if "Glow" in spec["material"]], "nothing glows"


def numbers(colour):
    """The brightest channel of each of a colour's two ends."""
    return [max(map(float, one)) for one in re.findall(r"float3\((0\.\d+), (0\.\d+), (0\.\d+)\)", colour)]


def test_deaths_dust_is_dark_and_what_a_soldiers_foot_throws_up_is_no_ring():
    """Death's at most 90 of 255 on the sunlit floor, as every other's. War's is lighter than the floor, the coordinating session on 2026-12-24: at the
    floor's own darkness nobody saw it. And thirty even clouds that ran alike were a circle drawn on the floor, which only a warning may be."""
    dust = EFFECTS["NS_Cast_Death"]["Dust"]
    assert dust["material"] == "MI_FX_Billow" and max(numbers(dust["colour"])) * (0.5 + MATTER.INSTANCES["MI_FX_Billow"][2]["Heat"]) * 0.6 <= 0.06
    war = EFFECTS["NS_Cast_War"]
    dust, many = war["Dust"], range(war["Dust"]["burst"])
    assert numbers(dust["colour"]) == [0.08, 0.145] and dust["alpha"].startswith("0.75 *") and len(many) == 11
    sides = [math.degrees(at_number(GENERAL.DUST_SIDE, n)) for n in many]
    speeds, larges = ([at_number(one, n) for n in many] for one in (GENERAL.DUST_FAST, GENERAL.DUST_LARGE))
    assert 110.0 <= min(speeds) <= 140.0 and 340.0 <= max(speeds) <= 370.0 and 110.0 * max(larges) >= 100.0 and 26.0 <= 110.0 * min(larges) <= 34.0
    before = [abs((side + 180.0) % 360.0 - 180.0) < 90.0 for side in sides]
    assert len(many) > sum(before) >= 8, "most of it lies the way he will shoot, and some behind him"
    # AT NO MOMENT ON MORE THAN A THIRD OF THE WAY ROUND: a cloud is seen to 0.35 of its width on each side of its middle.
    for seconds in (0.017, 0.033, 0.067, 0.1, 0.2, 0.3, 0.45, 0.6):
        gone = (1.0 - math.exp(-dust["drag"] * seconds)) / dust["drag"]
        grown = 0.35 + 0.65 * (1.0 - (1.0 - seconds / dust["life"][1]) ** 3)
        on = set()
        for side, speed, large in zip(sides, speeds, larges, strict=True):
            half = math.degrees(math.asin(min(1.0, 0.35 * 110.0 * large * grown / (20.0 + speed * gone))))
            on |= {degree % 360 for degree in range(int(side - half), int(side + half) + 1)}
        assert len(on) <= 120, (seconds, len(on))
    assert all(spec["follows"] and "14.0 - User.Floor" in spec["at"] for spec in war.values())


def test_the_voids_cast_is_a_black_lump_and_its_violet_is_only_an_edge():
    void = EFFECTS["NS_Cast_Void"]
    # SOLID TO ITS EDGE. `MI_Void_Clot` has holes, and the light behind it came through them (the second pictures of 2026-12-24).
    assert void["Lump"]["material"] == "M_FX_Drop" and void["Lump"]["wide"][0] >= 80 and void["Lump"]["alpha"] == "1.0 - 0.0 * {age}"
    assert void["Edge"]["behind"] and void["Edge"]["life"][1] < void["Lump"]["life"][0], "the light goes before the lump goes"
    assert void["Edge"]["colour"] == f"{GENERAL.VIOLET} * 0.8" and void["Edge"]["wide"][1] <= 1.9 * void["Lump"]["wide"][1]
    many = range(void["Strings"]["burst"])
    away, lit = ([at_number(one, n) for n in many] for one in (GENERAL.FAR, GENERAL.LIT))
    assert sum(lit) == len(many) / 4, "every fourth is lit"
    assert max(far for far, shines in zip(away, lit, strict=True) if not shines) >= 95.0
    assert max(far for far, shines in zip(away, lit, strict=True) if shines) <= 65.0, "black reaches farther than violet"
    # EACH COMES TO THE HAND before its time is up.
    for n in many:
        left = at_number(GENERAL.FAR_STILL, n, void["Strings"]["life"][0])
        assert left <= 15.0, (n, left)
    # NO SMALLER BEFORE A SMALL SHOT, and before the creature's own head.
    assert all(spec["size"].endswith(GENERAL.WIDE) and spec["toward"] >= 120.0 for spec in void.values())


def test_the_game_knows_where_the_effect_draws_the_hand():
    said = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmCastEffect.h").read_text(encoding="utf-8")
    ahead, by_scale, above = (float(re.search(rf"{name} = ([\d.]+)f;", said)[1]) for name in ("HandAheadCm", "HandAheadPerScaleCm", "HandAboveCm"))
    assert f"float3({ahead} + {by_scale} * User.Scale, 0.0, {above})" == GENERAL.HAND
