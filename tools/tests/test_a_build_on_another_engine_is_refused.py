"""A build, an editor run or a package on an engine other than the machine's is refused.

WHY. The plan for moving from Unreal Engine 5.8 to 5.9 (approved by the coordinating session on 2026-12-18).
UnrealBuildTool names its build lock from the engine's install path, so a 5.8 build and a 5.9 build take different
locks and neither waits for the other. Each checkout builds with the engine its own `tools/unreal_build.py` names, so
during the switch a checkout that has not merged development would build on 5.8 while others build on 5.9. The
coordinating session writes the version the machine is on to a marker file beside the editor lock
(`python tools/unreal_lock.py engine set 5.9`); every route to the engine reads it and refuses on a mismatch.

NOTHING HERE TOUCHES THE REAL MARKER, LOCK OR ENGINE. The marker is a file under the test's own temporary folder, set
through `CATACLYSM_UNREAL_ENGINE_MARKER`; the engine is a temporary folder holding only a `Build.version`; builds,
editors and packages are stubs that fail the test if they are reached.
"""

from __future__ import annotations

import json
import pathlib
import subprocess

import package_game
import pytest
import run_editor_python
import unreal_build
import unreal_lock
import unreal_parallel


def an_engine(root: pathlib.Path, major: int, minor: int) -> pathlib.Path:
    """A folder that looks like an engine install to `engine_version`: only its Build.version."""
    version = root / "Engine" / "Build" / "Build.version"
    version.parent.mkdir(parents=True)
    version.write_text(json.dumps({"MajorVersion": major, "MinorVersion": minor, "PatchVersion": 0}),
                       encoding="utf-8")
    return root


@pytest.fixture
def marker(tmp_path, monkeypatch):
    """This test's own marker file. It does not exist until a test writes it."""
    path = tmp_path / "engine-marker.txt"
    monkeypatch.setenv(unreal_lock.ENGINE_MARKER_VARIABLE, str(path))
    return path


@pytest.fixture
def on_58(tmp_path, monkeypatch):
    """This checkout's engine is 5.8."""
    root = an_engine(tmp_path / "UE_5.8", 5, 8)
    monkeypatch.setattr(unreal_build, "ENGINE_ROOT", root)
    return root


class Builds:
    """Stands in for `run_build_once` and counts how often it was reached."""

    def __init__(self):
        self.calls = 0

    def __call__(self, target, platform, configuration, timeout):
        self.calls += 1
        return unreal_build.BuildOutcome(0, "Result: Succeeded", "Succeeded", (), True, 0)


@pytest.fixture
def builds(tmp_path, monkeypatch):
    batch = tmp_path / "Build.bat"
    batch.write_text("", encoding="utf-8")
    monkeypatch.setattr(unreal_build, "BUILD_BATCH_FILE", batch)
    stub = Builds()
    monkeypatch.setattr(unreal_build, "run_build_once", stub)
    return stub


# --------------------------------------------------------------------------
# The marker file
# --------------------------------------------------------------------------

def test_with_no_marker_nothing_is_refused():
    assert unreal_build.engine_refusal("build", None, "5.8") is None
    assert unreal_build.engine_refusal("build", None, None) is None


def test_the_same_engine_is_allowed_and_another_is_refused():
    assert unreal_build.engine_refusal("build", "5.9", "5.9") is None
    reason = unreal_build.engine_refusal("build", "5.9", "5.8")
    assert reason is not None
    assert "Refusing to build" in reason and "'5.9'" in reason and "Unreal Engine 5.8" in reason
    assert "Merge origin/development" in reason


def test_an_engine_whose_version_cannot_be_read_is_refused_when_there_is_a_marker():
    reason = unreal_build.engine_refusal("build", "5.9", None)
    assert reason is not None and "cannot be read" in reason


def test_an_empty_marker_refuses_every_engine(marker):
    marker.write_text("\n", encoding="utf-8")
    named = unreal_lock.read_engine_marker(marker)
    assert named == ""
    assert unreal_build.engine_refusal("build", named, "5.9") is not None


def test_the_engine_version_is_read_from_the_install(tmp_path):
    assert unreal_build.engine_version(an_engine(tmp_path / "a", 5, 9)) == "5.9"
    assert unreal_build.engine_version(tmp_path / "no-engine-here") is None


