"""The scripts that make Death's signs, read and not run: they need the editor. How the signs look is judged in pictures."""
from __future__ import annotations

import importlib.util
import pathlib
import re
import sys
from unittest import mock

import numpy as np
import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import death_ground_pictures as PITS  # noqa: E402, N812

SCRIPT = (ROOT / "tools" / "generate_death_signs.py").read_text(encoding="utf-8")
#: Where Death's effects are given to its skills.
LOOKS = ("CataclysmDeathLookParts.h", "CataclysmDeathLookParts.cpp",
         *sorted(path.name for path in (ROOT / "game/Source/Cataclysm/AbilitySystem").glob("CataclysmSkillVisualsDeath*.cpp")))


def tables(name: str, **known):
    """The script, loaded with nothing behind `unreal`: only what it states is read, and nothing is built."""
    spec = importlib.util.spec_from_file_location(name, ROOT / "tools" / f"{name}.py")
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    with mock.patch.dict(sys.modules, {"unreal": mock.MagicMock(), **known}):
        spec.loader.exec_module(module)
    return module


MATERIALS = tables("generate_effect_materials")
EFFECTS = tables("generate_skill_effects")
DEATH = tables("generate_death_effects", generate_effect_materials=MATERIALS, generate_skill_effects=EFFECTS)
EMITTERS = [pytest.param(spec, id=f"{system} {name}") for system, emitters in DEATH.SYSTEMS.items() for name, spec in emitters.items()]


def test_every_sign_moves_the_pieces_of_a_model_and_has_a_skin():
    signs = re.findall(r'"(\w+)": \("SM_Death_(\w+)", ([A-Z_]+), (\w+), (True|False)\)', SCRIPT)
    assert [(name, model) for name, model, *_ in signs] == [
        ("Bones", "bones"), ("Linen", "linen"), ("Cloth", "burial_cloth"), ("Knife", "wraith_knife"), ("Hour", "burial_cloth"), ("Arm", "bony_arm"),
        ("String", "bone_necklace"), ("Grass", "grass_1"), ("Chain", "chain"), ("Coffin", "coffin_whole"), ("Bell", "husk_bell"), ("Earth", "burial_cloth"),
        ("Banner", "linen"), ("Soul_Flies", "face"), ("Toll", "bell"), ("Stone", "gravestone_1"), ("Slab", "slab"), ("Slab_Broken", "slab_broken"), ("Ridge", "ridge"),
        ("Shade", "face"), ("Dead_Arm", "dead_arm"), ("Dead_Hand", "dead_arm_shut"), ("Wraith", "wraith"), ("Icicles", "icicles"), ("Skull", "skull_half"),
        ("Stalks", "hemlock_fist"), ("Print", "handprint"), ("Vial", "vial"), ("Lash", "lash"), ("Grasp", "grip_hand"), ("Collar", "collar"), ("Tow", "chain"),
        ("Noose", "rope"), ("Great_Hook", "hook"), ("Splinter", "splinter_3"), ("Wing", "burial_cloth"), ("Rag", "burial_cloth"), ("Spill", "burial_cloth"),
        ("Reach", "reach"), ("Reaper", "reaper"), ("Nail", "nail"), ("Candle", "candle_1"), ("Frost", "burial_cloth"), ("Steed", "horse"), ("Crow", "crow"),
        ("Shard", "splinter_6")]
    for name, _, moves, skin, both in signs:
        begins = SCRIPT.index(f'{moves} = ')
        text = SCRIPT[begins:SCRIPT.index("- P;", begins)]
        # EVERY ONE SAYS where its corners go, which way they face, and what its skin has to know.
        # AN ICICLE'S OWN TIME is not the row's: each freezes after the one before it.
        assert "return " in text and "Bent = " in text and f"Told = float4(See, {'Came' if name == 'Icicles' else 't'}, " in text, name
        if name in ("Bones", "Linen"):
            assert "min(floor(Piece.y), 2)" in text
        # CLOTH IS SEEN FROM BOTH SIDES; bone and iron are not. A shadow is dressed with nothing.
        assert (both == "True") == (name in ("Linen", "Cloth", "Hour", "Grass", "Earth", "Banner", "Soul_Flies", "Shade", "Wraith", "Wing", "Rag", "Spill", "Frost"))
        # A SHADOW, EARTH, DUST, ROT AND JUICE have no picture of their own on the cloth's flat sheet.
        assert f"{skin} = " + ('"""' if name in ("Hour", "Earth", "Wing", "Rag", "Spill", "Frost") else "PALE_BONE_SKIN" if skin in ("PUSHED_SKIN", "SHARD_SKIN") else "DRY") in SCRIPT
    assert SCRIPT.count("Of.b > 0.5") == 6, "linen, burial cloth, the wraith, grass and the linen behind a soul and a shade are cut out by their picture"


