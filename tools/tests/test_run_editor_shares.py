"""A generator script run in several editors makes everything once, and fails as a whole when one editor fails.

NO EDITOR STARTS HERE. `Desk` stands in for the editors, the clock and the memory: an editor takes things by the rule
that stands at the top of `run_editor_shares.py`, one after the other as its time passes, and writes the log lines of a
script run. `conftest.py` replaces what starts a real one with a function that raises.
"""

from __future__ import annotations

import math
import pathlib
import subprocess
import sys

import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

import run_editor_python  # noqa: E402
import run_editor_shares  # noqa: E402
from run_editor_python import CannotRunEditorScript  # noqa: E402
from run_editor_shares import CLAIMS, EDITOR_MEMORY_MB, fits  # noqa: E402

START_UP = 60.0
EACH = 20.0
IN_ONE_EDITOR = 4


class Editor:
    """Takes a thing every `EACH` seconds after `START_UP`, at most `IN_ONE_EDITOR`, and ends."""

    def __init__(self, desk: Desk, number: int, claims: pathlib.Path, log: pathlib.Path):
        self.desk, self.number, self.claims, self.log = desk, number, claims, log
        self.next = desk.now + START_UP
        self.made: list[str] = []
        self.ended = self.killed = False
        self.how = desk.behaves.get(len(desk.editors) + 1, "")

    def taken(self, name: str) -> bool:
        return (self.claims / name).exists()

    def end(self, *lines: str) -> None:
        self.ended = True
        if self.how != "no log":
            self.log.write_text("\n".join([f"{run_editor_python.SCRIPT_STARTED} {self.desk.script}", *lines]),
                                encoding="utf-8")

    def poll(self) -> int | None:
        while not self.ended and self.desk.now >= self.next and self.how != "hangs":
            left = [name for name in self.desk.things if not self.taken(name)]
            if self.how in ("fails", "no log"):
                self.end(run_editor_python.SCRIPT_FAILED)
            elif self.how == "takes nothing":
                self.end(f"LogPython: More are still to be made: start this script again. Left: {len(left)}",
                         run_editor_python.SCRIPT_SUCCEEDED)
            elif left and len(self.made) < IN_ONE_EDITOR:
                (self.claims / left[0]).open("x").close()
                self.made.append(left[0])
                self.next += EACH
            else:
                self.end(*([f"LogPython: More are still to be made: start this script again. Left: {len(left)}"]
                           if left else []), run_editor_python.SCRIPT_SUCCEEDED)
        return 0 if self.ended else None

    def kill(self) -> None:
        self.ended = self.killed = True

    def wait(self) -> int:
        return 1


class Desk:
    """The editors that were started, the time, and the free memory."""

    def __init__(self, script: pathlib.Path, count: int, behaves: dict[int, str] | None = None):
        self.script, self.now = script, 0.0
        self.things = [f"Thing{number}" for number in range(count)]
        self.behaves = behaves or {}
        self.editors: list[Editor] = []
        self.commands: list[list[str]] = []
        self.free = 60_000
        self.most_at_once = 0

    def start(self, command, environment) -> Editor:
        self.commands.append(list(command))
        log = next(pathlib.Path(one.partition("=")[2]) for one in command if one.startswith("-abslog="))
        assert not log.exists(), "the log of an earlier start would be read as this one's"
        editor = Editor(self, int(log.stem.rpartition("-")[2]), pathlib.Path(environment[CLAIMS]), log)
        self.editors.append(editor)
        self.most_at_once = max(self.most_at_once, sum(one.poll() is None for one in self.editors))
        return editor

    def wait(self, seconds: float) -> None:
        assert self.now < 100_000, "it never ends"
        self.now += seconds

    def run(self, **more) -> int:
        return run_editor_shares.run(self.script, start=self.start, wait=self.wait, clock=lambda: self.now,
                                     free_memory=lambda: self.free, memory=lambda editor: 0, **more)

    @property
    def made(self) -> list[str]:
        return [name for editor in self.editors for name in editor.made]


@pytest.fixture
def script(monkeypatch, tmp_path) -> pathlib.Path:
    monkeypatch.setattr(run_editor_python, "check_preconditions", lambda: None)
    monkeypatch.setattr(run_editor_python, "working_tree_state", lambda: {})
    monkeypatch.setattr(run_editor_python, "RUN_LOG", tmp_path / "Saved" / "Logs" / "run_editor_python.log")
    monkeypatch.setattr(run_editor_shares, "GAME_DIR", tmp_path)
    file = tmp_path / "make_things.py"
    file.write_text(f"# reads {CLAIMS}\n", encoding="utf-8")
    return file


@pytest.mark.parametrize("count", (0, 1, 4, 5, 12, 13, 71))
def test_everything_is_made_once_whatever_the_number_of_editors(script, count):
    for editors in (1, 2, 3):
        desk = Desk(script, count)
        desk.run(editors=editors)
        assert sorted(desk.made) == sorted(desk.things)
        assert desk.most_at_once <= editors


