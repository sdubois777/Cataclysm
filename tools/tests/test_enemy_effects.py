"""The script that builds the enemies' effects, and the camera that films them. Neither the editor nor the game is started.

What the effects look like is judged in the camera's pictures (`tools/enemy_film.py`).
"""
import importlib.util
import math
import re
import sys
from pathlib import Path
from unittest import mock

import pytest

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "game/Source/Cataclysm/AbilitySystem"
sys.path.insert(0, str(ROOT / "tools"))

import enemy_film  # noqa: E402


def tables(name, **beside):
    """The script with nothing behind `unreal`: only what it states is read, and nothing is built."""
    spec = importlib.util.spec_from_file_location(name, ROOT / "tools" / f"{name}.py")
    module = importlib.util.module_from_spec(spec)
    with mock.patch.dict(sys.modules, {"unreal": mock.MagicMock(), **beside}):
        spec.loader.exec_module(module)
    return module


MATERIALS = tables("generate_effect_materials")
MATTER = tables("generate_matter_materials")
#: Dust, smoke and chips of stone: the simulated pictures, on a material of their own since 2026-12-30.
LIT = tables("generate_lit_effect_materials")
SKILLS = tables("generate_skill_effects")
#: Death's boss is made of Death's own matter.
DEATH = tables("generate_death_effects", generate_skill_effects=SKILLS)
ENEMIES = tables("generate_enemy_effects", generate_skill_effects=SKILLS, generate_death_effects=DEATH)
#: Every material an emitter can wear.
#: The Void Nexus is made of the Void's slime, whose three materials the Void's own script makes.
VOID = tables("generate_void_effects", generate_skill_effects=SKILLS, generate_effect_materials=MATERIALS)
WORN = {**MATERIALS.INSTANCES, **MATTER.INSTANCES, **MATTER.WORDS, **LIT.INSTANCES, **DEATH.INSTANCES, **VOID.INSTANCES}
EMITTERS = [pytest.param(spec, id=f"{system} {name}") for system, emitters in ENEMIES.SYSTEMS.items() for name, spec in emitters.items()]


def at_number(text, number, age=0.0):
    """What one of the script's expressions gives for the particle with this number, at size 1 with the floor 100 cm below. Not for one with `rand`."""
    words = text.replace(SKILLS.S, "1.0").replace("(float)Particles.UniqueID", f"{number}.0").replace("Particles.Age", str(age)).replace("User.Floor", "100.0")

    def times(one, other):
        return tuple(a * b for a, b in zip(one, other, strict=True)) if isinstance(other, Many) else tuple(a * other for a in one)

    class Many(tuple):
        __mul__ = __rmul__ = lambda self, other: Many(times(self, other))
        __add__ = lambda self, other: Many(a + b for a, b in zip(self, other, strict=True))
        __sub__ = lambda self, other: Many(a - b for a, b in zip(self, other, strict=True))

    allowed = {"float2": lambda *of: Many(of), "float3": lambda *of: Many(of), "frac": lambda of: of % 1.0, "step": lambda edge, of: float(of >= edge),
               "saturate": lambda of: min(max(of, 0.0), 1.0), "lerp": lambda a, b, share: a + (b - a) * share, "cos": math.cos, "abs": abs, "min": min, "sin": math.sin, "sqrt": math.sqrt, "pow": pow}
    return eval(words, {"__builtins__": {}}, allowed)  # noqa: S307 -- our own script's numbers


def brightness(text):
    """The three numbers of a colour in the Demonic type's fire, with every `rand` at its most."""
    words = text.replace(SKILLS.FIRE, "float3(1.0, 0.194618, 0.027321)").replace("rand", "")
    return at_number(words, 0)


@pytest.mark.parametrize("spec", EMITTERS)
def test_an_emitter_is_one_the_builder_can_make(spec):
    assert spec.get("material") in WORN if "light" not in spec else "material" not in spec
    assert ("burst" in spec) != ("rate" in spec)
    assert "{age}" in spec["alpha"] and ("{age}" in spec["grow"] or "light" in spec or "speed" in spec or "spin" in spec or "rate" in spec)


