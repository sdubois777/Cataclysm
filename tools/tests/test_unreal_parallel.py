"""An Unreal run, in one editor or in several, runs every test exactly once, or fails and says which it did not.

NO EDITOR STARTS HERE. `Editors` stands in for them: it reads the command that would have started one, picks the tests
that command's filter names from a small suite, and writes the log and the Saved folder an editor would. `conftest.py`
replaces what starts a real one with a function that raises, for every Python test. The lines a stand-in writes have the
shape of the 2026-12-21 whole run's log, except the engine's answer to `Automation List`.
"""

from __future__ import annotations

import inspect
import pathlib
import re
import sys

import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

import unreal_build  # noqa: E402
import unreal_parallel  # noqa: E402
from unreal_parallel import CannotDivide, Share, Times, Unit, shares  # noqa: E402

SUITE = tuple(f"Cataclysm.{group}.{test}" for group, count in (("Alpha", 9), ("Beta", 6), ("Gamma", 5), ("Delta", 4))
              for test in (f"Test{letter}DoesItsWork" for letter in "ABCDEFGHI"[:count]))

#: A group whose own name ends in "Cataclysm", as `Cataclysm.CreatureCataclysm.` does: "Cataclysm.A" is inside one of
#: its tests' names, and "Cataclysm.B" inside the other's.
ENDS_IN_CATACLYSM = ("Cataclysm.OtherCataclysm.AlphaIsInThisName", "Cataclysm.OtherCataclysm.BetaIsInThisOne")


def engine_picks(names, filters: str) -> list[str]:
    """What the ENGINE runs for `Automation RunTests <filters>`: a test whose full name holds one of them ANYWHERE,
    whatever the case. Measured 2026-12-21 on four editors' filters and the 8,116 tests they ran. Written out here and
    not asked of `unreal_parallel`, so a wrong idea there cannot make its own tests pass: one did."""
    return [name for name in names if any(one.lower() in name.lower() for one in filters.split("+"))]


# ---------------------------------------------------------------------------
# Dividing the tests
# ---------------------------------------------------------------------------

def picked(share: Share, names) -> set[str]:
    return set(engine_picks(names, share.filter))


@pytest.mark.parametrize("processes", [2, 4, 6, 8])
def test_every_declared_test_is_picked_by_exactly_one_editors_filter(processes: int) -> None:
    """On the real tree and the real times. Counted from the filters, not from what the shares say they hold."""
    declared = unreal_build.declared_tests()
    divided = shares("Cataclysm", declared, unreal_parallel.read_times(), processes)
    assert len(divided) == processes
    filters = [picked(share, declared) for share in divided]
    assert sum(len(some) for some in filters) == len(declared) and set().union(*filters) == set(declared)
    assert [set(share.names) for share in divided] == filters


def test_the_real_division_is_balanced_by_the_recorded_times() -> None:
    """The editor with the most recorded time has at most a tenth more than an equal share. CONTROL: dealing the same
    units out in name order, without their times, does not reach that."""
    declared, times = unreal_build.declared_tests(), unreal_parallel.read_times()
    divided = shares("Cataclysm", declared, times, 6)
    equal = sum(share.seconds for share in divided) / 6
    assert max(share.seconds for share in divided) < equal * 1.1
    every = sorted((unit for share in divided for unit in share.units), key=lambda unit: unit.filter)
    in_order = [Share(tuple(every[start::6])) for start in range(6)]
    assert max(share.seconds for share in in_order) > equal * 1.1


def test_a_name_that_is_the_start_of_another_stays_with_it() -> None:
    names = ("Cataclysm.Death.Clears", "Cataclysm.Death.ClearsToo", "Cataclysm.Death.Other")
    cut = unreal_parallel.units("Cataclysm.", names, Times(1.0), 0.1)
    assert sorted(unit.names for unit in cut) == [names[:2], names[2:]], cut


#: The tests that ran in two of the four editors of the whole run at commit 6410aded9, 2026-12-21: "Cataclysm.A",
#: "Cataclysm.I" and "Cataclysm.T" are inside their names as well as "Cataclysm.Cr".
RAN_TWICE = tuple("Cataclysm.CreatureCataclysm." + name for name in (
    "ACreatureARuleRaisesInAWarDungeonDealsWar",
    "ADeathDungeonsCreaturesDealDeathAndDrawOnlyDeathAndGenericModifiers",
    "ADemonicDungeonsCreaturesStayDemonicAndDrawWhatTheyDrewBefore",
    "AFallenCitysCreaturesTakeTheCataclysmThatFelledItsCity",
    "InADeathDungeonSoulHarvestFeedsTheDungeonsOwnCreatures",
    "TheBriefCarriesTheSenderAndDeathHasTheWraithWhereTheOthersHaveTheHellhound",
    "TheCorruptedStalkerAndTheDoubleDealTheirBuildsDamageType",
    "TheGatekeepersCalledImpsTakeItsCataclysm"))


