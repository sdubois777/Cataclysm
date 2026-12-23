"""Run the automation tests in several headless editors at once, and show that every test ran exactly once.

WHY. A whole run in one editor took 23 to 25 minutes on 2026-12-21 (8,103 and 8,108 tests), and one Unreal run happens at
a time on this desktop, so every branch waits for it. In four editors the same day it took 6 to 6.5 minutes.

    python tools/unreal_build.py tests                    # the whole suite, in several editors
    python tools/unreal_build.py tests --processes 1      # the whole suite in one editor, as it was before
    python tools/unreal_build.py tests --prefix Cataclysm.Brute.      # one group, in one editor

`unreal_build.main` calls `run` here. Guard proofs do not: they call `unreal_build.run_automation_tests`, one editor.

## How the tests are divided

THE ENGINE TAKES PIECES OF NAMES, NOT A LIST OF TESTS THAT WOULD FIT. Its command line holds 16,384 characters
(`FCommandLine::MaxCommandLineSize`, `Runtime/Core/Public/Misc/CommandLine.h`) and the suite's names are about 610,000
characters. So the names the source declares are cut into prefixes that no two of share a test (`units`), each cheap
enough to balance, and the prefixes are dealt out by the time `tools/unreal_test_times.json` records for them (`shares`).

A FILTER PICKS EVERY TEST WHOSE NAME HOLDS IT ANYWHERE (`picked_by`), so "Cataclysm.A" picks tests of
`Cataclysm.CreatureCataclysm.` as well. Units that pick each other's tests are made one unit (`joined`).

WHOLE GROUPS WOULD NOT BALANCE: `Cataclysm.DungeonModifierEffects` alone was 40% of the suite's time that day.

## What keeps the editors apart

| Shared thing | What this does |
|---|---|
| Saves, settings, everything under `FPaths::ProjectSavedDir()` | `-saveddirsuffix=TestsK`: `game/Saved_TestsK/`, one an editor |
| The log | `-abslog=`: one file an editor, joined into `Cataclysm.log` afterwards |
| The engine's message bus, which reaches other editors over the network | the UDP and TCP transports are turned off |
| The asset registry's cache in `game/Intermediate`, which every editor writes | `NO_ASSET_CACHE_WRITE`: read only |
| The MCP server's port | `unreal_build.MCP_SERVER_OFF`, as in every test editor |

## What makes a run fail though every test that ran passed

- An editor that crashes, never starts, or performs no test. Its share is missing, so the whole run has no count.
- An editor that ends with another code than 0 (`unreal_build.exit_failure`). It crashed after its last test.
- A test that ran in no editor, or in two (`coverage_problems`). It is asked of the names the source declares AND of the
  engine's own list of every test it holds, which the first editor prints. The second is what notices a test declared
  in a way `unreal_build.DECLARED_TEST` does not read: 51 were until 2026-12-21, their macros having a digit in the name.
- An editor that did not make its own Saved folder, so it shared one.

A run in one editor is held to the second, and to the third for the names the source declares.
"""

from __future__ import annotations

import argparse
import collections
import contextlib
import ctypes
import dataclasses
import datetime
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import time
from collections.abc import Callable, Iterable, Mapping, Sequence

import unreal_build
from unreal_build import TestOutcome

#: How many editors a whole run starts when nobody says. NO MORE HAS BEEN MEASURED: whole runs in 4 took 357 s and 385 s
#: on 2026-12-21 against about 1,366 s in one, with the processor 52% and 60% busy on average, 77% and 89% at most.
DEFAULT_PROCESSES = 4

#: What one of those editors may use at its highest, and what is left for everything else on the desktop, in megabytes.
#: `processes_that_fit` starts fewer editors when the machine has less free than they need. THE HIGHEST OF 15 WHOLE RUNS
#: from 2026-12-21 21:38 to 2026-12-22 20:19 was 5,020. It was 6,143 and this 6,200 before pull request #3493 stopped the
#: editors looking for art that is not there; with 6,200 nine of those runs started three editors, which took 319 to 393 s
#: where four took 231 to 270 s.
PROCESS_MEMORY_MB = 5_200
MEMORY_LEFT_FREE_MB = 6_000

