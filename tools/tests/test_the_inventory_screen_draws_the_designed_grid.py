"""The inventory screen draws the grid the design fixes, with its second channel.

WHY THIS IS CHECKED FROM PYTHON. Issue #731 drew the carried inventory and issue
#735 moved it from the canvas heads-up display into a widget. Continuous
integration compiles no C++ at all, so the automation tests in
`game/Source/Cataclysm/Tests/CataclysmInventoryScreenTests.cpp` never run on a
pull request. Reading the source as text does. That is the same arrangement
`tools/tests/test_the_carried_bag_is_twenty_by_twelve_cells.py` uses for the
capacity, and its header says why.

WHAT IS CHECKED, AND EACH IS A THING THAT COULD DRIFT SILENTLY.

**The grid's shape is read from the store, not copied.** The design fixes twelve
rows of twenty, `UCataclysmInventoryComponent` already holds those two numbers,
and a second copy would be a second answer.

**The bag's cells are one picture and not 240 widgets**, and a piece is one cell
of the widget however many cells of the bag it covers.

**The colours of the rarities are one table**, which the limits of the design page
are checked on in `test_the_inventory_screen_is_readable.py`.

**The widget builds its own tree.** That was the project owner's choice on
2026-08-19 over a generated widget Blueprint, so that every size and colour stays
readable in a diff. Since 2026-12-31 four pictures lie behind it: the panel, the
grid, a piece's ground and the sort button.

**The tree is built in the one place that works.** `NativeConstruct` runs after
Slate has already taken the root, so a tree built there never appears at all, and
nothing reports it.

**A click on the panel is still not a move order.** That guard works and the
project owner has played it; the port changed only what answers the question.

WHAT IS NOT CHECKED HERE. Anything about how it looks, which no test can see;
whether the panel is legible; and whether a real key press arrives. Those were
checked by playing.
"""

from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
SCREEN_CPP = SOURCE / "Interface" / "CataclysmInventoryScreen.cpp"
SCREEN_HEADER = SOURCE / "Interface" / "CataclysmInventoryScreen.h"
WIDGET_CPP = SOURCE / "Interface" / "CataclysmInventoryWidget.cpp"
WIDGET_HEADER = SOURCE / "Interface" / "CataclysmInventoryWidget.h"
CONTROLLER_CPP = SOURCE / "Player" / "CataclysmPlayerController.cpp"
BUILD_RULES = SOURCE / "Cataclysm.Build.cs"
GDD = REPO_ROOT / "docs" / "Cataclysm_GDD_v2.md"


def read(path: pathlib.Path) -> str:
    if not path.is_file():
        pytest.fail(
            f"{path.relative_to(REPO_ROOT).as_posix()} does not exist. The "
            f"inventory screen is issue #731 and its widget is issue #735; if a "
            f"file was renamed, rename it here too.")
    return path.read_text(encoding="utf-8")


def flat(path: pathlib.Path) -> str:
    """The file as one line, so a sentence broken across a wrap still matches."""
    if not path.is_file():
        pytest.skip(f"{path.name} is not present")
    return " ".join(path.read_text(encoding="utf-8").split())


def test_the_grid_shape_is_read_from_the_store() -> None:
    """Twenty columns and twelve rows come from UCataclysmInventoryComponent."""
    for path in (SCREEN_CPP, WIDGET_CPP):
        text = read(path)
        for number in ("Columns", "Rows"):
            assert f"UCataclysmInventoryComponent::{number}" in text, (
                f"{path.name} does not read UCataclysmInventoryComponent::{number}. The "
                f"store holds the grid's shape; a copy is a second answer that can "
                f"disagree with it.")


def test_the_grid_writes_no_second_copy_of_its_shape() -> None:
    """No bare 20 or 12 standing in for the grid's shape.

    THE NUMBERS ARE LOOKED FOR ONLY WHERE THEY WOULD BE A SHAPE. A literal 4.0f
    in a layout is ordinary arithmetic; `= 20` or `= 12` assigned to something is
    what a copied grid dimension looks like.
    """
    for path in (SCREEN_CPP, WIDGET_CPP):
        offenders = [
            line.strip()
            for line in read(path).splitlines()
            if re.search(r"\b(Columns|Rows)\s*=\s*(12|20)\b", line)
        ]
        assert not offenders, (
            f"{path.relative_to(REPO_ROOT).as_posix()} assigns the grid's shape "
            f"as a literal rather than reading it from "
            f"UCataclysmInventoryComponent:\n  " + "\n  ".join(offenders))