@pytest.mark.parametrize("processes", [2, 4])
def test_the_eight_tests_that_ran_in_two_editors_run_in_one(processes: int) -> None:
    others = ("Cataclysm.Archer.One", "Cataclysm.Imp.One", "Cataclysm.Town.One", "Cataclysm.Slow.One", "Cataclysm.Slow.Two")
    # The slow tests leave every quick group whole, so "Cataclysm.A", "Cataclysm.I" and "Cataclysm.T" are filters.
    times = Times(0.01, {"Cataclysm.Slow.One": 5.0, "Cataclysm.Slow.Two": 5.0})
    divided = shares("Cataclysm", (*RAN_TWICE, *others), times, processes)
    filters = "+".join(share.filter for share in divided).split("+")
    assert {"Cataclysm.A", "Cataclysm.I", "Cataclysm.T"} <= set(filters), "or this tests nothing"
    editors_running = {name: sum(name in picked(share, RAN_TWICE) for share in divided) for name in RAN_TWICE}
    assert editors_running == dict.fromkeys(RAN_TWICE, 1)


def test_a_narrower_prefix_runs_what_one_editor_would_run_for_it() -> None:
    """The engine picks "Cataclysm.Alpha" inside another group's names as well, so several editors must."""
    names = (*SUITE, *ENDS_IN_CATACLYSM)
    divided = shares("Cataclysm.Alpha+Cataclysm.Gamma.", names, Times(), 4)
    every = [name for share in divided for name in picked(share, names)]
    assert len(divided) > 1 and sorted(every) == sorted(engine_picks(names, "Cataclysm.Alpha+Cataclysm.Gamma."))
    assert ENDS_IN_CATACLYSM[0] in every


def test_a_narrower_prefix_is_divided_without_picking_a_test_outside_it() -> None:
    divided = shares("Cataclysm.Alpha.+Cataclysm.Beta.+Cataclysm.Beta.TestA", SUITE, Times(), 3)
    assert set().union(*(picked(share, SUITE) for share in divided)) == {
        name for name in SUITE if ".Alpha." in name or ".Beta." in name}
    assert sum(len(picked(share, SUITE)) for share in divided) == 15


def test_the_same_names_and_times_give_the_same_division_in_any_order() -> None:
    assert ([share.filter for share in shares("Cataclysm", SUITE, Times(), 3)]
            == [share.filter for share in shares("Cataclysm", SUITE[::-1], Times(), 3)])


def test_nothing_declared_is_nothing_to_divide() -> None:
    assert shares("Cataclysm", (), Times(), 4) == []


def test_a_division_that_leaves_a_test_out_or_gives_it_twice_is_refused() -> None:
    divided = shares("Cataclysm", SUITE, Times(), 3)
    unreal_parallel.refuse_a_bad_division(SUITE, divided)  # the control: the whole division is accepted
    with pytest.raises(CannotDivide, match="not picked by exactly one"):
        unreal_parallel.refuse_a_bad_division(SUITE, divided[1:])
    with pytest.raises(CannotDivide, match="not picked by exactly one"):
        unreal_parallel.refuse_a_bad_division(SUITE, [*divided, divided[0]])
    long = Share((Unit("Cataclysm", SUITE, 1.0), Unit("X" * unreal_parallel.FILTER_LIMIT, (), 0.0)))
    with pytest.raises(CannotDivide, match="fit on the engine's command line"):
        unreal_parallel.refuse_a_bad_division(SUITE, [long])


def test_how_many_editors_the_free_memory_has_room_for() -> None:
    each, left = unreal_parallel.PROCESS_MEMORY_MB, unreal_parallel.MEMORY_LEFT_FREE_MB
    fit = unreal_parallel.processes_that_fit
    assert fit(6, left + 6 * each) == 6 and fit(6, left + 99 * each) == 6
    assert fit(6, left + 6 * each - 1) == 5 and fit(6, 0) == 1
    assert fit(6, None) == 6, "a machine that cannot be asked is not a reason to run fewer"


# ---------------------------------------------------------------------------
# Running them, with stand-ins for the editors
# ---------------------------------------------------------------------------

def result_lines(name: str, result: str = "Success") -> list[str]:
    short = name.rsplit(".", 1)[-1]
    at = "[2026.12.21-18.34.20:000][  1]"
    return [f"{at}LogAutomationController: Display: Test Started. Name={{{short}}} Path={{{name}}}",
            f"{at}LogCataclysm: Display: something nobody reads",
            f"{at}LogCataclysm: Display: Test saves: 2 written and deleted, 0 left behind",
            f"{at}LogAutomationController: Display: Test Completed. Result={{{result}}} Name={{{short}}} Path={{{name}}}"]