#: The seconds each slow test took, and the average of the rest. Written by `record-times`, below.
TIMES_FILE = pathlib.Path(__file__).resolve().parent / "unreal_test_times.json"

#: A test at or above this many seconds is written to `TIMES_FILE` by name.
NAMED_TEST_SECONDS = 0.5

#: How many units each editor's share is cut into, about. More units balance better and make a longer command line.
UNITS_PER_PROCESS = 8

#: The engine's limit is 16,384 characters for the whole command line. The filters may use this much of it.
FILTER_LIMIT = 14_000

#: The engine's message bus reaches other editors on this machine and the local network over UDP and TCP, and the
#: automation controller finds its worker over that bus. Off, an editor can find only its own.
#: `EnableTransport` is a config property of both settings classes (`UdpMessagingSettings.h`; `BaseEngine.ini`).
MESSAGING_OFF = ("-ini:Engine:[/Script/UdpMessaging.UdpMessagingSettings]:EnableTransport=False",
                 "-ini:Engine:[/Script/TcpMessaging.TcpMessagingSettings]:EnableTransport=False")

#: Seconds after it starts, an editor writes what it learned of the assets to `game/Intermediate/CachedAssetRegistry`.
#: Off, it still reads what an ordinary editor wrote there (`AssetDataGatherer.h`, `IsCacheReadEnabled` and
#: `HasSerializedDiscoveryCache`). MEASURED 2026-12-21, three editors without this: one could not move its file into
#: place, the engine logged that as an error, and the test then running failed. It passed alone.
NO_ASSET_CACHE_WRITE = "-NoAssetRegistryCacheWrite"

#: The engine's answer to `Automation List`: this line, then one line a test. Not `unreal_build.TESTS_FOUND`, which is
#: the list of the tests a filter picked.
ENGINE_LIST = re.compile(r"LogAutomationCommandLine: (?:Display: )?Found (\d+) Automation Tests")
LISTED_TEST = re.compile(r"LogAutomationCommandLine: (?:Display: )?\t'?(.+?)'?\s*$")

PEAK_MEMORY = re.compile(r"CataclysmTestMemorySummary: .*?peak_used_virtual_mb=(\d+)")

#: The lines of a log that anything here or in `unreal_build` reads. A whole run's logs are about 700 MB, nearly all of
#: it other lines, so `read_log` keeps only these. A new reader needs its line's text added here.
READ_LINES = (b"Test Started. Name=", b"Test Completed. Result=", b"Automation Test Queue Empty",
              b"LogAutomationCommandLine:", b"CATACLYSM_SKIPPED_HALF", b"Test saves:",
              b"LogModelContextProtocol: Starting", b"Failed to register test", b"CataclysmTestMemorySummary:")


class CannotDivide(RuntimeError):
    """The tests could not be divided so that each is picked by exactly one editor."""


# ---------------------------------------------------------------------------
# Dividing the tests
# ---------------------------------------------------------------------------

@dataclasses.dataclass(frozen=True)
class Times:
    """Seconds a test takes: `named` for the slow ones, `other` for every test not in it."""

    other: float = 0.1
    named: Mapping[str, float] = dataclasses.field(default_factory=dict)

    def of(self, name: str) -> float:
        return self.named.get(name, self.other)


def read_times(path: pathlib.Path = TIMES_FILE) -> Times:
    """The recorded times. A missing file gives every test the same time: the division is worse and still complete."""
    if not path.is_file():
        return Times()
    data = json.loads(path.read_text(encoding="utf-8"))
    return Times(float(data["other_tests_seconds"]), data["tests"])


