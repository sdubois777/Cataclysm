"""Runs the whole Python suite in parallel processes, and proves that every test ran exactly once.

    python tools/run_test_suite.py run                              the whole suite on this machine, 4 processes
    python tools/run_test_suite.py run --part 2/3 --workers 4 --out DIR     one part of three, as a CI job runs it
    python tools/run_test_suite.py collect --out DIR                every test pytest finds when it is given no paths
    python tools/run_test_suite.py total DIR                        add the parts up; fails unless they are the suite

HOW THE SUITE IS SPLIT. By whole test files, so a module's fixtures are still made once. `plan` gives each file to the
process with the least to do, slowest file first, by the seconds in `tools/test_file_seconds.json`. A file that is not
listed there counts as `UNLISTED_SECONDS`, so a new file needs no entry; it only makes the parts a little less even.
Files that share a long piece of work are given to one process, which then does it once: see `SHARED_WORK`.

HOW THE SPLIT IS PROVED COMPLETE. Not by trusting `plan`. `collect` asks pytest for every test with no paths given,
which is what `python -m pytest` runs, and `total` compares that list with the tests the processes say they ran, by
name. A test that ran nowhere, a test that ran twice, a test nobody collected, a process that left no result and a
missing part each fail it. So does a different count in the JUnit files pytest writes, which is the second count
CLAUDE.md asks for before a figure is quoted.

FILES THAT CHANGE THE REPOSITORY RUN ALONE. Some tests break a real file on purpose and put it back, and hundreds of
others read the same files. Those files are in `ALONE` and run after every other process of their part has finished.
A test in any other file that writes inside the repository fails its process, and the message names the test and the
path: see `RepositoryWrites`. That is checked while the tests run, not looked for in their text.

NEVER MORE PROCESSES THAN `--workers`, the one that lists the suite included. The default is 4 because several sessions
share the desktop; pass 1 while another session is building or testing in Unreal.

NO DEPENDENCY WAS ADDED. pytest-xdist was considered and refused: docs/DECISIONS.md, 2026-12-21.
"""

from __future__ import annotations

import argparse
import collections
import concurrent.futures
import json
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
import time
import xml.etree.ElementTree as ElementTree

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
TEST_FOLDERS = ("sim/tests", "tools/tests")
SECONDS_FILE = REPO_ROOT / "tools" / "test_file_seconds.json"

#: How many pytest processes run at once unless `--workers` says otherwise.
WORKERS = 4

#: What a file with no entry in SECONDS_FILE is taken to cost.
UNLISTED_SECONDS = 0.5

#: Test files that change files of the repository while they run, and what they change.
ALONE = {
    "tools/tests/test_deleting_a_character.py": "breaks docs/Cataclysm_GDD_v2.md with break_and_run",
    "tools/tests/test_prove_guard.py": "breaks files under tools/ and writes probe files beside the tests",
    "tools/tests/test_what_a_run_ending_costs.py": "breaks docs/Cataclysm_GDD_v2.md with break_and_run",
}

#: Work that a process does once and keeps, and that takes a minute or more: taking about 45 later scripts' edits out of
#: a copy of the design workbook, one load and one save each. A test file whose text has any of a line's names uses that
#: line's copy, and all of its files go to one process. A file missed here still passes; it only does the work again.
SHARED_WORK = (
    ("without_the_war_trees_rows", "without_the_aura_reservation"),
    ("take_out_after(",),
)

#: Folders inside the repository that hold caches, which any process may write.
CACHE_FOLDERS = ("__pycache__", ".pytest_cache", ".ruff_cache")


def test_files() -> list[str]:
    """Every test file, as a path from the repository root with forward slashes."""
    return sorted(path.relative_to(REPO_ROOT).as_posix()
                  for folder in TEST_FOLDERS for path in (REPO_ROOT / folder).rglob("test_*.py"))


