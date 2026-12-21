"""`tools/run_test_suite.py` runs every test exactly once, or says that it did not.

WHAT IS HELD. The continuous integration check runs the suite in parts on several machines, so "every check is green"
means "every test passed" only if the parts are the whole suite. Three things hold that, and each is broken here to
show that it notices:

- the plan gives every test file to exactly one process, for the parts and processes `.github/workflows/ci.yml` asks
  for;
- `total` compares the tests that ran with the tests pytest collects when it is given no paths, by name, and fails
  for a file left out, a test run twice, a missing part, a process that left no result, and a failure;
- the workflow's parts are numbered 1 to N and its last job adds up the same N.

THE RESULTS HERE ARE WRITTEN BY HAND, two or three tests at a time, in the form `work` writes them. The real thing is
the run you are reading this in, when it was started by that script.
"""

from __future__ import annotations

import json
import os
import pathlib
import re

import pytest

import run_test_suite as suite

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
WORKFLOW = REPO_ROOT / ".github" / "workflows" / "ci.yml"

SUITE = {"sim/tests/test_a.py": ["test_one", "test_two"], "tools/tests/test_b.py": ["test_three"],
         "tools/tests/test_c.py": ["test_four[x]"]}


def names(file: str) -> list[str]:
    return [f"{file}::{test}" for test in SUITE[file]]


def write_result(folder: pathlib.Path, process: str, files: list[str], **changed) -> None:
    folder.mkdir(parents=True, exist_ok=True)
    ran = [test for file in files for test in names(file)]
    result = {"name": process, "code": 0, "wall": 1.0, "ran": ran, "outcomes": dict.fromkeys(ran, "passed"),
              "skips": [], "repository_writes": [], "seconds": {}} | changed
    (folder / f"files-{process}.json").write_text(json.dumps(files), encoding="utf-8")
    (folder / f"result-{process}.json").write_text(json.dumps(result), encoding="utf-8")
    (folder / f"junit-{process}.xml").write_text(
        f'<testsuites><testsuite tests="{len(ran)}" failures="0" errors="0" skipped="0"/></testsuites>', encoding="utf-8")


@pytest.fixture
def results(tmp_path) -> pathlib.Path:
    """Two parts that together are the whole of SUITE, each in its own folder as the workflow downloads them."""
    collected = [test for file in SUITE for test in names(file)]
    (tmp_path / "list").mkdir()
    (tmp_path / "list" / "collected.json").write_text(json.dumps({"code": 0, "tests": collected}), encoding="utf-8")
    write_result(tmp_path / "part-1", "1.1", ["sim/tests/test_a.py"])
    write_result(tmp_path / "part-2", "2.1", ["tools/tests/test_b.py"])
    write_result(tmp_path / "part-2", "2.alone", ["tools/tests/test_c.py"])
    return tmp_path


def test_the_whole_suite_run_once_and_passing_is_accepted(results, capsys) -> None:
    assert suite.total([results], parts=2) == 0
    assert "4 tests in the suite; 4 ran in 3 processes: 4 passed, 0 skipped, 0 failed" in capsys.readouterr().out


def left_out(results: pathlib.Path) -> None:
    write_result(results / "part-2", "2.1", [])


def run_twice(results: pathlib.Path) -> None:
    write_result(results / "part-2", "2.1", ["tools/tests/test_b.py", "tools/tests/test_c.py"])


def part_missing(results: pathlib.Path) -> None:
    for path in (results / "part-1").iterdir():
        path.unlink()


def process_crashed(results: pathlib.Path) -> None:
    (results / "part-1" / "result-1.1.json").unlink()


def nobody_collected(results: pathlib.Path) -> None:
    (results / "list" / "collected.json").unlink()


def test_failed(results: pathlib.Path) -> None:
    write_result(results / "part-1", "1.1", ["sim/tests/test_a.py"], code=1,
                 outcomes=dict(zip(names("sim/tests/test_a.py"), ("passed", "failed"), strict=True)))


test_failed.__test__ = False


def process_failed_with_every_test_passing(results: pathlib.Path) -> None:
    write_result(results / "part-1", "1.1", ["sim/tests/test_a.py"], code=1)


def junit_disagrees(results: pathlib.Path) -> None:
    junit = results / "part-1" / "junit-1.1.xml"
    junit.write_text(junit.read_text(encoding="utf-8").replace('tests="2"', 'tests="1"'), encoding="utf-8")


def not_collected(results: pathlib.Path) -> None:
    listed = results / "list" / "collected.json"
    tests = json.loads(listed.read_text(encoding="utf-8"))["tests"]
    listed.write_text(json.dumps({"code": 0, "tests": tests[1:]}), encoding="utf-8")


