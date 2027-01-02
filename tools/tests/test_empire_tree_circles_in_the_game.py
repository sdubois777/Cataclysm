"""The empire tree's circles in the game, and the one free respec: the owner's yes of 2026-12-30.

`docs/DECISIONS.md`, 2026-12-30, "The empire tree's circles open with the run's tier". A node works only while the run's
open tier is at least the tier of the circle it stands in; below it the node SLEEPS. It keeps its points, counts for
buying, and does nothing. `test_empire_tree_circles.py` checks the tree file and the generated column; this file reads
the C++ for what the game does with it:

1. ONE FILTER. `UCataclysmEmpireTree::WakingAllocation` takes the sleeping points out, and the game instance calls it
   in one place, `WakingEmpireTreeFor`. The two functions every reader of an effect asks, `EmpireTreeBonusesFor` and
   `EmpireTreePlayerBonusesFor`, read that and nothing else; no other source file works an effect out of a tree.
2. BUYING IS UNCHANGED: nothing that decides a purchase asks whether a node sleeps.
3. THE SCREEN: a sleeping node is drawn dim and says "Works from tier N. This run is in tier M."; the whole tree's line
   says how many points work now.
4. A LOAD returns the points of nodes the table no longer has and does nothing else to a tree, so an allocation whose
   line the moves of that day broke loses nothing.
5. ONE FREE RESPEC for every account and every Solo Self-Found character saved before that day; a new one has none.
   It passes no day, and it writes the run all the same, whose cities the respecced tree has just scaled.
6. THE TIER THAT IS OPEN, ASKED AT AN UNUSUAL MOMENT. A load makes the restored run the game's before the character
   goes back, because the character's load reads the tree. A practice fight's run opens what the campaign's run opens.

These read source text because no Unreal build runs in the Python suite. The behaviour is tested by the automation
tests named at the end, which this file only checks are declared.
"""

from __future__ import annotations

import csv
import io
import json
import pathlib
import re
import subprocess
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))
import the_doors_into_a_run as doors  # noqa: E402

SOURCE = REPO_ROOT / "game" / "Source"
GAME = SOURCE / "Cataclysm"
TREE_H = GAME / "Player" / "CataclysmEmpireTree.h"
TREE_CPP = GAME / "Player" / "CataclysmEmpireTree.cpp"
INSTANCE_H = GAME / "Player" / "CataclysmGameInstance.h"
INSTANCE_CPP = GAME / "Player" / "CataclysmGameInstance.cpp"
STATE_H = GAME / "Player" / "CataclysmPlayerState.h"
ROWS_H = GAME / "Data" / "CataclysmDataRows.h"
LAYOUT_H = GAME / "Interface" / "CataclysmEmpireTreeLayout.h"
LAYOUT_CPP = GAME / "Interface" / "CataclysmEmpireTreeLayout.cpp"
WIDGET_CPP = GAME / "Interface" / "CataclysmEmpireTreeWidget.cpp"
RECORDS_H = GAME / "Save" / "CataclysmSaveRecords.h"
GATHER_CPP = GAME / "Save" / "CataclysmSaveGather.cpp"
APPLY_CPP = GAME / "Save" / "CataclysmSaveApply.cpp"
LOAD_CPP = GAME / "Save" / "CataclysmSaveLoad.cpp"
CIRCLES_TESTS = GAME / "Tests" / "CataclysmEmpireTreeCirclesTests.cpp"
SCREEN_TESTS = GAME / "Tests" / "CataclysmEmpireTreeScreenTests.cpp"
AUTO_LOOT_TESTS = GAME / "Tests" / "CataclysmAutoLootTests.cpp"
FIXTURES = REPO_ROOT / "game" / "Tests" / "SaveFixtures"


def body(path: pathlib.Path, signature: str) -> str:
    return doors.flat(doors.braced_body(doors.code(path), signature, path.name))


def named_outside_the_tests(name: str) -> dict[str, int]:
    """How often each source file outside the tests names `name` as a whole word start, comments removed."""
    found: dict[str, int] = {}
    for path in sorted([*SOURCE.rglob("*.cpp"), *SOURCE.rglob("*.h")]):
        if "/Tests/" in path.as_posix():
            continue
        count = len(re.findall(r"(?<![A-Za-z_])" + re.escape(name), doors.code(path)))
        if count:
            found[path.relative_to(SOURCE).as_posix()] = count
    return found


def class_text(path: pathlib.Path, declaration: str) -> str:
    """A class or struct from its declaration to its closing brace, comments removed."""
    return doors.flat(doors.braced_body(doors.code(path), declaration, path.name))


# --------------------------------------------------------------------------
# 1. The one filter
# --------------------------------------------------------------------------

def test_the_node_row_holds_the_tier_and_a_table_without_the_column_reads_one() -> None:
    row = class_text(ROWS_H, "struct FCataclysmEmpireTreeNodeRow : public FTableRowBase")
    assert "int32 WorksFromTier = 1;" in row, (
        "the node row's tier defaults to 1, so a table asset made before the column existed has every node awake")
    assert "FMath::Clamp(Row->WorksFromTier, 1, UCataclysmEmpireRun::EverythingOpenTier) : 1;" in body(
        TREE_CPP, "int32 UCataclysmEmpireTree::WorksFromTier(")


