"""The Warlord's stone is drawn in a packaged game: a project material marked for skeletal meshes.

The owner played the packaged game on 2026-12-12. While the Warlord was stone (Reforged, 4.4 s twice) the cook log
said BasicShapeMaterial was "missing usage flag SkeletalMesh! Default Material will be used in game", so his body was
drawn with the engine's default material. The coordinator ruled the same day (branch fix/warlord-play-1) that the
stone gets a project material with that mark. `tools/generate_stone_material.py` builds it inside the editor and
`ACataclysmWarlordCharacter::WearTheStone` paints it; the two name the same asset and the same parameter in two
languages, and these checks hold them together. `Cataclysm.Warlord.HisStoneIsAProjectMaterialMarkedForSkeletal
MeshesSoAPackagedGameDrawsIt` checks the built asset carries the mark.
"""
from __future__ import annotations

import ast
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[2]
GENERATOR = ROOT / "tools" / "generate_stone_material.py"
BOSS_H = ROOT / "game" / "Source" / "Cataclysm" / "Character" / "CataclysmWarlordCharacter.h"
BOSS_CPP = ROOT / "game" / "Source" / "Cataclysm" / "Character" / "CataclysmWarlordCharacter.cpp"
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
    expected = f'StoneMaterialPath = TEXT("{asset}.{constants["ASSET_NAME"]}");'
    assert expected in text(BOSS_CPP), f"the Warlord does not load {asset}, the asset the generator builds"


def test_the_stone_is_not_the_engines_unmarked_basic_material() -> None:
    cpp = text(BOSS_CPP)
    constructor = cpp[cpp.index("ACataclysmWarlordCharacter::ACataclysmWarlordCharacter("):]
    constructor = constructor[:constructor.index("\n}\n")]
    # AT THE START OF A LINE, so a comment naming it does not count.
    assert not re.search(r"^\s*TEXT\(\"/Engine/BasicShapes/BasicShapeMaterial", constructor, re.M), (
        "the stone is the engine's BasicShapeMaterial again, which a packaged game draws as its default material")
    assert re.search(r"^\s*static ConstructorHelpers::FObjectFinder<UMaterialInterface> Stone\(StoneMaterialPath\);",
                     constructor, re.M), "the constructor no longer loads the stone from StoneMaterialPath"


def test_the_parameter_and_the_grey_agree() -> None:
    constants = generator_constants()
    assert f'SetVectorParameterValue(TEXT("{constants["COLOUR_PARAMETER_NAME"]}")' in text(BOSS_CPP), (
        "the colour parameter the game sets is not the one the material has")
    hex_colour = re.search(r'StoneColourHex = TEXT\("([0-9A-F]{6})"\);', text(BOSS_CPP))
    assert hex_colour, "StoneColourHex is not written out"
    channels = tuple(int(hex_colour.group(1)[i:i + 2], 16) for i in (0, 2, 4))
    assert channels == constants["DEFAULT_COLOUR_SRGB"], "the material's default grey is not the game's"


def test_the_material_is_lit_opaque_and_marked_for_skeletal_meshes() -> None:
    generator = text(GENERATOR)
    assert 'set_and_check(material, "shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)' in generator
    assert 'set_and_check(material, "blend_mode", unreal.BlendMode.BLEND_OPAQUE)' in generator
    # WITHOUT IT A PACKAGED GAME DRAWS HIS BODY WITH THE ENGINE'S DEFAULT MATERIAL.
    assert re.search(r'^\s*set_and_check\(material, "used_with_skeletal_mesh", True\)', generator, re.M)
    assert "unreal.MaterialProperty.MP_BASE_COLOR" in generator


def test_its_folder_is_cooked() -> None:
    folder = str(generator_constants()["PACKAGE_PATH"])
    cooked = re.findall(r'^\+DirectoriesToAlwaysCook=\(Path="([^"]+)"\)', text(DEFAULT_GAME_INI), flags=re.M)
    assert any(folder == each or folder.startswith(each + "/") for each in cooked), f"{folder} is not cooked"


def test_the_header_names_the_path_for_tests() -> None:
    assert "static const TCHAR* StoneMaterialPath;" in text(BOSS_H)
