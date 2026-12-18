"""The crafting screen's frames are drawn from frame textures, so every pixel of a frame is its exact colour.

Crafting screen slice 2b, 2026-12-17. The generator drew each frame (the panel, the item card, a chosen piece, the
buttons) as a rounded box's outline. The engine's rounded-box shader smooths the outline's outer pixel even with no
corner radius, so the slice 2a captures drew the card's 1-pixel frame `#3B424B` for the mocks' `#4A525C`, the panel's
outer pixel `#3A414A`, and the confirm's edge `#564A37` for `#6B5A42`. Lines drawn with a plain brush were exact. A frame
is now a Box brush over a texture `UCataclysmWidgetAuthoring::CreateFrameTexture` makes: a ring round a centre, its
margin the ring's width over the texture's side.

These read the generator's text, because it runs only inside the editor.
"""
from __future__ import annotations

import ast
import pathlib
import re

REPO = pathlib.Path(__file__).resolve().parents[2]
GENERATOR = REPO / "tools" / "generate_crafting_screen_assets.py"
AUTHORING_HEADER = REPO / "game" / "Source" / "CataclysmEditor" / "CataclysmWidgetAuthoring.h"


def _generator_constant(name: str):
    tree = ast.parse(GENERATOR.read_text(encoding="utf-8"))
    for node in tree.body:
        if isinstance(node, ast.Assign) and any(isinstance(t, ast.Name) and t.id == name for t in node.targets):
            return ast.literal_eval(node.value)
    raise AssertionError(f"generate_crafting_screen_assets.py no longer defines {name}.")


def _function_source(name: str) -> str:
    text = GENERATOR.read_text(encoding="utf-8")
    tree = ast.parse(text)
    for node in tree.body:
        if isinstance(node, ast.FunctionDef) and node.name == name:
            return ast.get_source_segment(text, node)
    raise AssertionError(f"generate_crafting_screen_assets.py no longer defines {name}().")


def test_the_generators_frame_texture_side_is_the_editor_helpers() -> None:
    """The margin is the ring's width over the texture's side, so the generator and the C++ helper must agree on it."""
    found = re.search(r"static\s+constexpr\s+int32\s+FrameTextureSize\s*=\s*(\d+)\s*;",
                      AUTHORING_HEADER.read_text(encoding="utf-8"))
    assert found, "CataclysmWidgetAuthoring.h no longer declares FrameTextureSize."
    assert _generator_constant("FRAME_TEXTURE_SIZE") == int(found.group(1))


def test_a_frame_is_a_box_brush_over_a_frame_texture() -> None:
    body = _function_source("framed")
    assert "create_frame_texture" in body
    assert "SlateBrushDrawType.BOX" in body
    assert re.search(r"width\s*/\s*float\(FRAME_TEXTURE_SIZE\)", body), "the margin is no longer width over the side"


def test_no_brush_the_generator_makes_is_a_rounded_box() -> None:
    """A rounded box's outline is the brush that drew the darker frames; nothing in the generator may draw one."""
    code = "\n".join(line for line in GENERATOR.read_text(encoding="utf-8").splitlines()
                     if not line.lstrip().startswith("#"))
    tree = ast.parse(code)
    rounded = [
        node.lineno for node in ast.walk(tree)
        if isinstance(node, ast.Attribute) and node.attr in ("ROUNDED_BOX", "outline_settings")
    ]
    rounded += [
        node.lineno for node in ast.walk(tree)
        if isinstance(node, ast.Constant) and node.value == "outline_settings"
    ]
    assert not rounded, f"generate_crafting_screen_assets.py draws a rounded box or an outline at lines {rounded}"