def test_the_empty_cells_are_one_picture() -> None:
    """240 widgets for 240 mostly empty cells cost a frame its time and show nothing the picture does not."""
    text = read(WIDGET_CPP)
    assert "T_Inventory_Grid" in text
    assert not re.search(r"Columns\s*\*\s*UCataclysmInventoryComponent::Rows;", text), (
        "CataclysmInventoryWidget.cpp counts through every cell of the bag, as if it built one widget for each.")


def test_a_cells_colours_come_from_the_one_table() -> None:
    """A colour written anywhere else would be a palette the design page knows nothing about."""
    text = read(SCREEN_CPP)
    assert "namespace CataclysmCellColours" in text, "the table of the rarities' colours is gone or renamed"
    assert "CellColoursFor(" in read(WIDGET_CPP), "the widget decides a cell's colours itself"


def test_the_design_names_the_inventory_frame_as_a_rarity_surface() -> None:
    text = flat(GDD)
    assert ("the frame and the drop marker must differ by shape or motion as "
            "well as by colour") in text, (
        "The Interface Colour section of docs/Cataclysm_GDD_v2.md no longer "
        "asks for a second sign beside the colour.")
    assert "the tooltip names the rarity in words instead" in text, (
        "docs/Cataclysm_GDD_v2.md no longer says what the second sign is on the "
        "inventory grid, where the frame's thickness stopped being it on 2026-12-31.")


def test_the_module_depends_on_all_three_widget_modules() -> None:
    """UMG alone does not compile, and the failure is confusing when it happens.

    UMG lists Slate and SlateCore as private dependencies of itself, so neither
    propagates, while UMG's own public headers include SlateCore headers. Adding
    only UMG produces an error inside an engine header, which reads like an
    engine fault rather than a missing dependency.
    """
    text = read(BUILD_RULES)

    for module in ("UMG", "Slate", "SlateCore"):
        assert f'"{module}"' in text, (
            f"game/Source/Cataclysm/Cataclysm.Build.cs does not depend on "
            f"{module}. The inventory screen is a UUserWidget and needs all "
            f"three; see the comment beside them for why UMG alone is not "
            f"enough. Issue #735.")


def test_the_widget_builds_its_own_tree() -> None:
    """No widget Blueprint.

    The project owner chose a C++ tree over a generated asset on 2026-08-19, so
    that every size and colour stays readable in a diff.
    """
    text = read(WIDGET_CPP)

    assert "WidgetTree->ConstructWidget" in text, (
        "CataclysmInventoryWidget.cpp does not construct any widget into its "
        "own WidgetTree, so it is no longer a screen built in C++.")

    # THE ASSIGNMENT, NOT THE NAME. Looking for `WidgetTree->RootWidget`
    # anywhere passed a build where the assignment had been deleted, because
    # RebuildWidget still reads the same member to decide whether to build.
    # Found by breaking this guard on purpose.
    assert "WidgetTree->RootWidget = " in text, (
        "CataclysmInventoryWidget.cpp never assigns WidgetTree->RootWidget. "
        "UUserWidget::RebuildWidget falls back to an empty SSpacer when it is "
        "unset, so the screen would open and show nothing at all.")

    # A PICTURE IS READ THROUGH THE READY ASSETS AND NEVER WAITED FOR: a load in a tick stops the game for it.
    for loader in ("FObjectFinder", "LoadObject<", "LoadSynchronous"):
        assert loader not in text, f"CataclysmInventoryWidget.cpp uses {loader}: read it with FCataclysmReadyAssets"


