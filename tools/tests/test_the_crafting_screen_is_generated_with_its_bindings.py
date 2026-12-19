"""The crafting screen's generator builds every widget its C++ classes bind, and the forge's old screen is gone.

WHY THIS EXISTS. `tools/generate_crafting_screen_assets.py` runs only inside the editor, under the machine's lock,
after a compile. If it leaves out one `BindWidget` name, the Blueprint does not compile and the editor run stops
there -- a whole window spent on a missing line. This finds that on a pull request instead, as the other screens'
binding tests do; the reading helpers are the skill screen's, imported rather than copied.

It replaced `test_the_forge_screen_is_generated_with_its_bindings.py` when the forge's screen moved from
`tools/generate_interface_assets.py`'s unstyled `WBP_Forge` to the styled `WBP_CraftingScreen` (`docs/DECISIONS.md`,
2026-12-17).

WHAT IS CHECKED, AND ITS SCOPE: THE CRAFTING ASSETS ONLY. That every name `CataclysmForgeWidget.h` binds is added
by an `add(blueprint, unreal.<Type>, "<Name>", ...)` call in `make_crafting_screen` or a helper it calls (the panel
and top row both crafting screens share since crafting slice 5), and every name
`CataclysmCraftTab.h` and its base `CataclysmChoiceButton.h` bind is added in `make_craft_tab`; that the soft paths
the C++ opens name the assets the generator makes; that `main()` makes the tab before the screen; and that the old
generator no longer makes `WBP_Forge`, which could not compile against the forge's class now. The merchant's screen,
which the same generator makes since crafting slice 5, is
`test_the_merchant_screen_is_generated_with_its_bindings.py`.

WHAT IS NOT. That the generator was run, or that a widget's TYPE suits its binding. The editor's compile checks the
type when the asset is made.
"""
from __future__ import annotations

import ast
import pathlib
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))

from test_the_skill_assignment_screen_is_generated_with_its_bindings import (  # noqa: E402
    BIND_WIDGET,
    CONTROLLER_HEADER,
    names_added_by,
    without_comments,
)

INTERFACE = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Interface"
GENERATOR = REPO_ROOT / "tools" / "generate_crafting_screen_assets.py"
OLD_GENERATOR = REPO_ROOT / "tools" / "generate_interface_assets.py"


def _tree(path: pathlib.Path) -> ast.Module:
    return ast.parse(path.read_text(encoding="utf-8"))


def function(name: str, path: pathlib.Path = GENERATOR) -> ast.FunctionDef:
    for node in _tree(path).body:
        if isinstance(node, ast.FunctionDef) and node.name == name:
            return node
    raise AssertionError(f"{path.name} has no function {name}().")


def constant(name: str) -> str:
    for node in _tree(GENERATOR).body:
        if isinstance(node, ast.Assign) and name in [t.id for t in node.targets if isinstance(t, ast.Name)]:
            return ast.literal_eval(node.value)
    raise AssertionError(f"{GENERATOR.name} has no constant {name}.")


def bound_names(*headers: str) -> list[str]:
    """Every name those headers bind with `BindWidget` (not `BindWidgetOptional`), in order."""
    names: list[str] = []
    for header in headers:
        path = INTERFACE / header
        assert path.is_file(), f"{path.relative_to(REPO_ROOT)} does not exist."
        names += BIND_WIDGET.findall(without_comments(path.read_text(encoding="utf-8")))
    return names