def test_no_text_of_the_script_is_written_over_by_a_later_one_of_its_name():
    """2026-12-24: two texts were called REACH, the arms' movement and the rime's height. The arm got the rime's, and its material did not compile."""
    names = re.findall(r"^([A-Z][A-Z_0-9]*)(?:, [A-Z_0-9]+)* = ", SCRIPT, flags=re.MULTILINE)
    assert len(names) > 40
    assert not {name for name in names if names.count(name) > 1}


def test_the_icicles_are_rooted_in_the_blade_and_hang_to_the_floor():
    """2026-12-24: they stood ten centimetres beside the blade, one drawn point thick, and nobody saw them."""
    signs = tables("generate_death_signs", generate_effect_materials=MATERIALS, generate_ground_looks=mock.MagicMock())
    assert len(signs.ICE_AT) == 12 and f"float2 Hang[{len(signs.ICE_AT)}]" in signs.ICICLES
    # IN THE TABLE'S ORDER the first six are spread over the whole blade, and the others stand between them.
    first, later = sorted(at for at, _ in signs.ICE_AT[:6]), [at for at, _ in signs.ICE_AT[6:]]
    assert first[0] < 15 and first[-1] > 85 and all(min(abs(at - one) for one in first) > 6 for at in later)
    assert signs.ICE_LONG == (12.0, 25.0) and 3 <= 2 * signs.ICE_HALF <= 5
    assert "Way = normalize(Fall)" in signs.ICICLES, "the floor is asked for in every pose"
    assert "float3 To = float3(Mine.x * Shape.x / 100, 0, 0) +" in signs.ICICLES, "a root lies on the row's own line"


def test_the_models_of_later_sets_wear_their_own_pictures_and_their_pieces_are_counted_the_right_way():
    signs = tables("generate_death_signs", generate_effect_materials=MATERIALS, generate_ground_looks=mock.MagicMock())
    brought = tables("import_death_models", generate_effect_materials=MATERIALS, generate_ground_looks=mock.MagicMock(), generate_death_signs=signs)
    # EVERY MODEL THAT IS BROUGHT IN is one sign's or stands beside one, and just those signs wear the new pictures.
    whose = {model: name for name, (model, *_) in signs.SIGNS.items()} | {model: name for model, name in signs.OTHERS.values()}
    # THE HORSE OF BONES wears the pictures of the first things.
    assert {whose[f"SM_Death_{name}"] for name in brought.NAMES} == {*signs.WEARS, "Steed"}
    assert {model for model, name in whose.items() if name in signs.WEARS or name == "Steed"} == {f"SM_Death_{name}" for name in brought.NAMES}
    assert set(brought.SETS) == set(signs.WEARS.values()) == set(signs.THIRD) - {signs.PICTURES}
    # THE THIRD PICTURE'S ORDER is changed in the one line that reads it, which every skin of theirs has.
    for name in signs.WEARS:
        assert signs.SIGNS[name][2].count("float3 Of = Mask.SampleGrad(MaskSampler, UV, Ux, Uy).rgb") == 1, name
    assert SCRIPT.count('.replace("float3 Of = Mask.SampleGrad(MaskSampler, UV, Ux, Uy).rgb", "float3 Of = Mask.SampleGrad(MaskSampler, UV, Ux, Uy).grb")') == 1
    # A PIECE'S NUMBER AS THE IMPORTER LEAVES IT, 1 minus what the file has, and as the material then reads it.
    assert signs.UPRIGHT.strip() == "Piece.y = 1 - Piece.y;"
    # ACROSS THE SLAB the file counts from its side at -Y, which the importer lays at +Y.
    assert "(0.5 - frac(Piece.y) / 0.95) * 65.6" in signs.SIGNS["Slab_Broken"][1]