class Editors:
    """Stand-ins for the editors of one run. `change[number]` alters what editor `number` writes; the one editor of a run
    in one is number 1."""

    def __init__(self, engine_holds=SUITE) -> None:
        self.engine_holds = tuple(engine_holds)
        self.commands: list[list[str]] = []
        #: The filter of each run in one editor.
        self.alone: list[str] = []
        self.change: dict[int, object] = {}
        self.no_log: set[int] = set()
        self.no_saved_folder: set[int] = set()
        #: What an editor ends with, when it is not 0.
        self.exit_codes: dict[int, int] = {}
        self.killed: list[int] = []
        self.never_end = False

    def start(self, command):
        """In place of `unreal_parallel.start_editor`."""
        self.commands.append(list(command))
        number = len(self.commands)
        if number not in self.no_log:
            unreal_parallel.process_log(number).write_text(self.log(command, number), encoding="utf-8")
        if number not in self.no_saved_folder:
            unreal_parallel.saved_folder(number).mkdir(parents=True)
        return self.Process(self, number)

    def run_alone(self, command, timeout=None) -> int:
        """In place of `unreal_build.run_editor`."""
        self.alone.append(next(word for word in command if word.startswith("-ExecCmds=")).split("RunTests ")[1])
        unreal_build.TEST_LOG.write_text(self.log(command, 1), encoding="utf-8")
        return self.exit_codes.get(1, 0)

    def log(self, command, number: int) -> str:
        runs = next(word for word in command if word.startswith("-ExecCmds=")).split("RunTests ")
        names = engine_picks(self.engine_holds, runs[1])
        lines = ["Log file open, 12/21/26 11:34:03"]
        if "List;" in runs[0]:
            lines += [f"LogAutomationCommandLine: Display: Found {len(self.engine_holds) + 1} Automation Tests",
                      *(f"LogAutomationCommandLine: Display: \t'{name}'"
                        for name in ("System.Core.A Test Of The Engine's", *self.engine_holds))]
        lines += [f"LogAutomationCommandLine: Display: Found {len(names)} automation tests based on '{runs[1]}'",
                  *(f"LogAutomationCommandLine: Display: \t{name}" for name in names),
                  *(line for name in names for line in result_lines(name)),
                  f"LogAutomationCommandLine: Display: ...Automation Test Queue Empty {len(names)} tests performed."]
        if number in self.change:
            lines = self.change[number](lines)
        return "\n".join(lines) + "\n"

    class Process:
        def __init__(self, editors: Editors, number: int) -> None:
            self.editors, self.number = editors, number

        def poll(self):
            return None if self.editors.never_end else self.editors.exit_codes.get(self.number, 0)

        def kill(self) -> None:
            self.editors.killed.append(self.number)


@pytest.fixture
def editors(tmp_path: pathlib.Path, monkeypatch: pytest.MonkeyPatch) -> Editors:
    these = Editors()
    log = tmp_path / "Saved" / "Logs" / "Cataclysm.log"
    log.parent.mkdir(parents=True)
    monkeypatch.setattr(unreal_build, "GAME_DIR", tmp_path)
    monkeypatch.setattr(unreal_build, "TEST_LOG", log)
    monkeypatch.setattr(unreal_build, "declared_tests", lambda: SUITE)
    monkeypatch.setattr(unreal_build, "current_commit", lambda: "0" * 9)
    monkeypatch.setattr(unreal_build, "EDITOR_CMD", pathlib.Path(__file__))  # a file that is there
    monkeypatch.setattr(unreal_build, "run_editor", these.run_alone)
    monkeypatch.setattr(unreal_parallel, "start_editor", these.start)
    monkeypatch.setattr(unreal_parallel, "free_memory_mb", lambda: None)
    return these


def command_line(capsys: pytest.CaptureFixture[str], *arguments: str) -> tuple[int, str]:
    capsys.readouterr()
    code = unreal_build.main(["tests", "--no-build", *(arguments or ("--processes", "3"))])
    return code, capsys.readouterr().out


def test_a_clean_run_reports_what_one_editor_would_and_passes(editors: Editors, capsys, tmp_path) -> None:
    code, printed = command_line(capsys)
    assert code == 0, printed
    assert len(editors.commands) == 3
    assert "Tests: 24 tests performed, 24 succeeded, 0 failed\n" in printed, printed
    assert "Test saves: 6 written and deleted, 0 left behind" in printed, printed
    assert unreal_build.MCP_NOT_STARTED in printed and "every declared test was reported by the run" in printed, printed
    assert "FAILED" not in printed, printed
    log = unreal_build.TEST_LOG.read_text(encoding="utf-8")
    assert log.count("==== The log of test process") == 3 and log.count("something nobody reads") == 24
    assert sorted(path.name for path in tmp_path.rglob("*") if path.name != "Logs") == ["Cataclysm.log", "Saved"], (
        "a passing run leaves the one log and no other file or folder of its own")


