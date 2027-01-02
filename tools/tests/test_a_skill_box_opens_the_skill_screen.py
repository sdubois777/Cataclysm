"""A press on a skill box opens the skill screen, the bar names K, and a new weapon's skills are told (issue #837).

WHY THIS EXISTS. Slice 2 of the skill selection plan, approved by the project owner on 2026-11-24 ("Approve all three
(Recommended)", Q2, Q3 and Q4). The plan found that nothing on screen named the skill screen's key: the owner's logs held
62 passive and attribute point lines and no skill chosen in five days.

WHAT IS CHECKED, by reading the C++ with comments removed, because a test world has no viewport to press in and no
screen to draw on:

  1. the left press asks for a skill box FIRST, before the interface test, and when it finds one opens the screen and
     returns, so the press is neither a move nor a swing;
  2. opening from the bar never closes the screen, and selects the key;
  3. K is the key `tools/generate_input_assets.py` binds to `IA_ToggleSkillAssignment` in both control schemes, and
     the bar's line says K;
  4. the heads-up display draws the bar's line and the skill pool's notice;
  5. the pawn says what a change of gear added only for a change of gear, never for a load, and a pool skill that is
     not built yet is marked on the screen.

WHAT IS NOT. What the notice says and what the key lookup answers: the `Cataclysm.SkillBar.` and
`Cataclysm.SkillDefaults.` automation tests check those.
"""

from __future__ import annotations

import ast
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "tests"))

from test_the_play_loop_is_logged_at_each_step import function_body, read_code  # noqa: E402

SOURCE = ROOT / "game" / "Source" / "Cataclysm"
CONTROLLER = SOURCE / "Player" / "CataclysmPlayerController.cpp"
FLOOR_MAP = SOURCE / "Interface" / "CataclysmFloorMap.cpp"
HUD = SOURCE / "Interface" / "CataclysmHUD.cpp"
BAR = SOURCE / "Interface" / "CataclysmSkillBar.cpp"
PAWN = SOURCE / "Character" / "CataclysmPlayerCharacter.cpp"
SCREEN = SOURCE / "Interface" / "CataclysmSkillAssignmentWidget.cpp"
INPUTS = ROOT / "tools" / "generate_input_assets.py"


def test_a_press_on_a_skill_box_is_asked_first_and_goes_no_further() -> None:
    code = read_code(CONTROLLER)
    press = function_body(code, "void ACataclysmPlayerController::Input_MoveToCursorStarted()")
    # ASKED THROUGH `SkillBoxUnderCursor` since the screen-key audit of 2026-12-13, which the paused route in
    # `InputKey` asks too; it is what calls `SkillBoxKeyAt`.
    under = function_body(code, "ECataclysmAbilitySlot ACataclysmPlayerController::SkillBoxUnderCursor()")
    assert "SkillBoxKeyAt(" in under, "SkillBoxUnderCursor no longer asks the skill bar's boxes"
    asked = press.find("SkillBoxUnderCursor()")
    interface = press.find("bPressBeganOnInterface = CursorIsOverInterface() || HoldsAPieceOnTheCursor();")
    assert asked != -1, "the left press no longer asks whether it landed on a skill box"
    assert interface != -1 and asked < interface, (
        "the left press asks the interface test before the skill bar, which the heads-up display draws and the "
        "interface test does not see")
    opened = press.find("OpenSkillAssignmentOn(Box); return;", asked)
    assert opened != -1 and opened < interface, (
        "a press on a skill box no longer opens the screen and returns, so it would also move or swing")


def test_opening_from_the_bar_never_closes_the_screen_and_selects_the_key() -> None:
    body = function_body(read_code(CONTROLLER), "bool ACataclysmPlayerController::OpenSkillAssignmentOn(")
    assert "if (!SkillAssignmentScreen || !SkillAssignmentScreen->IsInViewport()) { ToggleSkillAssignment(); }" in body, (
        "OpenSkillAssignmentOn toggles the screen without asking whether it is open, so a second click would close it")
    assert "SkillAssignmentScreen->SelectSlot(Key);" in body, "OpenSkillAssignmentOn no longer selects the key"