@pytest.mark.parametrize("spec", EMITTERS)
def test_the_engine_reads_its_numbers_as_they_are_meant(spec):
    """`rand(25)` is another function than `rand(25.0)`, and `pow` of a number below nought is no number. A size is never below nought."""
    words = [text for text in spec.values() if isinstance(text, str)]
    assert not [text for text in words if re.search(r"rand\(\d+\)", text)]
    assert not [text for text in words if re.search(r"pow\((?!\{age\},|1\.0 - \{age\},|frac\(|Engine\.Owner\.Scale\.x,)", text)]


def test_the_table_names_each_effect_the_script_builds():
    named = {name for path in SOURCE.glob("CataclysmEnemyVisuals*.cpp")
             for name in re.findall(r'CATACLYSM_ENEMY_EFFECT\("(\w+)"\)', path.read_text(encoding="utf-8"))}
    assert named == set(ENEMIES.SYSTEMS)


def test_the_two_fireballs_can_be_told_apart():
    """The owner's pick of 2026-12-23: the Succubus's is dark red with black smoke, the Sentinel's a bright orange lump."""
    soulfire, siege = ENEMIES.SYSTEMS["NS_Soulfire_Flight"], ENEMIES.SYSTEMS["NS_SiegeBolt_Flight"]
    assert soulfire["Smoke"]["colour"] == ENEMIES.SOOT and not [name for name, spec in siege.items() if spec.get("material") == "MI_FX_Billow"]
    # A THIN YELLOW RIM round the white heart is all of it that is not dark red.
    assert [name for name, spec in soulfire.items() if ENEMIES.FIRE in spec["colour"].replace(ENEMIES.DEEP, "").replace(ENEMIES.WHITE, "")] == ["Rim"]
    assert soulfire["Rim"]["wide"][1] < 80 and soulfire["Heart"]["wide"][1] < 50
    assert not [name for name, spec in siege.items() if ENEMIES.DEEP in spec["colour"]]
    # THE LUMP IS 45 CM: its picture reaches 0.8 of its half width on the average.
    assert siege["Lump"]["material"] == "MI_FX_Slag" and siege["Lump"]["colour"] == ENEMIES.CRUST and "falls" in siege["Drops"]
    assert 43.0 <= 0.7 * siege["Lump"]["wide"][1] <= 47.0


def test_slag_glows_orange_and_never_yellow():
    """The pictures of 2026-12-24: 24 times (0.09, 0.021, 0.0019) came out of the game's camera as 255, 206, 70, a yellow ball with spots."""
    for name in ("Lump", "Slag"):
        for system in ("NS_SiegeBolt_Flight", "NS_SiegeBolt_Strike", "NS_Sentinel_Backfires"):
            for spec in (one for at, one in ENEMIES.SYSTEMS[system].items() if at == name):
                red, green, blue = (one * (0.5 + MATTER.INSTANCES["MI_FX_Slag"][2]["Heat"]) for one in brightness(spec["colour"]))
                assert 0.9 <= red <= 1.3 and green <= 0.25 * red and blue <= 0.06 * red, (system, name)


def test_siege_bolt_splashes_and_its_drops_are_dark_within_a_second():
    """The coordinating session, 2026-12-24: drops of 4 to 25 cm, away from whoever shot, close together where it struck and fewer farther out, each
    turned at random. One particle draws the glow and the crust that is left of it."""
    drops = ENEMIES.SYSTEMS["NS_SiegeBolt_Strike"]["Spots"]
    assert drops["material"] == ENEMIES.SYSTEMS["NS_SiegeBolt_Flight"]["Spots"]["material"] == "M_FX_Spot"
    assert drops["floor"] and drops["tilt"] == 180 and 20 <= drops["burst"] <= 30 and drops["alpha"] == "1.0 - {age}"
    assert not [name for name, spec in ENEMIES.SYSTEMS["NS_SiegeBolt_Strike"].items() if spec["colour"] in (ENEMIES.SOOT, ENEMIES.BLACK)]
    # THE GLOW IS GONE WITHIN A SECOND: the hottest place of the picture is 1, and the crust stays longer.
    words = MATTER.WORDS["M_FX_Spot"][1]
    hotter, dies = map(float, re.search(r"Heat \+ ([\d.]+) - ([\d.]+) \* Gone", words).groups())
    assert (1.0 + hotter) / dies * drops["life"][1] <= 1.0 and float(re.search(r"smoothstep\(([\d.]+), 1\.0, Gone\)", words)[1]) > (1.0 + hotter) / dies
    least, most = (float(re.search(way, drops["size"])[1]) for way in (r"\(([\d.]+) \+", r"\+ ([\d.]+) \* rand\(1\.0\) \* rand\(1\.0\)"))
    assert least >= 4.0 and least + most <= 25.0
    # THE PRODUCT OF TWO CHANCES is small more often than not: half of the drops lie within a fifth of the way.
    assert drops["at"].startswith("float3(rand(125.0) * rand(1.0) - 10.0,")