def test_a_node_sleeps_while_the_open_tier_is_below_its_own() -> None:
    assert body(TREE_CPP, "bool UCataclysmEmpireTree::IsAsleep(") == (
        "{ return WorksFromTier(NodeTable, Node) > OpenTier; }")


def test_the_filter_takes_out_every_sleeping_node_and_the_extra_option_with_its_granter() -> None:
    waking = body(TREE_CPP, "FCataclysmPassiveAllocation UCataclysmEmpireTree::WakingAllocation(")
    assert waking.startswith("{ FCataclysmPassiveAllocation Waking = Allocation;"), "the filter works on a copy"
    assert "if (OpenTier >= UCataclysmEmpireRun::EverythingOpenTier) { return Waking; }" in waking
    assert ("Waking.Nodes.RemoveAll([NodeTable, OpenTier](const FCataclysmSpentNode& Spent) "
            "{ return IsAsleep(NodeTable, Spent.Node, OpenTier); });") in waking
    assert "Row->Effect == ECataclysmEmpireTreeEffect::ExtraEarlierMilestoneOption" in waking
    assert "bGranterAwake = !IsAsleep(NodeTable, FName(*Row->Node), OpenTier);" in waking
    assert ("if (!bGranterAwake || IsAsleep(NodeTable, Waking.ExtraOptionNode, OpenTier)) "
            "{ Waking.SetExtraOption(NAME_None, 0); }") in waking


def test_the_game_filters_in_one_place_with_the_tier_the_run_has_open() -> None:
    assert named_outside_the_tests("WakingAllocation(") == {
        "Cataclysm/Player/CataclysmEmpireTree.h": 1,  # the declaration
        "Cataclysm/Player/CataclysmEmpireTree.cpp": 1,  # the definition
        "Cataclysm/Player/CataclysmGameInstance.cpp": 1,  # the one call
    }
    one = body(INSTANCE_CPP, "bool UCataclysmGameInstance::WakingEmpireTreeFor(")
    assert ("OutWaking = UCataclysmEmpireTree::WakingAllocation(UCataclysmEmpireTree::LoadNodeTable(), "
            "UCataclysmEmpireTree::LoadEffectTable(), *Held.Allocation, OpenTierFor(WorldContext));") in one


def test_both_readers_of_an_effect_read_the_filtered_tree_and_nothing_else_reads_one() -> None:
    city = body(INSTANCE_CPP, "FCataclysmEmpireTreeBonuses UCataclysmGameInstance::EmpireTreeBonusesFor(")
    player = body(INSTANCE_CPP,
                  "FCataclysmEmpireTreePlayerBonuses UCataclysmGameInstance::EmpireTreePlayerBonusesFor(")
    for name, text, call in (
        ("EmpireTreeBonusesFor", city, "UCataclysmEmpireTree::CityBonusesFor( UCataclysmEmpireTree::LoadNodeTable(), "
                                       "UCataclysmEmpireTree::LoadEffectTable(), Waking);"),
        ("EmpireTreePlayerBonusesFor", player,
         "UCataclysmEmpireTree::PlayerBonusesFor(UCataclysmEmpireTree::LoadNodeTable(), "
         "UCataclysmEmpireTree::LoadEffectTable(), Waking);"),
    ):
        assert "if (!WakingEmpireTreeFor(WorldContext, Waking))" in text, f"{name} does not ask for the waking tree"
        assert call in text, f"{name} does not work its effects out of the waking tree"
        assert "Held.Allocation" not in text and "EmpireTreeHeldBy(" not in text, (
            f"{name} reads the whole tree as well, so a sleeping node's effect can reach a reader")

    # NOTHING ELSE WORKS AN EFFECT OUT OF A TREE. Every other reader asks one of the two functions above.
    assert named_outside_the_tests("CityBonusesFor(") == {
        "Cataclysm/Player/CataclysmEmpireTree.h": 1,
        "Cataclysm/Player/CataclysmEmpireTree.cpp": 1,  # the definition
        "Cataclysm/Player/CataclysmGameInstance.cpp": 1,  # EmpireTreeBonusesFor
    }
    assert named_outside_the_tests("PlayerBonusesFor(") == {
        "Cataclysm/Player/CataclysmEmpireTree.h": 1,
        # the definition, and RefusalForChoosingExtraOption: a question of BUYING, asked of the whole tree.
        "Cataclysm/Player/CataclysmEmpireTree.cpp": 2,
        "Cataclysm/Player/CataclysmGameInstance.cpp": 1,  # EmpireTreePlayerBonusesFor
    }
    assert "PlayerBonusesFor(NodeTable, EffectTable, Allocation)" in body(
        TREE_CPP, "FString UCataclysmEmpireTree::RefusalForChoosingExtraOption(")