@dataclasses.dataclass(frozen=True)
class Unit:
    """The tests `filter` picks, which are always run by one editor. `filter` is one name prefix or, for units that
    pick each other's tests, several joined with "+"."""

    filter: str
    names: tuple[str, ...]
    seconds: float


@dataclasses.dataclass(frozen=True)
class Share:
    """What one editor runs."""

    units: tuple[Unit, ...]

    @property
    def names(self) -> tuple[str, ...]:
        return tuple(name for unit in self.units for name in unit.names)

    @property
    def seconds(self) -> float:
        return sum(unit.seconds for unit in self.units)

    @property
    def filter(self) -> str:
        return "+".join(unit.filter for unit in self.units)


def picked_by(names: Iterable[str], filters: Sequence[str]) -> list[str]:
    """The names the engine picks for `filters`: those that hold one of them ANYWHERE, without regard to case.

    NOT ONLY AT THE START, which this file and CLAUDE.md both said until four editors ran 8,116 tests of 8,108 on
    2026-12-21. Each ran exactly the tests whose names hold one of its filters anywhere, and 8 ran twice.
    """
    pieces = [piece.lower() for piece in filters]
    return [name for name in names if any(piece in name.lower() for piece in pieces)]


def units(prefix: str, names: Sequence[str], times: Times, most_seconds: float) -> list[Unit]:
    """`names`, all starting with `prefix`, cut into units of at most `most_seconds` where a prefix can cut them.

    A NAME THAT IS THE START OF ANOTHER STAYS WITH IT, because no prefix picks the shorter one alone. Two pairs did on
    2026-12-21, `Cataclysm.Death.ARespawnClearsTheHealthDebt` and the same with `UnderTheReckoningToo` among them.
    """
    seconds = sum(times.of(name) for name in names)
    whole = [Unit(prefix, tuple(names), seconds)]
    if len(names) == 1 or seconds <= most_seconds:
        return whole
    shared = len(os.path.commonprefix([name.lower() for name in names]))
    if any(len(name) == shared for name in names):
        return whole
    by_next_letter: dict[str, list[str]] = collections.defaultdict(list)
    for name in names:
        by_next_letter[name[shared].lower()].append(name)
    return [unit for _, some in sorted(by_next_letter.items())
            for unit in units(some[0][:shared + 1], some, times, most_seconds)]


def joined(every: Sequence[Unit], names: Sequence[str]) -> list[Unit]:
    """`every`, with units that pick each other's tests made one, so that one editor runs them and runs them once."""
    owner = {name: number for number, unit in enumerate(every) for name in unit.names}
    group = list(range(len(every)))
    for number, unit in enumerate(every):
        for name in picked_by(names, [unit.filter]):
            old, new = group[owner[name]], group[number]
            if old != new:
                group = [new if each == old else each for each in group]
    together: dict[int, list[Unit]] = collections.defaultdict(list)
    for number, unit in zip(group, every, strict=True):
        together[number].append(unit)
    return [Unit("+".join(unit.filter for unit in some), tuple(name for unit in some for name in unit.names),
                 sum(unit.seconds for unit in some)) for some in together.values()]


def shares(prefix: str, declared: Sequence[str], times: Times, processes: int) -> list[Share]:
    """The declared tests `prefix` names, divided between at most `processes` editors by time.

    THE LONGEST UNIT FIRST, EACH TO THE EDITOR WITH THE LEAST SO FAR. The same names and times always give the same
    division, so a failure that needs two tests in one editor comes back when the run is repeated.
    """
    asked: list[str] = []
    for one in sorted(unreal_build.split_prefixes(prefix), key=len):
        if not picked_by([one], asked):
            asked.append(one)
    names = picked_by(declared, asked)
    if not names:
        return []

    most = sum(times.of(name) for name in names) / (processes * UNITS_PER_PROCESS)
    every: list[Unit] = []
    for one in asked:
        # What an earlier filter picked is its own. A filter that also picks names it does not start is not cut, because
        # a longer one would not pick them.
        some = [name for name in picked_by(names, [one]) if not any(name in unit.names for unit in every)]
        if some and all(name.lower().startswith(one.lower()) for name in some):
            every += units(one, some, times, most)
        elif some:
            every.append(Unit(one, tuple(some), sum(times.of(name) for name in some)))
    every = joined(every, names)
    dealt: list[list[Unit]] = [[] for _ in range(min(processes, len(every)))]
    for unit in sorted(every, key=lambda unit: (-unit.seconds, unit.filter)):
        min(dealt, key=lambda units_so_far: sum(each.seconds for each in units_so_far)).append(unit)
    divided = [Share(tuple(some)) for some in dealt]
    refuse_a_bad_division(names, divided, declared)
    return divided


