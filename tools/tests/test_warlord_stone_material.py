"""The plain stone is drawn in a packaged game: a project material marked for skeletal meshes, which the Brute's rock wears.

The owner played the packaged game on 2026-12-12. While the Warlord was stone (Reforged, 4.4 s twice) the cook log
said BasicShapeMaterial was "missing usage flag SkeletalMesh! Default Material will be used in game", so his body was
drawn with the engine's default material. The coordinator ruled the same day (branch fix/warlord-play-1) that the
stone gets a project material with that mark. `tools/generate_stone_material.py` builds it inside the editor.

SINCE 2026-12-30 THE WARLORD WEARS DARK GRANITE OF HIS OWN (`test_warlord_granite.py`), and this plain stone is the
Brute's rock, the stone of the Void Nexus's room and of three film scenes. The generator and the Brute name the same
asset and the same parameter in two languages, and these checks hold them together.
"""
from __future__ import annotations

import ast
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[2]
GENERATOR = ROOT / "tools" / "generate_stone_material.py"
BRUTE_CPP = ROOT / "game" / "Source" / "Cataclysm" / "Character" / "CataclysmBruteCharacter.cpp"
FLOOR_CPP = ROOT / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmDungeonFloor.cpp"
DEFAULT_GAME_INI = ROOT / "game" / "Config" / "DefaultGame.ini"


def generator_constants() -> dict[str, object]:
    """The generator's module-level constants, read without importing it: it imports `unreal`."""
    found: dict[str, object] = {}
    for node in ast.parse(GENERATOR.read_text(encoding="utf-8")).body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                found[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return found


def text(path: pathlib.Path) -> str:
    return path.read_bytes().decode("utf-8").replace("\r\n", "\n")


def test_the_game_loads_the_asset_the_generator_builds() -> None:
    constants = generator_constants()
    asset = f"{constants['PACKAGE_PATH']}/{constants['ASSET_NAME']}"
    named = f'TEXT("{asset}.{constants["ASSET_NAME"]}")'
    assert f"RockMaterialPath = {named};" in text(BRUTE_CPP), f"the Brute's rock does not load {asset}, the asset the generator builds"
    assert named in text(FLOOR_CPP), f"the Void Nexus's room does not load {asset}"


def test_the_brute_paints_it_by_the_parameter_it_has() -> None:
    constants = generator_constants()
    assert f'SetVectorParameterValue(TEXT("{constants["COLOUR_PARAMETER_NAME"]}")' in text(BRUTE_CPP), (
        "the colour parameter the Brute sets is not the one the material has")


def test_the_material_is_lit_opaque_and_marked_for_skeletal_meshes() -> None:
    generator = text(GENERATOR)
    assert 'set_and_check(material, "shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)' in generator
    assert 'set_and_check(material, "blend_mode", unreal.BlendMode.BLEND_OPAQUE)' in generator
    # WITHOUT IT A PACKAGED GAME DRAWS A BODY WITH THE ENGINE'S DEFAULT MATERIAL.
    assert re.search(r'^\s*set_and_check\(material, "used_with_skeletal_mesh", True\)', generator, re.M)
    assert "unreal.MaterialProperty.MP_BASE_COLOR" in generator


def test_its_folder_is_cooked() -> None:
    folder = str(generator_constants()["PACKAGE_PATH"])
    cooked = re.findall(r'^\+DirectoriesToAlwaysCook=\(Path="([^"]+)"\)', text(DEFAULT_GAME_INI), flags=re.M)
    assert any(folder == each or folder.startswith(each + "/") for each in cooked), f"{folder} is not cooked"