def test_leaving_one_group_out_fails_the_run_and_names_its_tests(editors: Editors, capsys, monkeypatch) -> None:
    """THE CHECK THIS FILE EXISTS FOR. The division is broken after it was made, so nothing before the run can object:
    every editor finishes and passes everything it was given, and the run must still fail. CONTROL: the test above."""
    whole = unreal_parallel.shares

    def one_unit_short(*arguments):
        first, *others = whole(*arguments)
        left_out.extend(first.units[0].names)
        return [Share(first.units[1:]), *others]

    left_out: list[str] = []
    monkeypatch.setattr(unreal_parallel, "shares", one_unit_short)
    code, printed = command_line(capsys)
    assert left_out and code == 1, printed
    assert f"{24 - len(left_out)} succeeded, 0 failed" in printed, printed
    said = [line for line in printed.splitlines() if "ran in no process" in line]
    assert len(said) == 2 and "the source declares" in said[0] and "the engine holds" in said[1], printed
    assert all(name in line for name in left_out for line in said), said


def test_a_test_the_source_reader_misses_fails_the_run_from_the_engines_list(editors: Editors, capsys) -> None:
    """51 real tests were in this state until 2026-12-21, their wrapper macros having a digit in the name."""
    editors.engine_holds = (*SUITE, "Cataclysm.Zeta.DeclaredInAWayNothingReads")
    code, printed = command_line(capsys)
    assert code == 1, printed
    assert ("FAILED: 1 test the engine holds ran in no process: Cataclysm.Zeta.DeclaredInAWayNothingReads."
            in printed), printed
    assert "the source declares ran in no process" not in printed, printed


@pytest.mark.parametrize("missing", ["Automation Tests", "\t'Cataclysm.Zeta."], ids=["all of it", "one name"])
def test_a_run_without_the_engines_whole_list_fails(editors: Editors, capsys, missing) -> None:
    """The name left out is of a test the source reader misses, so nothing else would say that it did not run."""
    editors.engine_holds = (*SUITE, "Cataclysm.Zeta.DeclaredInAWayNothingReads")
    editors.change[1] = lambda lines: [line for line in lines if missing not in line]
    code, printed = command_line(capsys)
    assert code == 1 and "no process printed the engine's own list" in printed, printed


def test_a_test_that_ran_in_two_editors_fails_the_run(editors: Editors, capsys) -> None:
    def and_one_more(lines):
        elsewhere = next(name for name in SUITE if not any(name in line for line in lines))
        ran_again.append(elsewhere)
        return [*lines[:-1], *result_lines(elsewhere), lines[-1]]

    ran_again: list[str] = []
    editors.change[2] = and_one_more
    code, printed = command_line(capsys)
    assert code == 1 and f"FAILED: 1 test ran more than once: {ran_again[0]}." in printed, printed


@pytest.mark.parametrize("processes, number, whose", [("3", 1, "process 1"), ("3", 3, "process 3"), ("1", 1, "the editor")])
@pytest.mark.parametrize("code, said", [(3, "3"), (0xC0000005, "0xc0000005")])
def test_an_editor_that_crashes_after_its_last_test_fails_the_run(editors: Editors, capsys, processes, number, whose, code,
                                                                  said) -> None:
    """Every result and the total are in its log, so nothing but the code it ended with shows it. CONTROL: with 0, the
    same run passes; that is every other test here."""
    editors.exit_codes[number] = code
    result, printed = command_line(capsys, "--processes", processes)
    assert "Tests: 24 tests performed, 24 succeeded, 0 failed\n" in printed, printed
    assert result == 1 and printed.count("FAILED: ") == 1, printed
    assert f"FAILED: {whose} ended with exit code {said}." in printed, printed


@pytest.mark.parametrize("processes", ["3", "1"])
def test_one_name_declared_twice_fails_the_run(editors: Editors, capsys, monkeypatch, processes) -> None:
    """The engine holds one of the two, so the other never runs, and the name is among those that did."""
    monkeypatch.setattr(unreal_build, "declared_tests", lambda: (*SUITE, SUITE[3]))
    code, printed = command_line(capsys, "--processes", processes)
    assert code == 1 and "Tests: 24 tests performed, 24 succeeded, 0 failed\n" in printed, printed
    assert ("FAILED: 1 test declared more than once in the source, where the engine keeps one test for a name: "
            f"{SUITE[3]}." in printed), printed


@pytest.mark.parametrize("processes", ["3", "1"])
def test_a_declared_name_no_whole_run_picks_fails_the_run(editors: Editors, capsys, monkeypatch, processes) -> None:
    """CONTROL: a run of one group is not asked for it."""
    monkeypatch.setattr(unreal_build, "declared_tests", lambda: (*SUITE, "Another.Name.Entirely"))
    code, printed = command_line(capsys, "--processes", processes)
    assert code == 1 and ('FAILED: 1 test the source declares without "Cataclysm" in the name, which no run picks: '
                          "Another.Name.Entirely." in printed), printed
    code, printed = command_line(capsys, "--prefix", "Cataclysm.Alpha.")
    assert code == 0 and "FAILED" not in printed, printed


