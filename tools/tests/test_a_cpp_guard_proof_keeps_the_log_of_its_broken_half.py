"""A C++ guard proof keeps the log its run WITH THE BREAK IN wrote.

WHY THIS EXISTS. `prove_cpp_guard` runs the automation tests twice, once with the
break in and once restored, and both runs write `game/Saved/Logs/Cataclysm.log`.
The restored run overwrote the broken run's log, so its failure messages were
gone by the time anybody read them. On 2026-12-13 three proofs named a different
set of failures from the ones registered, and the reason could not be confirmed
from the log in any of them. The proof now copies the broken run's log aside,
puts the copy's path on the result as `break_log`, and names it in `summary`.

NONE OF THESE RUN A BUILD OR AN EDITOR. `prove_cpp_guard` takes `builder` and
`tester`, and the tester here writes the log a real run would.
"""

from __future__ import annotations

import os
import pathlib
import sys
import time

import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

import unreal_build  # noqa: E402
from unreal_build import BuildOutcome, TestOutcome, parse_build_output, prove_cpp_guard  # noqa: E402

BROKEN_LOG = "LogAutomationController: Error: Expected the cone to be gone, but it was drawn\n"
RESTORED_LOG = "LogAutomationController: Display: Test Completed. Result={Success}\n"


@pytest.fixture
def proof_files(tmp_path: pathlib.Path, monkeypatch: pytest.MonkeyPatch) -> dict[str, pathlib.Path]:
    """A file to break, the log, the recovery file and the kept-log folder, all under `tmp_path`."""
    monkeypatch.setattr(unreal_build, "REPO_ROOT", tmp_path)
    monkeypatch.setattr(unreal_build, "RECOVERY_FILE", tmp_path / "recovery" / "originals.json")
    log = tmp_path / "Logs" / "Cataclysm.log"
    log.parent.mkdir(parents=True)
    monkeypatch.setattr(unreal_build, "TEST_LOG", log)
    kept = tmp_path / "kept"
    monkeypatch.setattr(unreal_build, "BREAK_LOG_DIR", kept)
    source = tmp_path / "Thing.cpp"
    source.write_text("float Reach() { return 250.0f; }\n", encoding="utf-8")
    return {"log": log, "kept": kept, "source": source}


def outcome(text: str, returncode: int) -> BuildOutcome:
    return BuildOutcome(returncode, text, *parse_build_output(text))


def compiled() -> BuildOutcome:
    return outcome("Building X...\n[1/1] Compile [x64] Thing.cpp\nResult: Succeeded\n", 0)


def did_not_compile() -> BuildOutcome:
    return outcome("Thing.cpp(1): error C2143: syntax error\nResult: Failed\n", 6)


class WritesTheLog:
    """A tester that writes the log as a real run would: deleted, then written afresh."""

    def __init__(self, log: pathlib.Path, *runs: tuple[str, TestOutcome]) -> None:
        self.log = log
        self.runs = list(runs)

    def __call__(self, prefix: str) -> TestOutcome:
        text, result = self.runs.pop(0)
        self.log.unlink(missing_ok=True)
        self.log.write_text(text, encoding="utf-8")
        return result


def prove(files: dict[str, pathlib.Path], tester, builder=None):
    builds = iter([compiled(), compiled()]) if builder is None else builder
    return prove_cpp_guard({"Thing.cpp": lambda text: text.replace("250.0f", "0.0f")},
                           test_prefix="Cataclysm.BossFloor.",
                           builder=lambda target: next(builds), tester=tester)


def test_the_broken_halfs_log_is_kept_after_the_restored_run_overwrites_it(proof_files) -> None:
    result = prove(proof_files, WritesTheLog(
        proof_files["log"],
        (BROKEN_LOG, TestOutcome(2, ("a",), ("ConeIsGone",))),
        (RESTORED_LOG, TestOutcome(2, ("a", "ConeIsGone"), ()))))

    assert result.proved
    assert proof_files["log"].read_text(encoding="utf-8") == RESTORED_LOG, (
        "set-up: the restored run left its own log in place, as a real one does")
    assert result.break_log is not None, "the broken half's log was not kept"
    assert result.break_log.parent == proof_files["kept"]
    assert result.break_log.read_text(encoding="utf-8") == BROKEN_LOG, (
        "the kept log must be the run WITH THE BREAK IN, whose failure messages explain the proof")
    assert result.break_log.name.endswith("-Cataclysm.BossFloor-break.log"), result.break_log.name