def test_what_leaves_the_mouth_is_black_and_the_shot_lights_little_of_the_floor():
    """The pictures of 2026-12-24: a round dark red patch at the mouth, and four metres of floor coloured by the lump. A third of 16, 24 and 11."""
    mouth = ENEMIES.SYSTEMS["NS_SiegeBolt_Fire"]
    assert mouth["Smoke"]["colour"] == ENEMIES.BLACK and ENEMIES.FIRE not in ENEMIES.BLACK and "User." not in ENEMIES.BLACK
    for system, before in (("NS_SiegeBolt_Fire", 24.0), ("NS_SiegeBolt_Flight", 6.0), ("NS_SiegeBolt_Strike", 11.0)):
        assert float(re.search(r"\* (\d+\.\d+)$", ENEMIES.SYSTEMS[system]["Light"]["colour"])[1]) <= before / 2.9, system


def test_no_smoke_hides_a_person():
    """Soft, half see-through and gone after about half a second; NOTHING A STRIKE LEAVES STANDS ABOVE THE KNEE, which is 50 cm high (the owner,
    2026-12-24). SINCE 2026-12-31 THE ENEMIES' SMOKE AND DUST ARE UNDER THE PLAYER'S RULES: the simulated clouds, and no small cloud. Where a shot
    strikes, its place is 1 m across, and a place under 1.2 m has no cloud at all: sparks, pieces and fire only. So the knee holds by itself."""
    # THE SIEGE COMMANDER HAS A RULE OF HIS OWN, the next test: his orders strike strips and circles, not a place of a metre.
    smoke = {(system, name): spec for system, emitters in ENEMIES.SYSTEMS.items() if system not in ENEMIES.COMMANDER for name, spec in emitters.items()
             if spec.get("material") in ("MI_FX_Billow", "MI_FX_Smoke", "MI_FX_Dust", "M_FX_Puff") and not system.startswith("NS_Abomination_")}
    # THE MORTAR'S BALL IS THE EXCEPTION, by its approved line "thick smoke" (`test_the_mortar_leaves_nothing_burning`).
    assert smoke.pop(("NS_Mortar_Strike", "Smoke"))["material"] == "M_FX_Puff"
    assert smoke.pop(("NS_Mortar_Strike", "Flash"))["life"][1] <= 0.1, "a flash wears the same cloud and is no smoke"
    # THE SHADOW UNDER THE MORTAR'S SHOT is a mark on the floor and no smoke; it stays as it was drawn.
    assert smoke.pop(("NS_Mortar_Flight", "Shadow"))["floor"]
    assert {spec["material"] for spec in smoke.values()} == {"MI_FX_Smoke"}
    assert {at: spec["life"][1] for at, spec in smoke.items() if spec["life"][1] > 0.8} == {}
    assert not [at for at in smoke if at[0] in ("NS_Soulfire_Strike", "NS_SiegeBolt_Strike")], "no cloud where a shot strikes"
    ones = {at: spec for at, spec in smoke.items() if at != ("NS_Sentinel_Backfires", "Smoke")}
    # BEHIND THE TWO SHOTS THAT FLY IT IS ONE STREAK, a picture for every piece of their way (`SKILLS.by_the_metre`); the others are one cloud.
    streaks = {at for at, spec in ones.items() if SKILLS.KINDS.get(spec["wide"]) == "trail"}
    assert streaks == {("NS_Mortar_Flight", "Smoke"), ("NS_Soulfire_Flight", "Smoke")} and all(ones[at]["life"][1] <= 0.45 for at in streaks)
    ones = {at: spec for at, spec in ones.items() if at not in streaks}
    assert len(ones) == 3 and all(SKILLS.ONE_CLOUD_SHOWS in spec["alpha"] and spec["life"] == (0.45, 0.45) for spec in ones.values())