@pytest.mark.parametrize("processes", ["2", "1"])
def test_a_group_of_several_that_ran_no_test_fails_the_run(editors: Editors, capsys, processes) -> None:
    """A misspelt group. Asked for alone it fails too, because the run performs nothing. What the editors saved is kept,
    as after every failed run."""
    code, printed = command_line(capsys, "--processes", processes, "--prefix", "Cataclysm.Alpha.+Cataclysm.Nowhere.")
    assert "Group Cataclysm.Alpha.: 9 tests performed, 9 succeeded, 0 failed\n" in printed, printed
    assert 'FAILED: no test has "Cataclysm.Nowhere." in its name, so that group ran none.\n' in printed, printed
    assert code == 1
    assert unreal_parallel.saved_folder(1).is_dir() == (processes == "2")
    editors.commands.clear()
    code, printed = command_line(capsys, "--processes", processes, "--prefix", "Cataclysm.Alpha.+Cataclysm.Beta.")
    assert code == 0 and "FAILED" not in printed, printed


def test_the_runs_log_is_held_open_while_its_editors_run(editors: Editors, capsys, monkeypatch) -> None:
    """So another run in the same worktree is refused, as it is while the one editor of an ordinary run writes that log.
    Windows refuses to delete an open file. Elsewhere it can be deleted, so there only the open file is shown."""
    opened, open_, start, held = [], pathlib.Path.open, editors.start, []

    def noted(path: pathlib.Path, *arguments, **named):
        file = open_(path, *arguments, **named)
        if path == unreal_build.TEST_LOG:
            opened.append(file)
        return file

    def another_run_begins(command):
        held.append(bool(opened) and not opened[-1].closed)
        if sys.platform == "win32":
            with pytest.raises(unreal_build.FileStillHeld):
                unreal_build.delete_when_released(unreal_build.TEST_LOG, limit_seconds=0.0)
        return start(command)

    monkeypatch.setattr(pathlib.Path, "open", noted)
    monkeypatch.setattr(unreal_parallel, "start_editor", another_run_begins)
    code, printed = command_line(capsys)
    assert held == [True, True, True] and code == 0, printed
    assert all(file.closed for file in opened)


def test_an_editor_that_crashes_fails_the_run_though_every_other_passed(editors: Editors, capsys) -> None:
    """Its log stops during a test. The count must be unknown, not the other editors' total."""
    editors.change[2] = lambda lines: lines[:-3]
    code, printed = command_line(capsys)
    assert code == 1 and "Tests: unknown tests performed" in printed, printed
    assert "FAILED: process 2 never said how many tests it performed" in printed, printed
    assert "No test results were read" not in printed, "the other editors' results were, and are printed"
    assert unreal_parallel.saved_folder(2).is_dir(), "its crash report would be in there"


def test_an_editor_that_never_starts_fails_the_run(editors: Editors, capsys) -> None:
    editors.no_log.add(3)
    editors.no_saved_folder.add(3)
    code, printed = command_line(capsys)
    assert code == 1 and "Tests: unknown tests performed" in printed, printed
    assert "FAILED: process 3 wrote no log, so its editor failed to start." in printed, printed


def test_a_log_an_earlier_run_left_is_not_read_as_this_ones(editors: Editors, capsys) -> None:
    """A run that was stopped leaves the logs of the editors that had finished. Editor 3 writes none this time."""
    share = shares("Cataclysm", SUITE, unreal_parallel.read_times(), 3)[2]
    unreal_parallel.process_log(3).write_text(
        editors.log(unreal_parallel.editor_command(3, share), 3), encoding="utf-8")
    editors.no_log.add(3)
    code, printed = command_line(capsys)
    assert code == 1 and "FAILED: process 3 wrote no log, so its editor failed to start." in printed, printed


def test_a_saved_folder_an_earlier_run_left_is_not_taken_for_this_ones(editors: Editors, capsys) -> None:
    unreal_parallel.saved_folder(2).mkdir()
    editors.no_saved_folder.add(2)
    code, printed = command_line(capsys)
    assert code == 1 and "FAILED: process 2 made no Saved_Tests2 folder" in printed, printed


def test_an_editor_that_performed_nothing_fails_the_run(editors: Editors, capsys) -> None:
    editors.change[3] = lambda lines: [lines[0], "LogAutomationCommandLine: Display: ...Automation Test Queue Empty 0 "
                                                 "tests performed."]
    code, printed = command_line(capsys)
    assert code == 1 and "Tests: unknown tests performed" in printed, printed


def test_an_editor_that_shared_the_saved_folder_fails_the_run(editors: Editors, capsys) -> None:
    editors.no_saved_folder.add(2)
    code, printed = command_line(capsys)
    assert code == 1 and "FAILED: process 2 made no Saved_Tests2 folder" in printed, printed


