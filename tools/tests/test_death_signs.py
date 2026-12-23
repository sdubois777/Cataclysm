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
import death_sign_shapes as shapes  # noqa: E402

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


def whole(name):
    """The faces that have a size, their places rounded."""
    faces = [[tuple(round(one, 3) for one in at) for at, _, _ in face] for face in shapes.SHAPES[name]()]
    return [face for face in faces if len(set(face)) == 3]


def test_every_sign_has_a_shape_and_every_shape_a_sign():
    built = set(re.findall(r'"(\w+)": \([A-Z]+, \w+, (?:True|False), \w+\)', SCRIPT))
    assert built and set(shapes.SHAPES) == {f"SM_Death_{sign}" for sign in built}


@pytest.mark.parametrize(("name", "count"), [("SM_Death_Bones", shapes.BONES), ("SM_Death_Linen", shapes.STRIPS)])
def test_every_corner_says_which_bone_or_strip_it_belongs_to(name, count):
    faces = shapes.SHAPES[name]()
    assert all(len({int(on[0]) for _, on, _ in face}) == 1 for face in faces)
    assert {int(on[0]) for face in faces for _, on, _ in face} == set(range(count))
    assert f"min(floor(UV.x), {count - 1})" in SCRIPT and f"/ {shapes.WITHIN} - 0.5" in SCRIPT


def test_a_bone_is_closed_and_shows_its_outside():
    faces = whole("SM_Death_Bones")
    edges = [(face[i - 1], face[i]) for face in faces for i in range(3)]
    assert all((b, a) in set(edges) for a, b in set(edges)), "a bone has a hole"
    # SIX TIMES THE SPACE THE FACES ENCLOSE: above nought when their fronts are outside.
    space = sum(p[0] * (q[1] * r[2] - q[2] * r[1]) + p[1] * (q[2] * r[0] - q[0] * r[2]) + p[2] * (q[0] * r[1] - q[1] * r[0]) for p, q, r in faces)
    assert space > 0


def test_the_shapes_have_the_layout_a_blender_model_can_take_the_place_of():
    bones = [at for face in shapes.bones() for at, _, _ in face]
    assert -8 < min(x for x, _, _ in bones) < 0 and 95 < max(x for x, _, _ in bones) < 110
    linen = [at for face in shapes.linen() for at, _, _ in face]
    assert max(z for _, _, z in linen) == 0 and min(z for _, _, z in linen) == -100
    assert len(shapes.bones()) <= 1000 and len(shapes.linen()) <= 600


def test_the_linen_hangs_to_the_worlds_floor_and_not_to_the_arms():
    hang = SCRIPT[SCRIPT.index('HANG = AGE'):SCRIPT.index("#: WHAT BOTH SKINS")]
    assert "Up = -normalize(Fall)" in hang and "Up * To.z" in hang and "Up * Bent.z" in hang
    assert re.search(r'"Fall": turned\(g, .*LinearColor\(0\.0, 0\.0, -1\.0, 0\.0\)\), False\)', SCRIPT)


def test_the_rime_and_the_rot_read_every_number_they_are_given():
    text = SCRIPT[SCRIPT.index('BODY = """'):]
    shader, numbers = text[:text.index('"""\nBODY_SCALARS')], text[text.index("BODY_SCALARS"):text.index("#: What moves it")]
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
