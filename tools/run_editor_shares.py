"""Run one generator script in up to three editors at once, again and again until it has nothing left to make.

    python tools/run_editor_shares.py --allow-rendering --first tools/generate_effect_materials.py \\
        tools/generate_skill_effects.py

WHY. An editor that makes many Niagara effects one after the other keeps their memory, so a run of
`tools/generate_skill_effects.py` makes at most four and says that it must be started again. 71 effects were about 30
starts, one after the other, of about 2.3 minutes each (2026-12-23), and the Unreal lock was held all that time.

`--first` names a script that runs before, alone and once, in one editor: materials and pictures come first, because the
effects read them. It can be given several times. If one fails, nothing else starts. LEAVE IT OUT WHEN THE MATERIALS ARE
THERE: `generate_effect_materials.py` only builds from nothing and fails when it finds them.

## Who makes what: a claim, not a fixed share

THE EDITORS TAKE ONE THING AT A TIME. The script gets the name of an empty folder in the environment variable
`CATACLYSM_CLAIMS`. Before it makes a thing it creates a file of the thing's name there with mode "x", which only one
process can do, and it leaves out whatever has such a file. So no two editors make the same thing, and an editor whose
things are quick takes more of them.

A fixed share, such as every third effect, divides badly, because some of the effects have a file already: the 71
missing ones of 114 would have needed 9, 13 and 7 starts (calculated from the list of 2026-12-23), so one editor would
have worked on alone at the end. With claims the same list took 28 starts for all three together, tried without Unreal.

WHAT A SCRIPT HAS TO DO to be run here: read `CATACLYSM_CLAIMS` as above, and log a line that ends in "start this script
again. Left: N" when it stops with N things neither there nor claimed. A script that never mentions the variable is
refused, because every editor would make everything. A script that makes its things with another one's `build` has to
name the variable as well. DO THAT ONLY WHEN IT LEAVES THE CHOOSING TO THAT ONE: a script that picks a few things itself
and says in words of its own that some are left would look finished after its first starts.

## How many editors

Three at most; more have not been tried. ANOTHER ONE STARTS ONLY WHEN IT FITS INTO THE MEMORY with everything the running
ones may still take (`fits`). One always starts, as it does with `run_editor_python.py`. What does not fit now may fit
when an editor has ended, so this is asked again all the time.

EACH EDITOR STARTS SHADER COMPILE PROGRAMS OF ITS OWN: 13 on this desktop's 16 threads, seen in a log of 2026-12-23, so
39 for three editors. `compile_programs` divides twelve among them. One editor alone is left as the engine has it. Each
editor logs what it took: "LogShaderCompilers: Display: Using 4 local workers for shader compilation".

## What makes the whole run fail

Each start is checked as `run_editor_python.py` checks its one: a log was written, the script started, it ended without
errors. So is a start that says there is more to make when nothing was taken while it ran: it would go on for ever. When
one fails, no editor starts any more, those that run end what they are at, and the exit code is 2. The files that changed
are listed once for the whole run, a failed one too.

Every log is joined into `game/Saved/Logs/run_editor_python.log`, each under a line `==== Editor K, start N`. The editor
that failed also keeps its own log and its own Saved folder. What keeps the editors apart otherwise is what keeps the
test editors apart (`tools/unreal_parallel.py`).
"""

from __future__ import annotations

import argparse
import ctypes
import dataclasses
import os
import pathlib
import re
import shutil
import subprocess
import sys
import time
from collections.abc import Callable, Mapping, Sequence

import run_editor_python
import unreal_parallel
from run_editor_python import CannotRunEditorScript
from unreal_build import BELOW_NORMAL, GAME_DIR, REPO_ROOT, FileStillHeld, delete_when_released

#: How many editors at most.
MOST_EDITORS = 3