def sharing(files: list[str]) -> list[list[str]]:
    """The files of each line of `SHARED_WORK`. A file that uses two lines' work is given to the first."""
    left = {name: (REPO_ROOT / name).read_text(encoding="utf-8") for name in files if name not in ALONE}
    groups = []
    for names in SHARED_WORK:
        groups.append(sorted(name for name, text in left.items() if any(each in text for each in names)))
        for name in groups[-1]:
            del left[name]
    return [group for group in groups if group]


def plan(files: list[str], parts: int, workers: int, seconds: dict[str, float],
         together: list[list[str]]) -> dict[str, list[str]]:
    """Which files each process runs, by the process's name: "<part>.<worker>", and "<parts>.alone" for `ALONE`.

    Each list in `together` goes to one process whole. The alone files belong to the last part and run after its other
    processes, so all of that part's processes start with their time already counted."""
    cost = {name: seconds.get(name, UNLISTED_SECONDS) for name in files}
    alone = [name for name in files if name in ALONE]
    waiting = sum(cost[name] for name in alone)
    load = {f"{part}.{worker}": waiting if part == parts else 0.0
            for part in range(1, parts + 1) for worker in range(1, workers + 1)}
    given: dict[str, list[str]] = {name: [] for name in load}
    grouped = {name for group in together for name in group}
    units = together + [[name] for name in files if name not in ALONE and name not in grouped]
    for unit in sorted(units, key=lambda each: (-sum(cost[name] for name in each), each)):
        least = min(load, key=lambda each: (load[each], each))
        given[least] += unit
        load[least] += sum(cost[name] for name in unit)
    if alone:
        given[f"{parts}.alone"] = alone
    return {name: sorted(held) for name, held in given.items() if held}


class RepositoryWrites:
    """Records each write inside the repository, with the test that was running.

    Two things are not seen. A child process is one. The other is a file opened for writing by a name relative to an
    open folder, which only Linux allows: Python's `open` event does not say which folder, so the name is read as
    relative to the current one, and a write in the repository is missed when that is somewhere else."""

    WRITING = os.O_WRONLY | os.O_RDWR | os.O_CREAT | os.O_TRUNC | os.O_APPEND
    #: The events that change a path. For each path: which argument it is, and which argument is the number of the open
    #: folder it is relative to. Linux deletes a folder tree by bare file names and such numbers. -1 or None: no folder.
    CHANGING = {"os.remove": ((0, 1),), "os.rmdir": ((0, 1),), "os.mkdir": ((0, 2),), "os.rename": ((0, 2), (1, 3)),
                "os.truncate": ((0, None),), "shutil.rmtree": ((0, 1),), "shutil.move": ((0, None), (1, None))}

    def __init__(self) -> None:
        self.root = os.path.normcase(str(REPO_ROOT)) + os.sep
        self.running = "before the first test"
        self.found: list[str] = []

    def hear(self, event: str, arguments: tuple) -> None:
        if event == "open":
            path, mode, flags = arguments
            writes = any(letter in mode for letter in "wax+") if isinstance(mode, str) else flags & self.WRITING
            paths = ((path, None),) if writes else ()
        elif event in self.CHANGING:
            paths = [(arguments[path], None if folder is None else arguments[folder])
                     for path, folder in self.CHANGING[event]]
        else:
            return
        for path, folder in paths:
            if not isinstance(path, (str, bytes, os.PathLike)):
                continue
            path = os.fsdecode(path)
            if folder not in (None, -1):
                try:
                    path = os.path.join(os.readlink(f"/proc/self/fd/{folder}"), path)
                except OSError:
                    self.found.append(f"{self.running}: {event} {path}, in open folder {folder}, whose path could not be read")
                    continue
            full = os.path.normcase(os.path.abspath(path))
            if full.startswith(self.root) and not any(part in CACHE_FOLDERS for part in full.split(os.sep)):
                self.found.append(f"{self.running}: {event} {full[len(self.root):]}")