@pytest.mark.parametrize("number", [1, 2, 3])
@pytest.mark.parametrize("old, new, said", [
    ("Result={Success}", "Result={Fail}", "failed: "),
    ("2 written and deleted, 0 left behind", "2 written and deleted, 1 left behind: Run_A",
     "FAILED: the tests left 1 save slot behind: Run_A (in game/Saved_Tests{number}/SaveGames)."),
    ("Test saves:", "Nothing about saves:", "FAILED: the clean-up's summary was not logged"),
    ("Log file open", "LogModelContextProtocol: Starting MCP server on port 8000", "MCP server: started on port 8000"),
    ("Log file open", "LogInit: Failed to register test with the name 'FTwin'", "refused to register 1 test"),
], ids=["a failed test", "a save left", "no save line", "an MCP server", "a refused test"])
def test_what_fails_one_editors_run_fails_the_run_of_several(editors: Editors, capsys, old, new, said, number) -> None:
    """In each editor in turn, so a reader that keeps only the first's or the last's does not pass."""
    editors.change[number] = lambda lines: [line.replace(old, new) for line in lines]
    code, printed = command_line(capsys)
    assert code == 1 and said.replace("{number}", str(number)) in printed, printed


def test_a_log_another_process_still_holds_does_not_cost_the_results(editors: Editors, capsys, monkeypatch) -> None:
    """Windows refuses to delete a file another process has open. The refusal is made here, so that it is tested on
    every system."""
    held, unlink = unreal_parallel.process_log(2), pathlib.Path.unlink

    def refused_when_it_is_there(path: pathlib.Path, missing_ok: bool = False) -> None:
        if path == held and path.exists():
            raise PermissionError(13, "The process cannot access the file because it is being used by another process")
        unlink(path, missing_ok=missing_ok)

    monkeypatch.setattr(pathlib.Path, "unlink", refused_when_it_is_there)
    code, printed = command_line(capsys)
    assert held.is_file(), "or nothing was refused"
    assert code == 0 and "Tests: 24 tests performed, 24 succeeded, 0 failed" in printed, printed


def test_a_skipped_half_in_any_editor_is_named_once(editors: Editors, capsys) -> None:
    skip = "LogCataclysm: Display: CATACLYSM_SKIPPED_HALF Cataclysm.Alpha.TestADoesItsWork -- no art"
    editors.change[2] = editors.change[3] = lambda lines: [*lines[:-1], skip, skip, lines[-1]]
    code, printed = command_line(capsys)
    assert code == 0 and "1 skipped part of what they check: Cataclysm.Alpha.TestADoesItsWork" in printed, printed
    assert printed.count("skipped part of what they check") == 1, "once for the run, and not again for each editor"


def test_each_editor_has_its_own_folder_and_log_and_starts_no_server(editors: Editors, capsys) -> None:
    command_line(capsys)
    for number, command in enumerate(editors.commands, 1):
        assert f"-saveddirsuffix=Tests{number}" in command
        assert f"-abslog={unreal_parallel.process_log(number)}" in command
        assert unreal_build.MCP_SERVER_OFF in command
        for bus in ("Udp", "Tcp"):
            assert f"-ini:Engine:[/Script/{bus}Messaging.{bus}MessagingSettings]:EnableTransport=False" in command
        assert "-NoAssetRegistryCacheWrite" in command, (
            "each editor would write game/Intermediate/CachedAssetRegistry, and the one that loses fails a test")
    assert ["List;" in " ".join(command) for command in editors.commands] == [True, False, False]


def test_the_editors_still_running_are_stopped_when_the_run_is(editors: Editors) -> None:
    editors.never_end = True

    def interrupted(_seconds: float) -> None:
        raise KeyboardInterrupt

    with pytest.raises(KeyboardInterrupt):
        unreal_parallel.run("Cataclysm", shares("Cataclysm", SUITE, Times(), 3), SUITE, start=editors.start,
                            wait=interrupted)
    assert editors.killed == [1, 2, 3]


@pytest.mark.parametrize("free_mb, started", [(26_800, 4), (26_799, 3), (21_600, 3), (16_400, 2)])
def test_a_whole_run_starts_as_many_editors_as_there_is_memory_for(editors: Editors, capsys, monkeypatch, free_mb,
                                                                  started) -> None:
    """The editors that start, not only the arithmetic. For less than 16,400 MB it is one: the tests of one editor."""
    monkeypatch.setattr(unreal_parallel, "free_memory_mb", lambda: free_mb)
    code, printed = command_line(capsys, "--prefix", "Cataclysm")
    assert len(editors.commands) == started and not editors.alone and code == 0, printed
    assert (f"the tests run in {started} processes at once and not 4" in printed) == (started < 4), printed


# ---------------------------------------------------------------------------
# One editor
# ---------------------------------------------------------------------------