#: What one editor may need, its compile programs included. An effect of twelve emitters took about 10 GB alone
#: (2026-12-23); NOT KNOWN is whether that figure held the compile programs. The engine reckons with 0.4 GB for each
#: (`MemoryUsedPerSCWProcessInGB`, BaseEngine.ini), so four are 1.6 GB, and those of three editors, 4.8 GB, still fit into
#: `unreal_parallel.MEMORY_LEFT_FREE_MB`.
EDITOR_MEMORY_MB = 10_240

#: How many compile programs several editors may start together.
COMPILE_PROGRAMS_TOGETHER = 12

#: The program an editor starts for them. Only these are counted into its memory: an editor can also start the engine's
#: store of made data, which serves every editor and stays when it ends.
COMPILE_PROGRAM = "ShaderCompileWorker.exe"

#: The environment variable that names the folder of the claims.
CLAIMS = "CATACLYSM_CLAIMS"

#: What a script logs when it has to be started again, and how many things are then left.
GOES_ON = re.compile(r"start this script again\. Left: (\d+)")

#: Seconds between two looks at the running editors.
LOOK_AGAIN = 1.0


def saved_folder(number: int) -> pathlib.Path:
    """Editor `number`'s own Saved folder. `Tests` is in the name because `.gitignore` leaves out `Saved_Tests*`."""
    return GAME_DIR / f"Saved_TestsScript{number}"


def editor_log(number: int) -> pathlib.Path:
    return run_editor_python.RUN_LOG.with_name(f"run_editor_python-{number}.log")


def claims_folder() -> pathlib.Path:
    return run_editor_python.RUN_LOG.parent.parent / "EditorClaims"