def _mappings() -> dict[str, list]:
    found = {}
    for node in ast.parse(INPUTS.read_text(encoding="utf-8")).body:
        if (isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name)
                and node.targets[0].id in ("MOUSE_MAPPINGS", "KEYBOARD_MAPPINGS")):
            found[node.targets[0].id] = ast.literal_eval(node.value)
    return found


def test_k_opens_the_skill_screen_and_the_bar_says_so() -> None:
    mappings = _mappings()
    assert set(mappings) == {"MOUSE_MAPPINGS", "KEYBOARD_MAPPINGS"}, "the input generator's two schemes were not found"
    for scheme, rows in mappings.items():
        keys = sorted({key for action, key, _ in rows if action == "IA_ToggleSkillAssignment"})
        assert keys == ["K"], f"{scheme} binds IA_ToggleSkillAssignment to {keys}, and the bar says K"
    assert 'UCataclysmSkillBar::OpenScreenHint = TEXT("K: skills");' in read_code(BAR), (
        "the bar's line no longer says K")


def test_the_display_draws_the_bars_line_and_the_notice() -> None:
    hud = read_code(HUD)
    # PLACED BY THE BAR SINCE 2026-12-16, beside the boxes rather than above them: the display draws what
    # `ScreenHintFor` places, and that places `OpenScreenHint`.
    assert "UCataclysmSkillBar::ScreenHintFor(" in function_body(hud, "void ACataclysmHUD::DrawSkillBar()"), (
        "the skill bar no longer draws the line naming K")
    placed = function_body(read_code(BAR), "FCataclysmPlacedText UCataclysmSkillBar::ScreenHintFor(")
    assert "Hint.Text = OpenScreenHint;" in placed, "the line beside the bar no longer names K"
    assert "DrawSkillPoolNotice();" in hud, "the heads-up display no longer draws the skill pool's notice"


def test_the_click_and_the_drawing_ask_one_scale() -> None:
    """A CLICK FINDS THE BOX THE PLAYER SEES only while both ask the bar's one scale (2026-12-16): the Unreal test
    `Cataclysm.SkillBar.AtScaleTwoTheBoxesAreTwiceTheSizeAndAClickStillFindsEachKey` holds the geometry at a scale,
    and this holds that the drawing and the click are given the same one."""
    drawn = function_body(read_code(HUD), "void ACataclysmHUD::DrawSkillBar()")
    clicked = function_body(read_code(CONTROLLER), "ECataclysmAbilitySlot ACataclysmPlayerController::SkillBoxKeyAt(")
    assert "UCataclysmSkillBar::ScaleFor(Canvas->SizeX, Canvas->SizeY)" in drawn, "the bar is drawn at a scale of its own"
    assert "UCataclysmSkillBar::ScaleFor(Viewport.X, Viewport.Y)" in clicked, (
        "a click on the bar is looked up at a scale other than the one the bar is drawn at")


def test_the_lines_above_the_bar_and_the_floor_map_ask_one_question() -> None:
    """WHILE THE TAB MAP IS DRAWN, NOTHING IS STACKED ABOVE THE BAR (the coordinating session, 2026-12-16). The Unreal
    test `Cataclysm.SkillBar.WhileTheFloorMapIsDrawnNothingIsStackedAboveTheBar` holds what the stack does with the
    answer; this holds that the bar and the map are given the same answer, from one function."""
    hud = read_code(HUD)
    asked = function_body(hud, "bool ACataclysmHUD::IsTheFloorMapDrawn()")
    assert "UCataclysmFloorMap::ShouldDraw(Controller->IsFloorMapShown(), bHasFloor, Controller->IsAFullScreenOpen())" in (
        asked), "whether the map is drawn is no longer the floor map's own ShouldDraw"
    drawn = function_body(hud, "void ACataclysmHUD::DrawFloorMap()")
    assert "if (!IsTheFloorMapDrawn())" in drawn, "the floor map decides it is drawn by a question of its own"
    bar = function_body(hud, "void ACataclysmHUD::DrawSkillBar()")
    assert "UCataclysmSkillBar::StackAboveUnlessTheMapIsDrawn( IsTheFloorMapDrawn()," in bar, (
        "the lines above the bar are drawn without asking whether the floor map is")
    assert "UCataclysmSkillBar::StackAbove(" not in bar, "the bar stacks lines above itself without asking about the map"