def test_a_clocks_hand_cuts_when_it_stops_and_a_cloths_hem_reaches_as_far_as_it_cuts():
    assert "t - Shape.z);" in SCRIPT and "float Long = Shape.x" in SCRIPT
    # AT THE EDGE OF THE SQUARE, a quarter by the corner: 0.75 + 0.25 * 0.83 = 0.96 of the reach, and the folds on the floor add the rest.
    assert "Reach * lerp(max(abs(q.x), abs(q.y)), Far * 0.83, 0.25)" in SCRIPT


def test_the_arm_and_the_weapon_in_its_fist_turn_together_and_strike_when_the_game_says():
    # EACH SAYS WHICH KIND IT IS IN ITS OWN WAY, and the game tells it so.
    kinds = dict(re.findall(r'^(\w+) = AGE \+ "float Kind = ([^;"]+);" \+ HEWS', SCRIPT, re.MULTILINE))
    assert kinds == {"ARM": "Shape.z", "COPY": "Seed >= 1 ? 1 : 0"} and SCRIPT.count("+ HEWS") == 2
    game = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmDeathSign.cpp").read_text(encoding="utf-8")
    assert "KindStabs = 1.0f" in game and "KindHolds = 2.0f" in game and "(Arm.Bend == KindStabs ? 1.0f : 0.0f)" in game
    header = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmDeathSign.h").read_text(encoding="utf-8")
    struck = float(re.search(r"ArmStruckAfterSeconds = ([\d.]+)f;", header)[1])
    begins, takes = map(float, re.search(r"Hew = pow\(saturate\(\(t - ([\d.]+)\) / ([\d.]+)\), 2\)", SCRIPT).groups())
    assert begins + takes == pytest.approx(struck)
    assert f"max(t - {struck}, 0)" in SCRIPT


def test_a_soul_and_a_pale_edge_go_in_the_time_the_game_waits():
    header = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmDeathSign.h").read_text(encoding="utf-8")
    seconds = dict(re.findall(r"constexpr float (\w+)Seconds = ([\d.]+)f;", header))
    assert f"(Now - ClosesAt) / {seconds['SoulGoes']})" in SCRIPT and f"(Now - ClosesAt) / {seconds['EdgeGoes']})" in SCRIPT
    code = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmDeathSign.cpp").read_text(encoding="utf-8")
    for table, more in (("SOUL_SCALARS", {"Away"}), ("EDGE_SCALARS", {"Middle", "Across"})):
        for name in {*re.findall(r'"(\w+)": ', re.search(table + r" = \{(.*?)\}", SCRIPT)[1]), *more}:
            assert re.search(rf'TEXT\("{name}"\)|ACataclysmModelLook::{name}', code), f"the game never tells the material {name}"


def test_the_linen_hangs_to_the_worlds_floor_and_not_to_the_arms():
    hang = SCRIPT[SCRIPT.index('HANG = AGE'):SCRIPT.index("#: WHAT BOTH SKINS")]
    assert "Up = -normalize(Fall)" in hang and "Up * To.z" in hang and "Up * Bent.z" in hang
    assert re.search(r'"Fall": turned\(g, .*LinearColor\(0\.0, 0\.0, -1\.0, 0\.0\)\), False\)', SCRIPT)


def test_the_rime_and_the_rot_read_every_number_they_are_given():
    text = SCRIPT[SCRIPT.index('REACH = """'):]
    shader, numbers = text[:text.index('"""\nBODY_SCALARS')], text[text.index("BODY_SCALARS"):text.index("#: The model it is put on")]
    names = re.findall(r'"(\w+)": ', numbers)
    assert len(names) == 10 and [name for name in names if not re.search(rf"\b{name}\b", shader)] == []
    # A BODY NOBODY SLOWED AND NOBODY WOUNDED shows neither.
    assert '"RimeTo": 0.0' in numbers and '"RotCm": 0.0' in numbers and "Reach > 0.001 ?" in shader and shader.count("RotCm > 0.1 ?") == 2