class Recorder:
    """The pytest plugin a process runs with: what each test did, by pytest's own name for it."""

    def __init__(self, writes: RepositoryWrites | None) -> None:
        self.writes = writes
        self.outcomes: dict[str, str] = {}
        self.ran: list[str] = []
        self.skips: list[str] = []
        self.seconds: dict[str, float] = collections.defaultdict(float)
        self.collected: list[str] = []

    @pytest.hookimpl(wrapper=True)
    def pytest_make_collect_report(self, collector):
        """Importing a file is part of what it costs: some make their copy of the workbook as they are imported."""
        started = time.monotonic()
        report = yield
        if collector.nodeid.endswith(".py"):
            self.seconds[collector.nodeid] += time.monotonic() - started
        return report

    def pytest_collection_finish(self, session) -> None:
        self.collected = [item.nodeid for item in session.items]

    def pytest_runtest_logstart(self, nodeid: str) -> None:
        self.ran.append(nodeid)
        if self.writes:
            self.writes.running = nodeid

    def pytest_runtest_logreport(self, report) -> None:
        self.seconds[report.nodeid.split("::")[0]] += report.duration
        worst = self.outcomes.get(report.nodeid)
        if report.failed:
            self.outcomes[report.nodeid] = "failed" if report.when == "call" else "error"
        elif report.skipped and worst is None:
            self.outcomes[report.nodeid] = "xfailed" if hasattr(report, "wasxfail") else "skipped"
            if isinstance(report.longrepr, tuple):
                path, line, reason = report.longrepr
                where = os.path.relpath(path, REPO_ROOT).replace(os.sep, "/") if os.path.isabs(path) else path
                self.skips.append(f"{where}:{line}: {reason.removeprefix('Skipped: ')}")
        elif report.when == "call" and worst is None:
            self.outcomes[report.nodeid] = "passed"


def work(name: str, out: pathlib.Path) -> int:
    """One process: runs the files the plan gave `name` and writes result-<name>.json and junit-<name>.xml."""
    files = json.loads((out / f"files-{name}.json").read_text(encoding="utf-8"))
    writes = RepositoryWrites()
    sys.addaudithook(writes.hear)
    recorder = Recorder(writes)
    started = time.monotonic()
    code = int(pytest.main(
        ["-rs", "-p", "no:cacheprovider", f"--junit-xml={out / f'junit-{name}.xml'}",
         f"--basetemp={out / f'tmp-{name}'}", *files], plugins=[recorder]))
    found = [] if name.endswith(".alone") else sorted(set(writes.found))
    if found:
        print("\nA TEST CHANGED THE REPOSITORY WHILE OTHERS WERE READING IT. Write to tmp_path, or add the file to "
              "ALONE in tools/run_test_suite.py:\n  " + "\n  ".join(found))
        code = code or 1
    (out / f"result-{name}.json").write_text(json.dumps({
        "name": name, "code": code, "wall": round(time.monotonic() - started, 1), "ran": recorder.ran,
        "outcomes": recorder.outcomes, "skips": recorder.skips, "repository_writes": found,
        "seconds": {file: round(spent, 2) for file, spent in recorder.seconds.items()},
    }), encoding="utf-8")
    return code


def collect(out: pathlib.Path) -> int:
    """Writes collected.json: every test pytest finds when it is given no paths, which is the whole suite.

    `-q` on top of the one in pyproject.toml makes pytest print a count for each file rather than every test. The whole
    count is printed below, by this script."""
    recorder = Recorder(None)
    code = int(pytest.main(["--collect-only", "-q", "-p", "no:cacheprovider"], plugins=[recorder]))
    (out / "collected.json").write_text(json.dumps({"code": code, "tests": recorder.collected}), encoding="utf-8")
    print(f"{len(recorder.collected)} tests collected with no paths given; pytest exited {code}")
    return code


def _process(out: pathlib.Path, *arguments: str) -> int:
    """Runs this script again as a process of its own, waits for it, and prints what it printed."""
    log = out / f"log-{arguments[-1]}.txt"
    with open(log, "w", encoding="utf-8") as stream:
        code = subprocess.run([sys.executable, "-u", str(pathlib.Path(__file__).resolve()), *arguments,
                               "--out", str(out)], cwd=REPO_ROOT, stdout=stream, stderr=subprocess.STDOUT,
                              env={**os.environ, "PYTHONIOENCODING": "utf-8"}).returncode
    print(f"===== process {arguments[-1]}: exit {code} =====\n{log.read_text(encoding='utf-8', errors='replace')}",
          flush=True)
    return code