def test_the_tree_is_built_where_it_actually_appears() -> None:
    """In RebuildWidget, and not in NativeConstruct, which only makes the figure's stage.

    NativeConstruct runs after Slate has already taken the widget's root, so a
    tree built there never appears and nothing reports it. That trap is recorded
    on `game/Source/Cataclysm/Interface/CataclysmCombatOverlay.h` and it is the
    reason the canvas was chosen in the first place.
    """
    text = read(WIDGET_CPP)

    assert "::RebuildWidget()" in text, (
        "CataclysmInventoryWidget.cpp does not override RebuildWidget, which is "
        "the only place a C++ widget tree can be built and still appear.")

    construct = body_of(text, "::NativeConstruct()")
    for building in ("BuildTree", "ConstructWidget", "RootWidget"):
        assert building not in construct, (
            f"NativeConstruct uses {building}. It runs after Slate has taken the "
            f"root, so a tree built there never appears on screen and nothing "
            f"says so. Build it in RebuildWidget.")


def test_the_cells_can_be_hovered_but_the_widget_does_not_eat_the_click() -> None:
    """Two rules that pull against each other, and both have to hold.

    THE FIRST: A CELL HAS TO TAKE PART IN HIT TESTING. A Slate tool tip is only
    offered on a widget that does, and issue #733 puts one on every cell.

    THE SECOND: THE WIDGET ITSELF MUST NOT CONSUME THE CLICK. The left mouse
    button orders a move, and a widget eating the press would stop the character
    walking through a mechanism that disagrees with the controller's own guard.
    Which of the two is running cannot be tested here, so the guard the project
    owner has played is the one kept.

    `SelfHitTestInvisible` is the one value that satisfies both: it exempts this
    widget and not its children, and a `UBorder` binds no mouse handler, so
    `SBorder::OnMouseButtonDown` returns the event unhandled and it carries on to
    the viewport.

    WHY THIS TEST CHANGED ON 2026-08-22. It used to require
    `HitTestInvisible`, which applies to the whole subtree. The tool tips of
    issue #733 merged under it and **could never be shown**: the text was written
    onto every cell every time the contents changed and Slate had no reason to
    ask for any of it. Eleven automation tests covering the wording all passed,
    because the wording was right. No test in this project can watch a widget
    draw -- the automation command passes `-nullrhi`, which is issue #559 -- so
    there was nothing to fail.
    """
    text = read(WIDGET_CPP)

    assert "ESlateVisibility::SelfHitTestInvisible" in text, (
        "CataclysmInventoryWidget.cpp does not set its visibility to "
        "SelfHitTestInvisible. If it sets HitTestInvisible instead, that applies "
        "to the whole subtree and no cell can be hovered, so the tool tips of "
        "issue #733 are written and never shown. If it sets Visible, the widget "
        "itself starts consuming mouse events and the controller's click guard "
        "stops being the thing that decides. Issue #735.")

    # THE OPPOSITE MISTAKE: a cell's frame that takes no part in hit testing shows no tool tip.
    cell = body_of(text, "UCataclysmInventoryWidget::MakeCell(")
    assert "bTakesPartInHitTesting" in cell, (
        "MakeCell no longer separates the cells that show a tool tip from the piece on the cursor, which must not.")