@pytest.mark.parametrize("spec", EMITTERS)
def test_an_emitter_states_what_the_shared_script_needs(spec):
    assert ("burst" in spec) != ("rate" in spec)
    # Death's dust and chip are instances of `M_FX_Lit`, which `tools/generate_lit_effect_materials.py` builds (`test_effect_sheets.py`).
    assert spec.get("material") in {*MATERIALS.INSTANCES, *DEATH.INSTANCES, DEATH.DUSTY, DEATH.CHIP, DEATH.FLYING_BONE, "MI_FX_Dust", "MI_FX_Smoke", "MI_FX_Chunk", "MI_Death_Drag"} if "light" not in spec else "material" not in spec
    assert "{age}" in spec["alpha"] and ("{age}" in spec["grow"] or "light" in spec)
    assert not [text for text in spec.values() if isinstance(text, str) and re.search(r"rand\(\d+\)", text)], "`rand(25)` is not `rand(25.0)`"
    assert not ("floor" in spec and "User.Floor" in spec["at"]), "placed on the floor twice"


def test_our_instances_name_pictures_and_numbers_that_exist():
    for shape, noise, numbers in DEATH.INSTANCES.values():
        assert shape in MATERIALS.PICTURES and MATERIALS.PICTURES[noise], "a noise has to repeat at its edges"
        assert set(numbers) <= set(MATERIALS.SCALARS)


def test_death_has_no_fire_and_no_flash():
    """`docs/Skill_Looks.md`: "No fire, no slime, no sparks, and no red, because red is for warnings." """
    used = {spec["material"] for param in EMITTERS for spec in param.values if "material" in spec}
    assert not used & {"MI_FX_Flame", "MI_FX_FlameDeep", "MI_FX_Glow", "MI_FX_Ember", "MI_FX_Ring", "MI_FX_Slash", "MI_FX_Scorch"}


def test_what_stays_and_what_ends_by_itself():
    lasts = {name for name, emitters in DEATH.SYSTEMS.items() if any("rate" in spec for spec in emitters.values())}
    assert lasts == {"NS_Death_Poison", "NS_Death_Blood", "NS_Death_Grave", "NS_Death_Grave_Beside", "NS_Death_Wake", "NS_Death_Mouth",
                     "NS_Death_Pall", "NS_Death_Device_Holds", "NS_Death_Mist", "NS_Death_Sheds", "NS_Death_Splinter", "NS_Death_Gnaws", "NS_Death_Wisp",
                     "NS_Death_Flakes", "NS_Death_Flare", "NS_Death_Sung_Bone", "NS_Death_Cold_Strip", "NS_Death_Dust_Ball", "NS_Death_Marrow",
                     "NS_Death_Wraith", "NS_Death_Mouth_Edge", "NS_Death_Line", "NS_Death_Whirls", "NS_Death_Follows", "NS_Death_Lance_Dust", "NS_Death_Runs_Off", "NS_Death_Bolt_Tail"}
    assert not set(DEATH.SYSTEMS) & set(EFFECTS.SYSTEMS)


def test_the_game_and_the_script_agree_on_names_and_times():
    folder = ROOT / "game/Source/Cataclysm/AbilitySystem"
    header, code, shots = ((folder / name).read_text(encoding="utf-8")
                           for name in ("CataclysmDeathSign.h", "CataclysmDeathSign.cpp", "CataclysmDeathSignShots.cpp"))
    # A SIGN NAMES ITS MATERIAL'S CODE after its model; another model of a sign names that sign.
    signs = re.findall(r'"(\w+)": \("SM_Death_\w+", [A-Z]', SCRIPT)
    files, others = (code[code.index(f"{table}[] = "):].split("};")[0] for table in ("FFiles Files", "FOther Others"))
    assert re.findall(r"Meshes/SM_Death_(\w+)\.", files) == re.findall(r"Materials/M_Death_(\w+)\.", files) == signs
    # EVERY OTHER MODEL OF A SIGN stands under that sign, on both sides.
    built = re.findall(r'"(\w+)": \("SM_Death_\w+", "(\w+)"\)', SCRIPT)
    assert [(model, sign) for sign, model in re.findall(r"ECataclysmDeathSign::(\w+), TEXT\(\"/Game/Effects/Meshes/SM_Death_(\w+)\.", others)] == built and len(built) == 26
    for name in re.findall(r"Materials/M_Death_(\w+)\.M_Death_\w+\"\);", code):
        assert f'"M_Death_{name}"' in SCRIPT or f'unlit("{name}"' in SCRIPT or f'material("{name}"' in SCRIPT, name
    # WHAT THE GAME SETS ON A BODY the material has.
    told = set(re.findall(r'const FName (\w+)\(TEXT\("\1"\)\);', code))
    assert told - {"Wound"} == set(re.findall(r'"(\w+)": ', SCRIPT[SCRIPT.index("BODY_SCALARS = "):SCRIPT.index("#: The model it is put on")])) - {"Lift"}
    seconds = dict(re.findall(r"constexpr float (\w+)Seconds = ([\d.]+)f;", header))
    assert f"(Now - RimeFrom) / {seconds['RimeClimbs']})" in SCRIPT
    assert f"(Now - RimeEnds) / {seconds['RimeGoes']})" in SCRIPT
    assert f"(Now - RotEnds) / {seconds['RotGoes'].rstrip('0').rstrip('.')})" in SCRIPT
    # EVERY SYSTEM IS IN A PICTURE OR BELONGS TO A SKILL, and none that is not made.
    rows = "".join((folder / name).read_text(encoding="utf-8") for name in (*LOOKS, "CataclysmDeathGround.cpp"))
    assert set(re.findall(r'TEXT\("(/Game/[\w/]+)\.NS_', shots + rows)) == {f"{EFFECTS.FOLDER}/{name}" for name in DEATH.SYSTEMS}