def test_the_whole_suite_runs_in_several_and_anything_narrower_in_one(editors: Editors, capsys) -> None:
    command_line(capsys, "--prefix", "Cataclysm")
    assert len(editors.commands) == unreal_parallel.DEFAULT_PROCESSES and not editors.alone
    editors.commands.clear()
    command_line(capsys, "--processes", "1")
    command_line(capsys, "--prefix", "Cataclysm.Alpha.")
    assert editors.alone == ["Cataclysm", "Cataclysm.Alpha."] and not editors.commands
    command_line(capsys, "--prefix", "Cataclysm.Alpha.", "--processes", "2")
    assert len(editors.commands) == 2 and len(editors.alone) == 2


@pytest.mark.parametrize("arguments, free_mb", [
    (("--processes", "1"), None), (("--prefix", "Cataclysm"), 16_399), (("--prefix", "Cataclysm.Alpha."), None),
], ids=["the whole suite", "the whole suite, for want of memory", "one group"])
def test_one_editor_fails_the_run_when_a_declared_test_did_not_run(editors: Editors, capsys, monkeypatch, arguments,
                                                                   free_mb) -> None:
    """A test the binaries were built without. Every other test passes. CONTROLS: the same run passes once the editor
    runs that test, and a group's run says nothing of a test outside the group."""
    declared = (*SUITE, "Cataclysm.Alpha.WrittenAfterTheBuild")
    monkeypatch.setattr(unreal_build, "declared_tests", lambda: declared)
    monkeypatch.setattr(unreal_parallel, "free_memory_mb", lambda: free_mb)
    code, printed = command_line(capsys, *arguments)
    assert len(editors.alone) == 1 and not editors.commands, "or this is not a run in one editor"
    assert code == 1 and " 0 failed" in printed, printed
    assert ("FAILED: 1 test the source declares ran in no process: Cataclysm.Alpha.WrittenAfterTheBuild."
            in printed), printed

    editors.engine_holds = declared
    code, printed = command_line(capsys, *arguments)
    assert code == 0 and "FAILED" not in printed, printed

    editors.engine_holds = SUITE
    code, printed = command_line(capsys, "--prefix", "Cataclysm.Beta.")
    assert code == 0 and "FAILED" not in printed, printed


def test_one_editor_whose_total_is_higher_than_its_results_fails_the_run(editors: Editors, capsys) -> None:
    """The engine's total counts a test whose "Test Completed" line is not in the log, so nothing says it passed."""
    lost = SUITE[3]
    editors.change[1] = lambda lines: [line for line in lines if not ("Completed" in line and f"Path={{{lost}}}" in line)]
    code, printed = command_line(capsys, "--processes", "1")
    assert "Tests: 24 tests performed, 23 succeeded, 0 failed" in printed, printed
    assert code == 1 and f"FAILED: 1 test the source declares ran in no process: {lost}." in printed, printed


def test_one_editor_that_crashed_is_not_said_to_have_missed_every_test_it_did_not_reach(editors: Editors, capsys) -> None:
    editors.change[1] = lambda lines: lines[:-3]
    code, printed = command_line(capsys, "--processes", "1")
    assert code == 1 and "No test results were read" in printed, printed
    assert "ran in no process" not in printed, printed


def test_one_editor_is_started_with_these_words() -> None:
    """Word for word what `run_automation_tests` starts, for a group and for a guard proof. THE FRAMES COME FIRST: the
    engine runs the commands in their order, and `Automation` keeps running until the last test."""
    assert unreal_build.test_editor_command("Cataclysm.Brute.") == [
        str(unreal_build.EDITOR_CMD), str(unreal_build.PROJECT_FILE),
        "-ExecCmds=t.MaxFPS 1000,Automation RunTests Cataclysm.Brute.", "-unattended", "-nopause", "-nosplash", "-nullrhi",
        "-testexit=Automation Test Queue Empty", "-log", unreal_build.MCP_SERVER_OFF, "-poisonmallocproxy"]


def test_a_guard_proof_runs_its_tests_in_one_editor() -> None:
    for proof in (unreal_build.prove_cpp_guard, unreal_build.prove_data_guard):
        assert inspect.signature(proof).parameters["tester"].default is unreal_build.run_automation_tests


def test_no_python_test_can_start_an_editor(monkeypatch: pytest.MonkeyPatch, tmp_path: pathlib.Path) -> None:
    """Neither of several nor the one of an ordinary run, which `run_automation_tests` starts."""
    editor = tmp_path / "UnrealEditor-Cmd.exe"  # an empty file: started after all, it would fail another way
    editor.touch()
    monkeypatch.setattr(unreal_build, "TEST_LOG", tmp_path / "Cataclysm.log")
    monkeypatch.setattr(unreal_build, "EDITOR_CMD", editor)
    with pytest.raises(AssertionError, match="started a real editor"):
        unreal_parallel.start_editor([str(editor)])
    with pytest.raises(AssertionError, match="started a real editor"):
        unreal_build.run_automation_tests("Cataclysm.Brute.")


