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
        "HazardSaturation": "DEFAULT_SATURATION",
        "HazardIntensity": "DEFAULT_INTENSITY",
        "HazardDimIntensity": "DEFAULT_DIM_INTENSITY",
        "HazardOpacity": "DEFAULT_OPACITY",
        "HazardFloor": "DEFAULT_FLOOR",
        "HazardGain": "DEFAULT_GAIN",
        "HazardPanSpeed": "DEFAULT_PAN_SPEED",
        "HazardTileCm": "DEFAULT_TILE_CM",
        "HazardFadeStart": "DEFAULT_FADE_START",
    }
    for constant, default in pairs.items():
        found = re.search(rf"static constexpr float {constant} = ([0-9.]+)f;", header)
        assert found, f"{constant} is not declared as a constant in the marker's header"
        assert float(found.group(1)) == constants[default], (
            f"the game's {constant} is {found.group(1)} and the material's {default} is {constants[default]}")


def header_float(name: str) -> float:
    found = re.search(rf"static constexpr float {name} = ([0-9.]+)f;", text(MARKER_H))
    assert found, f"{name} is not declared as a constant in the marker's header"
    return float(found.group(1))


def test_the_defaults_are_easy_to_see_on_a_light_floor_and_a_dark_one() -> None:
    """The bounds the owner's two looks set, 2026-12-12. The figures inside them are judgements.

    The owner described the first flat fill, 0.35 opaque everywhere, as "a fully filled in light blue circle", so the
    pattern's dimmest stays below that. The owner then played the first build of this material, 0.45 at its brightest
    and 0.07 at its dimmest, and asked for it to be "a bit easier to see"; it was faint on the light graveyard floor.
    So the dimmest is at least 0.2, the brightest at least 0.6. A dim colour below one darkens a light floor, a bright
    one above one glows on a dark floor, and a saturation above one moves a pale colour away from a grey floor.
    """
    opacity = header_float("HazardOpacity")
    dimmest = opacity * header_float("HazardFloor")
    assert opacity >= 0.6, "a pattern less than 0.6 opaque at its brightest was too faint on a light floor"
    assert 0.2 <= dimmest < 0.35, (
        f"the pattern's dimmest opacity is {dimmest:.2f}: below 0.2 was faint, 0.35 everywhere was a filled circle")
    assert header_float("HazardIntensity") > 1.0, "an intensity of one or less does not glow on a dark floor"
    assert header_float("HazardDimIntensity") < 1.0, "a dim colour of one or more lightens a light floor"
    assert header_float("HazardSaturation") > 1.0, "a saturation of one or less leaves a pale colour pale"


def test_the_pattern_holds_to_the_edge_because_there_is_no_ring() -> None:
    """The owner asked for "the rings on the outside" to go, so the pattern itself has to show where the edge is."""
    assert header_float("HazardFadeStart") >= 0.85, "a pattern that fades from further in leaves no visible edge"
    constants = generator_constants()
    assert not any(name.startswith("RIM_") for name in constants), "the generator still builds a ring"


def test_the_marker_hides_every_telegraph_band_when_it_draws_the_hazard_look() -> None:
    """The dark outline band, the middle ring and the inner line all go when the material is drawn: a round zone's three
    rings, and a long zone's three strips (issue #553)."""
    source = text(MARKER_CPP)
    start = source.index("bHazardDrawnWithItsOwnMaterial = PaintTheHazard();")
    end = source.index("return;", start)
    hidden = source[start:end]
    assert set(re.findall(r"\b(\w+)\.Get\(\)", hidden)) == {"Edge", "Ring", "Inner", "ConeEdge", "ConeRing", "ConeInner"}, (
        "the hazard look no longer hides the outline band, the middle ring and the inner line together, for both shapes")
    assert "Gone->SetVisibility(false," in hidden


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