def test_a_row_says_the_size_its_effect_is_made_at():
    """What a skill strikes is drawn as wide as it strikes only when both say the same number."""
    rows = "".join((ROOT / "game/Source/Cataclysm/AbilitySystem" / name).read_text(encoding="utf-8") for name in LOOKS)
    systems = dict(re.findall(r'TCHAR\* (\w+) = TEXT\("[\w/]+/(\w+)\.', rows))
    sizes = {name: float(value) for name, value in re.findall(r"constexpr float (\w+Cm) = ([\d.]+)f;", rows)}
    drawn = re.findall(r'\{TEXT\("\w+"\), [\w:]+, (\w+), ESize::Radius, (\w+), ', rows)
    assert len(drawn) >= 15
    for effect, size in drawn:
        made, farthest = sizes[size], 0.0
        for spec in DEATH.SYSTEMS[systems[effect]].values():
            # HOW FAR OUT A PARTICLE MAY STAND as it is made, when it is made on a ring.
            for out, more in re.findall(r"^float3\(cos\(6\.2832 \* .*?\) \* \(([\d.]+) \+ rand\(([\d.]+)\)\)", spec.get("at", "")):
                farthest = max(farthest, float(out) + float(more))
        assert farthest <= made * 1.02, (systems[effect], farthest, made)


def test_the_axe_mows_the_grass_as_fast_as_its_edge_is_drawn():
    header = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmDeathGraves.h").read_text(encoding="utf-8")
    assert float(re.search(r"MowsInSeconds = ([\d.]+)f;", header)[1]) == DEATH.MOWN_RUN
    # ITS ANGLE IS THE SKILL'S OWN: half of 160 degrees.
    skills = (ROOT / "game/Data/WeaponSkills.csv").read_text(encoding="utf-8")
    angle = float(re.search(r"^Death_Greataxe_Heavy,.*?Angle=(\d+)", skills, re.MULTILINE)[1])
    assert abs(DEATH.MOWN_HALF - np.radians(angle) / 2) < 0.001
    # THE GAME TELLS THE GRASS WHEN: a parameter that only the grass has.
    code = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmDeathGraves.cpp").read_text(encoding="utf-8")
    assert 'Mown(TEXT("Mown"))' in code and 'TOLD = {"Grass": {"Mown": ' in SCRIPT and "Mown.x" in SCRIPT and "Mown.y" in SCRIPT