def test_a_click_on_the_panel_is_not_a_move_order() -> None:
    """The bug the screen would otherwise introduce.

    The left mouse button orders a move and the cursor trace passes behind
    anything drawn over the world, so without this a click on a grid cell sends
    the character walking to whatever floor lies behind the panel.
    """
    controller = read(CONTROLLER_CPP)

    # THE CALL, NOT THE NAME. Looking only for `CursorIsOverInterface` anywhere
    # in the file passed a build where the press handler had stopped calling it,
    # because the function's own definition still carried the name. Found by
    # breaking this guard on purpose.
    assert "bPressBeganOnInterface = CursorIsOverInterface() || HoldsAPieceOnTheCursor();" in controller, (
        "ACataclysmPlayerController::Input_MoveToCursorStarted no longer asks "
        "whether the cursor is over an open screen. Without that, clicking a "
        "grid cell orders the character to walk to the floor behind the panel. "
        "Issue #731.")

    # AND THE OTHER TWO HANDLERS HAVE TO HONOUR WHAT IT DECIDED, or the press is
    # ignored and the release still issues the order.
    for handler in ("Input_MoveToCursorHeld", "Input_MoveToCursorReleased"):
        body = controller.split(f"::{handler}()", 1)
        assert len(body) == 2, (
            f"CataclysmPlayerController.cpp has no {handler}. If it was "
            f"renamed, rename it here too.")
        assert "bPressBeganOnInterface" in body[1].split("\n}\n", 1)[0], (
            f"{handler} does not consult bPressBeganOnInterface, so a press "
            f"that began on the inventory panel still moves the character.")

    assert "CursorIsOverPanel" in controller, (
        "CataclysmPlayerController.cpp no longer asks the inventory widget "
        "whether the cursor is over its panel, so its move-order guard cannot "
        "know where the panel is.")

    widget = read(WIDGET_CPP)
    assert "IsUnderLocation" in widget and "ScreenToWidgetAbsolute" in widget, (
        "CataclysmInventoryWidget.cpp no longer converts the mouse position "
        "into Slate's coordinates and tests it against the panel's geometry. "
        "The mouse is reported in viewport pixels and a widget's geometry is "
        "absolute, and the two differ by the interface's scale.")


def test_the_screen_is_opened_and_closed_by_the_key() -> None:
    """The two ends of the chain: a key toggles it and it reaches the viewport."""
    controller = read(CONTROLLER_CPP)

    assert "Names::ToggleInventory" in controller, (
        "CataclysmPlayerController.cpp does not bind the ToggleInventory "
        "action, so nothing opens or closes the carried inventory.")

    assert "AddToViewport" in controller, (
        "CataclysmPlayerController.cpp never adds the inventory screen to the "
        "viewport, so the key is bound to a handler that draws nothing.")
    assert "RemoveFromParent" in controller, (
        "CataclysmPlayerController.cpp never removes the inventory screen from "
        "the viewport, so the key opens it and cannot close it again.")


def test_every_judgement_the_screen_makes_is_outside_the_widget() -> None:
    """The screen's decisions are statics, so they can be tested at all.

    THE LIST IS THE POINT. Each of these is a judgement that can be wrong, and
    each one moved into the widget would become untestable without anything
    reporting a loss of coverage: the automation command runs with -nullrhi and
    nothing that reaches the screen can be watched.

    """
    header = read(SCREEN_HEADER)

    for judgement in ("LandingCornerFor", "LandingBoxFor", "LandingColourFor",
                      "BesidePlaceFor", "LabelFontSizeFor", "LabelFor",
                      "QuantityTextFor", "CellColoursFor", "FrameThicknessFor",
                      "CountLineFor", "BesideLineFor", "SortLineFor",
                      "HeldSlotToDraw", "CellLookFor", "TextShownFor",
                      "HeldItemTopLeftFor"):
        assert re.search(rf"\b{judgement}\s*\(", header), (
            f"UCataclysmInventoryScreen no longer declares {judgement}. Every "
            f"judgement the inventory screen makes lives outside the widget so "
            f"that it can be tested; one moved into the widget is one nothing "
            f"can check, and the automation run would not say so.")

    widget = read(WIDGET_HEADER) + read(WIDGET_CPP)
    assert "UCataclysmInventoryScreen" in widget, (
        "CataclysmInventoryWidget no longer refers to "
        "UCataclysmInventoryScreen at all, so it is deciding for itself what "
        "each cell says and how big it is.")


def body_of(text: str, definition: str) -> str:
    """One function's body: from its definition to the first closing brace in
    the first column, which is where every function in these files ends."""
    parts = text.split(definition, 1)
    assert len(parts) == 2, (
        f"CataclysmInventoryWidget.cpp has no {definition}. If it was renamed, "
        f"rename it here too.")
    return parts[1].split("\n}", 1)[0]