def test_what_the_commanders_orders_throw_up_never_hides_the_player():
    """His page, 2026-12-31: what is wider than 3 m covers at most 0.55 in its first 0.2 s and 0.3 after 0.35 s and is gone at 0.9 s, and nothing a strike
    throws up stands above 50 cm after 0.3 s. THE GREAT WEAPON'S OWN SMOKE is outside the field, where nobody stands."""
    strikes = [name for name in ENEMIES.COMMANDER if name.endswith(("_Strike", "_Struck", "_Opens", "_Kick", "_Hits", "_Line"))]
    assert len(strikes) == 7
    wide = 0
    for system in set(ENEMIES.COMMANDER) - {"NS_Commander_Weapon_Fires"}:
        for name, spec in ENEMIES.COMMANDER[system].items():
            if spec.get("material") not in ("MI_FX_Smoke", "MI_FX_Dust") or spec["wide"][1] < 300:
                continue
            wide += 1
            life = spec["life"][1]
            assert life <= 0.9, (system, name)
            for seconds, most in ((0.0, 0.55), (0.2, 0.55), (0.36, 0.301), (0.7, 0.301)):
                assert at_number(spec["alpha"].format(age=seconds / life).replace("rand(1.0)", "1.0"), 0) <= most, (system, name, seconds)
    assert wide >= 1


def test_what_flies_up_from_the_commanders_strikes_is_low_again_after_three_tenths():
    """How high a clod or a splash is 0.3 s after the blow, thrown as fast upward as it can be and with no drag."""
    checked = 0
    for system in ("NS_Commander_Shell_Strike", "NS_Commander_Strip_Struck", "NS_Commander_Kick"):
        for name, spec in ENEMIES.COMMANDER[system].items():
            if spec.get("material") != "MI_FX_Chunk":
                continue
            upward = re.search(r"([\d.]+) \+ rand\(([\d.]+)\)\)$", spec["speed"])
            up, falls = float(upward[1]) + float(upward[2]), float(spec["falls"])
            assert 10.0 + up * 0.3 + falls * 0.045 <= 50.0, (system, name, up, falls)
            checked += 1
    assert checked >= 8


def test_the_dust_of_deaths_boss_is_the_players_recipe_or_deaths_own_and_gone_in_time():
    """Grey, and gone 0.9 s after it was made. What a blow throws up is `SKILLS.thrown_dust`; what goes on is Death's dust. Where its body breaks
    down one begins later (`after`)."""
    dust = {(system, name): spec for system, emitters in ENEMIES.SYSTEMS.items() if system.startswith("NS_Abomination_") for name, spec in emitters.items()
            if spec.get("material") in ("MI_FX_Billow", "MI_FX_Smoke", "MI_FX_Dust", "M_FX_Puff", "MI_Death_Dust")}
    assert {at for at, spec in dust.items() if not SKILLS.is_thrown(spec) and spec["material"] != "MI_Death_Dust"} == set()
    assert {at for at, spec in dust.items() if spec["life"][1] > 0.9} == set()
    for at, spec in dust.items():
        for colour in re.findall(r"float3\(([\d.]+), ([\d.]+), ([\d.]+)\)", spec["colour"]):
            assert max(map(float, colour)) <= 1.12 * min(map(float, colour)), at
    # EVERY BLOW OF IT, and what it does as it gets up, as it is torn and as it dies, has some.
    assert {system for system, _ in dust} >= {f"NS_Abomination_{name}" for name in ("Sweep", "Sweep_Left", "Fall", "Harvest", "Burst", "ArmIn", "Steps", "Sheds", "Dies")}