def test_a_node_that_counts_a_branchs_points_is_given_the_waking_ones() -> None:
    """The count is made inside `CityBonusesFor`, from the allocation it is handed, which is the filtered one."""
    code = doors.flat(doors.code(TREE_CPP))
    assert "UCataclysmEmpireTree::SpentInBranch(NodeTable, Allocation, Row.StepBranch) / Row.StepPoints" in code
    city = body(TREE_CPP, "FCataclysmEmpireTreeBonuses UCataclysmEmpireTree::CityBonusesFor(")
    assert "TotalFor(NodeTable, *Row, Allocation, Points)" in city


def test_a_run_reads_its_bonuses_after_its_tier_is_known() -> None:
    """A run enters a new tier by being begun at it, and a loaded run by being rebuilt: both set what is open first."""
    begin = doors.flat(doors.game_instance_begin())
    assert begin.index("EmpireRun->bOpensWithTheTier = bOpensWithTheTier;") < begin.index("SetTreeBonuses("), (
        "a run the game begins is handed the tree's bonuses before it is known which tier it has open")
    assert "EmpireTreeBonusesFor(" in begin[begin.index("SetTreeBonuses("):][:200], (
        "the bonuses a run is begun with are not the ones the filter gives")

    load = doors.flat(doors.code(LOAD_CPP))
    assert load.index("Instance->EmpireRun = RestoredEmpire;") < load.index(
        "UCataclysmGameInstance::HandEmpireTreeBonusesToALoadedRun(&World);")
    assert "Run.bOpensWithTheTier = Record.bOpensWithTheTier;" in doors.flat(doors.code(APPLY_CPP))


# --------------------------------------------------------------------------
# 2. Buying is unchanged
# --------------------------------------------------------------------------

def test_nothing_that_decides_a_purchase_asks_whether_a_node_sleeps() -> None:
    for path, signature in (
        (TREE_CPP, "FString UCataclysmEmpireTree::RefusalForSpending("),
        (TREE_CPP, "bool UCataclysmEmpireTree::Spend("),
        (TREE_CPP, "bool UCataclysmEmpireTree::EdgesAllow("),
        (TREE_CPP, "bool UCataclysmEmpireTree::CapstoneThreshold("),
        (TREE_CPP, "int32 UCataclysmEmpireTree::SpentInBranch("),
        (INSTANCE_CPP, "bool UCataclysmGameInstance::BuyEmpireTreePoint("),
        (INSTANCE_CPP, "FString UCataclysmGameInstance::RefusalForBuyingEmpireTreePoint("),
    ):
        text = body(path, signature)
        for word in ("IsAsleep", "WakingAllocation", "WakingEmpireTreeFor", "SpentAwake", "OpenTier", "WorksFromTier"):
            assert word not in text, (
                f"{signature.split('::')[1]} names {word}: buying counts every point and a sleeping node can be bought")
    # The helpers that ask about sleep are named where they are defined, by the filter and by the screen. Nowhere else.
    assert named_outside_the_tests("IsAsleep(") == {
        "Cataclysm/Player/CataclysmEmpireTree.h": 1,
        "Cataclysm/Player/CataclysmEmpireTree.cpp": 6,  # its definition, WakingAllocation x3, SpentAwake, SleepingLine
    }


# --------------------------------------------------------------------------
# 3. The screen
# --------------------------------------------------------------------------

def test_a_sleeping_node_says_from_which_tier_it_works_and_which_the_run_is_in() -> None:
    line = body(TREE_CPP, "FString UCataclysmEmpireTree::SleepingLine(")
    assert line.startswith("{ if (!IsAsleep(NodeTable, Node, OpenTier)) { return FString(); }")
    assert 'TEXT("Works from tier %d. This run is in tier %d."), WorksFromTier(NodeTable, Node), FMath::Max(1, OpenTier)' \
        in line


def test_the_screen_says_it_in_the_detail_and_on_the_mark_before_a_point_is_spent() -> None:
    asked = ("UCataclysmEmpireTree::SleepingLine(NodeTable(), Node, UCataclysmGameInstance::OpenTierFor(Context()))")
    detail = body(WIDGET_CPP, "FText UCataclysmEmpireTreeWidget::DescriptionText(")
    assert asked in detail
    assert '+ (Sleeping.IsEmpty() ? FString() : TEXT(" ") + Sleeping)' in detail
    # THE DETAIL IS OF THE NODE HOVERED, which no point is spent to read.
    hovered = body(WIDGET_CPP, "void UCataclysmEmpireTreeWidget::HandleNodeHovered(")
    assert "LastTouched = Node;" in hovered and "ShowDescription();" in hovered
    assert "BuyPoint(" not in hovered and "TouchNode(" not in hovered

    mark = body(WIDGET_CPP, "void UCataclysmEmpireTreeWidget::DescribeNodeButton(")
    assert asked in mark
    assert "Button.SetMarkColour(UCataclysmEmpireTreeLayout::MarkColourFor(*Row, !Sleeping.IsEmpty()));" in mark
    assert 'Tip = Tip.IsEmpty() ? Sleeping : Tip + TEXT(" ") + Sleeping;' in mark
    # NOT DIMMED AS A NODE THAT CANNOT BE BOUGHT IS: the dimming still follows the refusal alone.
    assert "Button.SetDimmed(!Refusal.IsEmpty() && !bAwaitsChoice);" in mark