def widgets_made_by(node: ast.FunctionDef, _seen: frozenset[str] = frozenset()) -> list[str]:
    """`names_added_by`, and the names given to `rule(blueprint, "<Name>", ...)`, which adds a size box of that
    name through `add` with the name in a variable `names_added_by` cannot read.

    AND WHAT THE GENERATOR'S OWN HELPERS ADD WHEN THIS FUNCTION CALLS THEM (crafting slice 5, which moved the panel,
    the top row, the card and the buttons into helpers both screens call): every name a called helper adds with a
    literal, and every literal this function passes to a helper that adds it under a parameter's name, as
    `preview_row(blueprint, "PreviewRow1", "PreviewKey1", "PreviewValue1")` does."""
    ruled = [
        n.args[1].value for n in ast.walk(node)
        if isinstance(n, ast.Call) and isinstance(n.func, ast.Name) and n.func.id == "rule"
        and len(n.args) >= 2 and isinstance(n.args[1], ast.Constant)
    ]
    made = names_added_by(node) + ruled
    helpers = {n.name: n for n in _tree(GENERATOR).body if isinstance(n, ast.FunctionDef)}
    for call in ast.walk(node):
        if not (isinstance(call, ast.Call) and isinstance(call.func, ast.Name)):
            continue
        helper = helpers.get(call.func.id)
        if helper is None or helper.name in ("add", "rule") or helper.name in _seen or helper.name == node.name:
            continue
        made += widgets_made_by(helper, _seen | {node.name})
        parameters = [argument.arg for argument in helper.args.args]
        for inner in ast.walk(helper):
            if (isinstance(inner, ast.Call) and isinstance(inner.func, ast.Name) and inner.func.id in ("add", "rule")
                    and len(inner.args) >= 3 - (inner.func.id == "rule")):
                name_argument = inner.args[2] if inner.func.id == "add" else inner.args[1]
                if isinstance(name_argument, ast.Name) and name_argument.id in parameters:
                    index = parameters.index(name_argument.id)
                    if index < len(call.args) and isinstance(call.args[index], ast.Constant):
                        made.append(call.args[index].value)
    return made


def calls_in(node: ast.AST) -> list[str]:
    return [n.func.id for n in ast.walk(node) if isinstance(n, ast.Call) and isinstance(n.func, ast.Name)]


def test_every_bound_widget_of_the_crafting_screen_is_added_by_its_generator() -> None:
    bound = bound_names("CataclysmForgeWidget.h")
    # A FLOOR, so a header whose declarations changed shape cannot pass with nothing to compare: twelve today, the
    # forge's first seven and the tab row, the gold, Cancel, the confirm and its words.
    assert len(bound) >= 12, f"Only {len(bound)} BindWidget names were read from CataclysmForgeWidget.h: {bound}."
    added = widgets_made_by(function("make_crafting_screen"))
    missing = [name for name in bound if name not in added]
    assert not missing, (
        f"CataclysmForgeWidget.h binds {bound}; make_crafting_screen() adds {added}. Missing: {missing}. "
        "The editor would refuse to compile WBP_CraftingScreen.")


def test_every_bound_widget_of_a_tab_is_added_by_its_generator() -> None:
    bound = bound_names("CataclysmChoiceButton.h", "CataclysmCraftTab.h")
    assert {"ChoiceButton", "ChoiceLabel", "TabUnderline"} <= set(bound), (
        f"Read {bound} from the tab's two headers; a tab binds its button, its label and its underline.")
    added = widgets_made_by(function("make_craft_tab"))
    missing = [name for name in bound if name not in added]
    assert not missing, (
        f"A tab binds {bound}; make_craft_tab() adds {added}. Missing: {missing}. "
        "The editor would refuse to compile WBP_CraftTab.")