def test_three_editors_need_about_a_third_of_the_time(script):
    one, three = Desk(script, 71), Desk(script, 71)
    assert one.run(editors=1) == 18
    three.run()
    assert three.most_at_once == 3
    assert three.now < 0.4 * one.now


def test_no_editor_starts_when_the_running_ones_have_taken_the_rest(script):
    """Thirteen things: three editors take twelve, one more takes the last, and nobody starts to find nothing."""
    desk = Desk(script, 13)
    assert desk.run() == 4


def test_a_failing_editor_lets_the_others_end_and_nothing_starts_anew(script, capsys):
    desk = Desk(script, 71, {2: "fails"})
    with pytest.raises(CannotRunEditorScript, match="Editor 2, start 2: .*ran and reported errors"):
        desk.run()
    assert len(desk.editors) == 3
    assert [len(editor.made) for editor in desk.editors] == [4, 0, 4]
    assert not any(editor.killed for editor in desk.editors)
    assert "FAILED. No editor starts any more." in capsys.readouterr().out
    assert run_editor_shares.editor_log(2).is_file(), "the failed editor's log is what the message names"


@pytest.mark.parametrize("how, why", (("no log", "was not written"), ("takes nothing", "go on for ever")))
def test_a_start_that_did_nothing_fails_the_run(script, how, why):
    desk = Desk(script, 2, {number: how for number in range(1, 4)})
    with pytest.raises(CannotRunEditorScript, match=why):
        desk.run()
    assert len(desk.editors) == 3


def test_an_editor_that_hangs_is_stopped_after_the_timeout(script):
    desk = Desk(script, 5, {1: "hangs"})
    with pytest.raises(CannotRunEditorScript, match="Editor 1, start 1: It was stopped after 500 s"):
        desk.run(timeout=500.0)
    assert [editor.killed for editor in desk.editors][:3] == [True, False, False]


def test_the_editors_are_stopped_when_the_run_is_interrupted(script):
    desk = Desk(script, 71)

    def interrupted(seconds):
        raise KeyboardInterrupt

    desk.wait = interrupted
    with pytest.raises(KeyboardInterrupt):
        desk.run()
    assert [editor.killed for editor in desk.editors] == [True] * 3


def test_too_little_memory_means_fewer_editors_and_more_when_it_is_free_again(script, capsys):
    desk = Desk(script, 40)
    desk.free = 1_000
    ordinary = desk.wait

    def wait(seconds):
        ordinary(seconds)
        if desk.now > 300:
            desk.free = 60_000

    desk.wait = wait
    desk.run()
    assert sorted(desk.made) == sorted(desk.things)
    assert all(editor.number == 1 for editor in desk.editors[:2]), "one alone while memory was short"
    assert desk.most_at_once == 3
    assert capsys.readouterr().out.count("too little memory") == 1


def test_memory_is_kept_for_what_the_running_editors_may_still_take():
    left_free = run_editor_shares.unreal_parallel.MEMORY_LEFT_FREE_MB
    assert fits(0, []), "one always starts"
    assert fits(None, [0, 0]), "not Windows: nothing to go by"
    assert fits(2 * EDITOR_MEMORY_MB + left_free, [0])
    assert not fits(2 * EDITOR_MEMORY_MB + left_free - 1, [0])
    assert fits(EDITOR_MEMORY_MB + left_free, [EDITOR_MEMORY_MB])
    assert fits(EDITOR_MEMORY_MB + left_free, [EDITOR_MEMORY_MB + 5_000]), "what one took beyond it is gone already"
    assert not fits(EDITOR_MEMORY_MB + left_free, [EDITOR_MEMORY_MB + 5_000, EDITOR_MEMORY_MB - 1])