def test_a_sleeping_mark_is_its_kinds_colour_drawn_faint() -> None:
    assert "static constexpr float SleepingMarkOpacity = 0.35f;" in doors.flat(doors.code(LAYOUT_H))
    code = doors.flat(doors.code(LAYOUT_CPP))
    assert ("FLinearColor UCataclysmEmpireTreeLayout::MarkColourFor(const FCataclysmEmpireTreeNodeRow& Row, bool bAsleep) "
            "{ const FLinearColor Colour = MarkColourFor(Row); "
            "return bAsleep ? Colour.CopyWithNewOpacity(SleepingMarkOpacity) : Colour; }") in code


def test_the_whole_trees_line_says_how_many_points_work_now() -> None:
    line = body(LAYOUT_CPP, "FString UCataclysmEmpireTreeLayout::BranchLine(")
    assert 'TEXT("%s: %d point%s spent, %d work%s now"), *ViewLabel(View), SpentInTree' in line
    assert 'WorkingInTree, WorkingInTree == 1 ? TEXT("s") : TEXT("")' in line
    assert 'TEXT("%s: %d point%s spent here, %d in the whole tree")' in line, "a branch whose points all work"
    assert 'if (WorkingHere < SpentHere)' in line and 'spent here, %d work%s now; %d in the whole tree")' in line
    shown = body(WIDGET_CPP, "FText UCataclysmEmpireTreeWidget::BranchText(")
    assert "const int32 Open = UCataclysmGameInstance::OpenTierFor(Context());" in shown
    assert "UCataclysmEmpireTree::SpentAwake(NodeTable(), Allocation(), Open, ShownBranch)" in shown
    assert "UCataclysmEmpireTree::SpentAwake(NodeTable(), Allocation(), Open))" in shown
    awake = body(TREE_CPP, "int32 UCataclysmEmpireTree::SpentAwake(")
    assert ("if (Spent.Points > 0 && !IsAsleep(NodeTable, Spent.Node, OpenTier) "
            "&& (InBranch.IsEmpty() || BranchOf(NodeTable, Spent.Node) == InBranch)) { Sum += Spent.Points; }") in awake


# --------------------------------------------------------------------------
# 4. A load loses nothing
# --------------------------------------------------------------------------

def test_a_load_returns_retired_nodes_points_and_checks_no_line() -> None:
    """Edges are asked only when a point is spent, so points behind a line the moves broke stay and still work."""
    returned = body(TREE_CPP, "int32 UCataclysmEmpireTree::ReturnPointsOfRetiredNodes(")
    assert "FindNode(NodeTable, " in returned, "a node is retired when the table no longer has its row"
    for word in ("EdgesAllow", "EdgeTable", "RequiredPoints", "IsAsleep", "WorksFromTier"):
        assert word not in returned, f"ReturnPointsOfRetiredNodes names {word}: a load would take points for it"

    asked = {path: count for path, count in named_outside_the_tests("EdgesAllow(").items() if "EmpireTree" in path}
    assert asked == {
        "Cataclysm/Player/CataclysmEmpireTree.h": 1,
        "Cataclysm/Player/CataclysmEmpireTree.cpp": 2,  # its definition and RefusalForSpending
    }
    # THE TWO PLACES A SAVED TREE COMES BACK: the account record and a Solo Self-Found character's own.
    account = body(INSTANCE_CPP, "UCataclysmAccountSave* UCataclysmGameInstance::AccountFor(")
    assert "UCataclysmEmpireTree::ReturnPointsOfRetiredNodes(UCataclysmEmpireTree::LoadNodeTable()," in account
    apply = doors.flat(doors.code(APPLY_CPP))
    assert ("UCataclysmEmpireTree::ReturnPointsOfRetiredNodes(UCataclysmEmpireTree::LoadNodeTable(), "
            "State->EditOwnEmpireTree(),") in apply
    for text, where in ((account, "AccountFor"), (apply, APPLY_CPP.name)):
        for word in ("UCataclysmEmpireTree::Respec(", "RefusalForSpending(", "WakingAllocation("):
            assert word not in text, f"{where} names {word}: a load would change a tree for more than a retired node"


