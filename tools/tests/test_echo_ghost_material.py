"""An Echo of the Past is drawn ghostly and partly see-through, issue #3041.

The owner ruled on 2026-12-02 that echoes are "drawn at a ghostly, partly see-through opacity".
`tools/generate_ghost_material.py` builds the material inside the editor, and
`ACataclysmEnemyCharacter::WearTheGhostLook` puts it on every slot of an echo's meshes. The two name the same asset
and the same two parameters in two languages, and nothing but these checks holds them together: a parameter name
that differs leaves every echo at the material's default, which looks right and is not what the game set.

The `Cataclysm.DungeonModifierEffects.` automation tests check what the game draws; these check the agreement and
the generator's settings, which no automation test reads.
"""
from __future__ import annotations

import ast
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[2]
GENERATOR = ROOT / "tools" / "generate_ghost_material.py"
SOURCE = ROOT / "game" / "Source" / "Cataclysm"
ENEMY_H = SOURCE / "Character" / "CataclysmEnemyCharacter.h"
ENEMY_CPP = SOURCE / "Character" / "CataclysmEnemyCharacter.cpp"
GAME_MODE = SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp"


def generator_constants() -> dict[str, object]:
    """The generator's module-level constants, read without importing it: it imports `unreal`."""
    tree = ast.parse(GENERATOR.read_text(encoding="utf-8"))
    found: dict[str, object] = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                found[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return found


def srgb_to_linear(channel: int) -> float:
    c = channel / 255.0
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def text(path: pathlib.Path) -> str:
    return path.read_bytes().decode("utf-8").replace("\r\n", "\n")


def test_the_game_loads_the_asset_the_generator_builds() -> None:
    constants = generator_constants()
    asset = f"{constants['PACKAGE_PATH']}/{constants['ASSET_NAME']}"
    expected = f'GhostMaterialPath = TEXT("{asset}.{constants["ASSET_NAME"]}");'
    assert expected in text(ENEMY_CPP), f"the game does not load {asset}, the asset the generator builds"


def test_the_two_parameter_names_agree() -> None:
    constants = generator_constants()
    cpp = text(ENEMY_CPP)
    assert f'GhostTintParameter(TEXT("{constants["TINT_PARAMETER_NAME"]}"));' in cpp, "the tint parameter's name differs"
    assert f'GhostOpacityParameter(TEXT("{constants["OPACITY_PARAMETER_NAME"]}"));' in cpp, (
        "the opacity parameter's name differs")


def test_the_opacity_and_tint_the_game_sets_are_the_materials_defaults() -> None:
    constants = generator_constants()
    opacity = re.search(r"static constexpr float GhostOpacity = ([0-9.]+)f;", text(ENEMY_H))
    assert opacity, "GhostOpacity is not declared as a constant"
    assert float(opacity.group(1)) == constants["DEFAULT_OPACITY"]
    assert 0.0 < float(opacity.group(1)) < 1.0, "an echo must be partly see-through, below full opacity"

    tint = re.search(r"GhostTint\(([0-9.]+)f, ([0-9.]+)f, ([0-9.]+)f, 1\.0f\);", text(ENEMY_CPP))
    assert tint, "GhostTint is not written out as linear constants"
    for written, channel in zip(tint.groups(), constants["DEFAULT_TINT_SRGB"], strict=True):
        assert abs(float(written) - srgb_to_linear(channel)) < 0.0001, (
            f"the game's tint {tint.groups()} is not the generator's sRGB {constants['DEFAULT_TINT_SRGB']} in linear")


def test_the_material_is_unlit_translucent_and_used_with_skeletal_meshes() -> None:
    generator = text(GENERATOR)
    assert 'set_and_check(material, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)' in generator
    assert 'set_and_check(material, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)' in generator
    # WITHOUT IT A PACKAGED GAME DRAWS AN ECHO'S BODY WITH THE ENGINE'S DEFAULT MATERIAL.
    assert 'set_and_check(material, "used_with_skeletal_mesh", True)' in generator
    assert "unreal.MaterialProperty.MP_OPACITY" in generator and "unreal.MaterialProperty.MP_EMISSIVE_COLOR" in generator


def test_an_echo_is_given_the_look_when_it_is_raised() -> None:
    mode = text(GAME_MODE)
    start = mode.index("void ACataclysmDungeonGameMode::RaiseTheEchoes(")
    end = mode.index("\nvoid ACataclysmDungeonGameMode::", start + 1)
    raise_them = mode[start:end]
    # AT THE START OF A LINE, so a call commented out does not pass.
    assert re.search(r"^\s*Echo->WearTheGhostLook\(\);", raise_them, re.M), "RaiseTheEchoes no longer draws an echo ghostly"
    assert raise_them.index("Echo->bIsAnEchoOfThePast = true;") < raise_them.index("Echo->WearTheGhostLook();")


def test_every_mesh_slot_gets_its_own_instance() -> None:
    cpp = text(ENEMY_CPP)
    start = cpp.index("int32 ACataclysmEnemyCharacter::WearTheGhostLook()")
    body = cpp[start:cpp.index("\n}\n", start)]
    assert "GetComponents<UMeshComponent>(Meshes);" in body, "only one mesh is drawn ghostly, not every one it carries"
    assert "for (int32 Slot = 0; Slot < Body->GetNumMaterials(); ++Slot)" in body
    assert "UMaterialInstanceDynamic::Create(Ghost, this)" in body, "a slot does not get its own instance"
    assert "Body->SetMaterial(Slot, Instance);" in body