def test_soulfires_light_on_the_floor_is_a_third_of_the_first_films():
    """9, 7 and 14 were the films' of 2026-12-24, in which the floor under it was red like a warning."""
    for system, before in (("NS_Soulfire_Gather", 9.0), ("NS_Soulfire_Flight", 7.0), ("NS_Soulfire_Strike", 14.0)):
        assert float(re.search(r"\* (\d+\.\d+)$", ENEMIES.SYSTEMS[system]["Light"]["colour"])[1]) <= before / 3.0, system


def test_no_shot_wears_a_lamp_and_no_light_reddens_the_floor():
    """The first films, 2026-12-23: a white point in front of Siege Bolt, and a red disc of light under Soulfire like a warning."""
    assert not [name for name, spec in ENEMIES.SYSTEMS["NS_SiegeBolt_Flight"].items() if ENEMIES.WHITE in spec["colour"]]
    for system in ("NS_Soulfire_Flight", "NS_SiegeBolt_Flight", "NS_Mortar_Flight"):
        for name, spec in ENEMIES.SYSTEMS[system].items():
            assert "light" not in spec or (spec["light"] <= 300.0 and float(re.search(r"\* (\d+\.\d+)$", spec["colour"])[1]) <= 8.0), (system, name)


def test_what_burns_in_the_hand_is_gone_a_tenth_of_a_second_after_the_throw():
    hand = ENEMIES.SYSTEMS["NS_Soulfire_Gather"]
    assert hand["Flames"]["life"][1] <= 0.1
    assert max(spec["life"][1] for spec in hand.values() if "burst" in spec) <= 0.56


def test_the_drops_of_slag_are_of_three_kinds_and_3_to_25_cm_long():
    """`M_FX_Drop` chooses the kind; its sprite is a square, of which a lump fills three quarters and a thread the whole length."""
    for system in ("NS_SiegeBolt_Flight", "NS_SiegeBolt_Strike", "NS_Sentinel_Backfires"):
        drops = ENEMIES.SYSTEMS[system]["Drops"]
        assert drops["material"] == "M_FX_Drop" and drops["wide"] == drops["tall"] == (1, 1) and drops["along"] and "tilt" not in drops
        long = [at_number(drops["size"], n) for n in range(40)]
        assert 5.0 <= min(long) <= 7.0 and 20.0 <= max(long) <= 25.0


def test_the_mortar_leaves_nothing_burning():
    """The approved page: "One pale yellow flash, thick smoke; nothing stays burning." The coordinating session, 2026-12-24: filled, 0.1 s at most and
    dimming in its second half, hardly wider than the smoke that stands in it, no wreath of flames, and after it only smoke and a few glowing lumps."""
    strike, flight = ENEMIES.SYSTEMS["NS_Mortar_Strike"], ENEMIES.SYSTEMS["NS_Mortar_Flight"]
    assert set(strike) == {"Flash", "Light", "Smoke", "Lumps", "Hops", "Cracks"}
    assert max(strike[name]["life"][1] for name in ("Flash", "Light")) <= 0.1 and strike["Cracks"]["life"][1] <= 0.3
    assert not [name for name, spec in strike.items() if spec.get("floor") or "rate" in spec]
    # Made for a radius of 300 cm; of a puff's picture the cloud fills 0.68.
    assert strike["Flash"]["material"] == "M_FX_Puff" and strike["Flash"]["colour"].startswith(f"{ENEMIES.PALE} * (2.4 + ")
    assert strike["Flash"]["alpha"].endswith("* saturate((1.0 - {age}) / 0.5)") and 265.0 <= 0.68 * max(strike["Flash"]["wide"]) <= 285.0
    assert "(1.0 - 0.45 * " in strike["Flash"]["size"], "its second cloud is the brighter middle"
    assert flight["Pitch"]["colour"] == ENEMIES.PITCH and flight["Shadow"]["floor"] and "User.Floor" in flight["Shadow"]["size"]