def test_the_log_of_many_joined_groups_is_kept_under_a_name_a_file_can_have(proof_files) -> None:
    """The copy was named after the whole filter. Ten groups joined with "+" made a name of 282 characters where a file may
    have 255, so on 2026-12-21 a proof of several branches at once would have lost the log of its broken half."""
    tester = WritesTheLog(proof_files["log"], (BROKEN_LOG, TestOutcome(2, ("a",), ("ConeIsGone",))),
                          (RESTORED_LOG, TestOutcome(2, ("a", "ConeIsGone"), ())))
    builds = iter([compiled(), compiled()])
    result = prove_cpp_guard({"Thing.cpp": lambda text: text.replace("250.0f", "0.0f")},
                             test_prefix="+".join(f"Cataclysm.TheGroupOfBranch{number:02d}." for number in range(12)),
                             builder=lambda target: next(builds), tester=tester)

    assert result.break_log is not None, "the broken half's log was not kept"
    assert result.break_log.read_text(encoding="utf-8") == BROKEN_LOG
    assert "-Cataclysm.TheGroupOfBranch00." in result.break_log.name, "the name begins with the filter still"


def test_the_summary_names_the_kept_log(proof_files) -> None:
    result = prove(proof_files, WritesTheLog(
        proof_files["log"],
        (BROKEN_LOG, TestOutcome(2, ("a",), ("ConeIsGone",))),
        (RESTORED_LOG, TestOutcome(2, ("a", "ConeIsGone"), ()))))

    assert result.summary.startswith("PROVED: "), result.summary
    assert result.summary.endswith(f" | log with the break in: {result.break_log}"), result.summary


def test_a_crashed_broken_run_keeps_its_log_too(proof_files) -> None:
    """The case the log matters most: the run says nothing, and the log says why."""
    result = prove(proof_files, WritesTheLog(
        proof_files["log"], (BROKEN_LOG, TestOutcome(None, (), ()))))

    assert result.crashed
    assert result.break_log is not None
    assert result.break_log.read_text(encoding="utf-8") == BROKEN_LOG
    assert result.summary.startswith("NO MEASUREMENT"), result.summary
    assert str(result.break_log) in result.summary


def test_a_log_older_than_the_broken_run_is_not_kept(proof_files) -> None:
    """A log the run did not write belongs to some earlier run; keeping it would mislead."""
    log = proof_files["log"]
    log.write_text("an earlier run's failures\n", encoding="utf-8")
    long_ago = time.time() - 3600.0
    os.utime(log, (long_ago, long_ago))

    halves = [TestOutcome(2, ("a",), ("ConeIsGone",)), TestOutcome(2, ("a", "ConeIsGone"), ())]

    def writes_nothing(prefix: str) -> TestOutcome:
        return halves.pop(0)

    result = prove(proof_files, writes_nothing)

    assert result.break_log is None
    assert not proof_files["kept"].exists() or not any(proof_files["kept"].iterdir())
    assert result.summary.endswith(" | no log with the break in was kept"), result.summary


def test_a_break_that_did_not_compile_keeps_no_log_and_says_nothing_of_one(proof_files) -> None:
    builds = iter([did_not_compile(), compiled()])
    ran: list[str] = []

    def tester(prefix: str) -> TestOutcome:
        ran.append(prefix)
        return TestOutcome(1, ("a",), ())

    result = prove(proof_files, tester, builder=builds)

    assert ran == [], "set-up: no tests run when the break does not compile"
    assert result.break_log is None
    assert "log with the break in" not in result.summary, result.summary