def test_the_marker_sits_beside_the_editor_lock(monkeypatch):
    """The same directory as the lock, which `git rev-parse --git-common-dir` reports alike from every worktree."""
    monkeypatch.delenv(unreal_lock.ENGINE_MARKER_VARIABLE, raising=False)
    monkeypatch.delenv(unreal_lock.LOCK_PATH_VARIABLE, raising=False)
    assert unreal_lock.engine_marker_path().parent == unreal_lock.lock_path().parent
    assert unreal_lock.engine_marker_path() != unreal_lock.lock_path()


def test_the_command_line_sets_shows_and_clears_the_marker(marker, capsys):
    assert unreal_lock.main(["engine"]) == 0
    assert "no engine marker" in capsys.readouterr().out
    assert unreal_lock.main(["engine", "set", "5.9"]) == 0
    assert unreal_lock.read_engine_marker(marker) == "5.9"
    capsys.readouterr()
    assert unreal_lock.main(["engine", "show"]) == 0
    assert "'5.9'" in capsys.readouterr().out
    assert unreal_lock.main(["engine", "clear"]) == 0
    assert unreal_lock.read_engine_marker(marker) is None
    history = unreal_lock.history_path(marker).read_text(encoding="utf-8")
    assert "engine set 5.9" in history and "engine cleared" in history


def test_the_command_line_refuses_a_set_with_no_version(marker):
    with pytest.raises(SystemExit):
        unreal_lock.main(["engine", "set"])
    assert not marker.exists()


# --------------------------------------------------------------------------
# Each route to the engine refuses
# --------------------------------------------------------------------------

def test_a_build_on_another_engine_is_refused_before_it_starts(marker, on_58, builds):
    marker.write_text("5.9\n", encoding="utf-8")
    with pytest.raises(unreal_build.EngineMismatch, match="Refusing to build"):
        unreal_build.build(attempts=1)
    assert builds.calls == 0


def test_a_build_on_the_machines_engine_runs(marker, on_58, builds):
    marker.write_text("5.8\n", encoding="utf-8")
    assert unreal_build.build(attempts=1).succeeded
    assert builds.calls == 1


def test_a_build_with_no_marker_runs(marker, on_58, builds):
    assert unreal_build.build(attempts=1).succeeded
    assert builds.calls == 1


def test_a_test_run_on_another_engine_is_refused_before_the_editor_starts(marker, on_58, monkeypatch):
    marker.write_text("5.9\n", encoding="utf-8")

    def no_editor(*args, **kwargs):
        raise AssertionError("an editor was started when it should have been refused")

    monkeypatch.setattr(subprocess, "run", no_editor)
    with pytest.raises(unreal_build.EngineMismatch, match="Refusing to run the automation tests"):
        unreal_build.run_automation_tests("Cataclysm.Nothing.")


def test_a_test_run_in_several_editors_on_another_engine_is_refused_before_any_starts(
        marker, on_58, monkeypatch, tmp_path):
    marker.write_text("5.9\n", encoding="utf-8")
    # SOMEWHERE ELSE, for the day it is not refused: a run begins by deleting the last one's log and folders.
    monkeypatch.setattr(unreal_build, "GAME_DIR", tmp_path)
    monkeypatch.setattr(unreal_build, "TEST_LOG", tmp_path / "Saved" / "Logs" / "Cataclysm.log")
    started = []
    monkeypatch.setattr(unreal_parallel, "start_editor", started.append)
    names = ("Cataclysm.Nothing.One", "Cataclysm.Nothing.Two")
    divided = unreal_parallel.shares("Cataclysm", names, unreal_parallel.Times(), 2)
    assert len(divided) == 2
    with pytest.raises(unreal_build.EngineMismatch, match="Refusing to run the automation tests"):
        unreal_parallel.run("Cataclysm", divided, names)
    assert not started


def test_an_editor_script_on_another_engine_is_refused(marker, on_58):
    marker.write_text("5.9\n", encoding="utf-8")
    with pytest.raises(run_editor_python.CannotRunEditorScript, match="Refusing to run an editor script"):
        run_editor_python.check_preconditions()


def test_a_package_on_another_engine_is_refused(marker, on_58, tmp_path, capsys):
    marker.write_text("5.9\n", encoding="utf-8")
    checkout = tmp_path / "checkout"
    (checkout / "game").mkdir(parents=True)
    lock = tmp_path / "editor.lock"

    def never_run(command, log_file, clock, cwd):
        raise AssertionError("BuildCookRun was started when it should have been refused")

    code = package_game.main(["--checkout", str(checkout)], lock_file=lock,
                             processes=set, run=never_run)
    assert code == 1
    assert "Refusing to package" in capsys.readouterr().out
    assert not lock.exists(), "a refused package must not take the lock"