def test_the_mortars_smoke_is_one_dense_ball_that_hides_the_legs():
    """2.7 m across when the flash ends and 3 m after 0.6 s, its middle 80 to 100 cm above the floor; whole until then and gone after 1.2."""
    ball = ENEMIES.SYSTEMS["NS_Mortar_Strike"]["Smoke"]
    assert 5 <= ball["burst"] <= 7 and "after" not in ball and ball["life"] == (1.2, 1.2)
    assert "tilt" not in ball and "spin" not in ball and "along" not in ball, "the light is drawn into its picture"
    size = sum(ball["wide"]) / 2.0

    def puffs(age):
        """Where each stands above the floor, and how wide the cloud in its sprite is: 0.72 of it."""
        gone = (1.0 - math.exp(-ball["drag"] * age)) / ball["drag"]
        for number in range(ball["burst"]):
            at, speed = at_number(ball["at"], number), at_number(ball["speed"], number)
            x, y, z = (a + v * gone for a, v in zip(at, speed, strict=True))
            yield (x, y, z + 100.0), 0.72 * size * (0.86 + 0.14 * (1.0 - (1.0 - age / 1.2) ** 12))

    for age, least, most in ((0.1, 255.0, 285.0), (0.6, 285.0, 315.0)):
        there = list(puffs(age))
        assert least <= max(y + wide / 2 for (_, y, _), wide in there) - min(y - wide / 2 for (_, y, _), wide in there) <= most, age
        # NO FLOOR IN THE MIDDLE: every place within a third of it lies in a puff.
        for turn in range(12):
            for far in (0.0, 0.33 * least / 2):
                x, y = far * math.cos(turn / 12 * math.tau), far * math.sin(turn / 12 * math.tau)
                assert min(math.hypot(px - x, py - y) / wide for (px, py, _), wide in there) <= 0.42, (age, turn)
    middles = {age: sum(z for (_, _, z), _ in puffs(age)) / ball["burst"] for age in (0.0, 0.3, 0.6, 1.2)}
    assert 80.0 <= middles[0.3] <= middles[0.6] <= 104.0 and 55.0 <= middles[1.2] - middles[0.0] <= 65.0
    alphas = {age: [at_number(ball["alpha"].replace("{age}", "0.0"), number, age) for number in range(ball["burst"])] for age in (0.59, 0.85, 1.01, 1.2)}
    assert set(alphas[0.59]) == {1.0} and set(alphas[1.2]) == {0.0}
    # OUTSIDE FIRST: the one in the middle is the last.
    assert [n for n, alpha in enumerate(alphas[1.01]) if alpha > 0.0] == [3] and max(alphas[0.85]) == alphas[0.85][3]


def test_each_lump_of_the_mortar_lands_and_hops_once():
    """`Lumps`, `Hops` and `Cracks` are three pictures of one lump: at the moment it lands the first is in the place of the second."""
    strike = ENEMIES.SYSTEMS["NS_Mortar_Strike"]
    lumps, hops, cracks = (strike[name] for name in ("Lumps", "Hops", "Cracks"))
    assert lumps["burst"] == hops["burst"] == cracks["burst"] <= 10 and cracks["life"] == (0.3, 0.3)
    assert not [name for spec in (lumps, hops, cracks) for name in ("at", "speed", "size", "tilt", "drag") if "rand" in str(spec.get(name, "")) or name in ("tilt", "drag") and name in spec]
    assert {what: cracks[what] for what in ENEMIES.THROWN} == {what: lumps[what] for what in ENEMIES.THROWN}

    def place(spec, number, age):
        start, speed = at_number(spec["at"], number), at_number(spec["speed"], number)
        return tuple(a + v * age + pull * age * age / 2.0 for a, v, pull in zip(start, speed, (0.0, 0.0, spec["falls"]), strict=True))

    sizes = []
    for number in range(lumps["burst"]):
        lands = at_number(ENEMIES.LANDS, number)
        sizes += at_number(lumps["size"], number)
        assert place(lumps, number, lands) == pytest.approx(place(hops, number, lands)) and place(lumps, number, lands)[2] == pytest.approx(-93.0)
        assert [at_number(lumps["grow"], number, lands + late) for late in (-0.01, 0.01)] == [1.0, 0.0]
        assert [at_number(hops["alpha"].replace("{age}", "0.0"), number, lands + late) for late in (-0.01, 0.01)] == [0.0, 1.0]
        assert lands < lumps["life"][0] and at_number(hops["grow"].replace("{age}", "0.0"), number, hops["life"][0]) == 0.0
    assert 5.5 <= min(sizes) and 20.0 <= max(sizes) <= 25.0


