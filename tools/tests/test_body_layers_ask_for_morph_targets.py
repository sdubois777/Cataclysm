"""A material that can lie on the player's figure, or stand in its place, asks for morph targets as well.

The player's own body, head, hair and clothes are moved by morph targets. On such a mesh the engine draws its
grey default material in a packaged game for every material that was not made for skeletal meshes AND for morph
targets (`SkeletalMeshSceneProxy.cpp`, 1836 to 1862); the editor adds a missing usage by itself, so only the
packaged game shows it. The scripts below make the layers of Death, War and the Void, the ghost, and the embers
and the heat of a body. Each place in them that asks for skeletal meshes has to ask for morph targets too, and
`tools/set_body_layer_usage.py`, which gives the files that exist already the same two usages, has to name every
material that these scripts make so.
"""

from __future__ import annotations

import ast
import pathlib

TOOLS = pathlib.Path(__file__).resolve().parents[1]
SCRIPTS = ("generate_death_signs.py", "generate_death_bare.py", "generate_death_body.py",
           "generate_void_forms.py", "generate_void_dagger.py", "generate_war_signs.py", "generate_ghost_material.py",
           "generate_reaper_glow.py", "generate_body_materials.py")
SKELETAL, MORPHS = "used_with_skeletal_mesh", "used_with_morph_targets"
#: Each function of those scripts that asks for skeletal meshes, and the materials it makes.
MAKES = {
    "generate_death_signs.py::on_a_body": ("/Game/Effects/Materials/M_Death_Body", "/Game/Effects/Materials/M_Death_Shroud"),
    "generate_death_signs.py::soul": ("/Game/Effects/Materials/M_Death_Soul",),
    "generate_death_bare.py::surface": ("/Game/Effects/Materials/M_Death_Bare",),
    "generate_death_body.py::parent": ("/Game/Models/DeathServants/M_Death_Body",),
    "generate_void_forms.py::coat": ("/Game/Effects/Materials/M_Void_Slime",),
    "generate_void_dagger.py::coat": ("/Game/Effects/Materials/M_Void_Swells", "/Game/Effects/Materials/M_Void_Outline",
                                      "/Game/Effects/Materials/M_Void_FarEdge",
                                      "/Game/Effects/Materials/M_Void_WetAll"),
    "generate_void_forms.py::test_floor": ("/Game/Effects/Materials/M_FX_TestFloor",),
    "generate_war_signs.py::layer": ("/Game/Effects/Materials/M_War_Stripe",
                                     "/Game/Effects/Materials/M_War_Dents"),
    "generate_ghost_material.py::build": ("/Game/Effects/M_EchoGhost",),
    "generate_reaper_glow.py::material": ("/Game/Effects/Materials/M_FX_ReaperGlow",),
    "generate_body_materials.py::material": ("/Game/Effects/Materials/M_FX_BodyEmbers",
                                             "/Game/Effects/Materials/M_FX_BodyHeat"),
}


def makers(script: str) -> dict:
    """Every function of a script that asks for skeletal meshes: its name, and its own text."""
    text = (TOOLS / script).read_text(encoding="utf-8")
    return {f"{script}::{one.name}": ast.get_source_segment(text, one)
            for one in ast.walk(ast.parse(text))
            if isinstance(one, ast.FunctionDef) and SKELETAL in ast.get_source_segment(text, one)}


def test_every_material_made_for_a_body_asks_for_morph_targets_too():
    found = {name: text for script in SCRIPTS for name, text in makers(script).items()}
    # A NEW PLACE THAT ASKS FOR SKELETAL MESHES is written into `MAKES` with what it makes.
    assert set(found) == set(MAKES)
    without = sorted(f"{name} makes {', '.join(MAKES[name])}"
                     for name, text in found.items() if MORPHS not in text)
    assert not without, "These ask for skeletal meshes and not for morph targets:\n" + "\n".join(without)
    # THE FILES THAT EXIST ALREADY get both usages from one list, and it names the same materials.
    text = (TOOLS / "set_body_layer_usage.py").read_text(encoding="utf-8")
    listed = next(ast.literal_eval(one.value) for one in ast.parse(text).body
                  if isinstance(one, ast.Assign) and one.targets[0].id == "LAID_ON_BODIES")
    assert sorted(listed) == sorted(path for paths in MAKES.values() for path in paths)
    assert f'USAGES = ("{SKELETAL}", "{MORPHS}")' in text