def test_open_graves_pit_reaches_its_rim_and_is_as_deep_as_the_game_draws_it():
    """The only one of Death's grounds with depth so far. WHAT LOOKS FALLEN IN is what is struck, to within a seventh of its radius."""
    a, b, radius, deep = PITS.everything()["OpenGrave"]
    x, y = PITS.grid(a.shape[0])
    far = np.hypot(x, y)
    assert a[far < 0.80, 0].min() > 0.25 and a[far > 1.08, 0].max() < 0.02
    assert a[..., 1].max() == 0, "nothing of Death's glows"
    edge = np.concatenate([a[0], a[-1], a[:, 0], a[:, -1]])
    assert edge[:, 3].max() == 0 and edge[:, 0].max() == 0 and b.shape == a.shape
    rows = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmDeathGround.cpp").read_text(encoding="utf-8")
    assert re.findall(r'"Death_Greataxe_Movement"\), OpenGrave, ([\d.]+)f, 0,', rows) == [f"{deep:.1f}"] and radius == 500.0
    script = (ROOT / "tools/generate_death_grounds.py").read_text(encoding="utf-8")
    assert set(re.findall(r"MI_Death_Ground_(\w+)\.", rows)) == set(PITS.everything()) == set(re.findall(r'"(\w+)": \{"Spread"', script))


def test_grave_returns_grave_is_as_long_as_a_body_and_as_deep_as_the_game_draws_it():
    a, _, radius, deep = PITS.everything()["OneGrave"]
    x, y = PITS.grid(a.shape[0])
    hollow = a[..., 0] > 0.25
    # LONGER THAN IT IS WIDE, along the way it faces, and inside its own square.
    assert np.abs(x[hollow]).max() > 1.8 * np.abs(y[hollow]).max() and np.abs(x[hollow]).max() < 1.0
    rows = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmDeathGround.cpp").read_text(encoding="utf-8")
    assert re.findall(r'"Death_Wand_Movement"\), OneGrave, ([\d.]+)f, 0,', rows) == [f"{deep:.1f}"]
    code = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmDeathStones.cpp").read_text(encoding="utf-8")
    assert float(re.search(r"GraveHalfCm = ([\d.]+)f;", code)[1]) == radius


def test_broken_earth_lies_over_the_rim_of_every_pit():
    """The kind of ground that is the rim alone is drawn from an edge `Rim` inside its outline: there the pictures have to begin to fall."""
    earth = SCRIPT.split('EARTH_SKIN = """')[1].split('"""')[0]
    rim, long, across = (float(number) for number in re.search(r"abs\(In - ([\d.]+)\) / \(\(Long \? ([\d.]+) : ([\d.]+)\)", earth).groups())
    pits = PITS.everything()
    a = pits["OpenGrave"][0]
    x, y = PITS.grid(a.shape[0])
    begins = (a[..., 0] > 0.10) & (a[..., 0] < 0.25) & (np.hypot(x, y) > 0.75)
    assert np.abs(1 - np.hypot(x, y)[begins] - rim).max() < across, "a part of the round pit's edge is bare"
    a, _, radius, _ = pits["OneGrave"]
    x, y = PITS.grid(a.shape[0])
    code = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmDeathStones.cpp").read_text(encoding="utf-8")
    half_long, half_wide = (float(re.search(rf"Rim{name}Cm = ([\d.]+)f;", code)[1]) / 2 for name in ("Long", "Wide"))
    hollow = a[..., 0] > 0.10
    for place, half in ((x, half_long), (y, half_wide)):
        edge = np.abs(place[hollow]).max() * radius
        assert abs((half - edge) / half_wide - rim) < long, f"the long grave's edge at {edge:.0f} cm is not under earth that ends at {half:.0f} cm"


def test_the_slope_of_torn_earth_is_measured_for_every_dot():
    """THE EDGE OF A SMALL GRAVE HAD STEPS TWO DOTS WIDE (seen 2026-12-24): the graphics card measures a slope once for two by two dots."""
    earth = SCRIPT.split('EARTH_SKIN = """')[1].split('"""')[0]
    assert "DDX(High" not in earth and "DDY(High" not in earth
    assert "Highs[Step] = High;" in earth and "(Highs.y - Highs.x) * Ax + (Highs.z - Highs.x) * Bx" in earth
    # EACH KIND THAT THE GAME ASKS FOR is drawn: 0 a grave, 1 frozen, 2 a heap, 3 hoarfrost, 4 dead ground, 5 a rim alone.
    graves = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmDeathGraves.cpp").read_text(encoding="utf-8")
    asked = {float(re.search(rf"{name} = ([\d.]+)f;", graves)[1]) for name in ("IsAHeap", "HasALightInItsCracks", "IsTheRimAlone")}
    assert asked == {2.0, 4.0, 5.0} and "bool Alone = Kind > 4.5" in earth