def test_the_moved_nodes_kept_their_row_names_in_the_table_the_game_reads() -> None:
    """A row name is what a save holds; a moved node that kept it is not retired by a load."""
    nodes = (REPO_ROOT / "game" / "Data" / "EmpireTreeNodes.csv").read_text(encoding="utf-8")
    tree = json.loads((REPO_ROOT / "docs" / "Empire_Development_Tree_Final.json").read_text(encoding="utf-8"))
    by_name = {node["data"]["name"]: node["id"] for node in tree["nodes"]}
    rows = {row["Name"]: row for row in csv.DictReader(io.StringIO(nodes))}
    before = subprocess.run(["git", "show", "f8f503ca6:game/Data/EmpireTreeNodes.csv"], cwd=REPO_ROOT,
                            capture_output=True, text=True, encoding="utf-8", check=False)
    for name, tier in (("Tool Maintenance", 3), ("Limited Knowledge", 3), ("Architectural Synergy", 3),
                       ("Tax Collection", 3), ("Apprentice Smith", 2), ("Heat Shielding", 1), ("Forge Upgrades", 1)):
        row = rows.get(by_name[name])
        assert row is not None and row["NodeName"] == name, f"{name} has no row of its own in EmpireTreeNodes.csv"
        assert int(row["WorksFromTier"]) == tier, f"{name} works from tier {row['WorksFromTier']}, not {tier}"
        # AND IT IS THE ROW NAME THE NODE HAD BEFORE THE MOVES, where git can still say (not in a shallow checkout).
        if before.returncode == 0:
            was = {old["Name"]: old["NodeName"] for old in csv.DictReader(io.StringIO(before.stdout))}
            assert was.get(by_name[name]) == name, f"{name} did not have the row name {by_name[name]} before the moves"


# --------------------------------------------------------------------------
# 5. The one free respec
# --------------------------------------------------------------------------

def test_a_record_without_the_value_has_one_free_respec_and_no_version_moved() -> None:
    account = class_text(RECORDS_H, "class CATACLYSM_API UCataclysmAccountSave")
    character = class_text(RECORDS_H, "class CATACLYSM_API UCataclysmCharacterSave")
    assert re.search(r"UPROPERTY\(SaveGame\b[^)]*\) int32 FreeEmpireTreeRespecs = 1;", account)
    assert re.search(r"UPROPERTY\(SaveGame\b[^)]*\) int32 PrivateFreeEmpireTreeRespecs = 1;", character)
    assert "static constexpr int32 SchemaVersionNow = 8;" in account
    assert "static constexpr int32 SchemaVersionNow = 19;" in character


def test_a_new_account_and_a_new_character_have_none() -> None:
    account = body(INSTANCE_CPP, "UCataclysmAccountSave* UCataclysmGameInstance::AccountFor(")
    assert "Fresh->FreeEmpireTreeRespecs = 0;" in account, "a new account record begins with no free respec"
    assert "int32 OwnFreeEmpireTreeRespecs = 0;" in doors.flat(doors.code(STATE_H))


def test_a_characters_own_free_respecs_are_saved_and_put_back() -> None:
    assert "Record.PrivateFreeEmpireTreeRespecs = State->GetOwnFreeEmpireTreeRespecs();" in doors.flat(
        doors.code(GATHER_CPP))
    assert "State->SetOwnFreeEmpireTreeRespecs(Record.PrivateFreeEmpireTreeRespecs);" in doors.flat(
        doors.code(APPLY_CPP))


def test_a_tree_saved_before_its_nodes_changed_has_one_free_respec_again() -> None:
    """Fourteen nodes do something else since 2027-01-01. A file that does not say which nodes its tree was saved with is older than that."""
    account = class_text(RECORDS_H, "class CATACLYSM_API UCataclysmAccountSave")
    character = class_text(RECORDS_H, "class CATACLYSM_API UCataclysmCharacterSave")
    assert re.search(r"UPROPERTY\(SaveGame\b[^)]*\) int32 EmpireTreeNodesMade = 1;", account)
    assert re.search(r"UPROPERTY\(SaveGame\b[^)]*\) int32 PrivateEmpireTreeNodesMade = 1;", character)
    loaded = body(INSTANCE_CPP, "UCataclysmAccountSave* UCataclysmGameInstance::AccountFor(")
    assert "Fresh->EmpireTreeNodesMade = UCataclysmEmpireTree::NodesMadeNow;" in loaded, "a new account has none"
    assert "GiveAFreeRespecForOlderNodes(Account->EmpireTreeNodesMade, Account->FreeEmpireTreeRespecs)" in loaded
    assert "GiveAFreeRespecForOlderNodes(NodesMade, State->EditOwnFreeEmpireTreeRespecs());" in doors.flat(doors.code(APPLY_CPP))
    assert "Record.PrivateEmpireTreeNodesMade = UCataclysmEmpireTree::NodesMadeNow;" in doors.flat(doors.code(GATHER_CPP)), (
        "without this a character would get a free respec at every load")


def test_the_tree_is_held_with_the_free_respecs_of_the_record_that_holds_it() -> None:
    held = body(INSTANCE_CPP, "bool UCataclysmGameInstance::EmpireTreeHeldBy(")
    assert "OutHeld.FreeRespecs = &State->EditOwnFreeEmpireTreeRespecs();" in held
    assert "OutHeld.FreeRespecs = &Account->FreeEmpireTreeRespecs;" in held
    struct = class_text(INSTANCE_H, "struct FCataclysmHeldEmpireTree")
    assert "int32* FreeRespecs = nullptr;" in struct
    assert "bool HasAFreeRespec() const { return FreeRespecs != nullptr && *FreeRespecs > 0; }" in struct