def test_every_bound_widget_of_a_piece_and_a_card_line_is_added_by_its_generator() -> None:
    """Crafting screen slice 2a: `WBP_CraftPiece` and `WBP_CraftLine` bind what their C++ asks for."""
    for headers, maker, floor in ((("CataclysmChoiceButton.h", "CataclysmCraftPiece.h"), "make_craft_piece",
                                   {"ChoiceButton", "ChoiceLabel", "WhereLabel", "PieceGround"}),
                                  (("CataclysmCraftLine.h",), "make_craft_line",
                                   {"LeftLabel", "RightLabel", "LineRule", "TierPips"}),
                                  # Crafting screen slice 2b: an action row.
                                  (("CataclysmChoiceButton.h", "CataclysmCraftActionRow.h"), "make_craft_action_row",
                                   {"ChoiceButton", "ChoiceLabel", "MaterialLabel", "GoldLabel", "DaysLabel",
                                    "ReasonLabel", "RowGround"}),
                                  # The progressive views (the owner, 2026-12-18): a pressable card line.
                                  (("CataclysmChoiceButton.h", "CataclysmCraftCardRow.h"), "make_craft_card_row",
                                   {"ChoiceButton", "ChoiceLabel", "NoteLabel", "ArrowLabel", "CardRowGround"})):
        bound = bound_names(*headers)
        assert floor <= set(bound), f"Read {bound} from {headers}; expected at least {sorted(floor)}."
        added = widgets_made_by(function(maker))
        missing = [name for name in bound if name not in added]
        assert not missing, f"{headers} bind {bound}; {maker}() adds {added}. Missing: {missing}."


def test_the_c_plus_plus_opens_the_assets_the_generator_makes() -> None:
    screen = constant("SCREEN_ASSET")
    tab = constant("TAB_ASSET")
    controller = CONTROLLER_HEADER.read_text(encoding="utf-8")
    widget = (INTERFACE / "CataclysmForgeWidget.h").read_text(encoding="utf-8")
    for text, asset, where in ((controller, screen, "CataclysmPlayerController.h"),
                               (widget, tab, "CataclysmForgeWidget.h"),
                               (widget, constant("PIECE_ASSET"), "CataclysmForgeWidget.h"),
                               (widget, constant("LINE_ASSET"), "CataclysmForgeWidget.h"),
                               (widget, constant("ACTION_ROW_ASSET"), "CataclysmForgeWidget.h"),
                               (widget, constant("CARD_ROW_ASSET"), "CataclysmForgeWidget.h")):
        path = f"/Game/Interface/{asset}.{asset}_C"
        assert text.count(path) == 1, f"{where} names {path} {text.count(path)} times; it must name it once."
    for constant_name, header in (("SCREEN_PARENT", "CataclysmForgeWidget.h"), ("TAB_PARENT", "CataclysmCraftTab.h"),
                                  ("PIECE_PARENT", "CataclysmCraftPiece.h"), ("LINE_PARENT", "CataclysmCraftLine.h"),
                                  ("ACTION_ROW_PARENT", "CataclysmCraftActionRow.h"),
                                  ("CARD_ROW_PARENT", "CataclysmCraftCardRow.h")):
        parent = constant(constant_name)
        assert f"class CATACLYSM_API U{parent} : public " in (INTERFACE / header).read_text(encoding="utf-8"), (
            f"{constant_name} is {parent!r}, but {header} does not declare U{parent}.")


def test_main_makes_the_tab_before_the_screen_and_retires_the_old_one() -> None:
    calls = calls_in(function("main"))
    assert "make_craft_tab" in calls and "make_crafting_screen" in calls, f"main() calls {calls}."
    assert calls.index("make_craft_tab") < calls.index("make_crafting_screen"), (
        "main() makes the screen before its tab, so the screen's TabClass would point at nothing on a first run.")
    for maker in ("make_craft_piece", "make_craft_line", "make_craft_action_row", "make_craft_card_row"):
        assert maker in calls and calls.index(maker) < calls.index("make_crafting_screen"), (
            f"main() must call {maker}() before make_crafting_screen(), which names the asset it makes.")
    assert "delete_if_present" in calls and constant("RETIRED_ASSET") == "WBP_Forge", (
        "main() must delete WBP_Forge: the forge's class binds widgets that asset does not have.")


def test_the_old_generator_no_longer_makes_the_forges_screen() -> None:
    assert "make_forge" not in calls_in(function("main", OLD_GENERATOR)), (
        "tools/generate_interface_assets.py still makes WBP_Forge, which the crafting generator deletes and which "
        "cannot compile against the forge's class.")
    assert '"WBP_Forge"' not in OLD_GENERATOR.read_text(encoding="utf-8")