def test_the_frame_where_a_lifted_piece_lands_goes_when_the_piece_is_down() -> None:
    """The frame over the cells is hidden by its visibility, never by an opacity.

    A rounded box's outline keeps its own opacity whatever its widget's is
    (`FSlateBrushOutlineSettings::bUseBrushTransparency` is false), so a frame
    whose widget was faded to nothing lost its fill and kept its red line on
    the cells, in the pictures of 2026-12-31, 16:25. The tests draw nothing
    (`-nullrhi`), so the source is what is checked.
    """
    text = read(WIDGET_CPP)
    assert "Landing->SetRenderOpacity(" not in text
    assert text.count("Landing->SetVisibility(ESlateVisibility::Hidden);") == 3, (
        "the frame is hidden when it is made, when nothing is lifted, and when the lifted piece is beside the grid")
    assert body_of(text, "::PlaceHeldItem(").count("Landing->SetVisibility(ESlateVisibility::HitTestInvisible);") == 1


def test_no_words_lie_over_the_cells_while_a_piece_is_lifted() -> None:
    """The tooltip of the piece below hid the cells and the frame that says where the lifted one lands."""
    body = body_of(read(WIDGET_CPP), "::TellOfThePieceUnderTheMouse(")
    lifted = body.index("if (bLifted)")
    assert "FScreen::HeldSlotToDraw(Inventory) != INDEX_NONE" in body[:lifted]
    assert body.index("SetToolTipText(FText::GetEmpty());", lifted) < body.index("return;", lifted) < body.index("TooltipColumnsFor(")


def test_the_held_item_is_drawn_without_rebuilding_anything() -> None:
    """The item on the cursor follows the mouse every frame and builds nothing.

    Issue #878 draws a held item under the cursor and its slot as lifted. Both
    happen every frame the screen is open, and the trap beside them is issue
    #1192: a tool tip set every frame is a new tool tip object every frame,
    and Slate closes and re-opens it until it never shows. Building or adding
    a widget every frame would be the same mistake for the whole cell.

    SO THE PER-FRAME FUNCTION IS READ FOR WHAT IT MUST NOT DO, and the
    cell it writes is checked to be built once, with the tree, and to take no
    part in hit testing, or the cell under a held item could never show its own
    tool tip. No test can watch any of this draw, because the automation
    command passes -nullrhi (issue #559), so the source is what is checked.
    """
    text = read(WIDGET_CPP)

    for definition in ("::PlaceHeldItem(",):
        body = body_of(text, definition)
        for forbidden in ("ConstructWidget", "MakeCell(", "SetToolTip",
                          "AddChild", "RemoveFromParent"):
            assert forbidden not in body, (
                f"UCataclysmInventoryWidget{definition.rstrip('(')} calls "
                f"{forbidden}. It runs every frame the screen is open; building "
                f"a widget or setting a tool tip there rebuilds it every frame, "
                f"which is issue #1192's fault. Build the cell once in BuildTree "
                f"and only write its colour, text, opacity and translation.")

    build = body_of(text, "::BuildTree(")
    assert "MakeCell(/*bTakesPartInHitTesting=*/false)" in build, (
        "BuildTree no longer builds the item on the cursor as a cell that takes "
        "no part in hit testing. Drawn over the grid where the cursor is, a "
        "hit-testable one would be the widget under the cursor all the time an "
        "item is held, and the cell beneath would never show its tool tip.")

    # WHAT IS DRAWN, AND WHERE, ARE THE SCREEN'S JUDGEMENTS, which the
    # automation tests in CataclysmHeldItemTests.cpp cover.
    for call in ("FScreen::HeldSlotToDraw(", "FScreen::CellLookFor(",
                 "FScreen::TextShownFor(", "FScreen::LandingColourFor(",
                 "FScreen::HeldItemTopLeftFor("):
        assert call in text, (
            f"CataclysmInventoryWidget.cpp no longer calls {call.rstrip('(')}, "
            f"so the held item or the lifted cell is decided inside the widget, "
            f"where no test can reach it.")
    assert "SetRenderTranslation(" in body_of(text, "::PlaceHeldItem("), (
        "PlaceHeldItem no longer moves the item on the cursor with a render "
        "translation. Anything that moves it through layout lays the panel out "
        "again every frame the mouse moves.")