def test_the_free_respec_is_used_first_and_passes_no_day() -> None:
    respec = body(INSTANCE_CPP, "bool UCataclysmGameInstance::RespecEmpireTree(")
    assert "const bool bFree = Held.HasAFreeRespec();" in respec
    assert "RefusalForRespec(*Held.Allocation, bFree || Run != nullptr);" in respec, (
        "a free respec takes no days, so it needs no run to take them from")
    used = "if (bFree) { --*Held.FreeRespecs; }"
    days = "const int32 Days = bFree || Run == nullptr ? 0 : UCataclysmEmpireTree::RespecDays("
    passed = "if (Days > 0) { NamesBeforeTheDays = FCataclysmPlayLoopLog::NamesStanding(Run); TheDays = Run->AdvanceDays(Days); }"
    for needed in (used, days, passed):
        assert respec.count(needed) == 1, f"RespecEmpireTree holds {needed!r} {respec.count(needed)} times, not once"
    assert respec.index(used) < respec.index(days) < respec.index(passed), (
        "the free respec is not used before the days are worked out, so a paid one could be charged first")
    assert respec.count("AdvanceDays(") == 1, "days pass in a second place, which a free respec could reach"
    # NOTHING IS TOLD OF DAYS THAT DID NOT PASS: the account of them and what the screen keeps are for a paid one.
    told = respec[respec.index("if (Days > 0) { FCataclysmPlayLoopLog::Say(FCataclysmPlayLoopLog::AwayAccount("):]
    told = told[:told.index("}") + 1]
    assert "KeepCapitalDays(" in told, f"the days' account is not kept for the screen beside where it is said: {told}"
    assert respec.count("FCataclysmPlayLoopLog::AwayAccount(") == 1 and respec.count("KeepCapitalDays(") == 1, (
        "the days are told in a second place, which a free respec could reach")
    assert "if (Days <= 0)" not in respec and respec.count("return true;") == 1, (
        "a free respec leaves by a way of its own again, which is how it came to write no run")
    assert "OutDays = Days;" in respec


def test_a_free_respec_writes_the_run_too() -> None:
    """It passes no day, but the tree it hands over scales every city's defence and population (issue #2859)."""
    respec = body(INSTANCE_CPP, "bool UCataclysmGameInstance::RespecEmpireTree(")
    saved = ("NoteTheEmpireTreeChanged(WorldContext, Held); if (Run != nullptr) { UCataclysmSaveWriter::NoteTriggerIn("
             "CataclysmGameInstanceEmpireTree::WorldOf(WorldContext), ECataclysmSaveTrigger::EmpireTreeRespecced); } "
             "return true; }")
    assert respec.endswith(saved), (
        "every respec that is done, free or paid, must end by writing the record that holds the tree and then the run "
        f"record when there is a run; RespecEmpireTree ends: ...{respec[-260:]}")
    assert respec.count("ECataclysmSaveTrigger::EmpireTreeRespecced") == 1
    handed = respec.index("RefreshEmpireTreeBonuses(WorldContext);")
    assert handed < respec.index(saved), "the run is written before the respecced tree has scaled its cities"
    # AND THAT TRIGGER ONLY WRITES: nothing outside the save's own files asks for it, so a free respec says and charges
    # nothing by raising it.
    readers = {name: count for name, count in named_outside_the_tests("ECataclysmSaveTrigger::EmpireTreeRespecced").items()
               if not name.startswith("Cataclysm/Save/CataclysmSaveTriggers.")}
    assert readers == {"Cataclysm/Player/CataclysmGameInstance.cpp": 1}, (
        f"something besides the save's trigger table now reads the respec's trigger: {readers}. If it tells of days or "
        "takes any, a free respec must not raise it")


# --------------------------------------------------------------------------
# 6. The tier that is open, asked at an unusual moment
# --------------------------------------------------------------------------

def test_a_load_makes_the_restored_run_the_games_before_the_character_goes_back() -> None:
    """`CharacterInto` measures a Consumption mark of the old limits with Residue Protocols, a node of circle 4."""
    apply = body(APPLY_CPP, "bool FCataclysmSaveApply::CharacterInto(")
    assert "!Record.bMarkIsOfTheLimitsOf20261230" in apply and "UCataclysmWearing::CountedWornResidue(" in apply, (
        "the character's load no longer measures a mark of the old limits, so this test's reason is gone")

    load = body(LOAD_CPP, "FCataclysmLoadReport FCataclysmSaveLoad::CharacterAndRun(")
    held = "UCataclysmEmpireRun* HeldBefore = Instance->EmpireRun.Get();"
    given = "Instance->EmpireRun = RestoredEmpire;"
    character = "if (!FCataclysmSaveApply::CharacterInto(*SavedCharacter, Character, Report.SkillsRefused, Why))"
    back = "Instance->EmpireRun = HeldBefore; return Refused("
    for needed in (held, given, character, back):
        assert load.count(needed) == 1, f"CharacterAndRun holds {needed!r} {load.count(needed)} times, not once"
    assert load.index(held) < load.index(given) < load.index(character) < load.index(back), (
        "the restored run must be the game's before the character goes back, and the run held before must come back "
        "when the character refuses")
    assert load.index("FCataclysmSaveApply::RunInto(") < load.index(given), (
        "the run is made the game's before it was restored, so one that refuses would be held")
    # NOTHING ELSE BETWEEN THE REFUSAL AND THE CHARACTER: the pointer is put back in the refusal's own braces.
    refusal = load[load.index(character):load.index(back) + len(back)]
    assert refusal == f"{character} {{ {back}", f"something stands between the refusal and the run put back: {refusal}"


