"""Ground that can hurt the player is drawn with the material the generator builds, 2026-12-12.

`tools/generate_hazard_ground_material.py` builds `/Game/Effects/M_HazardGround` inside the editor, and
`ACataclysmTelegraphMarker::PaintTheHazard` sets its parameters on every hazard in the game. The two name the same
asset and the same parameters in two languages, and nothing but these checks holds them together: a name that
differs leaves that value at the material's default on every hazard, which looks plausible and is not what the game
set. The `Cataclysm.Effects.` automation tests check what the game draws; these check the agreement, which no
automation test reads.
"""
from __future__ import annotations

import ast
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[2]
GENERATOR = ROOT / "tools" / "generate_hazard_ground_material.py"
SOURCE = ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem"
MARKER_H = SOURCE / "CataclysmTelegraphMarker.h"
MARKER_CPP = SOURCE / "CataclysmTelegraphMarker.cpp"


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


def text(path: pathlib.Path) -> str:
    return path.read_bytes().decode("utf-8").replace("\r\n", "\n")


def paint_the_hazard() -> str:
    """The body of `ACataclysmTelegraphMarker::PaintTheHazard`, which is where every parameter is set."""
    source = text(MARKER_CPP)
    start = source.index("bool ACataclysmTelegraphMarker::PaintTheHazard()")
    end = source.index("\n}\n", start)
    return source[start:end]


def test_the_game_loads_the_asset_the_generator_builds() -> None:
    constants = generator_constants()
    asset = f"{constants['PACKAGE_PATH']}/{constants['ASSET_NAME']}"
    expected = f'HazardMaterialPath = TEXT("{asset}.{constants["ASSET_NAME"]}");'
    assert expected in text(MARKER_CPP), f"the game does not load {asset}, the asset the generator builds"


def test_every_parameter_the_generator_names_is_set_by_the_game_and_no_other() -> None:
    constants = generator_constants()
    named = {value for key, value in constants.items() if key.endswith("_PARAMETER_NAME")}
    # THE PATTERN IS THE ONE THE GAME LEAVES ALONE: the material's own default is the texture, the same for every
    # type in this slice. A pattern per type is slice 2.
    named.discard(constants["PATTERN_PARAMETER_NAME"])
    body = paint_the_hazard()
    set_by_the_game = set(re.findall(r'Set(?:Scalar|Vector)ParameterValue\(TEXT\("([A-Za-z]+)"\)', body))
    assert set_by_the_game == named, (
        f"the game sets {sorted(set_by_the_game)} and the generator names {sorted(named)}; a name on one side only "
        "is a value left at the material's default on every hazard")


def test_the_defaults_the_game_sets_are_the_materials_defaults() -> None:
    constants = generator_constants()
    header = text(MARKER_H)
    pairs = {
        "HazardIntensity": "DEFAULT_INTENSITY",
        "HazardOpacity": "DEFAULT_OPACITY",
        "HazardFloor": "DEFAULT_FLOOR",
        "HazardGain": "DEFAULT_GAIN",
        "HazardPanSpeed": "DEFAULT_PAN_SPEED",
        "HazardTileCm": "DEFAULT_TILE_CM",
        "HazardFadeStart": "DEFAULT_FADE_START",
        "HazardRimBoost": "DEFAULT_RIM_BOOST",
    }
    for constant, default in pairs.items():
        found = re.search(rf"static constexpr float {constant} = ([0-9.]+)f;", header)
        assert found, f"{constant} is not declared as a constant in the marker's header"
        assert float(found.group(1)) == constants[default], (
            f"the game's {constant} is {found.group(1)} and the material's {default} is {constants[default]}")


def test_the_defaults_glow_and_the_floor_shows_through() -> None:
    """Bright, and see-through. Both asked for on 2026-12-12.

    The ruling asked for defaults "deliberately readable rather than subtle" on a dark floor: emissive above one is
    what makes an unlit material glow there. The owner then described the flat fill, 0.35 opaque everywhere, as "a
    fully filled in light blue circle", and the coordinating session asked that the floor show through the pattern: so
    its brightest is held at or below one half and its dimmest at or below a tenth. The figures inside these bounds
    are judgements.
    """
    header = text(MARKER_H)
    intensity = float(re.search(r"HazardIntensity = ([0-9.]+)f;", header).group(1))
    opacity = float(re.search(r"HazardOpacity = ([0-9.]+)f;", header).group(1))
    floor_value = float(re.search(r"HazardFloor = ([0-9.]+)f;", header).group(1))
    assert intensity > 1.0, "an intensity of one or less does not glow on a dark floor"
    assert opacity <= 0.5, "a pattern more than half opaque at its brightest hides the floor"
    assert opacity * floor_value <= 0.1, "a pattern more than a tenth opaque at its dimmest reads as a filled circle"


def test_the_material_is_unlit_and_translucent_and_reads_its_pattern() -> None:
    generator = text(GENERATOR)
    assert 'set_and_check(material, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)' in generator
    assert 'set_and_check(material, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)' in generator
    assert "MP_EMISSIVE_COLOR" in generator and "MP_OPACITY" in generator
    constants = generator_constants()
    assert constants["PATTERN_TEXTURE_PATH"] == "/Game/RPGEnvironmentVFX/Essentials/Textures/T_TiledFire", (
        "slice 1 uses T_TiledFire for every type, as ruled on 2026-12-12")


def test_the_two_copies_scroll_in_different_directions() -> None:
    """One direction would slide the pattern as one sheet; the churn needs the two copies to move apart."""
    constants = generator_constants()
    first, second = constants["PAN_A"], constants["PAN_B"]
    assert first[0] * second[1] - first[1] * second[0] != 0.0, "the two directions are parallel"
