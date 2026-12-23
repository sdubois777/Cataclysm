"""The scripts that make Death's signs, read and not run: they need the editor. How the signs look is judged in pictures."""
from __future__ import annotations

import importlib.util
import pathlib
import re
import sys
from unittest import mock

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

SCRIPT = (ROOT / "tools" / "generate_death_signs.py").read_text(encoding="utf-8")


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
    signs = re.findall(r'"(\w+)": \("SM_Death_(\w+)", ([A-Z]+), (\w+), (True|False)\)', SCRIPT)
    assert [(name, model) for name, model, *_ in signs] == [("Bones", "bones"), ("Linen", "linen")]
    for _, _, moves, skin, _ in signs:
        begins = SCRIPT.index(f'{moves} = AGE + """')
        assert "min(floor(Piece.y), 2)" in SCRIPT[begins:SCRIPT.index("return To - P;", begins)]
        assert f"{skin} = DRY" in SCRIPT
    # CLOTH IS SEEN FROM BOTH SIDES AND TORN BY ITS PICTURE; bone is not.
    assert [both for *_, both in signs] == ["False", "True"] and SCRIPT.count("Of.b > 0.5") == 1


def test_the_linen_hangs_to_the_worlds_floor_and_not_to_the_arms():
    hang = SCRIPT[SCRIPT.index('HANG = AGE'):SCRIPT.index("#: WHAT BOTH SKINS")]
    assert "Up = -normalize(Fall)" in hang and "Up * To.z" in hang and "Up * Bent.z" in hang
    assert re.search(r'"Fall": turned\(g, .*LinearColor\(0\.0, 0\.0, -1\.0, 0\.0\)\), False\)', SCRIPT)


def test_the_rime_and_the_rot_read_every_number_they_are_given():
    text = SCRIPT[SCRIPT.index('BODY = """'):]
    shader, numbers = text[:text.index('"""\nBODY_SCALARS')], text[text.index("BODY_SCALARS"):text.index("#: The model it is put on")]
    names = re.findall(r'"(\w+)": ', numbers)
    assert len(names) == 10 and [name for name in names if not re.search(rf"\b{name}\b", shader)] == []
    # A BODY NOBODY SLOWED AND NOBODY WOUNDED shows neither.
    assert '"RimeTo": 0.0' in numbers and '"RotCm": 0.0' in numbers and "Reach > 0.001 ?" in shader and shader.count("RotCm > 0.1 ?") == 2


@pytest.mark.parametrize("spec", EMITTERS)
def test_an_emitter_states_what_the_shared_script_needs(spec):
    assert ("burst" in spec) != ("rate" in spec)
    assert spec.get("material") in {*MATERIALS.INSTANCES, *DEATH.INSTANCES} if "light" not in spec else "material" not in spec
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
    assert lasts == {"NS_Death_Poison", "NS_Death_Blood"}
    assert not set(DEATH.SYSTEMS) & set(EFFECTS.SYSTEMS)


def test_the_game_and_the_script_agree_on_names_and_times():
    folder = ROOT / "game/Source/Cataclysm/AbilitySystem"
    header, code, shots = ((folder / name).read_text(encoding="utf-8")
                           for name in ("CataclysmDeathSign.h", "CataclysmDeathSign.cpp", "CataclysmDeathSignShots.cpp"))
    signs = re.findall(r'"(\w+)": \("SM_Death_', SCRIPT)
    assert re.findall(r"Meshes/SM_Death_(\w+)\.", code) == re.findall(r"Materials/M_Death_(\w+)\.M_Death_\w+\"\)\},", code) == signs
    # WHAT THE GAME SETS ON A BODY the material has.
    told = set(re.findall(r'const FName (\w+)\(TEXT\("\1"\)\);', code))
    assert told - {"Wound"} == set(re.findall(r'"(\w+)": ', SCRIPT[SCRIPT.index("BODY_SCALARS = "):SCRIPT.index("#: The model it is put on")])) - {"Lift"}
    seconds = dict(re.findall(r"constexpr float (\w+)Seconds = ([\d.]+)f;", header))
    assert f"(Now - RimeFrom) / {seconds['RimeClimbs']})" in SCRIPT
    assert f"(Now - RimeEnds) / {seconds['RimeGoes']})" in SCRIPT
    assert f"(Now - RotEnds) / {seconds['RotGoes'].rstrip('0').rstrip('.')})" in SCRIPT
    # EVERY SYSTEM IS IN A PICTURE, and none that is not made.
    assert set(re.findall(r'TEXT\("(/Game/[\w/]+)\.NS_', shots)) == {f"{EFFECTS.FOLDER}/{name}" for name in DEATH.SYSTEMS}