def test_a_practice_fights_run_opens_what_the_campaigns_run_opens() -> None:
    """Ruled 2026-12-30: a practice is fought with the character as it stands in its campaign."""
    run_h = doors.flat(doors.code(SOURCE / "CataclysmEmpire" / "Empire" / "CataclysmEmpireRun.h"))
    assert "int32 OpenTierOfTheCampaign = 0;" in run_h, "every other run must answer for itself: 0"
    run_cpp = SOURCE / "CataclysmEmpire" / "Empire" / "CataclysmEmpireRun.cpp"
    assert body(run_cpp, "int32 UCataclysmEmpireRun::OpenTier(") == (
        "{ return OpenTierOfTheCampaign > 0 ? FMath::Min(OpenTierOfTheCampaign, EverythingOpenTier) : "
        "OpenTierFor(DifficultyTier, bOpensWithTheTier); }")

    practice = body(INSTANCE_CPP, "UCataclysmEmpireRun* UCataclysmGameInstance::BeginAPracticeRun(")
    read = "const int32 OpenInTheCampaign = UCataclysmEmpireRun::OpenTierOf(EmpireRun.Get());"
    assert practice.count(read) == 1, "a practice run no longer reads what the run it replaces has open"
    assert practice.index(read) < practice.index("BeginACharactersEmpireRunFacing("), (
        "what the campaign's run opens is read after the practice run has replaced it")
    assert practice.rstrip(" }").endswith("{Cataclysm}, true, OpenInTheCampaign);"), (
        f"the practice run is not handed what the campaign's run opens: {practice}")

    begin = doors.flat(doors.game_instance_begin())
    sets = "EmpireRun->OpenTierOfTheCampaign = OpenTierOfTheCampaign;"
    assert begin.count(sets) == 1 and begin.index(sets) < begin.index("EmpireRun->SetTreeBonuses("), (
        "the practice run must know what it opens BEFORE the tree's bonuses are read")
    # NOBODY ELSE SETS IT, and nothing saves it: nothing of a practice fight is saved.
    assert named_outside_the_tests("OpenTierOfTheCampaign") == {
        "Cataclysm/Player/CataclysmGameInstance.cpp": 3, "Cataclysm/Player/CataclysmGameInstance.h": 1,
        "CataclysmEmpire/Empire/CataclysmEmpireRun.cpp": 2, "CataclysmEmpire/Empire/CataclysmEmpireRun.h": 1}


def test_the_button_says_respec_free() -> None:
    label = body(LAYOUT_CPP, "FString UCataclysmEmpireTreeLayout::FreeRespecLabel(")
    assert label == ('{ return bAwaitingTheSecondPress ? FString(TEXT("Press again to respec: free")) '
                     ': FString(TEXT("Respec: free")); }')
    shown = body(WIDGET_CPP, "FText UCataclysmEmpireTreeWidget::RespecText(")
    assert "UCataclysmEmpireTreeLayout::FreeRespecLabel(bAwaitingTheSecondRespecPress)" in shown
    assert "HasAFreeRespec()" in shown


def test_the_example_save_files_hold_the_values() -> None:
    account = (FIXTURES / "Account_v8.json").read_text(encoding="utf-8")
    character = (FIXTURES / "Character_v19.json").read_text(encoding="utf-8")
    # ONE TAB AND THE WHOLE LINE: the automation test takes this very line out to make a file of before 2026-12-30.
    assert account.count('\t"FreeEmpireTreeRespecs": 1,\n') == 1
    assert character.count('\t"PrivateFreeEmpireTreeRespecs": 1,\n') == 1
    assert json.loads(account)["FreeEmpireTreeRespecs"] == 1
    assert json.loads(character)["PrivateFreeEmpireTreeRespecs"] == 1


# --------------------------------------------------------------------------
# The automation tests named for these rules
# --------------------------------------------------------------------------

# --------------------------------------------------------------------------
# 7. Across the two parts of 2026-12-30: Hunting Grounds
# --------------------------------------------------------------------------