@pytest.mark.skipif(sys.platform != "win32", reason="reads Windows' own counters")
def test_the_memory_of_a_running_program_can_be_read():
    program = subprocess.Popen([sys.executable, "-c", "held = bytearray(200_000_000); print('held', flush=True); input()"],
                               stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    try:
        program.stdout.readline()
        assert 190 <= run_editor_shares.memory_of(program) <= 600
    finally:
        program.communicate(b"\n")


@pytest.mark.skipif(sys.platform != "win32", reason="reads Windows' own counters")
@pytest.mark.parametrize("counted", (True, False))
def test_the_compile_programs_an_editor_started_count_as_its_memory(monkeypatch, counted):
    """Another program it started, such as the store every editor uses, does not."""
    if counted:
        monkeypatch.setattr(run_editor_shares, "COMPILE_PROGRAM", pathlib.Path(sys.executable).name.upper())
    holds = "held = bytearray(200_000_000); print('held', flush=True); input()"
    editor = subprocess.Popen(
        [sys.executable, "-c", f"import subprocess, sys; subprocess.run([sys.executable, '-c', {holds!r}])"],
        stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    try:
        editor.stdout.readline()
        assert (run_editor_shares.memory_of(editor) >= 190) == counted
    finally:
        editor.communicate(b"\n")


def _programs(arguments: list[str], threads: int) -> tuple[int, int]:
    """How many compile programs the engine starts by each of its two keys, reckoned as its source does."""
    said = {key: float(value) for key, _, value in (one.rpartition(":")[2].partition("=") for one in arguments)}
    assert all(one.startswith("-ini:Engine:[DevOptions.Shaders]:") for one in arguments)
    free = said["NumUnusedShaderCompilingThreads"], math.ceil(
        threads * said["PercentageUnusedShaderCompilingThreads"] / 100)
    return tuple(max(1, int(threads - one)) for one in free)


def test_several_editors_share_twelve_compile_programs_and_one_is_left_as_the_engine_has_it(script):
    assert run_editor_shares.compile_programs(1, 16) == []
    assert _programs(run_editor_shares.compile_programs(2, 16), 16) == (6, 6)
    assert _programs(run_editor_shares.compile_programs(3, 16), 16) == (4, 4)
    for threads in range(1, 129):
        for editors in (2, 3):
            assert max(_programs(run_editor_shares.compile_programs(editors, threads), threads)) <= 12 // editors
    for editors in (1, 3):
        desk = Desk(script, 5)
        desk.run(editors=editors)
        for command in desk.commands:
            assert [one for one in command if "DevOptions" in one] == run_editor_shares.compile_programs(editors)


def test_what_comes_first_runs_alone_and_its_failure_starts_nothing(script, monkeypatch):
    materials = script.with_name("materials.py")
    desk = Desk(script, 3)
    ran = []

    def alone(one, timeout, allow_rendering):
        assert not desk.editors
        ran.append((one, allow_rendering))
        return "the log of the materials"

    monkeypatch.setattr(run_editor_python, "run", alone)
    desk.run(first=[materials], allow_rendering=True)
    assert ran == [(materials, True)]
    assert "the log of the materials" in run_editor_python.RUN_LOG.read_text(encoding="utf-8")

    def fails(one, timeout, allow_rendering):
        raise CannotRunEditorScript("no materials")

    monkeypatch.setattr(run_editor_python, "run", fails)
    desk = Desk(script, 3)
    with pytest.raises(CannotRunEditorScript, match="no materials"):
        desk.run(first=[materials])
    assert not desk.editors


def test_a_script_that_knows_nothing_of_claims_is_refused(script):
    script.write_text("print('makes everything')\n", encoding="utf-8")
    desk = Desk(script, 3)
    with pytest.raises(CannotRunEditorScript, match=f"never reads {CLAIMS}"):
        desk.run()
    assert not desk.editors


def test_more_editors_than_have_been_tried_are_refused(script):
    for editors in (0, 4):
        with pytest.raises(CannotRunEditorScript, match="1 to 3 can be asked for"):
            Desk(script, 3).run(editors=editors)


def test_each_editor_has_its_own_log_and_saved_folder(script):
    desk = Desk(script, 12)
    desk.run(allow_rendering=True)
    for said in ("-abslog=", "-saveddirsuffix="):
        assert len({part for command in desk.commands for part in command if part.startswith(said)}) == 3
    for command in desk.commands:
        assert run_editor_python.ALLOW_RENDERING in command
        assert run_editor_shares.unreal_parallel.NO_ASSET_CACHE_WRITE in command
        suffix = next(part.partition("=")[2] for part in command if part.startswith("-saveddirsuffix="))
        number = next(int(pathlib.Path(part).stem.rpartition("-")[2]) for part in command if part.startswith("-abslog="))
        assert run_editor_shares.saved_folder(number).name == f"Saved_{suffix}"
    joined = run_editor_python.RUN_LOG.read_text(encoding="utf-8")
    assert all(f"start {number}\n" in joined for number in range(1, len(desk.commands) + 1))


@pytest.mark.parametrize("fails", (False, True))
def test_the_command_lists_the_changed_files_once_and_its_exit_code_says_whether_it_failed(
        script, monkeypatch, capsys, fails):
    states = iter(({}, {"game/Content/New.uasset": "??"}))
    monkeypatch.setattr(run_editor_python, "working_tree_state", lambda: next(states))
    desk = Desk(script, 9, {1: "fails"} if fails else {})
    monkeypatch.setattr(run_editor_shares, "start_editor", desk.start)
    monkeypatch.setattr(run_editor_shares, "LOOK_AGAIN", 0.0)
    ticks = iter(range(0, 100_000, 5))

    real = run_editor_shares.run

    def clock():
        desk.now = float(next(ticks))
        return desk.now

    monkeypatch.setattr(run_editor_shares, "run", lambda *args, **more: real(
        *args, **more, clock=clock, free_memory=lambda: None, memory=lambda editor: 0))
    assert run_editor_shares.main([str(script)]) == (2 if fails else 0)
    said = capsys.readouterr()
    assert (said.err if fails else said.out).count("game/Content/New.uasset") == 1


def test_a_test_cannot_start_a_real_editor():
    with pytest.raises(AssertionError, match="started a real editor"):
        run_editor_shares.start_editor(["C:/UE/UnrealEditor-Cmd.exe"], {})