def run(part: int, parts: int, workers: int, out: pathlib.Path, whole: bool) -> int:
    """Runs one part. `whole` also lists the suite and adds everything up, for a run on one machine."""
    seconds = json.loads(SECONDS_FILE.read_text(encoding="utf-8")) if SECONDS_FILE.exists() else {}
    files = test_files()
    mine = {name: held for name, held in plan(files, parts, workers, seconds, sharing(files)).items()
            if name.split(".")[0] == str(part)}
    for name, files in mine.items():
        (out / f"files-{name}.json").write_text(json.dumps(files), encoding="utf-8")
    together = [("collect",)] if whole else []
    together += [("work", name) for name in mine if not name.endswith(".alone")]
    after = [("work", name) for name in mine if name.endswith(".alone")]
    failed = False
    for group in (together, after):
        with concurrent.futures.ThreadPoolExecutor(workers) as pool:
            failed = any(list(pool.map(lambda arguments: _process(out, *arguments), group))) or failed
    # Before anything is added up: a file a test wrote must not be read as a result.
    for folder in out.glob("tmp-*"):
        shutil.rmtree(folder, ignore_errors=True)
    return total([out], parts) if whole else int(failed)


def total(folders: list[pathlib.Path], parts: int | None = None) -> int:
    """Adds the processes' results up and says whether they were the whole suite, once each, with nothing failed."""
    found = sorted((path.name, path) for folder in folders for path in folder.rglob("*.json"))
    results = [json.loads(path.read_text(encoding="utf-8")) for name, path in found if name.startswith("result-")]
    problems = []
    given = sorted(name[len("files-"):-len(".json")] for name, _ in found if name.startswith("files-"))
    silent = sorted(set(given) - {result["name"] for result in results})
    if silent:
        problems.append(f"left no result, so it crashed or was stopped: process {', '.join(silent)}")
    missing_parts = sorted(set(range(1, (parts or 1) + 1)) - {int(name.split(".")[0]) for name in given})
    if missing_parts:
        problems.append(f"no result from part {', '.join(map(str, missing_parts))} of {parts}")
    lists = [path for name, path in found if name == "collected.json"]
    listed = json.loads(lists[0].read_text(encoding="utf-8")) if lists else {"code": 0, "tests": []}
    collected = listed["tests"]
    if not collected:
        problems.append("nobody collected the whole suite, so nothing says the parts are all of it")
    if listed["code"]:
        problems.append(f"collecting the whole suite exited {listed['code']}, so its list may be short")

    times = collections.Counter(test for result in results for test in result["ran"])
    outcomes = {test: outcome for result in results for test, outcome in result["outcomes"].items()}
    for tests, what in (
            (sorted(set(collected) - set(times)), "in the suite and ran in no part"),
            (sorted(test for test, count in times.items() if count > 1), "ran more than once"),
            (sorted(set(times) - set(collected)) if collected else [], "ran and not in the collected suite"),
            (sorted(set(times) - set(outcomes)), "started and gave no outcome"),
            (sorted(test for test, outcome in outcomes.items() if outcome in ("failed", "error")), "failed")):
        if tests:
            files = collections.Counter(test.split("::")[0] for test in tests)
            problems.append(f"{len(tests)} test(s) {what}, in {len(files)} file(s):\n    " + "\n    ".join(tests[:40]))
    problems += [f"process {result['name']} exited {result['code']}" for result in results if result["code"]]
    junit = collections.Counter()
    for folder in folders:
        for path in folder.rglob("junit-*.xml"):
            counted = ElementTree.parse(path).getroot().find("testsuite")
            junit.update({kind: int(counted.get(kind)) for kind in ("tests", "failures", "errors", "skipped")})
    if junit["tests"] != sum(times.values()):
        problems.append(f"the JUnit files count {junit['tests']} tests and the processes say {sum(times.values())} ran")

    for reason, count in sorted(collections.Counter(skip for result in results for skip in result["skips"]).items()):
        print(f"SKIPPED [{count}] {reason}")
    for result in results:
        print(f"process {result['name']}: {len(result['ran'])} tests in {result['wall']:.0f}s")
    kinds = collections.Counter(outcomes.values())
    print(f"{len(collected)} tests in the suite; {sum(times.values())} ran in {len(results)} processes: "
          + ", ".join(f"{kinds[kind]} {kind}" for kind in ("passed", "skipped", "xfailed", "failed", "error")
                      if kinds[kind] or kind in ("passed", "skipped", "failed")))
    print("JUnit: " + ", ".join(f"{junit[kind]} {kind}" for kind in ("tests", "failures", "errors", "skipped")))
    for problem in problems:
        print(f"PROBLEM: {problem}")
    print("NOT THE WHOLE SUITE, OR NOT PASSING" if problems else "THE WHOLE SUITE RAN, EACH TEST ONCE, AND PASSED")
    return int(bool(problems))