def compile_programs(editors: int, threads: int | None = None) -> list[str]:
    """The arguments that leave one of `editors` its share of `COMPILE_PROGRAMS_TOGETHER`. None for one editor.

    THE ENGINE IS TOLD HOW MANY THREADS TO LEAVE FREE, as a number in one key and in percent in another, and takes one of
    them by whether it is a commandlet and by the number of threads (`CalculateNumberOfCompilingThreads`,
    ShaderCompiler.cpp). So both are set. It rounds the percent up, which gives one program fewer at most.
    """
    threads = threads or os.cpu_count() or 1
    if editors == 1:
        return []
    free = max(0, threads - COMPILE_PROGRAMS_TOGETHER // editors)
    section = "-ini:Engine:[DevOptions.Shaders]"
    return [f"{section}:NumUnusedShaderCompilingThreads={free}",
            f"{section}:PercentageUnusedShaderCompilingThreads={100 * free / threads:.2f}"]


def editor_command(script: pathlib.Path, number: int, allow_rendering: bool, editors: int) -> list[str]:
    return [*run_editor_python.editor_command(script, editor_log(number), allow_rendering),
            f"-saveddirsuffix=TestsScript{number}", *unreal_parallel.MESSAGING_OFF, *compile_programs(editors),
            unreal_parallel.NO_ASSET_CACHE_WRITE]


def start_editor(command: Sequence[str], environment: Mapping[str, str]) -> subprocess.Popen:
    """Start one editor. Its output is thrown away: what it did is in its log."""
    return subprocess.Popen(command, cwd=GAME_DIR, env=environment, stdin=subprocess.DEVNULL,
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, creationflags=BELOW_NORMAL)


def _compile_programs_of(editor: int) -> list[int]:
    """The process ids of the compile programs that the program with this process id started. Windows only."""
    class Entry(ctypes.Structure):
        # PROCESSENTRY32W.
        _fields_ = [("dwSize", ctypes.c_ulong), ("cntUsage", ctypes.c_ulong), ("th32ProcessID", ctypes.c_ulong),
                    ("th32DefaultHeapID", ctypes.c_size_t), ("th32ModuleID", ctypes.c_ulong),
                    ("cntThreads", ctypes.c_ulong), ("th32ParentProcessID", ctypes.c_ulong),
                    ("pcPriClassBase", ctypes.c_long), ("dwFlags", ctypes.c_ulong), ("szExeFile", ctypes.c_wchar * 260)]

    kernel = ctypes.windll.kernel32
    kernel.CreateToolhelp32Snapshot.restype = ctypes.c_void_p
    processes = ctypes.c_void_p(kernel.CreateToolhelp32Snapshot(0x2, 0))  # TH32CS_SNAPPROCESS
    entry, found = Entry(dwSize=ctypes.sizeof(Entry)), []
    try:
        more = kernel.Process32FirstW(processes, ctypes.byref(entry))
        while more:
            if entry.th32ParentProcessID == editor and entry.szExeFile.lower() == COMPILE_PROGRAM.lower():
                found.append(entry.th32ProcessID)
            more = kernel.Process32NextW(processes, ctypes.byref(entry))
    finally:
        kernel.CloseHandle(processes)
    return found


def memory_of(editor: subprocess.Popen) -> int:
    """Megabytes a running editor and its compile programs have reserved, 0 when that cannot be read."""
    if sys.platform != "win32":
        return 0
    kernel = ctypes.windll.kernel32
    kernel.OpenProcess.restype = ctypes.c_void_p
    reserved = _reserved(int(editor._handle))
    for one in _compile_programs_of(editor.pid):
        # ONE THAT HAS ENDED SINCE cannot be opened, and has nothing reserved.
        if handle := kernel.OpenProcess(0x1000, False, one):  # PROCESS_QUERY_LIMITED_INFORMATION
            reserved += _reserved(handle)
            kernel.CloseHandle(ctypes.c_void_p(handle))
    return reserved // (1024 * 1024)


def _reserved(handle: int) -> int:
    """The bytes the program behind this handle has reserved, 0 when that cannot be read. Windows only."""
    class Counters(ctypes.Structure):
        # PROCESS_MEMORY_COUNTERS_EX.
        _fields_ = [("cb", ctypes.c_ulong), ("PageFaultCount", ctypes.c_ulong),
                    *((name, ctypes.c_size_t) for name in (
                        "PeakWorkingSetSize", "WorkingSetSize", "QuotaPeakPagedPoolUsage", "QuotaPagedPoolUsage",
                        "QuotaPeakNonPagedPoolUsage", "QuotaNonPagedPoolUsage", "PagefileUsage", "PeakPagefileUsage",
                        "PrivateUsage"))]

    counters = Counters(cb=ctypes.sizeof(Counters))
    read = ctypes.windll.kernel32.K32GetProcessMemoryInfo(
        ctypes.c_void_p(handle), ctypes.byref(counters), counters.cb)
    return counters.PrivateUsage if read else 0


def fits(free_mb: int | None, running_mb: Sequence[int]) -> bool:
    """Whether one more editor fits beside those that run, which have reserved `running_mb` so far.

    WHAT THEY HAVE NOT TAKEN YET IS KEPT FOR THEM: an editor that has just started has reserved little and may still
    need all of `EDITOR_MEMORY_MB`.
    """
    if not running_mb or free_mb is None:
        return True
    still_theirs = sum(max(0, EDITOR_MEMORY_MB - used) for used in running_mb)
    return free_mb - still_theirs - unreal_parallel.MEMORY_LEFT_FREE_MB >= EDITOR_MEMORY_MB


@dataclasses.dataclass
class Running:
    """One editor while it runs."""

    editor: subprocess.Popen
    start: int
    began: float
    #: How many things were taken when it started.
    claimed_before: int
    peak_mb: int = 0


def run(script: pathlib.Path, *, editors: int = MOST_EDITORS, first: Sequence[pathlib.Path] = (),
        timeout: float = 1800.0, allow_rendering: bool = False, changes: list[tuple[str, str]] | None = None,
        start: Callable[[Sequence[str], Mapping[str, str]], subprocess.Popen] | None = None,
        wait: Callable[[float], None] = time.sleep, clock: Callable[[], float] = time.monotonic,
        free_memory: Callable[[], int | None] = unreal_parallel.free_memory_mb,
        memory: Callable[[subprocess.Popen], int] = memory_of) -> int:
    """Run `script` until nothing is left, and answer how many editors were started. CannotRunEditorScript on a failure.

    @param first    scripts that run before it, alone and once.
    @param timeout  seconds for one start of one editor, which is then stopped.
    @param changes  filled in with every path whose git status the whole run changed.
    `start`, `wait`, `clock`, `free_memory` and `memory` are ONLY EVER PASSED BY TESTS.
    """
    if not 1 <= editors <= MOST_EDITORS:
        raise CannotRunEditorScript(f"{editors} editors: 1 to {MOST_EDITORS} can be asked for.")
    run_editor_python.check_preconditions()
    script = script.resolve()
    if not script.is_file():
        raise CannotRunEditorScript(f"{script} does not exist.")
    if CLAIMS not in script.read_text(encoding="utf-8"):
        raise CannotRunEditorScript(
            f"{script.name} never reads {CLAIMS}, so each editor would make everything.\n"
            "  tools/run_editor_shares.py says at its top what a script has to do. Until then run it with "
            "tools/run_editor_python.py.")

    before = run_editor_python.working_tree_state()
    try:
        logs = []
        for one in first:
            print(f"First, alone: {one.name}", flush=True)
            try:
                text = run_editor_python.run(one, timeout=timeout, allow_rendering=allow_rendering)
            except subprocess.TimeoutExpired:
                raise CannotRunEditorScript(f"{one.name} was stopped after {timeout:.0f} s.") from None
            logs.append((one.name, text))
        return _run_all(script, editors, logs, timeout, allow_rendering, start or start_editor, wait, clock,
                        free_memory, memory)
    finally:
        # A FAILED RUN'S TOO: that is where nobody expects a changed file.
        if changes is not None:
            changes[:] = run_editor_python.changes_between(before, run_editor_python.working_tree_state())


def _run_all(script, editors, logs, timeout, allow_rendering, start, wait, clock, free_memory, memory) -> int:
    claims = claims_folder()
    shutil.rmtree(claims, ignore_errors=True)
    claims.mkdir(parents=True)
    environment = {**os.environ, CLAIMS: str(claims)}
    joined_log = run_editor_python.RUN_LOG
    joined_log.parent.mkdir(parents=True, exist_ok=True)
    try:
        joined_log.unlink(missing_ok=True)
        for number in range(1, editors + 1):
            editor_log(number).unlink(missing_ok=True)
    except OSError as locked:
        raise CannotRunEditorScript(f"An earlier log could not be deleted: {locked}\n  Another run in this checkout may "
                                    "be going on.") from locked
    for number in range(1, editors + 1):
        shutil.rmtree(saved_folder(number), ignore_errors=True)

    def claimed() -> int:
        return sum(1 for _ in claims.iterdir())

    running: dict[int, Running] = {}
    problems: list[str] = []
    #: How many things there were to make when the run began, as far as an editor's "Left: N" has shown it.
    all_of_them = float("inf")
    starts, seconds_of_starts, waiting_for_memory, began = 0, 0.0, False, clock()

    # HELD OPEN THE WHOLE TIME: a second run in this checkout then cannot delete it, and is refused.
    with joined_log.open("w", encoding="utf-8") as joined:
        for name, text in logs:
            joined.write(f"==== First: {name}\n{text}\n")
        try:
            while True:
                for number, one in list(running.items()):
                    one.peak_mb = max(one.peak_mb, memory(one.editor))
                    lasted = clock() - one.began
                    stopped = False
                    if one.editor.poll() is None:
                        if lasted < timeout:
                            continue
                        one.editor.kill()
                        one.editor.wait()
                        stopped = True
                    del running[number]
                    seconds_of_starts += lasted
                    whose = f"Editor {number}, start {one.start}"
                    log = editor_log(number)
                    if log.is_file():
                        joined.write(f"==== {whose}\n{log.read_text(encoding='utf-8', errors='replace')}\n")
                        joined.flush()
                    said = f"{whose}: {lasted:.0f} s, at most {one.peak_mb:,} MB"
                    try:
                        if stopped:
                            raise CannotRunEditorScript(f"It was stopped after {timeout:.0f} s. Read {log}.")
                        text = run_editor_python.read_log_of_success(script, log)
                        taken = claimed()
                        found = GOES_ON.findall(text)
                        left = int(found[-1]) if found else 0
                        # OTHERS MAY HAVE TAKEN SOME SINCE IT SAID SO. Then this is too high, never too low, and one
                        # more editor starts and finds nothing.
                        all_of_them = min(all_of_them, left + taken if left else 0)
                        if left and taken == one.claimed_before:
                            raise CannotRunEditorScript(f"It says that {left} are left, and nothing was taken while it "
                                                        f"ran, so it would go on for ever. Read {log}.")
                        # DELETED, so that it is never read as what the next start wrote.
                        delete_when_released(log, wait=wait)
                    except (CannotRunEditorScript, FileStillHeld) as failure:
                        problems.append(f"{whose}: {failure}")
                        print(f"{said}. FAILED. No editor starts any more.", flush=True)
                        continue
                    print(f"{said}. {taken} taken so far, {left} left when it ended.", flush=True)

                for number in range(1, editors + 1):
                    if number in running or problems:
                        continue
                    # ONE LEFT IS NOT WORK FOR THREE. An editor has certainly taken nothing yet when nothing at all was
                    # taken since it started, and it will take one of those that are left.
                    taken = claimed()
                    if taken + sum(one.claimed_before == taken for one in running.values()) >= all_of_them:
                        break
                    if not fits(free_memory(), [memory(one.editor) for one in running.values()]):
                        if not waiting_for_memory:
                            print(f"{len(running)} of {editors} editors: too little memory is free for another now.",
                                  flush=True)
                        waiting_for_memory = True
                        break
                    if running:
                        waiting_for_memory = False
                    starts += 1
                    running[number] = Running(start(editor_command(script, number, allow_rendering, editors), environment),
                                              starts, clock(), claimed())
                if not running:
                    break
                wait(LOOK_AGAIN)
        finally:
            # STOPPED IF THIS IS, as `subprocess.run` does for a single editor.
            for one in running.values():
                one.editor.kill()

    print(f"{starts} starts in {clock() - began:.0f} s; the starts together lasted {seconds_of_starts:.0f} s. "
          f"{claimed()} taken.", flush=True)
    if problems:
        raise CannotRunEditorScript("\n".join(problems))
    for number in range(1, editors + 1):
        shutil.rmtree(saved_folder(number), ignore_errors=True)
    shutil.rmtree(claims, ignore_errors=True)
    return starts


def main(argv: Sequence[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Run a generator script in several Unreal editors at once until it has nothing left to make.")
    parser.add_argument("script", help="path to the script, relative to the repository root or absolute")
    parser.add_argument("--first", action="append", default=[], metavar="SCRIPT",
                        help="a script to run before, alone and once; can be given several times")
    parser.add_argument("--editors", type=int, default=MOST_EDITORS,
                        help=f"how many editors at most (default and highest {MOST_EDITORS})")
    parser.add_argument("--timeout", type=float, default=1800.0,
                        help="seconds one start of an editor may take (default 1800)")
    parser.add_argument("--allow-rendering", action="store_true",
                        help="give the editors a renderer, as in run_editor_python.py")
    args = parser.parse_args(argv)

    changes: list[tuple[str, str]] = []
    try:
        # AN ABSOLUTE PATH STAYS ITSELF when it is joined to the root.
        run(REPO_ROOT / args.script, editors=args.editors, first=[REPO_ROOT / one for one in args.first],
            timeout=args.timeout, allow_rendering=args.allow_rendering, changes=changes)
        failed = False
    except CannotRunEditorScript as failure:
        print(failure, file=sys.stderr)
        failed = True
    report = run_editor_python.describe_changes(changes)
    if report:
        print(f"\n{report}", file=sys.stderr if failed else sys.stdout)
    if failed:
        return 2
    print(f"{pathlib.Path(args.script).name} has nothing left to make. Read {run_editor_python.RUN_LOG} for what it did.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