def test_the_bell_tolls_through_the_blows_own_angle_as_fast_as_its_rust_falls():
    header = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmDeathStones.h").read_text(encoding="utf-8")
    code = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmDeathStones.cpp").read_text(encoding="utf-8")
    half, runs = re.search(r"const float Half = ([\d.]+), Runs = ([\d.]+);", SCRIPT).groups()
    assert float(runs) == DEATH.TOLL_RUN == float(re.search(r"TollsInSeconds = ([\d.]+)f;", header)[1])
    skills = (ROOT / "game/Data/WeaponSkills.csv").read_text(encoding="utf-8")
    angle = float(re.search(r"^Death_Greatsword_Heavy,.*?Angle=(\d+)", skills, re.MULTILINE)[1])
    assert float(half) == DEATH.TOLL_HALF and abs(DEATH.TOLL_HALF - np.radians(angle) / 2) < 0.001
    # THE GAME TELLS THE BELL WHEN, through a parameter that only the bell has.
    assert 'Tolls(TEXT("Tolls"))' in code and '"Toll": {"Tolls": ' in SCRIPT and "Tolls.x" in SCRIPT


def test_requiems_ridge_is_a_shut_ring_of_as_many_pieces_as_the_game_lays():
    code = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmDeathStones.h").read_text(encoding="utf-8")
    pieces = int(re.search(r"RidgePieces = (\d+);", code)[1])
    assert f"float Wide = 6.28318 * At / {pieces} / 240, " in SCRIPT and f"Around = (Seed + Is.y / 240 / {pieces}) * 6.28318;" in SCRIPT


def test_the_pall_reaches_as_far_as_its_aura_and_hangs_as_a_banner():
    header = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmDeathGraves.h").read_text(encoding="utf-8")
    reach = float(re.search(r"FloorReach = ([\d.]+)f;", header)[1])
    assert f'"Reach": {reach}' in SCRIPT
    # THE TWO WORDS THE BANNER CHANGES in the linen's own shader are there to be changed.
    hangs = SCRIPT.split('HANG = AGE + """')[1].split('"""')[0]
    assert hangs.count("Level = normalize(East)") == 1 and hangs.count("Shape.y * 1.25") == 1


def test_every_card_takes_its_pictures_while_its_sign_is_there(tmp_path):
    """The times and places of the cards are written a second time in C++; a card of a moment before its sign shows an empty floor."""
    sys.path.insert(0, str(ROOT / "tools"))
    import death_sign_cards as cards
    from PIL import Image

    shots = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmDeathSignShots.cpp").read_text(encoding="utf-8")
    begins = {name: float(at) for at, name in re.findall(r"\{([\d.]+)f, &(\w+)\}", shots)}
    shown_by = {"bones": "Bones", "rime": "Rime", "linen": "Linen", "rot": "Rot", "poison": "Poisoned", "blood": "Bleeding", "breath": "BreathToThePlayer",
                "grave": "GraveAndBurst", "burst": "GraveAndBurst", "soul half": "SoulsHalfOut", "soul": "SoulsFly", "chain": "Dragged", "rope": "Dragged",
                "cloth": "Cloths"}
    order = sorted(begins.values())
    for name, (comes, full, places) in cards.CARDS.items():
        start = begins[next(moment for sign, moment in shown_by.items() if name.startswith(sign))]
        ends = next((at for at in order if at > start), 24.6)
        assert start < comes < full < ends, name
        for place in places:
            bare = re.sub(r"_(pale|dark)$", "", place)
            assert f'"{place}"' in shots or f'"{bare}"' in shots or f'"{bare}_%s"' in shots, place

    # AND IT CUTS THEM: one picture for each second, all places in the middle.
    lines = []
    for comes, full, places in cards.CARDS.values():
        for at in (cards.BEFORE, comes, full):
            file = cards.file_at(tmp_path, "today", at)
            file.parent.mkdir(exist_ok=True)
            Image.new("RGB", (640, 480), "grey").save(file)
        lines += [f"MODEL LOOK AT: today {place} 300 200 340 280" for place in places]
    (tmp_path / "looks.log").write_text("\n".join(lines), encoding="utf-8")
    assert cards.main([str(tmp_path)]) == 0
    assert len(list((tmp_path / "cards/unnamed").glob("*.png"))) == len(cards.CARDS) == len(list((tmp_path / "cards/named").glob("*.png")))