def test_the_bursting_barrel_harms_nobody_and_is_soon_gone():
    """Two seconds after the burst, by the coordinator's order of 2026-12-23. Nothing lies on the floor, where it would look like a warning."""
    burst = ENEMIES.SYSTEMS["NS_Sentinel_Backfires"]
    assert not [name for name, spec in burst.items() if "rate" in spec or spec.get("floor")]
    assert max(spec.get("after", 0.0) + spec["life"][1] for spec in burst.values()) <= ENEMIES.BACKFIRES_AT + 2.0
    assert ENEMIES.BACKFIRES_AT == 0.55
    assert [name for name, spec in burst.items() if spec["after"] < ENEMIES.BACKFIRES_AT] == ["Coal"]


def test_the_camera_and_the_script_name_the_same_scenes():
    text = (SOURCE / "CataclysmEnemyFilm.cpp").read_text(encoding="utf-8")
    there = re.findall(r'^\t\t\t\{TEXT\("(\w+)"\), ', text, flags=re.MULTILINE)
    assert sorted(there) == sorted([*enemy_film.SCENES, "cost"])


def test_the_sheet_of_the_general_effects_shows_each_while_it_plays():
    text = (SOURCE / "CataclysmEnemyFilm.cpp").read_text(encoding="utf-8")
    begins = {name: float(at) for name, at in re.findall(r"constexpr float (\w+)At = ([\d.]+)f;", text)}
    shown = enemy_film.GENERAL
    assert len(shown) == 12
    for words, name, lasts in (("a blow from the left", "Blow", 0.1), ("a blow of no side", "BlowOfNoSide", 0.35), ("a cast begins", "Cast", 0.44),
                               ("just before it is done", "Cast", 0.44), ("a swing", "Strike", 0.12), ("an area, later", "Area", 0.5), ("a shot", "Shot", 0.4)):
        assert begins[name] < shown[words] < begins[name] + lasts, words
    assert begins["Hurts"] < shown["ground that hurts"] < shown["one second later"] < 7.5


def test_the_shared_builder_chooses_what_one_editor_makes(monkeypatch):
    """It holds the memory limit, and `run_editor_shares.py` counts on its last line."""
    builder = mock.MagicMock()
    monkeypatch.setattr(ENEMIES, "skills", builder)
    ENEMIES.build()
    assert builder.SYSTEMS is ENEMIES.SYSTEMS and builder.FOLDER == ENEMIES.FOLDER and builder.System is ENEMIES.EnemySystem
    builder.build.assert_called_once_with()


def test_no_effect_has_more_emitters_than_one_editor_should_build():
    assert {name: len(emitters) for name, emitters in ENEMIES.SYSTEMS.items() if len(emitters) > 8} == {}


def test_nothing_starts_while_somebody_plays(tmp_path, monkeypatch):
    monkeypatch.setattr(enemy_film, "somebody_plays", lambda: True)
    assert enemy_film.run(ROOT, tmp_path / "film", ("soulfire",), "", (640, 360)) == 3
    assert not (tmp_path / "film").exists()


def test_no_picture_goes_into_the_repository(tmp_path, monkeypatch):
    monkeypatch.setattr(enemy_film, "somebody_plays", lambda: False)
    inside = ROOT / "game" / "Saved" / "a_folder_no_test_may_make"
    assert enemy_film.run(ROOT, inside, ("soulfire",), "", (640, 360)) == 2
    assert not inside.exists()
    (tmp_path / "old.png").write_bytes(b"")
    assert enemy_film.run(ROOT, tmp_path, ("soulfire",), "", (640, 360)) == 2


def test_a_gap_in_the_pictures_is_seen():
    assert enemy_film.missing([Path("0000.png"), Path("0001.png"), Path("0003.png")]) == [2]
    assert enemy_film.missing([]) == []