def test_hunting_grounds_stands_in_circle_3_and_the_dungeon_reads_it_through_the_filter() -> None:
    """So it raises no enemy's rank in a run of tier 1 or 2 that opens with its tier, and does from tier 3."""
    with (REPO_ROOT / "game" / "Data" / "EmpireTreeNodes.csv").open(encoding="utf-8", newline="") as handle:
        rows = {row["Name"]: row for row in csv.DictReader(handle)}
    assert "basic_expl_t3g" not in rows, "Charted Shortcuts' row is back; its points were returned on 2026-12-30"
    assert rows["basic_expl_t3h"]["NodeName"] == "Hunting Grounds"
    assert rows["basic_expl_t3h"]["WorksFromTier"] == "3", (
        "Hunting Grounds stands where Charted Shortcuts stood, between the circles at 410 and 540")
    # AND LORDS OF THE DEEP in circle 4, on the key Collapsed Passages had until 2027-01-01.
    assert (rows["basic_expl_t4f"]["NodeName"], rows["basic_expl_t4f"]["WorksFromTier"]) == ("Lords of the Deep", "4")
    with (REPO_ROOT / "game" / "Data" / "EmpireTreeEffects.csv").open(encoding="utf-8", newline="") as handle:
        effects = [row for row in csv.DictReader(handle) if row["Node"] == "basic_expl_t3h"]
    assert [(row["Effect"], row["PerPoint"]) for row in effects] == [("CommonEnemiesRaised", "0.025")]

    # ONE READER OF THE SHARE, the dungeon's, and it asks the game instance, which filters by the tier that is open.
    mode_cpp = GAME / "Dungeon" / "CataclysmDungeonGameMode.cpp"
    readers = {name: count for name, count in named_outside_the_tests("CommonEnemiesRaised").items()
               if "EmpireTree" not in name and "DataRows" not in name}
    mode = doors.flat(doors.code(mode_cpp))
    assert "EmpireTreePlayerBonusesHere().CommonEnemiesRaised" in mode, (
        f"the dungeon no longer reads Hunting Grounds' share where this expects; it is named in {readers}")
    assert mode.count("PlayerBonusesFor(") == mode.count("UCataclysmGameInstance::EmpireTreePlayerBonusesFor("), (
        "the dungeon's game mode works a player bonus out of a tree itself, past the filter")
    here = body(mode_cpp, "FCataclysmEmpireTreePlayerBonuses ACataclysmDungeonGameMode::EmpireTreePlayerBonusesHere(")
    assert here.endswith("return UCataclysmGameInstance::EmpireTreePlayerBonusesFor(this); }"), (
        f"the dungeon's bonuses are no longer the filtered ones: {here}")
    filtered = body(INSTANCE_CPP, "FCataclysmEmpireTreePlayerBonuses UCataclysmGameInstance::EmpireTreePlayerBonusesFor(")
    assert "WakingEmpireTreeFor(WorldContext, " in filtered


def test_the_automation_tests_named_for_the_rules_exist() -> None:
    for path, names in (
        (CIRCLES_TESTS, (
            "Cataclysm.EmpireTreeCircles.ANodeWorksFromTheTierOfItsCircle",
            "Cataclysm.EmpireTreeCircles.ASleepingNodeIsTakenOutBeforeAnyEffectIsRead",
            "Cataclysm.EmpireTreeCircles.ImperialProwesssExtraOptionSleepsWithTheMilestoneThatGrantsIt",
            "Cataclysm.EmpireTreeCircles.TheGameReadsTheTreeForTheTierTheRunHasOpenAndBuyingIsUnchanged",
            "Cataclysm.EmpireTreeCircles.PointsBehindALineTheMovesBrokeAreKeptAndStillWork",
            "Cataclysm.EmpireTreeCircles.AnAccountOrCharacterSavedBeforeTheCirclesHasOneFreeRespec",
            "Cataclysm.EmpireTreeCircles.TheFreeRespecCostsNoDaysAndIsUsedFirst",
            "Cataclysm.EmpireTreeCircles.AFreeRespecWritesTheRunItsCitiesWereScaledIn",
            "Cataclysm.EmpireTreeCircles.AMarkOfTheOldLimitsIsMeasuredWithTheTreeTheLoadedRunHasOpen",
            "Cataclysm.EmpireTreeCircles.APracticeFightOpensWhatTheCampaignsRunOpens",
            "Cataclysm.EmpireTreeCircles.HuntingGroundsRaisesNoEnemysRankBeforeTier3",
        )),
        (SCREEN_TESTS, (
            "Cataclysm.EmpireTreeScreen.ASleepingNodeIsDrawnDimAndSaysFromWhichTierItWorks",
            "Cataclysm.EmpireTreeScreen.TheFreeRespecSaysFreeAndPassesNoDay",
        )),
    ):
        tests = path.read_text(encoding="utf-8")
        for name in names:
            assert tests.count(f'"{name}"') == 1, f"{name} is not declared once in {path.name}"


def test_the_auto_loot_scene_has_a_run_with_every_circle_open() -> None:
    """Auto-Loot works from tier 4, and a scene without a run reads the tree as in tier 1, where it sleeps."""
    scene = AUTO_LOOT_TESTS.read_text(encoding="utf-8").replace("\r\n", "\n")
    assert "Run->Begin(/* InSeed */ 2741, ECataclysmSurgeMode::Static, /* LethalityRung */ 0);" in scene
    assert "Out.Instance->EmpireRun = Run;" in scene
    assert "bOpensWithTheTier" not in doors.code(AUTO_LOOT_TESTS), (
        "the scene's run is begun bare, as a run saved before 2026-12-30 loads, which has everything open")
