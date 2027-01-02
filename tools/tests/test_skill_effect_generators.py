"""The scripts that build our own skill effects, the pictures they start from and the code that plays them name the same things.

The scripts run inside the editor and import `unreal`, so they are read here and not run. What they build is checked by
looking at it: `tools/effect_shots.py`.
"""
from __future__ import annotations

import csv
import importlib.util
import math
import pathlib
import re
import sys
import types
from unittest import mock

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
#: ONE TEXT FOR EACH DAMAGE TYPE'S FILE: two of them may give the same name to different effects.
#: What Death's three files share, among it paths and sizes of effects. Read with each of them.
SHARED = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmDeathLookParts.h").read_text(encoding="utf-8")
TABLES = [(SHARED if "Death" in path.name else "") + path.read_text(encoding="utf-8") for path in
          sorted((ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem").glob("CataclysmSkillVisuals*.cpp"))]
PLAYED = "".join(TABLES)


def tables(name: str):
    """The script, loaded with nothing behind `unreal`: only what it states is read, and nothing is built."""
    spec = importlib.util.spec_from_file_location(name, ROOT / "tools" / f"{name}.py")
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    with mock.patch.dict(sys.modules, {"unreal": mock.MagicMock()}):
        spec.loader.exec_module(module)
    return module


MATERIALS = tables("generate_effect_materials")
#: Dust, smoke and chips of stone are instances of `M_FX_Lit` since 2026-12-30 (`test_effect_sheets.py`).
LIT = tables("generate_lit_effect_materials")
EFFECTS = tables("generate_skill_effects")
CUT_FIRE = EFFECTS.cut_fire
BURNT_PLACES = EFFECTS.burnt_places
with mock.patch.dict(sys.modules, {"generate_effect_materials": MATERIALS, "generate_skill_effects": EFFECTS}):
    REAPER = tables("generate_reaper_glow")
    VOID = tables("generate_void_effects")
    with mock.patch.dict(sys.modules, {"generate_void_effects": VOID}):
        VOID_DAGGER = tables("generate_void_dagger")
    DEATH = tables("generate_death_effects")
    WAR = tables("generate_war_effects")
    with mock.patch.dict(sys.modules, {"generate_war_effects": WAR}):
        WAR_HEAVY = tables("generate_war_heavy")
        with mock.patch.dict(sys.modules, {"generate_war_heavy": WAR_HEAVY}):
            WAR_CLOSE = tables("generate_war_close")
            WAR_CUNNING = tables("generate_war_cunning")
            WAR_GREATSWORD = tables("generate_war_greatsword")
            with mock.patch.dict(sys.modules, {"generate_war_greatsword": WAR_GREATSWORD}):
                WAR_SPEAR = tables("generate_war_spear")
                ENEMIES = tables("generate_enemy_effects")
#: What the Demonic, the Void's and War's scripts build, whose emitters are judged here. Death's own are in `test_death_signs.py`.
SYSTEMS = {**EFFECTS.SYSTEMS, **VOID.SYSTEMS, **VOID_DAGGER.SYSTEMS, **WAR.SYSTEMS, **WAR_HEAVY.SYSTEMS, **WAR_CLOSE.SYSTEMS, **WAR_CUNNING.SYSTEMS, **WAR_GREATSWORD.SYSTEMS, **WAR_SPEAR.SYSTEMS}
#: Every system that skills play.
PLAYABLE = {**SYSTEMS, **DEATH.SYSTEMS}
EMITTERS = [pytest.param(spec, id=f"{system} {name}")
            for system, emitters in {**SYSTEMS, REAPER.SYSTEM: REAPER.GLOW}.items()
            for name, spec in emitters.items()]


def test_each_picture_a_material_uses_is_committed():
    for name in MATERIALS.PICTURES:
        assert (ROOT / "game" / "SourceArt" / "Effects" / f"{name}.png").is_file(), name
    used = set()
    for name, (shape, noise, numbers) in {**MATERIALS.INSTANCES, **WAR.INSTANCES}.items():
        assert set(numbers) <= set(MATERIALS.SCALARS), name
        assert MATERIALS.PICTURES[noise], f"{name}: a noise has to repeat at its edges, or its sliding shows a seam"
        used |= {shape, noise}
    # THE BURNT STRIP'S PICTURE is on a material of its own, which is no instance.
    used |= set(re.findall(r'"(T_FX_\w+)"', (ROOT / "tools/generate_burnt_ring.py").read_text(encoding="utf-8")))
    assert used == set(MATERIALS.PICTURES)


@pytest.mark.parametrize("spec", EMITTERS)
def test_an_emitter_wears_a_material_the_other_script_builds_or_is_a_light(spec):
    built = {*MATERIALS.INSTANCES, *VOID.INSTANCES, *WAR.INSTANCES, *CUT_FIRE.CUTS, *LIT.INSTANCES, "M_FX_Haze", "MI_FX_Billow", REAPER.POOL_MATERIAL}
    assert spec.get("material") in built if "light" not in spec else "material" not in spec


def test_no_simulated_puff_is_drawn_out_into_a_rope():
    """A puff of the sheet has lumps, a lit and a shaded side. Drawn out along its way three to six times as long as it is wide it is a rope of lumps: the
    Scythe's arc, the Spear's stab and the Wand's bolt were so in the game's pictures of 2026-12-30, where a soft spot had made a thin trail. Those
    three wear the old soft spot (`MI_Death_Wisp`). The dark band under the Coils' fire is drawn out 3.1 times and was seen to be right."""
    drawn_out = {}
    for module in (EFFECTS, VOID, VOID_DAGGER, DEATH, WAR, WAR_HEAVY, WAR_CLOSE, WAR_CUNNING, WAR_GREATSWORD, WAR_SPEAR):
        for system, emitters in module.SYSTEMS.items():
            for name, spec in emitters.items():
                if spec.get("along") and "wide" in spec and sum(spec["tall"]) >= 2.5 * sum(spec["wide"]):
                    drawn_out[f"{system} {name}"] = spec.get("material")
    assert {where for where, material in drawn_out.items() if LIT.INSTANCES.get(material, ("",))[0] == "Puff"} == {"NS_Coils_Demonic Band"}
    assert {drawn_out[where] for where in ("NS_Death_Stab Trail", "NS_Death_Reap Trail", "NS_Death_Bolt_Tail Dust")} == {DEATH.WISP}
    assert DEATH.INSTANCES[DEATH.WISP][0] == "T_FX_Soft"


def test_a_simulated_cloud_drawn_small_becomes_fewer_larger_pictures_over_the_same_area():
    """The coordinating session on the game's pictures of 2026-12-31: scattered by the dozen at 20 to 60 cm, the simulated puff "reads as dead leaves flying
    about". The rule in one place (`generate_skill_effects.massed`): 1.0 to 2.2 m, the number down with the square but never under half of what a row
    needs, thinner by what that leaves too many, lifted so that its body is not under the floor. Only fine single things stay small."""
    assert (EFFECTS.MASS_BELOW, EFFECTS.FINE_BELOW, EFFECTS.MASS_SIZES) == (90.0, 20.0, (100.0, 220.0))
    assert set(EFFECTS.CLOUDS) == {name for name, (sheet, _) in LIT.INSTANCES.items() if sheet == "Puff"}, "an instance that wears the simulated puff is not under the rule"
    leaf = {"material": "MI_FX_Dust", "burst": 70, "life": (0.4, 0.8), "wide": (60, 104), "tall": (45, 78), "at": "float3(0, 0, 10.0)", "alpha": "0.7 * (1.0 - {age})", "grow": "1.0"}
    made = EFFECTS.massed(leaf)
    larger = made["wide"][0] / leaf["wide"][0]
    assert larger == pytest.approx(2.4) and made["tall"] == (108.0, 187.2) and 100 <= sum(made["wide"]) / 2 <= 220
    # 70 / 2.4^2 is 12.2 and half a row is 14.6: fifteen, and thinner by 12.2 / 15.
    assert made["burst"] == 15 and made["alpha"] == "0.81 * (0.7 * (1.0 - {age}))" and made["at"] == "float3(0, 0, 10.0) + float3(0.0, 0.0, 34.4)"
    assert EFFECTS.massed(made) == made, "a mass is massed again"
    # THE SMALLEST GOES TO A METRE, and a few of them stay at least one.
    small = EFFECTS.massed(leaf | {"wide": (20, 30), "tall": (20, 30), "burst": 3})
    assert small["wide"] == (80.0, 120.0) and small["burst"] == 1
    # ONE THAT LIES ON THE FLOOR IS NOT LIFTED, and one that is drawn out tall is not drawn out to a pillar.
    assert EFFECTS.massed(leaf | {"floor": True})["at"] == leaf["at"]
    assert EFFECTS.massed(leaf | {"tall": (130, 220)})["tall"] == (195.0, 330.0)
    # MADE ALL THE TIME: fewer a second, and at least one and a half alive at once.
    assert EFFECTS.massed(leaf | {"rate": 60.0} | {"burst": None})["rate"] == 12.5 and EFFECTS.massed({k: v for k, v in leaf.items() if k != "burst"} | {"rate": 3.0})["rate"] == 2.5
    # WHAT IS NO LEAF COMES BACK AS IT IS: a large cloud, a fine thread, a chip, a spark.
    for other in ({"wide": (95, 140)}, {"wide": (11, 19)}, {"material": "MI_FX_Chunk"}, {"material": "MI_FX_Ember"}):
        assert EFFECTS.massed(leaf | other) is not None and EFFECTS.massed(leaf | other) == leaf | other


def test_no_effect_wears_leaves_and_seven_keep_fewer_larger_clouds_by_name():
    """THE RULES ARE ON EVERY EFFECT since the run that made all of them again (2026-12-31), the enemies' too. There is no small cloud (the test
    below); only the seven effects of `MASSED`, each accepted by the coordinating session with fewer, larger clouds, keep those."""
    every = PLAYABLE | WAR_CUNNING.SYSTEMS | ENEMIES.SYSTEMS
    assert set(EFFECTS.MASSED) <= set(every) and len(EFFECTS.MASSED) == len(set(EFFECTS.MASSED)) == 7
    # (A jolt of a tenth of a second under a blow is no cloud that stands, and the rule that there is no small cloud leaves it: `JOLT_AT_MOST`.)
    leaves = {(name, part) for name, emitters in every.items() for part, spec in emitters.items() if EFFECTS.is_a_leaf(spec) and spec["life"][1] > EFFECTS.JOLT_AT_MOST
              and spec["wide"] not in EFFECTS.KINDS and (name, part) not in EFFECTS.BY_HAND}
    assert not leaves, f"{len(leaves)} emitters still wear leaves: {sorted(leaves)[:8]}"
    every = PLAYABLE | WAR_CUNNING.SYSTEMS
    # THE FINE SINGLE THINGS that stay small, by name: flakes of ash, threads of smoke, and the dust that springs off a rope as it goes taut.
    fine = {(name, part) for name, emitters in every.items() for part, spec in emitters.items() if spec.get("material") in EFFECTS.CLOUDS and sum(spec["wide"]) / 2 < EFFECTS.FINE_BELOW}
    assert fine == {("NS_Madness_Demonic", "Smoke"), ("NS_Ashes_Demonic", "Flakes"), ("NS_Spark_Demonic", "Thread"), ("NS_Whisper_Demonic", "Thread"), ("NS_Coils_Demonic", "Band"),
                    ("NS_War_Hemp", "Springs")}
    # THE CLOSING BLOW OF SAVAGE LEAP, by hand: its clouds were large enough for the rule and still "about forty of them in a circle, no mass".
    heave = WAR_HEAVY.SYSTEMS["NS_War_Heave"]
    assert heave["Blast"]["material"] == "MI_FX_Burst" and heave["Blast"]["burst"] == 1 and heave["Blast"].get("flat") and heave["Blast"]["wide"][0] >= 500
    # ITS RING OF CLOUDS WAS REFUSED ("the lumps round it stand alone"), and so was one wave of simulated clouds ("dense clouds in the shape of
    # letters"). ROUND THE BURST NOW: the way many games show it, kept on this one effect beside the veil the others have. A dozen of the wall's
    # balls of dust thrown outward from 40 cm and braked at once, each over its neighbours by half, unequal in size, turn and speed, 0.3 to 0.4 opaque.
    thrown = heave["Thrown"]
    assert "Stands" not in heave and "Runs" not in heave and thrown == EFFECTS.thrown_dust(350.0, WAR_HEAVY.WAVE_DUST), "HeaveRadiusCm in CataclysmSkillVisualsWarHeavy.cpp"
    assert thrown["material"] == "MI_FX_Dust" and 10 <= thrown["burst"] <= 14 and thrown["drag"] >= 5 and thrown["spin"] and thrown["at"].startswith(f"{EFFECTS.OUT} * 40.0")
    assert thrown["wide"][1] >= 1.3 * thrown["wide"][0] and "0.55 + 0.45 * frac(" in thrown["speed"] and "(0.3 + 0.1 * frac(" in thrown["alpha"]
    # ITS OUTER EDGE COMES AS FAR AS THE BLOW STRIKES: where the fastest comes to rest (its speed over its drag, from 40 cm) and half its grown width.
    rests = 40.0 + float(re.search(r"\* \((\d+)\.0 \* \(0\.55", thrown["speed"])[1]) / thrown["drag"]
    assert rests + 1.15 * thrown["wide"][1] / 2 == pytest.approx(350, rel=0.06)
    # AND THE SLOWEST, at 0.55 of that speed, still lie over the middle.
    assert 40.0 + (rests - 40.0) * 0.55 - 1.15 * thrown["wide"][0] / 2 <= 40.0
    import effect_cover as cover
    assert cover.cover(thrown) >= cover.LEAST, "they lie over each other, which is what makes them one mass, and the cover rule leaves their speed alone"


def test_dust_over_a_wide_area_thins_so_that_enemies_stay_visible():
    """The coordinating session on the game's pictures of 2026-12-31: "Dust over an area wider than 3 m: at most 0.55 opaque in its first 0.2 s, at
    most 0.3 after 0.35 s, gone at 0.9 s. Only at the contact (1 m round it) it may be denser. That holds for WarWorld too." """
    every = PLAYABLE | WAR_CUNNING.SYSTEMS
    wide = {(name, part): spec for name, emitters in every.items() for part, spec in emitters.items()
            if spec.get("material") in ("MI_FX_Wave", "MI_FX_Burst", "MI_Death_Drag")
            and spec["wide"][0] * (2 * EFFECTS.WAVE_FRONT if spec["material"] == "MI_FX_Wave" else 1.0) > EFFECTS.WIDE_FROM}
    assert {name for name, _ in wide} >= {"NS_Slam_Demonic", "NS_Collapse_Demonic", "NS_Plunge_Demonic", "NS_War_Heave", "NS_War_World", "NS_Death_Reap"}

    def covers(spec: dict, seconds: float) -> float:
        names = {"lerp": lambda a, b, t: a + (b - a) * t, "saturate": lambda x: min(max(x, 0.0), 1.0)}
        said = spec["alpha"].format(age=seconds / spec["life"][1]).replace("(float)Particles.UniqueID", "1.0")
        return eval(said, {"__builtins__": {}}, names | {"frac": lambda x: 0.999}) if seconds < spec["life"][1] else 0.0  # noqa: S307 -- our own expressions

    # ONE WAITS for the run that makes every effect again: the fist's contact, a burst 4 m wide at the scale it is made for, accepted as it is seen.
    waits = {("NS_War_Haymaker", "Blast")}
    assert waits <= set(wide) and covers(wide[("NS_War_Haymaker", "Blast")], 0.1) > EFFECTS.WIDE_COVERS, "it thins now: take it off the list"
    for where, spec in wide.items():
        if where in waits:
            continue
        assert spec["life"][1] <= EFFECTS.WIDE_GONE and spec["burst"] == 1, where
        assert max(covers(spec, one) for one in (0.0, 0.05, 0.1, 0.2)) <= EFFECTS.WIDE_COVERS + 1e-6, where
        assert max(covers(spec, one) for one in (0.35, 0.45, 0.6, 0.8)) <= EFFECTS.WIDE_LATER + 1e-6, where
        assert covers(spec, 0.1) >= 0.45, f"{where}: and it is there at first"
    # THE RECIPE'S THROWN BALLS lie over each other, and each covers less for it: 0.4 at most (the Void's dark dust 0.6), half of that after 0.35 s.
    thrown = {where: spec for name, emitters in every.items() for part, spec in emitters.items() if EFFECTS.is_thrown(spec) for where in [(name, part)]}
    assert len(thrown) == 23
    for where, spec in thrown.items():
        assert "lerp(1.0, 0.5, saturate(({age} * " in spec["alpha"] and spec["life"][1] <= EFFECTS.WIDE_GONE, where
        assert max(covers(spec, one) for one in (0.0, 0.1, 0.2)) <= (0.6 if where[0].startswith("NS_Void_") else 0.4) + 1e-6, where
        assert max(covers(spec, one) for one in (0.36, 0.5)) <= 0.3 + 1e-6, where


def test_there_is_no_small_cloud():
    """The coordinating session on the game's pictures of 2026-12-31: "THERE IS NO SMALL CLOUD. Where an effect has clouds seen smaller than 1.2 m,
    they are replaced by ONE cloud over the same place", gone after 0.45 s (a light blow) or 0.7 s (a heavy one). "THE PLACE decides, not the size
    of the single picture." And after the next pictures: "A SINGLE picture of the wall standing alone reads as a lump cut out with scissors ... a
    place under 1.2 m gets NO cloud, only sparks, chips, drops; a larger one gets at least 3 (3 to 5) pictures, half over each other, each 0.15 to
    0.25 opaque, unlike in turn, size and start (within 0.08 s) ... The same for fire's smoke." ON EVERY EFFECT, the enemies' too ("the player sees the enemies' blows
    as often as their own"), but the seven of `MASSED`, whose small clouds are fewer and larger."""
    import effect_cover as cover
    every = PLAYABLE | WAR_CUNNING.SYSTEMS | ENEMIES.SYSTEMS
    clouds = {(name, part): spec for name, emitters in every.items() for part, spec in emitters.items() if spec.get("material") in EFFECTS.CLOUDS}
    # NO CLOUD SMALLER THAN 1.2 m IS LEFT except the fine things under 20 cm and a jolt of a tenth of a second under a blow.
    small = {where for where, spec in clouds.items() if where[0] not in EFFECTS.MASSED and EFFECTS.FINE_BELOW <= sum(spec["wide"]) / 2 < EFFECTS.ONE_CLOUD_BELOW
             and spec["life"][1] > EFFECTS.JOLT_AT_MOST and spec["wide"] not in EFFECTS.KINDS and where not in EFFECTS.BY_HAND}
    assert not small, f"still clouds of under 1.2 m: {sorted(small)}"
    # COUNTED: the clouds there are, how many of them are one cloud in place of small ones, and the enemies' among those.
    ones = {where for where, spec in clouds.items() if spec["wide"] == EFFECTS.ONE_CLOUD_SIZES and spec["life"][0] == spec["life"][1] and spec["life"][0] in EFFECTS.ONE_CLOUD_GONE
            and where not in EFFECTS.BY_HAND and EFFECTS.ONE_CLOUD_SHOWS in spec["alpha"] and spec.get("burst", 3) <= 5}
    counted = (len(clouds), len(ones), len({where for where in ones if where[0] in ENEMIES.SYSTEMS}))
    assert counted == (374, 113, 8), f"{counted[0]} clouds, {counted[1]} of them one cloud in place of small ones, {counted[2]} of those the enemies'"
    # THE ENEMIES' SMOKE AND DUST ARE THE SIMULATED CLOUDS: the drawn billow is left only as a shadow on the floor.
    drawn = {(name, part) for name, emitters in ENEMIES.SYSTEMS.items() for part, spec in emitters.items() if spec.get("material") in ("MI_FX_Billow", "M_FX_Puff")}
    assert drawn == {("NS_Mortar_Flight", "Shadow"), ("NS_Mortar_Strike", "Flash"), ("NS_Mortar_Strike", "Smoke")}, drawn
    every = PLAYABLE | WAR_CUNNING.SYSTEMS
    # NO PICTURE STANDS ALONE: every such cloud is three to five pictures, or as many alive at once where it is made all the time.
    for where in ones:
        spec = clouds[where]
        assert 3 <= spec.get("burst", round(spec.get("rate", 0.0) * spec["life"][0])) <= 5 and EFFECTS.ONE_CLOUD_SHOWS in spec["alpha"], where
    # THE RULE ITSELF. Forty clouds of 0.4 m scattered over 3 m: four of the wall's pictures over those 3 m, half over each other, thin and short,
    # each turned another way and begun at its own moment within 0.08 s.
    crumbs = {"material": "MI_FX_Dust", "burst": 40, "life": (0.6, 1.0), "wide": (30, 50), "tall": (30, 50), "alpha": "1.0 - {age}", "grow": "1.0 + 0.0 * {age}",
              "at": f"{EFFECTS.OUT} * rand(130.0)"}
    assert 250 <= cover.place_across(crumbs) <= 330
    one = EFFECTS.one_cloud(crumbs)
    assert (one["burst"], one["wide"], one["life"], one["tilt"]) == (4, (120, 180), (0.7, 0.7), 35) and one["at"].startswith(crumbs["at"])
    assert "(0.15 + 0.10 * frac(" in one["alpha"] and "Particles.Age < frac(" in one["alpha"] and "* 0.08 ? 0.0" in one["alpha"]
    assert EFFECTS.one_cloud(crumbs | {"at": f"{EFFECTS.OUT} * rand(400.0)"})["burst"] == 5, "five at most, however wide the place"
    # A LIGHT BLOW'S IS GONE SOONER, and a stream keeps as many alive at once: three at least, four where it drew a trail of forty.
    assert EFFECTS.one_cloud(crumbs | {"life": (0.3, 0.5)})["life"] == (0.45, 0.45)
    stream = EFFECTS.one_cloud({k: v for k, v in crumbs.items() if k != "burst"} | {"rate": 60.0})
    assert "burst" not in stream and stream["rate"] == round(5 / 0.7, 1), "forty-eight alive at once drew a trail: five"
    # WHERE THE WHOLE PLACE IS UNDER 1.2 m THERE IS NO CLOUD: nine puffs of 40 cm within a metre. A stream there keeps a cloud: it may be moving.
    spot = crumbs | {"burst": 9, "wide": (30, 50), "at": f"{EFFECTS.OUT} * rand(30.0)"}
    assert cover.place_across(spot) < EFFECTS.NO_PLACE_BELOW == 120.0 and EFFECTS.one_cloud(spot) is None
    assert EFFECTS.one_cloud({k: v for k, v in spot.items() if k != "burst"} | {"rate": 9.0})["rate"] == round(3 / 0.7, 1)
    # WHAT IS NO SMALL CLOUD COMES BACK AS IT IS: a large cloud, a fine thread, a stone, a jolt of a tenth of a second.
    for other in ({"wide": (120, 140)}, {"wide": (11, 19)}, {"material": "MI_FX_Chunk"}, {"life": (0.1, 0.1)}):
        assert EFFECTS.one_cloud(crumbs | other) == crumbs | other
    # A JAB AND A PRICK WHOSE LINE NAMES NO DUST HAVE NO CLOUD AT ALL. The stakes of a trap have one cloud for the group, and the ring of
    # those that grew has eight pictures along it, placed by hand.
    for name in ("NS_War_Jab", "NS_Prick_Demonic"):
        assert not [spec for spec in every[name].values() if spec.get("material") in EFFECTS.CLOUDS and spec["life"][1] > 0.12], name
    assert all(every["NS_War_Stakes"][part]["burst"] == 3 for part in ("Puffs", "Settles"))
    ring = every["NS_War_Stakes_Grown"]["Puffs"]
    assert ring == WAR_SPEAR.SYSTEMS["NS_War_Stakes_Grown"]["Puffs"] and ("NS_War_Stakes_Grown", "Puffs") in EFFECTS.BY_HAND
    assert ring["burst"] == 8 and ring["wide"] == (120, 180) and "45.0 * " in ring["at"] and EFFECTS.ONE_CLOUD_SHOWS in ring["alpha"]
    # THE BOLT'S WAKE IS ONE STREAK along the way (the test below). CHIPS OF THE FLOOR ALONG THE WAY, each thrown as the bolt passes it.
    chips = every["NS_War_Bolt_Wake"]["Chips"]
    assert chips["material"] == "MI_FX_Chunk" and chips["wide"][0] >= 8 and "* 1000.0" in chips["at"] and "Particles.Age < " in chips["alpha"]


def _emitters(kind: str) -> dict:
    every = PLAYABLE | WAR_CUNNING.SYSTEMS | ENEMIES.SYSTEMS
    return {(name, part): spec for name, emitters in every.items() for part, spec in emitters.items()
            if spec.get("material") in EFFECTS.CLOUDS and EFFECTS.KINDS.get(spec["wide"]) == kind}


def test_a_wide_place_has_one_torn_front_and_a_way_has_one_streak():
    """The coordinating session on the pictures of all effects, 2026-12-31: three to five pictures over a place of 3 to 8 m were single lumps, and along
    a way of 10 m "a row of dots". A WAVE: low, at most 0.3 opaque (0.42 in a straight row, 0.4 round the wheel of bolts, a half for the Void's dark dust), never a closed ring, gone after
    0.55 s. A STREAK: pictures that lie half over each other and are not drawn out."""
    waves = _emitters("wave")
    assert {name for name, _ in waves} >= {"NS_Death_Hem", "NS_Death_Choir", "NS_Death_Sweeps", "NS_Death_Hour_Edge", "NS_War_Jump"}
    for (name, part), spec in waves.items():
        # ITS LONG SIDE LIES ALONG THE FRONT: a picture is turned to its flight, and the wheel's flies round, not outward.
        low = spec["wide"] if "float3(-sin(" in spec["speed"] else spec["tall"]
        assert spec["life"][1] <= 0.55 and spec["along"] and low == EFFECTS.WAVE_TALL, (name, part)
        covers = float(re.search(r"0\.0 : ([\d.]+) \* \(0\.6", spec["alpha"])[1])
        ring = "/ " in spec["at"] and "cos((((" in spec["at"]
        assert covers <= (0.5 if name.startswith("NS_Void_") else 0.4 if name == "NS_Death_Wheel" else 0.3 if ring else 0.42), (name, part)
        # NOT CLOSED: its pictures stand over 285 of the 360 degrees, and each frays off to one side.
        assert not ring or f"* {2 * math.pi * 285 / 360:.3f} + " in spec["at"], (name, part)
        assert spec["burst"] <= 64, (name, part)
    # THE RULE ITSELF: forty lumps on a circle of 4 m become one front of a picture for every 40 cm of what is not open.
    ring = {"material": "MI_FX_Dust", "burst": 40, "life": (0.4, 0.8), "wide": (40, 70), "tall": (30, 50), "at": f"{EFFECTS.OUT} * 200.0", "speed": f"{EFFECTS.OUT} * 60.0",
            "colour": "float3(0.1, 0.1, 0.1)", "alpha": "0.6 * (1.0 - {age})", "grow": "1.0"}
    made = EFFECTS.matter_of("NS_One", "Ring", {"Ring": ring})
    assert EFFECTS.KINDS[made["wide"]] == "wave" and 26 <= made["burst"] <= 34
    # WITH STONES IN IT IT IS A BLOW, and the blow's dust is the recipe's.
    assert EFFECTS.is_thrown(EFFECTS.matter_of("NS_One", "Ring", {"Ring": ring, "Stones": {"material": "MI_FX_Chunk"}}))
    # A WAY: the bolt's, 10 m long. A picture for every 32 cm, 60 to 90 cm wide, each there once the bolt has passed it.
    streaks = {where: spec for where, spec in _emitters("trail").items() if spec.get("burst")}
    assert {name for name, _ in streaks} >= {"NS_War_Bolt_Wake", "NS_Death_Bolt_Line", "NS_War_Prints", "NS_AshTrail_Demonic"}
    for where, spec in streaks.items():
        assert not spec.get("along") and not spec.get("flat") and spec["tall"][0] >= 0.75 * spec["wide"][0], f"{where} is drawn out"
    wake = streaks[("NS_War_Bolt_Wake", "Veil")]
    assert 1000.0 / wake["burst"] <= sum(wake["wide"]) / 4 and "Particles.Age < " in wake["alpha"]


def test_the_dust_along_a_blades_arc_lies_along_it_at_uneven_steps_and_with_a_gap():
    """The coordinating session on the game's pictures of 2026-12-31: single tufts at even steps, each turned OUTWARD, for a picture is turned to its flight
    and what the blade drags along flies along the arc with its narrow side first. ASKED FOR: turned along the arc, one for every 28 cm and up to 12 cm off
    its place, at most 0.34 opaque, and one or two real gaps of 40 to 60 cm of free floor. MEASURED 0.3 s in, where the pictures of the sheet were taken."""
    import random

    import effect_cover as cover
    arcs = _emitters("arc")
    assert {name for name, _ in arcs} == {"NS_Sweep_Half", "NS_Sweep_Round", "NS_Hook_Demonic", "NS_Reap_Demonic", "NS_Quench_Demonic", "NS_Death_Swath", "NS_Death_Wave_Line",
                                          "NS_Death_Sweep_Half", "NS_Death_Sweep_Round", "NS_Death_Rust", "NS_War_Half", "NS_War_Round", "NS_War_Hew", "NS_War_Sunder",
                                          "NS_War_Gravel", "NS_War_Sentence", "NS_Abomination_Sweep", "NS_Abomination_Sweep_Left"}
    for where, spec in arcs.items():
        assert float(re.search(r"0\.0 : ([\d.]+) \* \(0\.6", spec["alpha"])[1]) == (0.17 if spec["material"] == "MI_FX_Smoke" else 0.34) and spec["life"][1] <= 0.55 and spec["along"], where
        chance, drag = random.Random(3), float(spec.get("drag") or 0.0)
        gone = (1.0 - math.exp(-drag * 0.3)) / drag if drag else 0.3
        places, turned = [], []
        for number in range(spec["burst"]):
            at, goes = cover.worked_out(spec["at"], number, chance), cover.worked_out(spec["speed"], number, chance)
            x, y = at.x + goes.x * gone, at.y + goes.y * gone
            places.append((math.atan2(y, x), math.hypot(x, y)))
            turned.append(abs(goes.x * y - goes.y * x) / math.hypot(x, y) / math.hypot(goes.x, goes.y))
        # (The smoke behind five arcs of fire covers half as much: there was next to none of it before.)
        # ITS LONG SIDE ALONG THE ARC: its height where it flies along the arc, its width where it flies outward.
        assert min(turned) > 0.8 and spec["tall"] == EFFECTS.ARC_LONG or max(turned) < 0.3 and spec["wide"] == EFFECTS.ARC_LONG, (where, min(turned), max(turned))
        far = sum(one for _, one in places) / len(places)
        steps = [abs((one - other + math.pi) % (2 * math.pi) - math.pi) * far for (one, _), (other, _) in zip(places, places[1:], strict=False)]
        gaps = [step for step in steps if step > 100.0]
        assert 1 <= len(gaps) <= 2 and max(gaps) < 185.0, (where, [round(step) for step in steps])
        others = [step for step in steps if step <= 100.0]
        assert max(others) < 75.0 and max(others) - min(others) > 15.0, f"{where}: even steps, or one more gap: {[round(step) for step in steps]}"


def test_what_the_games_pictures_showed_too_little_or_too_much_of():
    """The coordinating session on the sheets of 2026-12-31. MORE of what was hardly seen, LESS of what hid the rest, and one side open of what was a ring."""
    every = PLAYABLE | WAR_CUNNING.SYSTEMS | ENEMIES.SYSTEMS
    thick = {name: re.search(r"0\.0 : \(([\d.]+) \+ ([\d.]+) \*", every[name][part]["alpha"]) for name, part in
             {"NS_Death_Knuckles": "Burst", "NS_Death_Butt": "Puff", "NS_Death_Splinter_Breaks": "Dust", "NS_Death_Snap": "Dust"}.items()}
    assert {name: (float(found[1]), round(float(found[1]) + float(found[2]), 2)) for name, found in thick.items()} == {
        "NS_Death_Knuckles": (0.5, 0.6), "NS_Death_Butt": (0.5, 0.6), "NS_Death_Splinter_Breaks": (0.25, 0.35), "NS_Death_Snap": (0.38, 0.5)}
    assert all(every[name]["Dust"]["alpha"].startswith("1.70 * (") for name in ("NS_War_Saw", "NS_War_Gash"))
    assert (every["NS_War_Jab"]["Grains"]["burst"], every["NS_War_Jab"]["Grains"]["wide"], every["NS_War_Clap"]["Grit"]["wide"]) == (30, (5, 9), (5, 10))
    assert (every["NS_Death_Hands_Out"]["Dust"]["burst"], every["NS_War_Mine"]["Beaten"]["burst"]) == (6, 8)
    assert {name for name, emitters in every.items() for spec in emitters.values() if str(spec.get("alpha")).startswith(f"2.0 * {EFFECTS.ONE_CLOUD_SHOWS}")} == set(EFFECTS.CLOUD_THICKER)
    assert "0.072" in every["NS_Death_Hemlock_Goes"]["Green"]["colour"], "the poison's green"
    # ONE SIDE OPEN, 75 of 360 degrees: of the mine's dust, of the mist that rolls out, and of the wheel, which is not thin anywhere else.
    for name, part in (("NS_War_Mine", "Beaten"), ("NS_Death_Mist_Out", "Rolls"), ("NS_Death_Mist_Out", "Edge"), ("NS_Death_Wheel", "Dust")):
        spec = every[name][part]
        assert all(EFFECTS.ROUND not in spec[text] and f"* {2 * math.pi * 285 / 360:.3f} + " in spec[text] for text in ("at", "speed")), (name, part)
    assert every["NS_Death_Mist_Out"]["Rolls"]["alpha"].startswith("0.4 *") and "0.35 + 0.65" not in every["NS_Death_Wheel"]["Dust"]["alpha"]


#: The shots among what moves, and the row of `game/Data/WeaponSkills.csv` that says how fast each flies.
SPEED_ROWS = {"NS_War_Saw": "War_Greataxe_Special", "NS_War_Gash": "War_Greatsword_Special", "NS_War_Crumbles": "War_Warhammer_Special", "NS_Death_Marrow": "Death_Staff_Heavy",
              "NS_Death_Lance_Dust": "Death_Spear_Special", "NS_Crooked_Demonic": "Demonic_Wand_Heavy", "NS_Blood_Demonic": "Demonic_Fist_Special"}


def test_what_moves_leaves_dust_by_the_metre():
    """The shot tool shows a carried effect at rest. In the game a thrown axe goes 18 m a second, and at four pictures a second it left one lump every four
    metres. AT ITS OWN SPEED two pictures lie at most half a picture apart, and no more than about twenty are alive at once."""
    every = PLAYABLE | WAR_CUNNING.SYSTEMS | ENEMIES.SYSTEMS
    assert set(EFFECTS.MOVES) <= set(every)
    # A STREAM OF CLOUDS that is not carried by one of these stands still: those that move in the game are named.
    streams = {(name, part): spec for name, emitters in every.items() if name in EFFECTS.MOVES for part, spec in emitters.items()
               if spec.get("rate") and not spec.get("follows") and spec.get("material") in EFFECTS.CLOUDS and sum(spec["wide"]) / 2 >= EFFECTS.FINE_BELOW}
    assert {name for name, _ in streams} == set(EFFECTS.MOVES)
    for (name, part), spec in streams.items():
        if (name, part) in EFFECTS.BY_HAND:
            continue
        gap, wide = EFFECTS.MOVES[name] / spec["rate"], sum(spec["wide"]) / 2
        assert gap <= wide / 2, f"{name} {part}: {gap:.0f} cm from one picture to the next, and each is {wide:.0f} cm wide"
        assert spec["rate"] * spec["life"][1] <= EFFECTS.TRAIL_ALIVE + 1, (name, part)
    # THE SPEEDS ARE THE GAME'S OWN.
    with (ROOT / "game/Data/WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as file:
        said = {row["Name"]: row["ShapeParams"] for row in csv.DictReader(file)}
    for name, skill in SPEED_ROWS.items():
        assert float(re.search(r"Speed=([\d.]+)", said[skill])[1]) == EFFECTS.MOVES[name], (name, skill)


def test_an_effect_whose_approved_line_names_dust_has_some():
    """The owner approved the lines of `docs/Skill_Looks.md` on 2026-12-23, and the effect follows the line: "a pinch of dust where it lands" is a pinch,
    not nothing and not a cloud of 1.2 to 1.8 m. THREE PICTURES (two where a bolt strikes) of 35 to 60 cm, begun within 0.05 s and gone after 0.4 s; the jet has six along 1.2 m."""
    said = (ROOT / "docs/Skill_Looks.md").read_text(encoding="utf-8")
    every = PLAYABLE | WAR_CUNNING.SYSTEMS
    pinches = _emitters("pinch")
    assert set(pinches) == set(EFFECTS.A_PINCH), "a pinch nobody ordered, or one that is gone"
    for (name, part), words in EFFECTS.A_PINCH.items():
        spec = pinches[(name, part)]
        assert words in said, f"no line of the document says {words!r} any more"
        assert spec["burst"] == (6 if part == "Jet" else 2 if name in EFFECTS.PINCH_OF_TWO else 3) and spec["life"][1] <= 0.4 and "* 0.05 ? 0.0" in spec["alpha"], (name, part)
    # THE WIDER ONES WHOSE LINE NAMES IT: their waves and streaks.
    for name, words in {"NS_Death_Hem": "dust puffs out from its hem", "NS_Death_Lance_Dust": "a straight line of falling dust", "NS_War_Prints": "Dust jumps from a line of boot prints",
                        "NS_War_Point_Drags": "its dust rolls out"}.items():
        assert words.lower() in said.lower(), words
        assert any(spec.get("material") in EFFECTS.CLOUDS and spec["life"][1] > EFFECTS.JOLT_AT_MOST for spec in every[name].values()), name


def test_no_effect_is_left_with_nothing_to_see():
    """`NS_War_Clap` was six grains of 5 mm after its cloud was taken. WHAT IS SEEN of an effect, in cm2: its pictures times their size times how much they
    cover, a tenth of a second in. AT 1,150 THE CLAP OF 1,397 PASSED, and in the game's pictures nothing was seen of it (2026-12-31): 1,500. A flash that is gone after a tenth of a second does not count, for it is what was left of the clap; a light or a strip counts as
    seen. The small ones are named with what they are."""
    import random

    import effect_cover as cover

    def seen(emitters: dict) -> float:
        total = 0.0
        for spec in emitters.values():
            if spec.get("light") or "wide" not in spec:
                return math.inf
            if spec["life"][1] <= EFFECTS.JOLT_AT_MOST:
                continue
            try:
                covers = max(float(cover.worked_out(spec["alpha"], 1, random.Random(1), 0.1)), 0.0)
            except cover.NotWorkedOut:
                covers = 0.7
            total += cover.many_of(spec) * sum(spec["wide"]) * sum(spec["tall"]) / 4 * covers
        return total

    small = {name for name, emitters in (PLAYABLE | WAR_CUNNING.SYSTEMS | ENEMIES.SYSTEMS).items() if seen(emitters) < 1500.0}
    assert small == {
        "NS_War_Spear_Bleeds", "NS_Trail_Demonic", "NS_Simmer_Demonic", "NS_Ground_Demonic", "NS_WakeGround_Demonic",  # single drops and sparks, all the time
        "NS_Death_Grave_Beside", "NS_Death_Stalk_Crumbs", "NS_Death_Candle_Goes",  # crumbs beside a thing that is itself seen
        "NS_Prick_Demonic",  # a dagger's prick: a few sparks
        "NS_Death_Line",  # a line of cold light 1.1 m long, made anew thirty times a second
        "NS_Death_Shuts",  # flakes of rust as an iron collar shuts, and the collar is what is seen
        "NS_War_Sword_Dust",  # flecks and thin dust off the band of steel light, which is what is seen
    }


def test_a_blow_on_the_ground_has_one_wave_of_dust_and_a_torn_first_moment():
    """The coordinating session on the game's pictures, 2026-12-31: `NS_Slam_Demonic` was "a ring of separate lumps round the blow; the flash an even
    white ellipse", `NS_War_Heave` "middle good, the lumps round it stand alone", `NS_Death_Reap` "ten lumps strewn about", `NS_Void_Thud` "hardly
    seen: the Void's dust is as dark as the floor". THE ANSWER: one simulated wave that lies level (`EFFECTS.wave`), as far as the blow strikes, and
    for a slam Haymaker's torn moment in the kind's colour (`EFFECTS.bright_moment`)."""
    import effect_sheet_table as table
    assert EFFECTS.WAVE_FRONT == pytest.approx(3.0 / table.SHEETS["Wave"]["width_m"]), "the tongues come 3 m in a picture this wide (test_effect_sheets.py)"
    # AS FAR AS THE BLOW STRIKES, which is the size the game draws each at (`ESize::Radius` in its rows), or as far as its own words say.
    # THE WAVE OF SIMULATED CLOUDS stays only where it was accepted: the three slams of the Demonic and the fist's pressed dust. Round a wide blow it
    # stood as "dense clouds in the shape of letters".
    reaches = {("NS_Slam_Demonic", "Wall"): 500, ("NS_Collapse_Demonic", "Wall"): 500, ("NS_Plunge_Demonic", "Wall"): 500, ("NS_War_Haymaker", "Pressed"): 140}
    every = PLAYABLE | WAR_CUNNING.SYSTEMS
    waves = {(name, part): spec for name, emitters in every.items() for part, spec in emitters.items() if spec.get("material") == "MI_FX_Wave"}
    assert {where: round(spec["wide"][0] * EFFECTS.WAVE_FRONT) for where, spec in waves.items()} == reaches
    # EVERY OTHER BLOW ON THE GROUND HAS THE RECIPE (`EFFECTS.thrown_dust`), as far as the blow strikes: the size the game draws each at.
    blows = {("NS_War_Heave", "Thrown"): 350, ("NS_War_Rolls", "Thrown"): 600, ("NS_War_Shoves", "Thrown"): 500, ("NS_War_World", "Thrown"): 800,
             ("NS_Death_Slab", "Thrown"): 400, ("NS_War_Thrown_Down", "Pressed"): 240, ("NS_Void_Thud", "Dust"): 130, ("NS_Void_FallsIn", "Dust"): 130,
             ("NS_Void_GoesOut", "Dust"): 130, ("NS_War_Boulder", "Thrown"): 400, ("NS_Death_Fills", "Lies"): 430, ("NS_Void_TurnsOut", "Dust"): 400}
    # AND BLOWS THAT HAD SINGLE CLOUDS OVER A WIDE PLACE, since 2026-12-31: as far as their clouds stood (`EFFECTS.matter_of`).
    by_the_rule = {("NS_Split_Demonic", "Puff"), ("NS_Shatter_Demonic", "Puff"), ("NS_Death_Earth", "Dust"), ("NS_Death_Slab", "Powder"), ("NS_Death_Opens", "Dust"),
                   ("NS_Death_Hands_Out", "Dust"), ("NS_War_Device_Flare", "Dust"), ("NS_War_Storm", "Steps"), ("NS_War_Rammed", "Dust"), ("NS_War_Upheaved", "Low"),
                   ("NS_War_Mine", "Beaten")}
    assert {where for name, emitters in every.items() for part, spec in emitters.items() if EFFECTS.is_thrown(spec) for where in [(name, part)]} == set(blows) | by_the_rule
    for (name, part), reach in blows.items():
        spec = every[name][part]
        rests = float(re.search(r"\* ([\d.]+) \+", spec["at"])[1]) + float(re.search(r"\* \((\d+)\.0 \* \(", spec["speed"])[1]) / spec["drag"]
        assert rests + 1.125 * spec["wide"][1] / 2 == pytest.approx(reach, rel=0.06) or reach < 150, (name, part)
        # THEIR SIZE STAYS, and a larger blow has more of them: 2.0 to 3.2 m (1.4 to 2.0 m for a blow under 1.5 m), one for every 25 cm, 26 at most.
        assert (200 <= spec["wide"][0] and spec["wide"][1] <= 320) if reach >= 150 else spec["wide"] == (140, 200), (name, part)
        assert spec["burst"] == min(max(round(reach / 25), 6), 26) and spec["tall"][0] == round(0.8 * spec["wide"][0])
        # MOST OF THEM NEAR THE FRONT, FEW IN THE MIDDLE, where the blow is wider than the pictures reach.
        assert ("pow(frac(" in spec["speed"]) == (reach >= 500), (name, part)
    assert every["NS_Void_Thud"]["Dust"]["alpha"].startswith("(0.5 + 0.1 * frac(") and every["NS_War_World"]["Thrown"]["burst"] == 26
    for (name, part), spec in waves.items():
        # ONE, LEVEL, BEHIND WHAT STANDS IN IT, and it does not fly: its own pictures run.
        assert spec["burst"] == 1 and spec.get("flat") and spec.get("behind") and not {"speed", "rate", "floor"} & set(spec), (name, part)
        assert spec["wide"] == spec["tall"] and 0.4 <= spec["life"][0] == spec["life"][1] <= 1.0
        # ONLY ONE OF THEM in an effect: two of the same picture within its reach are seen as the same.
        assert sum(other.get("material") == "MI_FX_Wave" for other in every[name].values()) == 1
        # IT IS TURNED ANY WAY. The wave of 120 degrees is gone with its instance: the Reap's dust lies along the scythe's path.
        assert (spec.get("follows"), spec.get("tilt")) == (None, 180), (name, part)
    assert LIT.INSTANCES["MI_FX_Wave"][1]["Variants"] == 2.0 and not {"MI_FX_Wave_Arc", "MI_FX_Veil", "MI_FX_Soft"} & set(LIT.INSTANCES)
    # THE REAP'S ASH LIES ALONG THE SCYTHE'S PATH: one lying picture of what a blade drags, the user at its pivot, its band out to the pale line of
    # the edge at 684 cm (for a tip 690 cm out the line hung 60 cm outside the band, alone).
    ash = DEATH.SYSTEMS["NS_Death_Reap"]["Ash"]
    import effect_sheets
    drag = effect_sheets.DRAGGED["to"]
    assert "Mown" not in DEATH.SYSTEMS["NS_Death_Reap"] and ash["material"] == "MI_Death_Drag" and ash["burst"] == 1 and ash.get("flat") and ash.get("follows")
    assert ash["wide"][0] * drag[2] == pytest.approx(745, abs=1) and f"float3({(drag[1] - 0.5) * ash['wide'][0]:.1f}, 0.0, 0.0)" in ash["at"]
    # NO RING OF SINGLE CLOUDS IS LEFT ROUND THESE BLOWS: none of them still has an emitter of dust that runs outward faster than 3 m/s.
    for name in {name for name, _ in waves}:
        runs = [part for part, spec in every[name].items() if spec.get("material") in EFFECTS.CLOUDS and re.search(r"\* \((\d{3,4})\.0 \+ rand", spec.get("speed", ""))
                and float(re.search(r"\* \((\d{3,4})\.0 \+ rand", spec["speed"])[1]) >= 300 and EFFECTS.OUT in spec["speed"]]
        assert not runs, f"{name}: {runs} still run outward in a ring"
    # A SLAM'S FIRST MOMENT IS TORN: seven thin rays of unlike length and at most a small hot middle, never one picture of light wider than a metre.
    for name in ("NS_Slam_Demonic", "NS_Collapse_Demonic", "NS_Plunge_Demonic", "NS_Death_Slab"):
        slam = every[name]
        assert (slam["Flash"]["burst"], slam["Lance"]["burst"]) == (5, 2) and slam["Flash"].get("along") and slam["Flash"]["life"] == (0.12, 0.12)
        assert "frac(" in slam["Flash"]["size"] and "frac(" in slam["Lance"]["size"], "every ray has a length of its own"
        assert not [part for part, spec in slam.items() if spec.get("material") == "MI_FX_Glow" and spec["life"][1] <= 0.2 and spec["wide"][1] > 100]
    # DEATH HAS NO FIRE, NO SPARKS AND NO GLOW (`docs/Skill_Looks.md`): its torn moment is strokes of its own cold edge, pale green, and has no hot middle.
    slab = DEATH.SYSTEMS["NS_Death_Slab"]
    assert slab["Flash"]["material"] == slab["Lance"]["material"] == DEATH.EDGE and "Glint" not in slab and "float3(0.74, 1.0, 0.70)" in slab["Flash"]["colour"]
    assert "ElementColour" in EFFECTS.SLAM["Flash"]["colour"] and EFFECTS.SLAM["Glint"]["wide"] == (54, 54)
    # DEATH'S DUST OFF THE FLOOR IS NEVER BLUE-WHITE: red, green and blue fall toward blue and are within a twentieth of each other.
    red, green, blue = (float(one) for one in re.search(r"float3\(([\d.]+), ([\d.]+), ([\d.]+)\)", DEATH.GREY_DUST).groups())
    assert red >= green >= blue >= 0.93 * red and DEATH.GREY_DUST in slab["Thrown"]["colour"] and DEATH.GREY_DUST in ash["colour"]
    # THE VOID'S DUST IS SEEN AND NOT MILKY: grey-violet, its lit side at 130 of 255 at most IN THE GAME'S PICTURES. Those show it 1.28 times lighter
    # than the colour it is told: at (0.175, 0.165, 0.200), which this sum puts at 121, the sixth turn's pictures of the Thud had 155, "too milky".
    red, green, blue = (float(one) for one in re.search(r"float3\(([\d.]+), ([\d.]+), ([\d.]+)\)", VOID.DUST).groups())
    seen = [1.28 * 255 * (1.055 * (0.95 * one) ** (1 / 2.4) - 0.055) for one in (red, green, blue)]
    assert all(105 <= one <= 130 for one in seen) and blue > red > green, f"the Void's dust is seen at {seen}"


def test_haymakers_contact_is_seen_and_what_stays_is_the_floor_itself():
    """The coordinating session on the game's pictures of it. 2026-12-30: the contact was "a white dot of 10 cm", and what stayed was a drawn black crack
    with a white line in it, "a cartoon". 2026-12-31: the flash was there for one picture and 60 cm wide, and the sparks were "an even ring of 26 lines, a
    clock face". Now: seven rays out of one point, 1.2 to 1.6 m across at the scale it is played at, two of them about a metre long along the blow and the
    shortest 25 cm, full for 0.05 s and gone at 0.12 s, drawn in front of the dust; sparks at 3 to 14 m/s whose distances differ; dust pressed flat that
    is more than a metre out after 0.15 s; and no drawn crack, because the floor itself dents under the enemy."""
    blow, scale = WAR_CLOSE.SYSTEMS["NS_War_Haymaker"], 1.4
    assert "Crack" not in blow and not any(spec.get("material") == "MI_FX_Scorch" for spec in blow.values()), "a drawn crack is back"
    flash, lance = blow["Flash"], blow["Lance"]
    assert 5 <= flash["burst"] + lance["burst"] <= 9 and lance["burst"] == 2, "five to nine rays, two of them along the blow"
    numbers = lambda words: [float(v) for v in re.findall(r"\d+\.\d+", words)]  # noqa: E731
    short, more = numbers(WAR_CLOSE.RAY_LONG)[:2]
    long, further = numbers(WAR_CLOSE.LANCE_LONG)[:2]
    assert short * scale <= 26 and (short + more) * scale >= 3 * short * scale, "the torn rays are of one length: a disc"
    assert 80 <= long * scale and (long + further) * scale <= 105, f"the two along the blow are {long * scale:.0f} to {(long + further) * scale:.0f} cm long"
    assert WAR_CLOSE.LANCE_WAY.startswith("float3(0.95,"), "the long rays do not go the way the blow went"
    # ACROSS THE WHOLE: the middle one of the long rays ahead, and the middle one of the torn ones on the other side.
    across = ((3 + long + further / 2) + (3 + short + more / 2) * 0.95) * scale
    assert 120 <= across <= 160, f"the flash is {across:.0f} cm across"
    for ray, way, length in ((flash, WAR_CLOSE.RAY_WAY, WAR_CLOSE.RAY_LONG), (lance, WAR_CLOSE.LANCE_WAY, WAR_CLOSE.LANCE_LONG)):
        assert ray["material"] == "MI_FX_Ember" and ray["along"] and ray["follows"] and ray["front"] and "behind" not in ray
        # ONE STREAK OUT OF THE POINT: its length is its own number's, and its middle stands half that length out along the way it points.
        assert ray["size"] == f"float2({WAR_CLOSE.S}, {WAR_CLOSE.S} * {length})" and ray["tall"] == (1, 1)
        assert ray["at"] == f"{WAR_CLOSE.CONTACT} + {way} * (3.0 + 0.5 * {length})" and ray["speed"].startswith(f"{way} * ") and "rand(" not in ray["at"] + ray["speed"] + ray["size"]
        # FULL FOR 0.05 s AND GONE AT 0.12 s.
        assert ray["life"] == (0.12, 0.12) and ray["alpha"] == WAR_CLOSE.MOMENT == "saturate((1.0 - {age}) / 0.58)" and (1 - 0.05 / 0.12) / 0.58 >= 1.0
    assert blow["Glint"]["front"] and blow["Glint"]["alpha"] == WAR_CLOSE.MOMENT and blow["Lit"]["light"] >= 200 and blow["Lit"]["life"] == (0.12, 0.12)
    assert not any(spec.get("front") for name, spec in blow.items() if spec.get("material") in LIT.INSTANCES), "dust or stones are drawn in front of the flash"
    sparks = blow["Sparks"]
    assert sparks["burst"] == WAR_CLOSE.SPARK_COUNT and 20 <= sparks["burst"] <= 30 and sparks["drag"] == WAR_CLOSE.SPARK_DRAG and sparks["falls"] < 0 and sparks["life"] == (0.15, 0.5)
    assert 295 <= WAR_CLOSE.SPARK_SLOW * scale <= 305 and 1395 <= WAR_CLOSE.SPARK_FAST * scale <= 1405, "3 to 14 m/s in the game"
    assert sparks["speed"] == f"{WAR_CLOSE.SPARK_WAY} * ({WAR_CLOSE.SPARK_SLOW} + {WAR_CLOSE.SPARK_FAST - WAR_CLOSE.SPARK_SLOW} * {WAR_CLOSE.SPARK_SHARE})"
    assert WAR_CLOSE.SPARK_SHARE == f"pow(frac({WAR_CLOSE.NUMBER} * {WAR_CLOSE.SPARK_STEP}), 1.5)" and "rand(" not in sparks["speed"]
    assert sparks["size"] == f"float2({WAR_CLOSE.S}, {WAR_CLOSE.S} * (0.14 + 0.86 * {WAR_CLOSE.SPARK_SHARE}))" and sparks["tall"] == (43, 43)
    assert 8 <= 0.14 * 43 * scale <= 9 and 59 <= 43 * scale <= 61, "8 to 60 cm long"
    # WHERE EACH SPARK IS 0.1 s AFTER THE BLOW, reckoned as the emitter does: the air's drag takes the same share of every speed.
    goes = scale / WAR_CLOSE.SPARK_DRAG * (1 - math.exp(-WAR_CLOSE.SPARK_DRAG * 0.1))
    for first in (0, 7, 1000):     # whatever number the engine gives the first of them
        share = [math.fmod((first + k) * WAR_CLOSE.SPARK_STEP, 1.0) ** 1.5 for k in range(sparks["burst"])]
        far = [(WAR_CLOSE.SPARK_SLOW + (WAR_CLOSE.SPARK_FAST - WAR_CLOSE.SPARK_SLOW) * one) * goes for one in share]
        mean = sum(far) / len(far)
        spread = math.sqrt(sum((one - mean) ** 2 for one in far) / len(far))
        assert spread >= 0.4 * mean, f"the sparks' distances at 0.1 s differ by {spread:.0f} cm round a mean of {mean:.0f}: a ring"
        assert min(far) <= 45 and max(far) >= 100, "none is near or none is far"
        # NO TWO NEIGHBOURS AT THE SAME DISTANCE: their ways are a golden angle apart, so those beside each other differ by these numbers.
        for apart in (1, 2, 3, 5, 8, 13, 21):
            for k in range(sparks["burst"] - apart):
                assert abs(far[k] - far[k + apart]) >= 0.02 * mean, f"sparks {k} and {k + apart} fly side by side at one distance"
        # TWO OF THREE THE WAY THE BLOW WENT, within 60 degrees of it.
        within = sum(math.fmod((first + k) * 0.333334, 1.0) < 0.6 for k in range(sparks["burst"]))
        assert within >= sparks["burst"] * 0.62, f"{within} of {sparks['burst']} sparks go the way the blow went"
    assert "1.047 * sqrt(" in WAR_CLOSE.SPARK_OFF and WAR_CLOSE.SPARK_WAY.startswith(f"float3(cos({WAR_CLOSE.SPARK_OFF})")
    # THE PRESSED DUST IS ONE SMALL WAVE since the second turn of 2026-12-31 (16 single pictures in a ring before): there at once, level, and its
    # tongues at their full 2 m (140 cm at the effect's scale of one) when 0.6 of its 0.85 pictures are played, 0.32 s after the blow.
    pressed = blow["Pressed"]
    assert pressed["material"] == "MI_FX_Wave" and pressed["burst"] == 1 and pressed.get("flat") and "after" not in pressed
    assert pressed["wide"][0] * EFFECTS.WAVE_FRONT * scale >= 190 and pressed["life"][1] * 0.6 / 0.85 <= 0.35
    # THE FLOOR ITSELF: the row that dents it under whom the blow landed on, and the call that opens it there.
    source = pathlib.Path(__file__).resolve().parents[2] / "game" / "Source" / "Cataclysm" / "AbilitySystem"
    row = re.search(r'\{TEXT\("War_Fist_Heavy"\), Plates, ([^}]*\{\}[^}]*)\}', (source / "CataclysmWarGround.cpp").read_text(encoding="utf-8"))
    assert row, "Haymaker dents no floor"
    numbers = [float(v.rstrip("f")) for v in re.findall(r"\d+\.\d+f", row.group(1))]
    deep, across, seconds = numbers[0], numbers[-2] * 2, numbers[-1]
    assert deep <= 12 and 140 <= across <= 200 and seconds >= 5, "a dent and no crater, and it stays"
    assert "ACataclysmGroundLook::OpenUnderTheStruck(*Avatar(), LooksAs(), Seen," in (source / "CataclysmSkillTemplate.cpp").read_text(encoding="utf-8")


#: WHAT WAR BREAKS OFF IRON AND NOT OUT OF THE FLOOR: scraps and plates of armour, a blade's halves, a pot's shards, a peg, the grit of a blade that is
#: stopped. These stay iron's blue-grey (`CHIP`).
OF_IRON = {
    "NS_War_Blade_Slam Iron", "NS_War_Bladed Halves", "NS_War_Burst Chips", "NS_War_Chop Shed", "NS_War_Device_Burst Scraps", "NS_War_Device_Flare Scraps",
    "NS_War_Flung Scraps", "NS_War_Gore Scraps", "NS_War_Knives Shards", "NS_War_Mine Scraps", "NS_War_Powder Scraps", "NS_War_Rim Grit", "NS_War_Rings Chips",
    "NS_War_Sheaf Scraps", "NS_War_Shed Scraps", "NS_War_Slam Iron", "NS_War_Splinters Splinters", "NS_War_Stop Grit", "NS_War_Sword_Bites Shed", "NS_War_Sword_Dust Flecks", "NS_War_Sword_Struck Chips",
    "NS_War_Torn Plates", "NS_War_Wire Pegs"}
#: AND WHAT IT BREAKS OUT OF THE FLOOR: Haymaker's three clumps, what falls from the wall, Savage Leap's long splinters and the clods of its closing blow.
OF_THE_FLOOR = {"NS_War_Chips Long", "NS_War_Crash Later", "NS_War_Crash Stones", "NS_War_Haymaker Grit", "NS_War_Haymaker Rocks", "NS_War_Haymaker Stones",
                "NS_War_Heave Clods"}


def test_what_war_breaks_out_of_the_floor_is_told_the_floors_stone_and_iron_stays_iron():
    """The game's first pictures of the new chips (2026-12-30) showed Haymaker's stones pale blue-grey over a brown floor: they were told `CHIP`, which is
    iron's colour. The coordinating session: "Where CHIP is used for STONES in the other War systems, use the floor's stone colour as well; where it is
    iron, leave it." So each emitter that wears either colour is named here as one or the other, and a new one must be put on a side."""
    wears = {f"{system} {name}": spec.get("colour") for module in (WAR, WAR_HEAVY, WAR_CLOSE, WAR_CUNNING, WAR_GREATSWORD, WAR_SPEAR)
             for system, emitters in module.SYSTEMS.items() for name, spec in emitters.items()}
    assert {where for where, colour in wears.items() if colour == WAR.CHIP} == OF_IRON
    assert {where for where, colour in wears.items() if colour == WAR.STONE} == OF_THE_FLOOR
    stone, iron = ([float(v) for v in re.findall(r"\d+\.\d+", told)[:6]] for told in (WAR.STONE, WAR.CHIP))
    assert stone[3] > stone[4] > stone[5] and max(stone) <= 0.135, "a stone of the floor is brown-grey and told no more than about 0.13"
    assert iron[3] < iron[4] < iron[5], "iron is blue-grey"


def test_no_speed_is_built_from_the_effects_axes():
    """The engine turns a speed with the effect by itself, so one made of the effect's axes in the world is turned twice: at a quarter turn Haymaker's dust flew
    a half turn off, and at a half turn back at the player (found by a reader, 2026-12-30). A place of what does not follow a body is made of them."""
    wrong = [f"{system} {name}" for system, emitters in {**PLAYABLE, REAPER.SYSTEM: REAPER.GLOW}.items() for name, spec in emitters.items()
             if any(axis in str(spec.get("speed", "")) for axis in ("Engine.Owner.System", WAR.AHEAD, WAR.RIGHT))]
    assert not wrong, wrong
    spots = WAR.SYSTEMS["NS_War_Sword_Bites"]["Spots"]
    assert "follows" not in spots and WAR.AHEAD in spots["at"] and WAR.RIGHT in spots["at"], "spots on the floor that do not turn with the blow"
    assert WAR_CLOSE.AHEAD is WAR.AHEAD and any(WAR.AHEAD in str(spec["at"]) for spec in WAR_CLOSE.SYSTEMS["NS_War_Haymaker"].values())


@pytest.mark.parametrize("spec", EMITTERS)
def test_nothing_is_constant_over_a_particles_life(spec):
    """`docs/Niagara_Conventions.md` section 5A: at least two of size, colour, alpha and rotation change."""
    assert "{age}" in spec["alpha"] and ("{age}" in spec["grow"] or "light" in spec)


@pytest.mark.parametrize("spec", EMITTERS)
def test_an_emitter_makes_its_particles_at_once_or_by_the_second(spec):
    assert ("burst" in spec) != ("rate" in spec)


@pytest.mark.parametrize("spec", EMITTERS)
def test_every_number_inside_rand_has_a_point(spec):
    """`rand(25)` is another function than `rand(25.0)`: it put every particle ten thousand kilometres up."""
    whole = [text for text in spec.values() if isinstance(text, str) and re.search(r"rand\(\d+\)", text)]
    assert not whole


def test_the_models_a_skill_shows_use_only_what_the_scripts_build():
    said = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmSkillModel.cpp").read_text(encoding="utf-8")
    ground = (ROOT / "tools/generate_ground_looks.py").read_text(encoding="utf-8")
    # THE STONE OF UNBROKEN'S PLATES is built with the bodies' materials.
    bodies = (ROOT / "tools/generate_body_materials.py").read_text(encoding="utf-8")
    shown = set(re.findall(r'TEXT\("/Game/Effects/\w+/(\w+)\.', said))
    assert {"M_FX_HotIron", "M_FX_CrustStone"} < shown
    for name in shown:
        built = name.removeprefix("SM_FX_Stone_") if name.startswith("SM_FX_Stone_") else name
        assert f'"{built}"' in (bodies if name == "M_FX_CrustStone" else ground), name


def test_what_ends_by_itself_and_what_lasts():
    assert len(PLAYABLE) == sum(len(one.SYSTEMS) for one in (EFFECTS, VOID, VOID_DAGGER, WAR, WAR_HEAVY, WAR_CLOSE, WAR_CUNNING, WAR_GREATSWORD, WAR_SPEAR, DEATH)), "two scripts would build the same file"
    lasts = {name for name, emitters in SYSTEMS.items() if any("rate" in spec for spec in emitters.values())}
    assert lasts == {"NS_Body_Glow", "NS_Image_Demonic", "NS_Wound_Demonic", "NS_Ground_Demonic", "NS_Flight_Demonic", "NS_Blaze_Demonic",
                     "NS_Lava_Demonic", "NS_Blazing_Demonic", "NS_Trail_Demonic", "NS_AshCloud_Demonic", "NS_Device_Holds", "NS_Void_Holds", "NS_Void_Smear", "NS_Void_SmearOn",
                     # THE DROP FALL INWARD'S USER FALLS AS, for as long as the leap is in the air.
                     "NS_Void_DropTail",
                     *(f"NS_{name}_Demonic" for name in ("Butcher", "Whirl", "Rack", "Skid", "Lodged", "KillCut", "Coal", "Pyre", "Wedge", "Blood", "TallFire",
                                                         "HeldFire", "Comet", "Heft", "Burden", "Bulwark", "Smoulder", "Simmer", "Rooted", "Lance", "Skewer", "Skewered", "Bar",
                                                         "Madness", "Ashes", "CoalBall", "Claws", "Thrall", "HellGround", "Bundle", "Spark", "Hex", "Crooked", "Branded",
                                                         "Decoy", "WakeGround", "Coils", "Tether", "LashTip", "HellRing", "Inside")),
                     "NS_War_Drops", "NS_War_Flies", "NS_War_Drags", "NS_War_Ploughs", "NS_War_Beat",
                     "NS_War_Device_Holds", "NS_War_Grinds", "NS_War_Crumbles", "NS_War_Saw", "NS_War_Furrow", "NS_War_Slides", "NS_War_Taut",
                     "NS_War_Point_Drags", "NS_War_Gash", "NS_War_Chain", "NS_War_Gallop", "NS_War_Hemp"}


#: WHAT ONE SKILL PLAYS TOGETHER IS JUDGED AS ONE. The basic attack's arc is meant to be quiet, and its flash and falling sparks are
#: where it struck; an arrival of Everywhere at Once is its strokes and the fire behind them; Emberpierce's wound begins under its
#: fire; Slipstream's thin glow has its flare; and ground begins to burn under Ashwalk's fire.
TOGETHER = (("NS_Cut_Demonic", "NS_Nick_Demonic"), ("NS_Rend_Demonic", "NS_Gash_Demonic"),
            ("NS_Layer_Demonic", "NS_Wound_Demonic"), ("NS_Body_Glow", "NS_Flare_Demonic"), ("NS_Low_Demonic", "NS_Ground_Demonic"),
            # The Greataxe: every blow opens the small hit where it lands, and lava begins under the plunge.
            *((name, "NS_Nick_Demonic") for name in ("NS_Hew_Demonic", "NS_Cleave_Demonic", "NS_Wheel_Demonic", "NS_Flight_Demonic",
                                                           "NS_Sweep_Half", "NS_Sweep_Round")),
            ("NS_Body_Glow", "NS_Flare_Demonic", "NS_Blaze_Demonic"), ("NS_Plunge_Demonic", "NS_Lava_Demonic"),
            ("NS_Blast_Demonic", "NS_Blazing_Demonic"),
            # The circle of a gadget's aura lies there quietly; what flashes is the buff that arrives in it.
            ("NS_Device_Holds", "NS_Device_Given"),
            # Broken ground shuts under low dust, the last of what the slam began.
            ("NS_Slam_Demonic", "NS_Settle_Demonic"),
            # So does the banner's cloth sink, which came down in the ring of dust.
            ("NS_War_Cloth_Dust", "NS_War_Cloth_Goes"),
            # A flight as ash begins with the low fire, and a wound that festers ends in its burst.
            ("NS_Low_Demonic", "NS_AshCloud_Demonic"), ("NS_Return_Demonic", "NS_Low_Demonic", "NS_Way_Demonic"), ("NS_Fester_Demonic", "NS_Rupture_Demonic"),
            ("NS_Flight_Demonic", "NS_Nick_Demonic", "NS_Trail_Demonic"),
            # The Void: what a device gives runs over the floor to the user and up the legs.
            ("NS_Void_Stain", "NS_Void_Climb"),
            ("NS_Void_Holds", "NS_Void_Climb"),
            # Its Dagger: what leaves a stabbed body on the far side, and a runner whose flash is at each back it cuts.
            ("NS_Void_Spurts", "NS_Void_Splash"), ("NS_Void_Smear", "NS_Void_SmearOn", "NS_Void_Splash"),
            # The Axe and the Fist: what flies or stays on a body has its flash where it strikes, and what an enchantment adds has the skill's.
            *((f"NS_{name}_Demonic", "NS_Bite_Demonic") for name in ("Whirl", "Lodged", "Cord", "Hook", "Wedge", "Skid", "Coal", "Streak")),
            ("NS_Chop_Demonic", "NS_Nick_Demonic"), ("NS_Rack_Demonic", "NS_Nick_Demonic"), ("NS_Butcher_Demonic", "NS_Chop_Demonic", "NS_Nick_Demonic"),
            ("NS_KillCut_Demonic", "NS_Streak_Demonic", "NS_Bite_Demonic"), ("NS_Pyre_Demonic", "NS_Body_Glow"), ("NS_Blood_Demonic", "NS_Splash_Demonic"),
            ("NS_TallFire_Demonic", "NS_Splash_Demonic"), ("NS_HeldFire_Demonic", "NS_Body_Glow"), ("NS_Comet_Demonic", "NS_Slam_Demonic"),
            # The Greatsword and the Spear: what is held on a weapon ends in its blow, and what flies, runs or stays has its flash where it strikes.
            ("NS_Slant_Demonic", "NS_Nick_Demonic"), ("NS_Thrust_Demonic", "NS_Nick_Demonic"), ("NS_Heft_Demonic", "NS_Reap_Demonic", "NS_Bite_Demonic"),
            ("NS_Burden_Demonic", "NS_Topple_Demonic"), ("NS_Smoulder_Demonic", "NS_Simmer_Demonic", "NS_Pillar_Demonic"),
            # Its stone on the legs ends in its burst, its leap in the blow on the floor, and the sword that flies back strikes whoever stands between.
            ("NS_Rooted_Demonic", "NS_Shatter_Demonic"), ("NS_LeapTrail_Demonic", "NS_Thump_Demonic"), ("NS_CalledBack_Demonic", "NS_Nick_Demonic"),
            *((f"NS_{name}_Demonic", "NS_Bite_Demonic") for name in ("Answer", "Bulwark", "Pierce", "Lance", "Skewer", "Skewered", "Bar", "Madness")),
            # The Sword and the Staff: a fire that is taken or leaps has its flash on the enemy it leaves, and what is held or flies has it where it ends.
            ("NS_Fence_Demonic", "NS_Nick_Demonic"), *((f"NS_{name}_Demonic", "NS_Taken_Demonic") for name in ("Ashes", "Quench", "Leap")),
            ("NS_Dart_Demonic", "NS_Inrush_Demonic"), ("NS_Fuse_Demonic", "NS_Rupture_Demonic"), ("NS_CoalBall_Demonic", "NS_Puff_Demonic"),
            ("NS_ClawJump_Demonic", "NS_Claws_Demonic"), ("NS_Thrall_Demonic", "NS_Chains_Demonic"), ("NS_HellGround_Demonic", "NS_HellPillar_Demonic"),
            ("NS_Bundle_Demonic", "NS_HellBurst_Demonic"),
            # WAR'S SWORD: the arc and what it met, which since 2026-12-31 is the bundle of slivers where the blade meets the body and what the blow
            # tears out of it; a thrust, its wound and the drops after it; a sword that flies, sticks and makes the foot drag.
            ("NS_War_Cut", "NS_War_Sword_Bites", "NS_War_Sword_Struck"), ("NS_War_Sword_Dust", "NS_War_Sword_Bites", "NS_War_Sword_Struck"), ("NS_War_Thrust", "NS_War_Torn", "NS_War_Drops"), ("NS_War_Flies", "NS_War_Nick", "NS_War_Drags"),
            # Its Shield ploughs until the heap bursts, and the aura begins with a stamp and goes on as a beat.
            ("NS_War_Ploughs", "NS_War_Heaped"), ("NS_War_Jump", "NS_War_Beat"),
            # Its Warhammer: grit trembles or jumps until the floor slams up, and the boulder crumbles until it bursts. Its Greataxe saws until it turns.
            ("NS_War_Grinds", "NS_War_World"), ("NS_War_Crumbles", "NS_War_Boulder"), ("NS_War_Saw", "NS_War_Heaped"),
            # Its Axe is quiet in the air: the spark and the drops are the enemy's.
            ("NS_War_Chop", "NS_War_Nick"), ("NS_War_Long", "NS_War_Nick"),
            # Its Dagger: prints and smoke carry no spark, for nobody is struck there. Its Whip: a tie begins as the lash that is thrown strikes.
            ("NS_War_Prints", "NS_War_Round"), ("NS_War_Clay", "NS_War_Nick"), ("NS_War_Taut", "NS_War_Leather"),
            # Its Greatsword: the point drags until the ring is ripped, and the chain is nothing without the sword that comes back along it.
            ("NS_War_Point_Drags", "NS_War_Decree"), ("NS_War_Chain", "NS_War_Gash"),
            # The edge of a gadget's aura lies there quietly; what flashes is the buff that arrives in it.
            ("NS_War_Device_Holds", "NS_War_Device_Given"),
            # A blow blocked by Fortress stops dead and is thrown back.
            ("NS_War_Stop", "NS_War_Flung"),
            # War's Spear: a thrust draws blood or sparks where it lands, what the charge leaves behind it ends as its load is thrown down, and the dust under a bolt
            # ends where that bolt strikes. What a dragged machine leaves behind it ends as the floor breaks where it arrives: its own grit neither jumps nor
            # falls, because each grain is shown as the machine passes, up to half a second after it was made (the readers of 2026-12-30).
            ("NS_War_Thrust_Glances", "NS_War_Thrust_In"), ("NS_War_Gallop", "NS_War_Thrown_Down"), ("NS_War_Bolt_Wake", "NS_War_Blade_Nick"),
            ("NS_War_Dragged", "NS_War_Upheaved"),
            # The Wand, the Whip and the aura: what flies, winds or stays has its flash on the enemy it reaches.
            ("NS_Spark_Demonic", "NS_Prick_Demonic"), ("NS_Sign_Demonic", "NS_Hex_Demonic", "NS_HexSpark_Demonic", "NS_Taken_Demonic"),
            ("NS_Crooked_Demonic", "NS_BlackThread_Demonic", "NS_Prick_Demonic"), ("NS_Branded_Demonic", "NS_BrandFall_Demonic", "NS_ThreadsPull_Demonic"),
            ("NS_SmokeShape_Demonic", "NS_WakeGround_Demonic", "NS_Prick_Demonic"), ("NS_Decoy_Demonic", "NS_Rupture_Demonic"),
            ("NS_Whisper_Demonic", "NS_Prick_Demonic"), ("NS_Coils_Demonic", "NS_CoilSnap_Demonic", "NS_CoilCatch_Demonic"), ("NS_HaulCord_Demonic", "NS_Heap_Demonic"),
            ("NS_Tether_Demonic", "NS_LashTip_Demonic", "NS_Welt_Demonic"), ("NS_HellRing_Demonic", "NS_Inside_Demonic", "NS_Taken_Demonic"))
#: No skill and no blow: the dust where the grate over the dungeon's stairs has fallen. Iron on stone does not flash.
NO_BLOW = {"NS_Grate_Dust"}
#: ONLY THE DUST under a form of `CataclysmVoidForm.cpp`, and the thud's stones, which is what is seen of the blow itself: the space that Crush presses together,
#: and the folded floor of Fold Space. A flash of their own was the closed violet ring that went out on 2026-12-30.
UNDER_A_FORM = {"NS_Void_Thud", "NS_Void_Creases"}
ALONE = [(name,) for name in SYSTEMS if name not in NO_BLOW | UNDER_A_FORM and not any(name in names for names in TOGETHER)]


@pytest.mark.parametrize("names", [*TOGETHER, *ALONE], ids="+".join)
def test_an_effect_has_a_flash_something_that_runs_and_something_that_falls_or_cools(names):
    """The coordinator's judgement of 2026-12-22: shapes that only stand there look flat beside the V1 pack."""
    emitters = [spec for name in names for spec in SYSTEMS[name].values()]
    assert any(spec["life"][1] <= 0.12 for spec in emitters), "no flash of a few frames"
    assert any("drag" in spec or spec.get("material") == "MI_FX_Slash" for spec in emitters), "nothing runs and slows down"
    assert any("falls" in spec or spec.get("material") in ("MI_FX_Scorch", "MI_FX_Smoke", VOID.FILM) for spec in emitters)


@pytest.mark.parametrize("name", sorted(UNDER_A_FORM))
def test_what_lies_under_a_form_runs_and_has_no_light(name):
    emitters = SYSTEMS[name].values()
    assert any("drag" in spec for spec in emitters) and not any("light" in spec for spec in emitters)
    # ONLY THE THUD THROWS STONES. In the folds of Fold Space they lay about as round black dots, like errors (the coordinating session, 2026-12-30).
    stones = name == "NS_Void_Thud"
    assert any("falls" in spec for spec in emitters) == stones
    # THE THUD'S DUST IS THE RECIPE'S since 2026-12-31: 18 single clouds as dark as the floor were "hardly seen", and one wave of simulated clouds
    # was a clump of 0.9 m where the blow is 2 to 3 m wide in play.
    assert {spec["material"] for spec in emitters} == ({"MI_FX_Dust", "MI_FX_Chunk"} if stones else {"MI_FX_Dust"})


@pytest.mark.parametrize("name", ["NS_Cut_Demonic", "NS_War_Cut"])
def test_an_arc_can_be_turned_half_round_for_a_cut_from_the_left(name):
    """Turned about the way it points, so it may not stand on the floor or fall, and its height must have nought in the middle."""
    for spec in SYSTEMS[name].values():
        assert not {"floor", "falls"} & set(spec) and spec["follows"]
        height = spec["at"].rsplit(",", 1)[1].rstrip(") ").replace(EFFECTS.SHARE, "share")
        low, high = (eval(height, {"share": share}) for share in (0.0, 1.0))
        assert low == -high and low < 0


class Place(tuple):
    """As much of the engine's `float3` as the positions use."""

    def __add__(self, other):
        return Place(a + b for a, b in zip(self, other, strict=True))

    def __sub__(self, other):
        return Place(a - b for a, b in zip(self, other, strict=True))

    def __mul__(self, by):
        return Place(a * by for a in self)

    def __truediv__(self, by):
        return Place(a / by for a in self)


def lowest(spec: dict, scale: float, floor: float) -> float:
    """How far above the floor a particle begins at the least."""
    said = EFFECTS.place_of(spec)
    for name, number in ((EFFECTS.NUMBER, "7.0"), (EFFECTS.S, str(scale)), ("User.Floor", str(floor)), ("User.Strength", "1.0")):
        said = said.replace(name, number)
    heights = []
    for most in (False, True):
        names = {"float3": lambda *of: Place(map(float, of)), "rand": lambda of, most=most: of if most else 0.0, "cos": math.cos, "sin": math.sin,
                 "frac": lambda of: of % 1.0, "fmod": math.fmod, "floor": math.floor, "pow": pow, "sqrt": math.sqrt, "abs": abs, "radians": math.radians,
                 "lerp": lambda low, high, share: low + (high - low) * share}
        heights.append(eval(said, {"__builtins__": {}}, names)[2] + floor)
    return min(heights)


def drawn_by_radius():
    for played in TABLES:
        yield from drawn_by_radius_in(played)


def drawn_by_radius_in(played: str):
    """Each effect the game sizes by a radius, with the largest scale it is drawn at: twice what its row says, for 200 percent area of effect."""
    base = {name: float(cm) for name, cm in re.findall(r"constexpr float (\w+Cm) = ([\d.]+)f;", played)}
    system = dict(re.findall(r'constexpr const TCHAR\* (\w+) =\s*TEXT\("/Game/Effects/Systems/Skills/(\w+)\.', played))
    with open(ROOT / "game" / "Data" / "WeaponSkills.csv", encoding="utf-8-sig", newline="") as file:
        shapes = {row["Name"]: row["ShapeParams"] for row in csv.DictReader(file)}
    # A BASIC ATTACK'S SHAPE is its weapon's (the Greatsword's arc is sized by its reach since 2026-12-30).
    with open(ROOT / "game" / "Data" / "ItemBases.csv", encoding="utf-8-sig", newline="") as file:
        basics = {row["WeaponType"]: row["BasicShapeParams"] for row in csv.DictReader(file) if row["BasicShapeParams"]}
    shapes |= {row: basics[row.split("_")[1]] for row in re.findall(r'\{TEXT\("(\w+_Basic)"\), EMoment::\w+, \w+, ESize::Radius, ', played)}
    for row, moment, effect, size in re.findall(r'\{TEXT\("(\w+)"\), EMoment::(\w+), (\w+), ESize::Radius, (\w+), ', played):
        # WHAT ANY WIDENED STRIKE SHOWS is drawn as far as that reaches, 2.5 m for a sword and up to 5 m for one that hits all round.
        no_skill = row.endswith(("_Device", "_AnyStrike"))
        # WHAT A TRAP OR A GADGET SHOWS has no row there, and the pull's 5 m, the shockwave's 15 m and the burst's 2.5 m are what the effects are made at.
        said = dict(part.strip().split("=", 1) for part in shapes.get(row, "").split(";") if part.strip()) if not no_skill else {}
        # AN ENCHANTMENT'S OWN SIZE, not in the skill's row: the festering wound's 2.5 m, the ring's 5 m and a dropped cut's.
        # AND WHAT IS LEFT IN A STORE strikes as far as its enchantment says (Swallowed Light, 6 m).
        # A BASIC ATTACK'S SHOT is as thick as its weapon says and stands in no row here.
        # NOR IS WHAT BREAKS OUT ROUND ONE MACHINE as it comes (`BreaksTheFloorCm`, at most what the effect is made at), or under a shield that claps up.
        a_machines = moment == "Rises" or (moment == "Ground" and "TerrainSize" not in said)
        metres = base[size] / 100.0 if no_skill or a_machines or row.endswith("_Basic") or moment in ("Rupture", "Round", "HalfRound", "AllRound", "LeftBehind", "Stands", "StoreBursts") else float(said["TerrainSize" if moment == "Ground" else "TrapBlastRadius" if moment == "AtTheDevice" and "Radius" not in said else
                                                                               # A SHOUT THAT HELPS goes out as far as it helps.
                                                                               "AllyRadius" if moment == "Shout" and "Radius" not in said else "Radius"])
        yield system[effect], 100.0 * metres / base[size]


def test_what_is_made_to_lie_on_the_floor_never_begins_below_it():
    """At 100, 150 and 200 percent area of effect. Echo's ring of fire stood 47 cm deep at 100 and 190 at 200 (2026-12-23)."""
    drawn = list(drawn_by_radius())
    assert len(drawn) >= 10
    for system, scale in drawn:
        for area in (1.0, 1.5, 2.0):
            # A BODY'S MIDDLE, AND A TRAP'S, which stands lower.
            for floor in (96.0, 30.0):
                for name, spec in PLAYABLE[system].items():
                    if "User.Floor" in EFFECTS.place_of(spec) or floor == 96.0:
                        assert lowest(spec, scale * area, floor) >= -0.1, (system, name, scale * area, floor)


def test_the_check_of_the_floor_sees_a_ring_that_sinks():
    assert lowest({"at": "float3(0, 0, -62.0)"}, 1.5, 96.0) == pytest.approx(3.0)
    assert lowest({"at": "float3(0, 0, -62.0)"}, 2.31, 96.0) == pytest.approx(-47.2, abs=0.1)
    twice = {"at": EFFECTS.on_the_floor("2.0"), "floor": True}
    assert lowest(twice, 1.0, 96.0) == pytest.approx(-94.0)


def lies_on_the_floor(spec: dict) -> bool:
    """Whether an emitter's particles move with the effect and are placed from the floor."""
    return bool(spec.get("follows")) and (bool(spec.get("floor")) or "User.Floor" in spec["at"])


def test_what_lies_on_the_floor_round_a_body_is_marked_so_that_it_does_not_turn_with_it():
    """The owner on Conflagration's ring, 2026-12-24: "it spins with you when you turn which is super annoying"."""
    marked = []
    for played in TABLES:
        system = dict(re.findall(r'constexpr const TCHAR\* (\w+) =\s*TEXT\("/Game/Effects/Systems/Skills/(\w+)\.', played))
        # NOT `Carried` AND `Ploughs`: what goes ahead of a charge has a front, and turns with it.
        for row, moment, effect, rest in re.findall(r'\{TEXT\("(\w+)"\), EMoment::(While|HeldOn|Sheltered|Cursed|Commanded|DeviceHolds), (\w+), (ESize::[^}]*)\}', played):
            if effect in system and any(lies_on_the_floor(spec) for spec in PLAYABLE[system[effect]].values()):
                assert "ESize::Radius" in rest or "bOnTheFloor=*/true" in rest, (row, moment)
                marked.append((row, moment))
                assert not any("spin" in spec and spec.get("floor") for spec in PLAYABLE[system[effect]].values()), (row, moment, "it may not turn by itself either")
    assert {("Demonic_All_Aura", "While"), ("Demonic_All_Aura", "Cursed"), ("Demonic_Greataxe_Support", "HeldOn"), ("War_All_Aura", "While")} <= set(marked)


def worked_out(expression: str, number: int, rand=lambda most: most / 2.0):
    """What an expression of a particle's number gives, for the few functions the burnt ring uses. A place on the floor is one complex number."""
    names = {"cos": math.cos, "sin": math.sin, "fmod": math.fmod, "floor": math.floor, "rand": rand, "float3": lambda x, y, z: complex(x, y)}
    return eval(expression.replace("(float)Particles.UniqueID", f"{number}.0"), {"__builtins__": {}}, names)  # noqa: S307 -- our own expressions


def stands(spec: dict, number: int) -> complex:
    return worked_out(spec["at"].split(" + float3(0.0, 0.0,")[0], number)


def the_glows(glows: tuple[float, int]) -> list[tuple]:
    """Each glow as the time it begins, the shortest time it lasts and its place. Those below nought burn as the aura begins."""
    rate, burning = glows
    lasts = BURNT_PLACES.shortest(rate, burning)
    return [((number + 1) / rate, (number + 1) / rate + lasts, worked_out(BURNT_PLACES.at_in_hlsl(EFFECTS.NUMBER, "0.0"), number)) for number in range(-burning, 60)]


RINGS = (("HELL_RING", ("Flames", "Under", "Smoke"), BURNT_PLACES.CONFLAGRATION, (4, 5)), ("PYRE", ("RimFlames", "RimUnder", "RimSmoke"), BURNT_PLACES.LIVING_PYRE, (6, 8)))


@pytest.mark.parametrize(("ring", "over", "glows", "places"), RINGS)
def test_a_burnt_ring_glows_in_a_few_places_and_every_flame_stands_on_one(ring, over, glows, places):
    """The coordinator's order of 2026-12-25: four or five stretches glow at a time (six to eight on Living Pyre), and flames and smoke stand there."""
    ring, begun = getattr(EFFECTS, ring), the_glows(glows)
    assert all(abs(at) == pytest.approx(379.0) for _, _, at in begun)
    for moment in (0.3, 1.0, 2.0, 5.0, 11.3, 20.0, 29.0):
        burning = [at for begins, ends, at in begun if begins <= moment < ends]
        assert places[0] <= len(burning) <= places[1], moment
        assert min(abs(one - other) for index, one in enumerate(burning) for other in burning[:index]) > 60.0, "two glow side by side"
    assert 3.0 <= BURNT_PLACES.shortest(*glows) <= BURNT_PLACES.shortest(*glows) + BURNT_PLACES.LONGER <= 5.0
    for name in over:
        spec = ring[name]
        for number in range(int(spec["rate"] * 30)):
            made, at = (number + 1.01) / spec["rate"], stands(spec, number)
            assert min(abs(at - there) for begins, ends, there in begun if begins <= made < ends) <= 30.0, (name, number)


@pytest.mark.parametrize(("ring", "over", "glows", "places"), RINGS)
def test_no_flame_of_a_burnt_ring_stands_alone(ring, over, glows, places):
    """Two to four at each place at a time, side by side and not over one another."""
    flames, burning = getattr(EFFECTS, ring)[over[0]], glows[1]
    together = [life * flames["rate"] / burning for life in flames["life"]]
    assert 2.0 <= together[0] and together[1] <= 4.0
    spots = [stands(flames, number) for number in (0, burning, 2 * burning)]
    assert all(abs(one - other) > 15.0 for index, one in enumerate(spots) for other in spots[:index])
    assert flames["tall"][1] > 2.0 * flames["tall"][0], "of unequal height"


def test_living_pyres_flames_are_the_larger_ones_and_the_strip_is_no_effect_of_either():
    pyre, ring = EFFECTS.PYRE, EFFECTS.HELL_RING
    assert pyre["RimFlames"]["tall"][1] > 1.7 * ring["Flames"]["tall"][1]
    assert not any("light" in spec for spec in ring.values())
    assert not any(spec.get("floor") for one in (pyre, ring) for spec in one.values()), "the strip is one flat model"


with mock.patch.dict(sys.modules, {"generate_effect_materials": MATERIALS, "generate_ground_looks": mock.MagicMock()}):
    RING = tables("generate_burnt_ring")
BURNT_RING_SHOWN = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmBurntRing.cpp").read_text(encoding="utf-8")


def test_the_game_tells_the_burnt_strip_the_glows_its_flames_count():
    told = {row: (float(rate), int(float(burning))) for row, rate, burning in re.findall(r'\{TEXT\("(\w+)"\), ([\d.]+)f, ([\d.]+)f\}', BURNT_RING_SHOWN)}
    assert told == {"Demonic_All_Aura": BURNT_PLACES.CONFLAGRATION, "Demonic_Fist_Ultimate": BURNT_PLACES.LIVING_PYRE}
    assert f"ClosingSeconds = {RING.CLOSING}f;" in BURNT_RING_SHOWN, "how long it takes to end"


def test_the_burnt_strips_material_finds_the_place_and_the_glow_the_flames_stand_on():
    """The material asks from a place which glow began there last; the effects ask from a glow where it lies. Both have to mean the same one."""
    back = pow(BURNT_PLACES.NEXT, -1, BURNT_PLACES.PLACES)
    assert f"fmod(Youngest - Place * {back}.0 + 1600.0, {BURNT_PLACES.PLACES}.0)" in RING.LOOK
    for youngest in range(-1, 200):
        for place in range(BURNT_PLACES.PLACES):
            number = youngest - math.fmod(youngest - place * back + 1600.0, BURNT_PLACES.PLACES)
            assert youngest - BURNT_PLACES.PLACES < number <= youngest
            assert worked_out(f"float3({BURNT_PLACES.place_in_hlsl(EFFECTS.NUMBER)}, 0.0, 0.0)", int(number)) == place


def float3s(text: str) -> list[list[str]]:
    """The three parts of every `float3(...)` in a line of the effects' own language."""
    found = []
    for at in [k + len("float3(") for k in range(len(text)) if text.startswith("float3(", k)]:
        parts, deep, begun = [], 0, at
        for k in range(at, len(text)):
            if text[k] == ")" and deep == 0:
                parts.append(text[begun:k].strip())
                break
            deep += {"(": 1, ")": -1}.get(text[k], 0)
            if text[k] == "," and deep == 0:
                parts.append(text[begun:k].strip())
                begun = k + 1
        found.append(parts)
    return found


def points_somewhere(spec: dict) -> bool:
    """Whether an emitter states a place or a way that is not the same all round its middle: anything but a ring round it and a height."""
    ring = float3s(EFFECTS.OUT)[0]
    return any(one != ring and (one[0] not in ("0", "0.0") or one[1] not in ("0", "0.0"))
               for key in ("at", "speed") for one in float3s(spec.get(key) or ""))


def test_every_emitter_of_the_spear_that_states_a_place_or_a_way_turns_with_its_effect():
    """The readers of 2026-12-30: a thrust's streak lay along the world's X however its user stood, and so did five puffs and a shield's line of dust.

    Without `follows` an emitter's places and speeds are the world's. That is the same for a ring round the middle and for a height, and for nothing else.
    """
    stands = [f"{name}.{emitter}" for name, emitters in WAR_SPEAR.SYSTEMS.items() for emitter, spec in emitters.items()
              if points_somewhere(spec) and not spec.get("follows")]
    assert not stands, f"these state a place or a way and do not turn with their effect: {stands}"
    # CONTROL: the check sees one that points somewhere, and lets a ring and a height be.
    assert points_somewhere({"at": "float3(46.0, 10.0, 0.0) + float3(0.0, 0.0, 8.0)"}) and points_somewhere({"speed": "float3(rand(90.0), 0.0, 4.0)"})
    assert not points_somewhere({"at": f"{EFFECTS.OUT} * (10.0 + rand(50.0)) + float3(0.0, 0.0, 30.0 - User.Floor)", "speed": f"{EFFECTS.OUT} * 30.0"})
    # AND NOT EVERY ONE FOLLOWS: what is round its middle is left in the world, where a body that turns does not turn it.
    assert any(not spec.get("follows") for emitters in WAR_SPEAR.SYSTEMS.values() for spec in emitters.values())


def test_the_game_plays_only_systems_the_script_builds():
    built = {f"{EFFECTS.FOLDER}/{name}" for name in PLAYABLE}
    assert set(re.findall(r'TEXT\("(/Game/Effects/Systems/Skills/\w+)\.', PLAYED)) <= built


@pytest.mark.parametrize("claims", (False, True))
def test_one_editor_makes_four_effects_or_one_large_one_and_says_how_many_are_left(monkeypatch, tmp_path, claims):
    """Ten are missing and the sixth has seven emitters: it is made alone, and only the last start says nothing.

    With claims, two more are missing that other editors have taken: they are neither made nor counted, and what is made
    here is taken first.
    """
    systems = {f"NS_{number}": dict.fromkeys(range(7 if number == 5 else 6)) for number in range(12)}
    there = {"NS_10", "NS_11"}
    said, swept = [], []
    if claims:
        systems.update({"NS_12": {}, "NS_13": {}})
        (tmp_path / "NS_12").touch()
        (tmp_path / "NS_13").touch()
        monkeypatch.setattr(EFFECTS, "CLAIMS", str(tmp_path))

    class Made:
        def __init__(self, name):
            assert (tmp_path / name).exists() == claims
            self.name = name

        def emitter(self, *_):
            pass

        def at(self, *_):
            return {}

        def save(self):
            there.add(self.name)

    monkeypatch.setattr(EFFECTS, "SYSTEMS", systems)
    monkeypatch.setattr(EFFECTS, "System", Made)
    # THE MARKS OF WHAT IS MADE HERE stay out of the repository.
    marks, real = tmp_path / "made.json", EFFECTS.effect_settings
    monkeypatch.setattr(EFFECTS, "effect_settings", types.SimpleNamespace(
        mark=real.mark, is_older=lambda name, emitters: real.is_older(name, emitters, marks), record=lambda made: real.record(made, marks)))
    monkeypatch.setattr(EFFECTS, "tool", lambda *_, **__: None)
    monkeypatch.setattr(EFFECTS, "unreal", types.SimpleNamespace(
        log=said.append, log_error=said.append, SystemLibrary=types.SimpleNamespace(execute_console_command=lambda _, said: swept.append(said)),
        EditorAssetLibrary=types.SimpleNamespace(does_asset_exist=lambda path: path.rsplit("/", 1)[1] in there)))
    counts, more = [], []
    for _ in range(4):
        before = len(there)
        said.clear()
        EFFECTS.build()
        counts.append(len(there) - before)
        more.append([line.removeprefix(EFFECTS.GOES_ON) for line in said if line.startswith(EFFECTS.GOES_ON)])
    assert counts == [4, 4, 1, 1] and more == [["6"], ["2"], ["1"], []]
    assert swept == ["obj gc"] * 10
    assert set(real.recorded(marks)) == {f"NS_{number}" for number in range(10)}

    # A FILE THAT WAS MADE FROM OTHER SETTINGS is not taken for current: nothing is made, and it is named.
    systems["NS_3"] = {"Another": None}
    if claims:
        (tmp_path / "NS_3").unlink()
    with pytest.raises(SystemExit):
        EFFECTS.build()
    assert "NS_3." in said[-1] and len(there) == 12


def test_the_reapers_glow_is_the_one_the_game_puts_on_and_is_never_left_out():
    """Issue #3502. One hit of the Reaper kills, so its light has to be seen first, and further than its scythe reaches."""
    wraith = (ROOT / "game/Source/Cataclysm/Character/CataclysmWraithCharacter.cpp").read_text(encoding="utf-8")
    assert f"{REAPER.FOLDER}/{REAPER.SYSTEM}.{REAPER.SYSTEM}" in wraith
    assert f"{MATERIALS.MATERIALS}/{REAPER.MATERIAL}.{REAPER.MATERIAL}" in wraith
    assert REAPER.EFFECT_TYPE.endswith("FXT_MustBeSeen")
    assert REAPER.GLOW["Pool"]["wide"][0] / 2 >= 450 and set(REAPER.POOL_NUMBERS) <= set(MATERIALS.SCALARS)


# ==========================================================================
# The Demonic Greatsword's second turn, 2026-12-30: what the first film showed wrong
# ==========================================================================

GREATSWORD_ARCS = {"NS_Slant_Demonic": ("ItemBases.csv", "Weapon_Greatsword", "BasicShapeParams", "SlantReachCm", "ESize::Radius"),
                   "NS_Reap_Demonic": ("WeaponSkills.csv", "Demonic_Greatsword_Heavy", "ShapeParams", "ReapLengthCm", "ESize::Length")}


def shape_of(file: str, row: str, column: str) -> dict[str, float]:
    with (ROOT / "game" / "Data" / file).open(encoding="utf-8", newline="") as rows:
        cell = next(one[column] for one in csv.DictReader(rows) if one["Name"] == row)
    return {name.strip(): float(value) for name, value in (part.split("=") for part in cell.split(";")) if name.strip() in ("Radius", "Angle")}


@pytest.mark.parametrize("system", sorted(GREATSWORD_ARCS))
def test_an_arc_of_the_greatsword_is_one_surface_at_the_attacks_reach_over_its_angle(system):
    """Rows of strokes were rows of white drops, and the basic attack's arc was smaller than the attack (the film of 2026-12-30)."""
    file, row, column, constant, sized_by = GREATSWORD_ARCS[system]
    shape = shape_of(file, row, column)
    reach_cm = shape["Radius"] * 100.0
    arcs = {name: spec for name, spec in EFFECTS.SYSTEMS[system].items() if "plane" in spec}
    assert set(arcs) == {"Fire"}, "one sprite is the whole cut: a second one laid over it was a filled band"
    assert not any(spec.get("material") == "MI_FX_Slash" for spec in EFFECTS.SYSTEMS[system].values()), "a stroke is a comet with a head of its own"
    spec = arcs["Fire"]
    numbers = CUT_FIRE.CUTS[spec["material"]]
    assert spec["burst"] == 1 and spec["follows"] and "tilt" not in spec and "spin" not in spec, "one sprite in the plane of the cut, which does not turn"
    assert spec["wide"] == spec["tall"] == (2.0 * reach_cm / CUT_FIRE.EDGE_AT,) * 2, "its outer edge lies at the reach"
    assert CUT_FIRE.degrees(spec["material"]) == pytest.approx(shape["Angle"], abs=0.01), "over the attack's angle"
    # THE MATERIAL GOES BY THE PARTICLE'S AGE, and the blade passes in about a tenth of a second.
    assert spec["alpha"] == "1.0 - {age}" and spec["life"][0] == spec["life"][1]
    assert 0.08 <= spec["life"][0] * numbers["SWEEP"] <= 0.12
    assert spec["colour"].startswith(f"{EFFECTS.FIRE} * ") and not re.search(r"\) \+ [0-9]", spec["colour"]), "no white is added"
    table = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmSkillVisualsDemonic.cpp").read_text(encoding="utf-8")
    assert f"constexpr float {constant} = {reach_cm:.1f}f;" in table
    assert re.search(rf'EMoment::Way, Demonic{system[3:-8]}, {sized_by}, {constant}, ', table), "sized by what the outer edge is made for"


@pytest.mark.parametrize("name", sorted(CUT_FIRE.CUTS))
def test_a_cut_is_pointed_at_both_ends_swept_with_the_blade_and_dies_from_its_beginning(name):
    """The second version was "a smooth pale yellow banana with a cut-off end" (the film of 2026-12-30)."""
    numbers = CUT_FIRE.CUTS[name]
    swept = numbers["SWEEP"]
    # BOTH ENDS RUN OUT TO A POINT OVER AT LEAST A FIFTH OF THE LENGTH, and it is as wide as it says between them.
    assert numbers["POINT"] >= 0.2
    widths = [CUT_FIRE.band(name, step / 100.0, swept) for step in range(101)]
    assert widths[0] == widths[100] == 0.0 and max(widths) == pytest.approx(numbers["WIDTH"])
    assert all(a < b for a, b in zip(widths[:20], widths[1:21], strict=True)) and all(a > b for a, b in zip(widths[80:100], widths[81:], strict=True))
    # WITH THE BLADE: halfway through the sweep nothing lies ahead of it.
    assert CUT_FIRE.band(name, 0.2, swept / 2.0) > 0.0 and CUT_FIRE.band(name, 0.7, swept / 2.0) == 0.0
    # IT DIES FROM ITS BEGINNING, and nothing is left at its end.
    halfway = swept + (1.0 - swept) / 2.0
    assert CUT_FIRE.band(name, 0.1, halfway) == 0.0 and CUT_FIRE.band(name, 0.8, halfway) > 0.0
    assert all(CUT_FIRE.band(name, step / 20.0, 1.0) == 0.0 for step in range(21))
    # WHITE-HOT ONLY AS A THIN LINE, a tenth of the width at most.
    assert numbers["LINE"] <= 0.1
    # `band` IS THE WORDS' OWN ARITHMETIC.
    for line in ("float Ends = smoothstep(0.0, POINT, Far) * smoothstep(0.0, POINT, 1.0 - Far);", "float Front = smoothstep(0.0, 0.14, Swept * 1.14 - Far);",
                 "float Back = smoothstep(0.0, 0.3, Far + 0.3 - Dies * 1.3);", "float Band = WIDTH * Ends * Front * Back;"):
        assert line in CUT_FIRE.SHAPE and line in CUT_FIRE.words(name), line
    assert all(f"const float {key} = {float(value)};" in CUT_FIRE.words(name) for key, value in numbers.items())
    assert "for name in cut_fire.CUTS" in (ROOT / "tools/generate_body_materials.py").read_text(encoding="utf-8"), "and the script builds each kind"


def test_every_streak_and_every_tear_of_a_cut_runs_along_its_path():
    """Backswing's third version read "as a torn orange flag: ... holes with hard edges, and flaps that point INWARD" (the film of 2026-12-30)."""
    wide, thin = CUT_FIRE.CUTS["M_FX_CutWide"], CUT_FIRE.CUTS["M_FX_CutThin"]
    assert wide["WIDTH"] >= 0.45, "Backswing's fire lay 3 m away from the sword: at 450 cm it ends at 2.25 m"
    assert thin["WIDTH"] <= 0.15 and thin["GAP"] >= 0.6, "thin, fine streaks, and never a filled band"
    for name, numbers in CUT_FIRE.CUTS.items():
        # THE NOISE IS MANY TIMES LONGER ALONG THE CUT THAN ACROSS IT, and nothing leans inward.
        assert numbers["ACROSS"] >= 5.0 * numbers["ALONG"], name
        assert not {"LEAN", "STREAKS"} & set(numbers) and "* LEAN" not in CUT_FIRE.words(name), name
    words = CUT_FIRE.words("M_FX_CutWide")
    # ITS INNER SIDE DISSOLVES INTO THIN STREAKS: fewer of them are left the farther in, each with soft sides, and none of it is cut out by a
    # threshold on the heat, which is what made the holes.
    for line in ("float2 At = float2(Far * ALONG + Own * 7.31 - Now * SPEED, Deep * ACROSS + Own * 3.17);",
                 "float Gone = THIN * In * In * (1.0 + 1.5 * Old) - 0.3;",
                 "float Left = smoothstep(Gone, Gone + 0.34, Streak) * (1.0 - smoothstep(0.82, 1.0, Deep));"):
        assert line in words, line
    assert wide["THIN"] >= 1.0 and "Warm" not in CUT_FIRE.BODIES["M_FX_CutWide"]


def test_a_wide_cut_goes_from_a_white_line_through_yellow_and_red_into_black_smoke_and_its_beginning_is_older():
    """ "one flat bright orange": the white edge has to carry it, so the body is clearly darker than the third version's four fifths of the colour."""
    wide, body = CUT_FIRE.CUTS["M_FX_CutWide"], CUT_FIRE.BODIES["M_FX_CutWide"]
    # ACROSS THE WIDTH, from the leading edge inward: white to 6%, yellow-orange to a quarter, deep orange-red to half, then dark red into smoke.
    assert wide["LINE"] <= 0.06 and 0.2 <= wide["YELLOW"] <= 0.3 and 0.45 <= wide["RED"] <= 0.55 and wide["SMOKE"] >= wide["RED"] + 0.2
    for line in ("float3 Fire = lerp(Colour.r * float3(1.0, 0.32, 0.03) * 0.6, Colour * float3(1.0, 0.6, 0.4) * 0.3, smoothstep(YELLOW - 0.08, YELLOW + 0.05, Cool));",
                 "Fire = lerp(Fire, Colour * float3(0.5, 0.16, 0.1) * 0.2, smoothstep(RED - 0.1, RED + 0.08, Cool));",
                 "Fire = lerp(Fire, SOOTY, smoothstep(SMOKE - 0.12, SMOKE + 0.2, Cool));", "Fire *= 0.45 + 0.95 * Streak;"):
        assert line in body, line
    brightest = 0.45 + 0.95
    yellow = re.search(r"Colour\.r \* float3\(([^)]*)\) \* ([0-9.]+)", body)
    red, green, blue = (float(part) for part in yellow.group(1).split(","))
    assert 0.25 * red <= green <= 0.45 * red and blue <= 0.1 * red, "yellow-orange, not yellow and not white"
    assert float(yellow.group(2)) * brightest <= 0.9
    deeper = [max(float(part) for part in parts.split(",")) * float(times) * brightest
              for parts, times in re.findall(r"Colour \* float3\(([^)]*)\) \* ([0-9.]+)", body)]
    assert len(deeper) == 2 and deeper[0] <= 0.45 and deeper[1] <= 0.15, "orange-red at about half of what the third version showed, then dark red"
    sooty = [float(part) for part in re.search(r"const float3 SOOTY = float3\(([^)]*)\);", body).group(1).split(",")]
    assert max(sooty) <= 0.02 and wide["SOOT"] >= 0.6, "black smoke that darkens the floor behind the fire"
    # ALONG THE ARC THE START IS OLDER: darker, more dissolved and with less of the white line than where the blade is now.
    assert wide["OLDER"] >= 0.5
    for line in ("float Old = saturate((min(Swept, 1.0) - Far) * OLDER + Dies * 0.75);",
                 "float Cool = In + SHIFT * (0.5 - Streak) * (0.4 + In) + 0.35 * Old;",
                 "float Hottest = (1.0 - smoothstep(LINE * 0.55, LINE, Deep)) * (1.0 - 0.7 * Old) * (1.0 - Dies) * (1.0 - Dies);"):
        assert line in body, line


def test_a_cuts_fire_is_pale_only_in_its_line_and_never_pink():
    """Demonic's red made pale is pink: its green and blue are then as large as each other. The hot colour has twice the green."""
    fire, add = (1.0, 0.194618, 0.027321), re.search(r"float3\(([^)]*)\)", EFFECTS.ARC_HOT).group(1)
    hot = tuple(share * float(re.search(r"\* ([0-9.]+) \+", EFFECTS.ARC_HOT).group(1)) + float(more) for share, more in zip(fire, add.split(","), strict=True))
    assert hot[1] > 4.0 * hot[2] and hot[1] > 0.45 * hot[0], "yellow"
    # IN A CUT the particle's colour is only made darker or deeper; the one pale colour is the line's, and it is laid in by `Hottest` alone.
    for name, words in CUT_FIRE.BODIES.items():
        body = [tuple(float(part) for part in found.split(",")) for found in re.findall(r"Colour \* float3\(([^)]*)\)", words)]
        assert len(body) == 2 and all(max(parts) <= 1.0 and parts[0] > parts[1] >= parts[2] for parts in body), f"{name}: darker and deeper, never paler"
        assert words.count("float3(1.0, 0.82, 0.55) * HOT, Hottest)") == 1 and words.count(" * HOT") == 1, name
    assert "(0.25 + 0.55 * Warm)" in CUT_FIRE.BODIES["M_FX_CutThin"], "the thin cut at its warmest: four fifths of the colour"


def test_what_is_on_the_held_blade_goes_with_it():
    """A small flame and a white star stayed in the air where the blade had been held (the film of 2026-12-30)."""
    for system in ("NS_Heft_Demonic", "NS_Burden_Demonic"):
        left = [name for name, spec in EFFECTS.SYSTEMS[system].items() if not spec.get("follows")]
        assert not left, f"{system}: {left} would stay where the blade was"


@pytest.mark.parametrize("system", ["NS_Topple_Demonic", "NS_ToppleRound_Demonic"])
def test_the_whole_weights_wall_runs_out_to_nine_metres_and_nothing_of_it_is_made_later(system):
    """The fan of 2026-12-30 died at 5 m, and the wall before it had one picture without any fire, between the front and its breaking edge."""
    emitters = EFFECTS.SYSTEMS[system]
    assert not {"Tongues", "Streaks", "Breaks"} & set(emitters)
    for name in ("Front", "Heat", "Left"):
        spec = emitters[name]
        assert "after" not in spec and spec["follows"] and spec["drag"] == EFFECTS.WALL_SLOWS, f"{name}: thrown at once and slowed"
        assert spec["speed"].endswith(f"* {EFFECTS.WALL_SLOWS}"), f"{name}: thrown as hard as it is slowed, so it ends where it says"
        assert spec["life"][0] < spec["life"][1] and spec["wide"][0] < spec["wide"][1] and spec["tall"][0] < spec["tall"][1], f"{name}: no two alike"
    for name in ("Front", "Heat"):
        assert "900.0" in emitters[name]["speed"], f"{name}: to the blow's 9 m"
        assert emitters[name]["life"][0] >= 0.4, f"{name}: it stands at the edge and does not die on the way"
    assert emitters["Front"]["tall"][1] >= 360 and emitters["Front"]["wide"][0] >= 170, "as high and as wide as the wall of 2026-12-24"
    # THE FALLING LINE is soft lights that add up, and no row of heads. IT GOES OUT AS A LINE AND UNEVENLY: lights that shrank to their middles,
    # all alike and all at once, were equal dashes "like a painted road line" (the film of 2026-12-30).
    fall = emitters["Fall"]
    assert fall["material"] == "MI_FX_GlowEven" and MATERIALS.INSTANCES["MI_FX_GlowEven"][2]["Softness"] >= 5.0, "each fades as a whole"
    assert MATERIALS.INSTANCES["MI_FX_GlowEven"][:2] == MATERIALS.INSTANCES["MI_FX_Glow"][:2]
    assert fall["life"][1] >= 2.0 * fall["life"][0] and fall["tall"][1] >= 1.5 * fall["tall"][0], "no two as long, none lasts as long as the next"
    assert fall["alpha"].endswith("* (1.0 - {age})") and "/ 0.25" not in fall["alpha"], "each by its own life, not all within one time"


def test_the_columns_foot_is_uneven_tongues_and_its_dust_is_warm():
    """Twenty-two equal flames that began on one circle were a closed bright ring; neutral grey dust was pale blue beside the fire."""
    wave = EFFECTS.SYSTEMS["NS_Pillar_Demonic"]["Wave"]
    assert wave["burst"] <= 14 and "frac(" in wave["at"] and "frac(" in wave["speed"] and "Particles.Age <" in wave["alpha"]
    for system, name in (("NS_Pillar_Demonic", "Dust"), ("NS_Topple_Demonic", "Dust"), ("NS_Shatter_Demonic", "Puff")):
        assert EFFECTS.SYSTEMS[system][name]["colour"].startswith(EFFECTS.WARM_DUST), f"{system} {name}"
    low, high = (tuple(float(part) for part in found.split(",")) for found in re.findall(r"float3\(([^)]*)\)", EFFECTS.WARM_DUST))
    assert low[0] > low[1] > low[2] and high[0] > 1.3 * high[1] > 1.3 * high[2], "more red than green than blue"


def test_nothing_lies_over_buried_fires_cracks_while_they_are_dark():
    simmer, smoulder = EFFECTS.SYSTEMS["NS_Simmer_Demonic"], EFFECTS.SYSTEMS["NS_Smoulder_Demonic"]
    assert not any(spec.get("material") == "MI_FX_Smoke" for spec in simmer.values()), "a haze in the dark colour was a red-brown smear"
    for name in ("Licks", "Glints"):
        assert smoulder[name]["alpha"].startswith(f"saturate({EFFECTS.FULL} * 1.4 - 0.25)"), f"{name}: none until the cracks are a quarter hot"
    header = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmGroundLook.h").read_text(encoding="utf-8")
    assert "static constexpr float DimmestGlow = 0.2f;" in header


def test_unbrokens_pieces_are_dark_stone_none_of_them_glows_and_its_light_is_weak():
    shatter, rooted = EFFECTS.SYSTEMS["NS_Shatter_Demonic"], EFFECTS.SYSTEMS["NS_Rooted_Demonic"]
    for name in ("Pieces", "Chips"):
        assert shatter[name]["colour"] == EFFECTS.CRUST_STONE, f"{name}: as dark as the plates"
    brightest = max(float(part) for part in re.findall(r"float3\(([^)]*)\)", EFFECTS.CRUST_STONE)[1].split(","))
    assert brightest < 0.08, "the stone drawn as a sprite came out pale grey at 0.19"
    # WHAT FLIES AND GLOWS AT ITS EDGE ARE THE PLATES THEMSELVES (`ACataclysmSkillModel`). A glowing sprite on a piece was "whole yellow on one
    # side" and read "as scraps of paper" (the film of 2026-12-30), so every piece of stone here is dark and smaller than a plate.
    assert "Broken" not in shatter
    stones = [spec for spec in shatter.values() if spec.get("material") == "MI_FX_Chunk"]
    assert len(stones) == 2 and all(spec["colour"] == EFFECTS.CRUST_STONE and spec["tall"][1] <= 18 for spec in stones)
    assert rooted["Light"]["colour"] == f"{EFFECTS.FIRE} * (0.5 + 1.5 * {EFFECTS.FULL})", "half of what lay on the floor as a red patch"