def record_seconds(folders: list[pathlib.Path], at_least: float = 1.0) -> int:
    """Writes SECONDS_FILE from the results in `folders`: every file that took `at_least` seconds or more."""
    spent = {file: seconds for folder in folders for path in folder.rglob("result-*.json")
             for file, seconds in json.loads(path.read_text(encoding="utf-8"))["seconds"].items()}
    slow = {file: round(seconds, 1) for file, seconds in sorted(spent.items()) if seconds >= at_least}
    SECONDS_FILE.write_text(json.dumps(slow, indent=1) + "\n", encoding="utf-8", newline="\n")
    print(f"{len(slow)} of {len(spent)} files took {at_least}s or more; written to {SECONDS_FILE.name}")
    return 0


def main(arguments: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    commands = parser.add_subparsers(dest="command", required=True)
    running = commands.add_parser("run", help="run the suite, or one part of it, in parallel processes")
    running.add_argument("--part", default="1/1", help="k/n: the k-th of n parts (default: the whole suite)")
    running.add_argument("--workers", type=int, default=WORKERS,
                         help=f"how many pytest processes run at once (default: {WORKERS})")
    running.add_argument("--out", type=pathlib.Path, help="where results go (default: a new temporary folder)")
    for name, text in (("work", "one process of a part; `run` starts it"), ("collect", "list the whole suite")):
        each = commands.add_parser(name, help=text)
        if name == "work":
            each.add_argument("name")
        each.add_argument("--out", type=pathlib.Path, required=True)
    adding = commands.add_parser("total", help="add the parts up and fail unless they are the whole suite")
    adding.add_argument("folders", type=pathlib.Path, nargs="+")
    adding.add_argument("--parts", type=int, default=1)
    timing = commands.add_parser("record-seconds", help="rewrite the recorded seconds from a run's results")
    timing.add_argument("folders", type=pathlib.Path, nargs="+")
    given = parser.parse_args(arguments)

    if given.command == "total":
        return total(given.folders, given.parts)
    if given.command == "record-seconds":
        return record_seconds(given.folders)
    out = (given.out or pathlib.Path(tempfile.mkdtemp(prefix="suite-"))).resolve()
    if out.is_relative_to(REPO_ROOT):
        parser.error(f"--out {out} is inside the repository, where the tests would read it")
    out.mkdir(parents=True, exist_ok=True)
    if given.command == "work":
        return work(given.name, out)
    if given.command == "collect":
        return collect(out)
    part, parts = (int(number) for number in given.part.split("/"))
    if not 1 <= part <= parts:
        parser.error(f"--part {given.part}: the first number has to be between 1 and the second")
    print(f"results in {out}", flush=True)
    return run(part, parts, given.workers, out, whole=parts == 1)


if __name__ == "__main__":
    sys.exit(main())