def test_an_edge_marks_chevron_reaches_as_far_as_the_bars_map_check_says() -> None:
    """THE BAR'S MAP CHECK WORKS OUT HOW FAR A CHEVRON REACHES OUTSIDE THE SQUARE from this expression:
    `Cataclysm.SkillBar.TheBoxesAndNamesStayClearOfTheFloorMapAndItsEdgeMarks` uses `MarkSize / 2 + EdgeChevronPx + 2`
    for the stairs, what holds them, Legendary drops, the coffin of Funereal Procession, the wagon of Supply Lines, the
    marked prey and the last enemies of a floor.
    A chevron drawn further out would leave that test passing."""
    drawn = function_body(read_code(HUD), "void ACataclysmHUD::DrawFloorMap()")
    assert "Chevron(At + Out * (MarkSize * 0.5f + Size + 2.0f * Scale), Size, Colour);" in drawn, (
        "an edge mark's chevron is drawn somewhere the skill bar's map check does not know about")
    assert "const float Size = Map::EdgeChevronPxAt1080 * Scale;" in drawn
    for mark in ("Map::ExitMarkerPxAt1080", "Map::ObjectiveMarkerPxAt1080", "Map::DropMarkerPxAt1080",
                 "Map::ProcessionMarkerPxAt1080", "Map::SupplyWagonMarkerPxAt1080", "Map::MarkedPreyMarkerPxAt1080",
                 "Map::TheRestMarkerPxAt1080"):
        assert mark in drawn, f"{mark} no longer sizes a mark the map check counts"
    assert drawn.count("EdgeChevron(At, bOnTheEdge, Size,") == 8, (
        "a mark other than the stairs, what holds them, Legendary drops, the coffin, the wagon, the marked prey, the last "
        "enemies and the siege's weapons, which are as large as what holds them, now carries an edge chevron; add its size to "
        "UCataclysmFloorMap::EdgeMarkReachPx")
    reach = function_body(read_code(FLOOR_MAP), "float UCataclysmFloorMap::EdgeMarkReachPx()")
    for mark in ("Exit", "Objective", "Drop", "Procession", "SupplyWagon", "MarkedPrey", "TheRest"):
        assert f"{mark}MarkerPxAt1080" in reach, f"the reach of an edge mark no longer counts {mark}MarkerPxAt1080"


def test_a_change_of_gear_tells_and_a_load_does_not() -> None:
    changed = function_body(read_code(PAWN), "void ACataclysmPlayerCharacter::OnEquipmentChanged()")
    assert "NoteSkillsAddedToThePool(PoolBefore, TypesBefore);" in changed, (
        "a change of gear no longer says what it added to the skill pool")
    assert "!(Equipment && Equipment->IsAnnouncingARestore())" in changed, (
        "the notice is no longer held back for a load, whose one announcement comes through the same handler")
    label = function_body(read_code(SCREEN), "void UCataclysmSkillAssignmentWidget::DescribePoolButton(")
    assert "if (!UCataclysmWeaponSkills::IsBuilt(Skill)) { Label += NotBuiltYetMark; }" in label, (
        "a pool skill that is not built yet is no longer marked on the screen")


def test_a_paused_press_asks_for_a_skill_box_before_the_inventory() -> None:
    """THE SAME ORDER WHILE A MENU SCREEN PAUSES THE DUNGEON, where `InputKey` reads the press itself (2026-12-13)."""
    key = function_body(read_code(CONTROLLER), "bool ACataclysmPlayerController::InputKey(")
    asked = key.find("SkillBoxUnderCursor()")
    inventory = key.find("IsTheInventoryScreenOpen() && (CursorIsOverInterface()")
    assert asked != -1, "a paused left press no longer asks whether it landed on a skill box"
    assert inventory != -1 and asked < inventory, "a paused left press asks the inventory before the skill bar"
    assert key.find("OpenSkillAssignmentOn(Box);", asked) < inventory, (
        "a paused press on a skill box no longer opens the screen before the inventory is asked")