def refuse_a_bad_division(names: Sequence[str], divided: Sequence[Share], declared: Sequence[str] = ()) -> None:
    """Raise unless each of `names` is picked by exactly one share's filter, no other declared test is picked by any, and
    every filter fits on a command line."""
    wanted, every = set(names), {*names, *declared}
    times_picked = collections.Counter(
        name for share in divided for name in picked_by(every, share.filter.split("+")))
    wrong = sorted(name for name in every if times_picked[name] != (name in wanted))
    if wrong:
        raise CannotDivide(f"{len(wrong)} tests are not picked by exactly one editor's filter: {some_of(wrong)}")
    longest = max(len(share.filter) for share in divided)
    if longest > FILTER_LIMIT:
        raise CannotDivide(f"One editor's filter is {longest} characters and {FILTER_LIMIT} fit on the engine's "
                           "command line. Use fewer units (UNITS_PER_PROCESS) or more processes.")


def some_of(names: Sequence[str], most: int = 10) -> str:
    """The first `most` names, and how many more there are."""
    return ", ".join(names[:most]) + (f" and {len(names) - most} more" if len(names) > most else "")


# ---------------------------------------------------------------------------
# How many editors the machine has room for
# ---------------------------------------------------------------------------

def free_memory_mb() -> int | None:
    """Megabytes a new process can still be given: the smaller of free physical memory and what Windows will still
    commit. None when this is not Windows."""
    if sys.platform != "win32":
        return None

    class MemoryStatus(ctypes.Structure):
        _fields_ = [("dwLength", ctypes.c_ulong), ("dwMemoryLoad", ctypes.c_ulong),
                    *((name, ctypes.c_ulonglong) for name in (
                        "ullTotalPhys", "ullAvailPhys", "ullTotalPageFile", "ullAvailPageFile", "ullTotalVirtual",
                        "ullAvailVirtual", "ullAvailExtendedVirtual"))]

    status = MemoryStatus(dwLength=ctypes.sizeof(MemoryStatus))
    if not ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status)):
        return None
    return int(min(status.ullAvailPhys, status.ullAvailPageFile) // (1024 * 1024))


def processes_that_fit(wanted: int, free_mb: int | None) -> int:
    """`wanted`, or as many as fit in `free_mb` with `MEMORY_LEFT_FREE_MB` to spare, and never fewer than one.

    AN EDITOR THAT WINDOWS REFUSES MEMORY CRASHES, which fails the run after minutes; fewer editors only take longer.
    """
    if free_mb is None:
        return wanted
    return max(1, min(wanted, (free_mb - MEMORY_LEFT_FREE_MB) // PROCESS_MEMORY_MB))


# ---------------------------------------------------------------------------
# Running them
# ---------------------------------------------------------------------------

def saved_folder(number: int) -> pathlib.Path:
    """Editor `number`'s own Saved folder, which `-saveddirsuffix` names. Ignored by git."""
    return unreal_build.GAME_DIR / f"Saved_Tests{number}"


def process_log(number: int) -> pathlib.Path:
    """The log editor `number` writes, beside `Cataclysm.log`."""
    return unreal_build.TEST_LOG.with_name(f"Cataclysm-tests-{number}.log")


def editor_command(number: int, share: Share) -> list[str]:
    """What starts editor `number`: `unreal_build.test_editor_command`, and what keeps it apart from the others.

    THE FIRST ONE ALSO PRINTS THE ENGINE'S LIST OF EVERY TEST IT HOLDS (`coverage_problems`).
    """
    listing = "List;" if number == 1 else ""
    return [*unreal_build.test_editor_command(share.filter, before=listing),
            f"-saveddirsuffix=Tests{number}", f"-abslog={process_log(number)}", *MESSAGING_OFF,
            NO_ASSET_CACHE_WRITE]


def start_editor(command: Sequence[str]) -> subprocess.Popen:
    """Start one editor. Its output is thrown away: the results are in its log."""
    return subprocess.Popen(command, cwd=unreal_build.GAME_DIR, stdin=subprocess.DEVNULL,
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                            creationflags=unreal_build.BELOW_NORMAL)


@dataclasses.dataclass(frozen=True)
class ProcessResult:
    """What one editor did, read from its log."""

    number: int
    seconds: float
    #: What it ended with (`unreal_build.exit_failure`).
    exit_code: int
    #: The log's lines that anything reads (`READ_LINES`); empty when the editor wrote no log.
    text: str
    wrote_a_log: bool
    made_its_saved_folder: bool

    @property
    def tests(self) -> TestOutcome:
        return unreal_build.parse_test_log(self.text)

    @property
    def ran(self) -> tuple[str, ...]:
        """The full name of every test that finished here, once for each time it did."""
        return tuple(unreal_build.COMPLETED_PATH.findall(self.text))

    @property
    def engine_list(self) -> tuple[str, ...] | None:
        """Every test the engine holds, when this editor was asked to list them and did."""
        lines = iter(self.text.splitlines())
        for line in lines:
            found = ENGINE_LIST.search(line)
            if found:
                listed = []
                for after in lines:
                    test = LISTED_TEST.search(after)
                    if not test:
                        break
                    listed.append(test.group(1))
                return tuple(listed) if len(listed) == int(found.group(1)) else None
        return None

    def summary(self, of: int) -> str:
        peak = PEAK_MEMORY.search(self.text)
        memory = f", at most {int(peak.group(1)):,} MB" if peak else ""
        # The skipped halves and refused tests are named once, in the whole run's line.
        tests = dataclasses.replace(self.tests, skipped_half=(), refused_registration=())
        return f"Process {self.number} of {of}: {tests.summary}. {self.seconds:.0f} s{memory}."


def read_log(number: int, joined) -> str:
    """Editor `number`'s log: copied to the end of the open file `joined`, and the lines of `READ_LINES` returned."""
    joined.write(f"==== The log of test process {number}, from {process_log(number).name}\n".encode())
    log = process_log(number).read_bytes()
    joined.write(log)
    # FOUND BY SEARCHING THE BYTES, NOT LINE BY LINE: 11 s against under 3 for a whole run's 700 MB.
    lines: dict[int, int] = {}
    for text in READ_LINES:
        at = log.find(text)
        while at >= 0:
            end = log.find(b"\n", at)
            end = len(log) if end < 0 else end + 1
            lines[log.rfind(b"\n", 0, at) + 1] = end
            at = log.find(text, end)
    return b"".join(log[start:end] for start, end in sorted(lines.items())).decode("utf-8", errors="replace")


@dataclasses.dataclass(frozen=True)
class ParallelRun:
    """A run in several editors, in the terms `unreal_build.main` reports one in."""

    tests: TestOutcome
    saves_line: str
    mcp_line: str
    #: Every editor's kept lines, one editor after another, for `unreal_build.group_results`.
    text: str
    #: Why the run fails beyond what `unreal_build.exit_code_for` asks. Each is a whole sentence.
    problems: tuple[str, ...]


def coverage_problems(asked_for: str, declared: Sequence[str], ran: Iterable[str],
                      engine_list: Sequence[str] = ()) -> list[str]:
    """Why a run did not perform each test `asked_for` names exactly once; empty when it did. `ran` holds the full name
    of every test that finished, once for each time it did.

    TWO LISTS, BECAUSE EITHER CAN MISS A TEST. The declared names are read from the source, so they still hold a test
    the binaries were built without. The engine's list holds a test the source declares in a way nothing here reads,
    which none of several editors would have been given and nothing else would mention. One editor needs only the
    first: it runs every test the engine holds for the filter.
    """
    prefixes = unreal_build.split_prefixes(asked_for)
    times_run = collections.Counter(ran)
    named = picked_by(declared, prefixes)
    problems = []

    def fail(names: Iterable[str], why: str) -> None:
        if some := sorted(names):
            problems.append(f"FAILED: {len(some)} {'test' if len(some) == 1 else 'tests'} {why}: {some_of(some)}.")

    fail(set(named) - set(times_run), "the source declares ran in no process")
    fail(set(picked_by(engine_list, prefixes)) - set(times_run), "the engine holds ran in no process")
    fail((name for name, count in times_run.items() if count > 1), "ran more than once")
    # THE ENGINE KEEPS ONE TEST FOR A NAME, as far as its headers and the lists it logs show. The other never runs, and
    # the name is among those that did.
    fail((name for name, count in collections.Counter(named).items() if count > 1),
         "declared more than once in the source, where the engine keeps one test for a name")
    if asked_for == unreal_build.WHOLE_SUITE:
        fail(set(declared) - set(named), f"the source declares without \"{asked_for}\" in the name, which no run picks")
    # A GROUP THAT IS MISSPELT, OR WAS RENAMED. Asked for alone it fails, because a run that performs no test does. Beside
    # other groups it was one line with a 0 in it.
    for prefix in prefixes if len(prefixes) > 1 else ():
        if not picked_by((*declared, *times_run), [prefix]):
            problems.append(f"FAILED: no test has \"{prefix}\" in its name, so that group ran none.")
    return problems


def together(results: Sequence[ProcessResult]) -> TestOutcome:
    """The editors' outcomes as one. THE COUNT IS UNKNOWN IF ANY EDITOR'S IS, so a crash in one is a crash of the run
    (`TestOutcome.crashed`) and never a shorter pass."""
    outcomes = [result.tests for result in results]
    crashed = not outcomes or any(outcome.crashed for outcome in outcomes)
    return TestOutcome(
        None if crashed else sum(outcome.performed for outcome in outcomes),
        tuple(name for outcome in outcomes for name in outcome.succeeded),
        tuple(name for outcome in outcomes for name in outcome.failed),
        tuple(sorted({name for outcome in outcomes for name in outcome.skipped_half})),
        tuple(sorted({name for outcome in outcomes for name in outcome.refused_registration})),
        any(outcome.counted_from_completed_lines for outcome in outcomes))


def saves_together(results: Sequence[ProcessResult]) -> str:
    """The editors' "Test saves:" lines as one, for `unreal_build.saves_failure`. An editor that logged none makes the
    whole line say so, in words `saves_failure` does not read as a count."""
    written = left = 0
    names: list[str] = []
    for result in results:
        parts = unreal_build.TEST_SAVES_PARTS.fullmatch(unreal_build.test_saves_line(result.text))
        if parts is None:
            return f"Test saves: (no line in the log of process {result.number} after its last test started)"
        written += int(parts.group(1))
        left += int(parts.group(2))
        if parts.group(3):
            names.append(f"{parts.group(3)} (in game/{saved_folder(result.number).name}/SaveGames)")
    return f"Test saves: {written} written and deleted, {left} left behind" + (": " + ", ".join(names) if names else "")


def run(prefix: str, divided: Sequence[Share], declared: Sequence[str], *,
        start: Callable[[Sequence[str]], subprocess.Popen] | None = None,
        wait: Callable[[float], None] = time.sleep) -> ParallelRun:
    """Run each share in its own editor, all at once, and read what they did together.

    @param start  what starts an editor, and `wait` what waits. ONLY EVER PASSED BY TESTS.
    """
    unreal_build.refuse_a_different_engine("run the automation tests")
    start = start or start_editor
    unreal_build.TEST_LOG.parent.mkdir(parents=True, exist_ok=True)
    numbers = range(1, len(divided) + 1)
    # DELETED FIRST, so nothing an earlier run left can be read as this one's.
    unreal_build.delete_when_released(unreal_build.TEST_LOG, wait=wait)
    for number in numbers:
        unreal_build.delete_when_released(process_log(number), wait=wait)
        shutil.rmtree(saved_folder(number), ignore_errors=True)

    began = time.monotonic()
    running: dict[int, subprocess.Popen] = {}
    #: The seconds each editor took and the code it ended with, for those that have ended.
    ended: dict[int, tuple[float, int]] = {}
    results = []
    # OPEN FROM BEFORE THE FIRST EDITOR STARTS, though nothing is written to it until the last has ended. The one editor
    # of an ordinary run holds this file while it runs, so another run in the same worktree waits for it and is refused
    # (`unreal_build.delete_when_released`). These editors write to logs of their own, so without this such a run
    # started, held the file itself, and the join below failed.
    with unreal_build.TEST_LOG.open("wb") as joined:
        try:
            for number, share in zip(numbers, divided, strict=True):
                print(f"Process {number} of {len(divided)}: {len(share.names)} tests, recorded as "
                      f"{share.seconds:.0f} s.", flush=True)
                running[number] = start(editor_command(number, share))
            while True:
                for number, editor in running.items():
                    if number not in ended and (code := editor.poll()) is not None:
                        ended[number] = time.monotonic() - began, code
                if len(ended) == len(running):
                    break
                wait(0.5)
        finally:
            # STOPPED IF THIS IS, as `subprocess.run` does for the one editor of an ordinary run.
            for number, editor in running.items():
                if number not in ended:
                    editor.kill()

        for number in numbers:
            wrote = process_log(number).is_file()
            results.append(ProcessResult(number, *ended[number], read_log(number, joined) if wrote else "", wrote,
                                         saved_folder(number).is_dir()))
    for number in numbers:
        # ONE ANOTHER PROCESS STILL HOLDS IS LEFT, not waited for and not a reason to lose the results (issue #2459 is
        # about such a log): `Cataclysm.log` has its content by now, and the next run deletes it before it starts.
        with contextlib.suppress(PermissionError):
            process_log(number).unlink(missing_ok=True)
    for result in results:
        print(result.summary(len(results)), flush=True)

    problems = []
    for result in results:
        if not result.wrote_a_log:
            problems.append(f"FAILED: process {result.number} wrote no log, so its editor failed to start.")
        elif result.tests.crashed:
            problems.append(f"FAILED: process {result.number} never said how many tests it performed, so it crashed or "
                            f"ran none; {len(result.ran)} finished. Its part of {unreal_build.TEST_LOG.name} starts at "
                            f"\"==== The log of test process {result.number}\".")
        if ended_badly := unreal_build.exit_failure(result.exit_code, f"process {result.number}"):
            problems.append(ended_badly)
        if result.wrote_a_log and not result.made_its_saved_folder:
            problems.append(f"FAILED: process {result.number} made no {saved_folder(result.number).name} folder, so it "
                            "used game/Saved, which the other processes may have been using.")
    engine_list = next((result.engine_list for result in results if result.engine_list is not None), None)
    if engine_list is None:
        problems.append("FAILED: no process printed the engine's own list of its tests, so the run has not shown that "
                        "it holds none that the source reader missed.")
    problems += coverage_problems(prefix, declared, [name for result in results for name in result.ran],
                                  engine_list or ())
    outcome = ParallelRun(
        together(results), saves_together(results),
        next((line for result in results
              if (line := unreal_build.mcp_server_line(result.text)) != unreal_build.MCP_NOT_STARTED),
             unreal_build.MCP_NOT_STARTED),
        "".join(result.text for result in results), tuple(problems))
    # KEPT WHEN ANYTHING IS WRONG: a crash report is in there, and so is a slot a test left.
    if unreal_build.exit_code_for(outcome.tests, outcome.saves_line, outcome.mcp_line) == 0 and not problems:
        for number in numbers:
            shutil.rmtree(saved_folder(number), ignore_errors=True)
    return outcome


# ---------------------------------------------------------------------------
# Recording how long the tests take
# ---------------------------------------------------------------------------

STAMP = re.compile(r"^\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d:\d{3})\]")
STARTED_PATH = re.compile(r"Test Started\. Name=\{[^}]*\} Path=\{([^}]+)\}")


def measured_seconds(lines: Iterable[str]) -> dict[str, float]:
    """Seconds from each test's start to the next one's in the same editor, so what the engine does between two tests is
    in it, and to its own end for an editor's last. `lines` is a `Cataclysm.log`, of one editor or of several joined."""
    seconds: dict[str, float] = {}
    name, began, ended = None, 0.0, 0.0
    for line in lines:
        started = STARTED_PATH.search(line)
        if line.startswith("==== The log of test process") and name:
            seconds[name] = ended - began
            name = None
        elif started or "Test Completed. Result=" in line:
            stamp = STAMP.match(line)
            if not stamp:
                continue
            now = datetime.datetime.strptime(stamp.group(1), "%Y.%m.%d-%H.%M.%S:%f").timestamp()
            if not started:
                ended = now
                continue
            if name:
                seconds[name] = now - began
            name, began, ended = started.group(1), now, now
    if name:
        seconds[name] = ended - began
    return seconds


def record_times(log: pathlib.Path, path: pathlib.Path = TIMES_FILE) -> str:
    """Write `TIMES_FILE` from a whole run's log, and say what was written."""
    with log.open(encoding="utf-8", errors="replace") as lines:
        seconds = measured_seconds(lines)
    if not seconds:
        raise ValueError(f"{log} holds no \"Test Started\" line with a time, so there is nothing to record.")
    named = {name: round(took, 2) for name, took in sorted(seconds.items()) if took >= NAMED_TEST_SECONDS}
    rest = [took for name, took in seconds.items() if name not in named]
    other = round(sum(rest) / len(rest), 4) if rest else 0.1
    path.write_text(json.dumps({
        "what": "Seconds each slow Unreal automation test took, and the average of the rest. tools/unreal_parallel.py "
                "divides a whole run between editors by it. Write it again with: python tools/unreal_parallel.py "
                "record-times <a whole run's Cataclysm.log>",
        "other_tests_seconds": other, "tests": named}, indent=1) + "\n", encoding="utf-8", newline="\n")
    return (f"{path.name}: {len(seconds)} tests in {sum(seconds.values()):.0f} s; {len(named)} named, the other "
            f"{len(rest)} at {other} s each.")


def main(argv: Sequence[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="python tools/unreal_parallel.py", description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest="command", required=True)
    record = commands.add_parser("record-times", help=f"write {TIMES_FILE.name} from a whole run's log")
    record.add_argument("log", type=pathlib.Path)
    plan = commands.add_parser("plan", help="print how the tests would be divided, and start nothing")
    plan.add_argument("--processes", type=int, default=DEFAULT_PROCESSES)
    arguments = parser.parse_args(argv)
    if arguments.command == "record-times":
        print(record_times(arguments.log))
        return 0
    for number, share in enumerate(shares(unreal_build.WHOLE_SUITE, unreal_build.declared_tests(), read_times(),
                                          arguments.processes), 1):
        print(f"Process {number}: {len(share.names)} tests, {share.seconds:.0f} s, {len(share.filter)} characters: "
              f"{share.filter}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
