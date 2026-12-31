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
EFFECTS = tables("generate_skill_effects")
CUT_FIRE = EFFECTS.cut_fire
BURNT_PLACES = EFFECTS.burnt_places
with mock.patch.dict(sys.modules, {"generate_effect_materials": MATERIALS, "generate_skill_effects": EFFECTS}):
    REAPER = tables("generate_reaper_glow")
    VOID = tables("generate_void_effects")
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
#: What the Demonic, the Void's and War's scripts build, whose emitters are judged here. Death's own are in `test_death_signs.py`.
SYSTEMS = {**EFFECTS.SYSTEMS, **VOID.SYSTEMS, **WAR.SYSTEMS, **WAR_HEAVY.SYSTEMS, **WAR_CLOSE.SYSTEMS, **WAR_CUNNING.SYSTEMS, **WAR_GREATSWORD.SYSTEMS, **WAR_SPEAR.SYSTEMS}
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
    # THE SPEAR'S DUST is a material of its own that its own script builds, as the haze and the billow are.
    built = {*MATERIALS.INSTANCES, *VOID.INSTANCES, *WAR.INSTANCES, *CUT_FIRE.CUTS, "M_FX_Haze", "MI_FX_Billow", REAPER.POOL_MATERIAL, WAR_SPEAR.DUSTY}
    assert spec.get("material") in built if "light" not in spec else "material" not in spec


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
    assert len(PLAYABLE) == sum(len(one.SYSTEMS) for one in (EFFECTS, VOID, WAR, WAR_HEAVY, WAR_CLOSE, WAR_CUNNING, WAR_GREATSWORD, WAR_SPEAR, DEATH)), "two scripts would build the same file"
    lasts = {name for name, emitters in SYSTEMS.items() if any("rate" in spec for spec in emitters.values())}
    assert lasts == {"NS_Body_Glow", "NS_Image_Demonic", "NS_Wound_Demonic", "NS_Ground_Demonic", "NS_Flight_Demonic", "NS_Blaze_Demonic",
                     "NS_Lava_Demonic", "NS_Blazing_Demonic", "NS_Trail_Demonic", "NS_AshCloud_Demonic", "NS_Device_Holds", "NS_Void_Holds",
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
            # WAR'S SWORD: the arc and what it met; a thrust, its wound and the drops after it; a sword that flies, sticks and makes the foot drag.
            ("NS_War_Cut", "NS_War_Nick"), ("NS_War_Thrust", "NS_War_Torn", "NS_War_Drops"), ("NS_War_Flies", "NS_War_Nick", "NS_War_Drags"),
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
        # A BASIC ATTACK'S SHOT is as thick as its weapon says and stands in no row here.
        # NOR IS WHAT BREAKS OUT ROUND ONE MACHINE as it comes (`BreaksTheFloorCm`, at most what the effect is made at), or under a shield that claps up.
        a_machines = moment == "Rises" or (moment == "Ground" and "TerrainSize" not in said)
        metres = base[size] / 100.0 if no_skill or a_machines or row.endswith("_Basic") or moment in ("Rupture", "Round", "HalfRound", "AllRound", "LeftBehind", "Stands") else float(said["TerrainSize" if moment == "Ground" else "TrapBlastRadius" if moment == "AtTheDevice" and "Radius" not in said else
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