def test_the_code_a_program_ends_with_is_what_the_two_ways_to_start_one_give() -> None:
    """Every other test replaces both, so one that lost the code would pass them all and never fail a run."""
    ends_with_3 = [sys.executable, "-c", "raise SystemExit(3)"]
    assert unreal_build.run_editor(ends_with_3) == 3
    assert unreal_parallel.start_editor(ends_with_3).wait() == 3


# ---------------------------------------------------------------------------
# What is read, and what is recorded
# ---------------------------------------------------------------------------

#: The patterns that are not read from an editor's kept lines: four read the build's output or the C++ source, one reads
#: a line already found, and one reads the time at the start of a line. EVERY OTHER PATTERN IS HELD TO `READ_LINES`.
#: A new one that belongs here is added here; any other needs its line below and its text in `READ_LINES`.
NOT_READ_FROM_THE_KEPT_LINES = {
    "COMPILE_LINE", "RESULT_LINE", "ACTION_COUNT", "DECLARED_TEST", "TEST_SAVES_PARTS", "STAMP"}


def test_every_line_a_reader_wants_is_kept(editors: Editors) -> None:
    """Each pattern read from a log matches the same text in the kept lines as in the whole log. A pattern whose lines
    are not kept finds nothing in a run in several editors, and its check never fails one."""
    whole = "\n".join([
        "LogModelContextProtocol: Starting MCP server on port 8000 (override with -ModelContextProtocolPort=N).",
        "Failed to register test with the name 'FTwin'", "LogAutomationCommandLine: Display: Found 2 Automation Tests",
        "LogAutomationCommandLine: Display: \t'Cataclysm.A.B'", "nobody reads this",
        "LogAutomationCommandLine: Display: Found 1 automation tests based on 'Cataclysm'",
        "LogAutomationCommandLine: Display: \tCataclysm.A.B", *result_lines("Cataclysm.A.B"),
        "LogCataclysm: Display: CATACLYSM_SKIPPED_HALF Cataclysm.A.B -- no art",
        "CataclysmTestMemorySummary: tests=1 peak_used_virtual_mb=2772 final_used_virtual_mb=2414",
        "LogAutomationCommandLine: Display: ...Automation Test Queue Empty 1 tests performed."])
    unreal_parallel.process_log(1).write_bytes(whole.encode())
    with unreal_build.TEST_LOG.open("wb") as joined:
        kept = unreal_parallel.read_log(1, joined)
    assert "nobody reads this" not in kept and len(kept.splitlines()) == len(whole.splitlines()) - 2
    patterns = {name: value for module in (unreal_build, unreal_parallel) for name, value in vars(module).items()
                if isinstance(value, re.Pattern)}
    assert NOT_READ_FROM_THE_KEPT_LINES < set(patterns)
    for name in set(patterns) - NOT_READ_FROM_THE_KEPT_LINES:
        found = [[patterns[name].findall(line) for line in text.splitlines() if patterns[name].search(line)]
                 for text in (whole, kept)]
        assert found[0], f"no line above matches {name}, so nothing shows that its lines are kept"
        assert found[0] == found[1], f"READ_LINES lacks the text of {name}'s line, so a divided run never sees it"
    assert unreal_build.TEST_LOG.read_bytes().endswith(whole.encode())


def test_a_tests_time_runs_to_the_next_tests_start_in_the_same_editor() -> None:
    def at(second: int, what: str, name: str) -> str:
        return (f"[2026.12.21-18.34.{second:02}:500][  1]LogAutomationController: Display: Test {what} "
                f"Name={{{name[-1]}}} Path={{{name}}}")

    started, completed = "Started.", "Completed. Result={Success}"
    log = ["==== The log of test process 1", at(1, started, "C.A"), at(3, completed, "C.A"), at(4, started, "C.B"),
           at(6, completed, "C.B"), "==== The log of test process 2", at(1, started, "C.D"), at(2, completed, "C.D")]
    assert unreal_parallel.measured_seconds(log) == {"C.A": 3.0, "C.B": 2.0, "C.D": 1.0}


def test_recorded_times_are_read_back(tmp_path: pathlib.Path) -> None:
    log, times = tmp_path / "Cataclysm.log", tmp_path / "times.json"
    slow = [line.replace("34.20", "34.25") if "Completed" in line else line for line in result_lines("C.Slow")]
    log.write_text("\n".join([*slow, "==== The log of test process 2", *result_lines("C.Quick")]), encoding="utf-8")
    assert "2 tests in 5 s; 1 named" in unreal_parallel.record_times(log, times)
    read = unreal_parallel.read_times(times)
    assert read.of("C.Slow") == 5.0 and read.of("C.Quick") == read.of("C.NewSinceThen") == 0.0
    log.write_text("nothing about tests", encoding="utf-8")
    with pytest.raises(ValueError, match="nothing to record"):
        unreal_parallel.record_times(log, times)
    assert unreal_parallel.read_times(tmp_path / "absent.json") == Times()