def collecting_failed(results: pathlib.Path) -> None:
    """A test file that does not import is in no list and in no part, so only the exit code says it is missing."""
    listed = results / "list" / "collected.json"
    listed.write_text(json.dumps(json.loads(listed.read_text(encoding="utf-8")) | {"code": 2}), encoding="utf-8")


@pytest.mark.parametrize("break_it, said", [
    (left_out, "1 test(s) in the suite and ran in no part, in 1 file(s):\n    tools/tests/test_b.py::test_three"),
    (run_twice, "1 test(s) ran more than once, in 1 file(s):\n    tools/tests/test_c.py::test_four[x]"),
    (part_missing, "no result from part 1 of 2"),
    (process_crashed, "left no result, so it crashed or was stopped: process 1.1"),
    (nobody_collected, "nobody collected the whole suite"),
    (test_failed, "1 test(s) failed, in 1 file(s):\n    sim/tests/test_a.py::test_two"),
    (process_failed_with_every_test_passing, "process 1.1 exited 1"),
    (junit_disagrees, "the JUnit files count 3 tests and the processes say 4 ran"),
    (not_collected, "1 test(s) ran and not in the collected suite"),
    (collecting_failed, "collecting the whole suite exited 2, so its list may be short"),
], ids=lambda value: getattr(value, "__name__", ""))
def test_anything_less_than_the_whole_suite_passing_once_is_refused(results, capsys, break_it, said) -> None:
    break_it(results)
    assert suite.total([results], parts=2) == 1
    assert said in capsys.readouterr().out


def workflow_shape() -> tuple[list[int], int, int]:
    """The matrix's parts, the number of parts the last job adds up, and the processes each part runs."""
    text = WORKFLOW.read_text(encoding="utf-8")
    parts = [int(number) for number in re.search(r"^ +part: \[([\d, ]+)\]$", text, re.M).group(1).split(",")]
    added = int(re.search(r"run_test_suite\.py total .+ --parts (\d+)", text).group(1))
    of, workers = re.search(r"--part \$\{\{ matrix\.part \}\}/(\d+) --workers (\d+)", text).groups()
    assert int(of) == added, "the parts are cut for one number of parts and added up for another"
    return parts, added, int(workers)


def test_the_workflow_runs_every_part_it_adds_up() -> None:
    parts, added, _ = workflow_shape()
    assert parts == list(range(1, added + 1))


@pytest.mark.parametrize("shape", ["workflow", "one machine"])
def test_the_plan_gives_every_test_file_to_exactly_one_process(shape) -> None:
    files = suite.test_files()
    assert len(files) > 700, f"only {len(files)} test files were found"
    parts, workers = workflow_shape()[1:] if shape == "workflow" else (1, 8)
    seconds = json.loads(suite.SECONDS_FILE.read_text(encoding="utf-8"))
    together = suite.sharing(files)
    given = suite.plan(files, parts, workers, seconds, together)
    assert sorted(file for held in given.values() for file in held) == files
    assert given[f"{parts}.alone"] == sorted(suite.ALONE), "a file that changes the repository runs beside others"
    assert len(given) == parts * workers + 1, "a process was given nothing"
    assert len(together) == len(suite.SHARED_WORK), "a line of SHARED_WORK names something no test file uses any more"
    for group in together:
        assert sum(bool(set(group) & set(held)) for held in given.values()) == 1, "shared work is done in two processes"


def test_every_recorded_or_alone_file_exists() -> None:
    """A renamed test file leaves its old name in one of the two lists, where it would do nothing."""
    listed = set(json.loads(suite.SECONDS_FILE.read_text(encoding="utf-8"))) | set(suite.ALONE)
    assert not sorted(listed - set(suite.test_files()))


def test_a_write_inside_the_repository_is_recorded_and_other_writes_are_not(tmp_path) -> None:
    """The events are handed over by hand, so nothing is written: `open` as Python reports it, and a rename."""
    writes = suite.RepositoryWrites()
    writes.running = "the test"
    document = str(REPO_ROOT / "docs" / "DECISIONS.md")
    writes.hear("open", (document, "r", os.O_RDONLY))
    writes.hear("open", (str(tmp_path / "x"), "w", os.O_WRONLY))
    writes.hear("open", (str(REPO_ROOT / "tools" / "__pycache__" / "x.pyc"), "wb", os.O_WRONLY))
    assert writes.found == []
    writes.hear("open", (document, "r+", os.O_RDWR))
    writes.hear("open", (document, None, os.O_WRONLY))
    writes.hear("os.rename", (str(tmp_path / "x"), document, -1, -1))
    assert len(writes.found) == 3
    assert all(each.startswith("the test: ") and "decisions.md" in each.lower() for each in writes.found)
