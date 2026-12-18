"""The merchant's screen is built by the crafting screen's generator, with every widget its C++ class binds.

WHY THIS EXISTS. Issue #48, slice S1, made the first `WBP_Merchant` in `tools/generate_interface_assets.py`: unstyled,
one tab. Crafting slice 5 (the owner's approval of 2026-12-17 of the three merchant mocks) moved it to
`tools/generate_crafting_screen_assets.py`, which styles it from `tools/crafting_screen_spec.py` and builds it with the
forge's panel, top row, card and buttons. The generator runs only inside the editor, under the machine's lock, after a
compile. If it leaves out one `BindWidget` name, the Blueprint does not compile and the editor run stops there -- a
whole window spent on a missing line. This finds that on a pull request instead.

WHAT IS CHECKED, AND ITS SCOPE: THIS ONE SCREEN ONLY. That every name `CataclysmMerchantWidget.h` binds is added by
`make_merchant_screen()` or a helper it calls (read as the forge's test reads its screen); that `main()` builds the
screen after the tab, piece and line assets it makes at run time; that the controller's soft path and the widget's
three soft paths name the assets the generator makes; and that the old generator no longer makes it, since it would
build an asset with none of these widgets.

WHAT IS NOT. That the generator was run, or that a widget's TYPE suits its binding. The editor's compile checks the
type when the asset is made; `Cataclysm.MerchantScreen.TheGeneratedScreenFillsItsBoundWidgets` reads the made asset.
"""
from __future__ import annotations

import pathlib
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))

from test_the_crafting_screen_is_generated_with_its_bindings import (  # noqa: E402
    CONTROLLER_HEADER,
    INTERFACE,
    OLD_GENERATOR,
    bound_names,
    calls_in,
    constant,
    function,
    widgets_made_by,
)

HEADER = INTERFACE / "CataclysmMerchantWidget.h"


def test_every_bound_widget_of_the_merchant_screen_is_added_by_its_generator() -> None:
    bound = bound_names(HEADER.name)
    # A FLOOR, so a header whose declarations changed shape cannot pass with nothing to compare: the screen binds 32
    # today, 15 of them the five preview rows' row, key and value.
    assert len(bound) >= 30, f"Only {len(bound)} BindWidget names were read from {HEADER.name}: {bound}."
    assert {"PreviewRow5", "PreviewKey5", "PreviewValue5", "ShiftHint", "ListNote", "ColumnNote"} <= set(bound)
    added = widgets_made_by(function("make_merchant_screen"))
    missing = [name for name in bound if name not in added]
    assert not missing, (
        f"{HEADER.name} binds {bound}; make_merchant_screen() adds {added}. Missing: {missing}. "
        "The editor would refuse to compile WBP_Merchant.")


def test_main_makes_the_merchant_screen_after_the_parts_it_fills_itself_with() -> None:
    calls = calls_in(function("main"))
    assert "make_merchant_screen" in calls, f"main() calls {calls}; it must call make_merchant_screen()."
    for maker in ("make_craft_tab", "make_craft_piece", "make_craft_line"):
        assert maker in calls and calls.index(maker) < calls.index("make_merchant_screen"), (
            f"main() must call {maker}() before make_merchant_screen(): the screen makes that asset at run time.")


def test_the_c_plus_plus_opens_the_assets_the_generator_makes() -> None:
    asset = constant("MERCHANT_ASSET")
    parent = constant("MERCHANT_PARENT")
    header = HEADER.read_text(encoding="utf-8")
    path = f"/Game/Interface/{asset}.{asset}_C"
    controller = CONTROLLER_HEADER.read_text(encoding="utf-8")
    assert controller.count(path) == 1, f"CataclysmPlayerController.h names {path} {controller.count(path)} times."
    assert f"class CATACLYSM_API U{parent} : public UUserWidget" in header, (
        f"MERCHANT_PARENT is {parent!r}, but {HEADER.name} does not declare U{parent} as a UUserWidget.")
    for part in ("TAB_ASSET", "PIECE_ASSET", "LINE_ASSET"):
        name = constant(part)
        part_path = f"/Game/Interface/{name}.{name}_C"
        assert header.count(part_path) == 1, f"{HEADER.name} names {part_path} {header.count(part_path)} times."


def test_the_old_generator_no_longer_makes_the_merchant_screen() -> None:
    assert "make_merchant" not in calls_in(function("main", OLD_GENERATOR)), (
        "tools/generate_interface_assets.py still makes WBP_Merchant, unstyled and with none of the widgets the "
        "merchant's class binds now.")
    assert '"WBP_Merchant"' not in OLD_GENERATOR.read_text(encoding="utf-8")
