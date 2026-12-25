"""Run the game's frame benchmark, say what a frame costs, and compare two builds.

WHY THIS EXISTS. Issue #3032: the project owner's frame rate is rough, and the
target is a steady 60 frames a second. Nothing here could say whether a change
made the packaged game faster, because every earlier figure came from somebody
playing in the editor.

    python tools/frame_benchmark.py run --exe <Cataclysm.exe> --out <folder> --runs 2
    python tools/frame_benchmark.py report <folder>/run1
    python tools/frame_benchmark.py compare <before> <after>

WHAT IT RUNS. The packaged game with `-CataclysmBenchmark=fight`, which plays a
fixed fight by itself and exits (`CataclysmFrameBenchmark.h` says what is in the
scene). THE GAME DRAWS ON THE MAIN MONITOR FOR A FEW MINUTES A RUN, and anything
else using the machine changes the figures, so this takes the Unreal lock first
and refuses while another session holds it.

EACH RUN HAS A USER FOLDER OF ITS OWN, passed as `-UserDir`, so its settings,
saves and logs are in `--out` and no character's save is read or written.

WHAT MEASURES. The engine's CSV profiler writes one row a frame. This reads it
with nothing but the standard library, so it reads what Unreal 5.8 and 5.9 write
alike, provided the few column names in `HEADLINE` keep their names; a column
that is missing is reported as missing, never as nought.
"""

from __future__ import annotations

import argparse
import collections
import csv
import dataclasses
import itertools
import pathlib
import re
import statistics
import subprocess
import sys
import time
from collections.abc import Sequence

import unreal_lock

LOCK_HOLDER = "frame-benchmark"
CSV_NAME = "frame_benchmark.csv"
MAP = "/Game/Maps/L_Dungeon"

#: The owner's main monitor. Stated rather than read, so every run draws the same number of pixels.
WIDTH, HEIGHT = 2560, 1080

#: What the owner plays with, read from the packaged game's settings file on 2026-12-21, and what a run must have drawn
#: with. A resolution quality of 0 is the engine's "choose for me": the log's `render_percent` is what it chose.
OWNERS_SETTINGS = {
    "viewport": f"{WIDTH}x{HEIGHT}", "window_mode": "1", "dynamic_resolution": "0", "interface_size": "100",
    "sg.ResolutionQuality": "0", "sg.ViewDistanceQuality": "3", "sg.AntiAliasingQuality": "3", "sg.ShadowQuality": "3",
    "sg.GlobalIlluminationQuality": "3", "sg.ReflectionQuality": "3", "sg.PostProcessQuality": "3",
    "sg.TextureQuality": "3", "sg.EffectsQuality": "3", "sg.FoliageQuality": "3", "sg.ShadingQuality": "3",
    "sg.LandscapeQuality": "3", "r.VSync": "0", "t.MaxFPS": "0",
}

#: One frame at 60 a second.
TARGET_MS = 1000.0 / 60.0

#: A frame this long is seen as a stop rather than as a low frame rate.
STALL_MS = 50.0

#: The engine's columns, and what each is called here.
HEADLINE = (
    ("FrameTime", "whole frame"),
    ("GameThreadTime", "game thread"),
    ("RenderThreadTime", "render thread"),
    ("RHIThreadTime", "RHI thread"),
    ("GPUTime", "GPU"),
)

#: 1 on the frames the figures are taken from, 0 on the warm-up's.
MEASURED = "CataclysmBenchmark/Measured"

#: The columns that split a frame's cost. `Exclusive` counts no millisecond twice within one thread.
#: `CataclysmHud/GameThread/` is the interface's parts, which `Exclusive/GameThread/CataclysmHud` holds all together.
COST_PREFIXES = ("Exclusive/", "GPU/", "CataclysmBenchmark/Driver", "CataclysmHud/GameThread/")

#: The game thread's costs, its waits among them. Together they are the frame's length: in seven recordings of
#: 2026-12-21 the two differed by 0.16 to 0.22 ms on average.
WHOLE_FRAME = "Exclusive/GameThread/"

#: Longer than any honest run, the first start's shader compiling included. This is the game and not a build, so
#: stopping it leaves nothing holding a lock.
MOST_SECONDS_A_RUN = 2400


@dataclasses.dataclass(frozen=True)
class Capture:
    """One recorded run: the columns, one row a frame, and what the engine said about itself."""

    path: pathlib.Path
    columns: tuple[str, ...]
    rows: tuple[tuple[float, ...], ...]
    metadata: dict[str, str]

    def column(self, name: str, rows: Sequence[tuple[float, ...]] | None = None) -> list[float] | None:
        """The values of one column, or None when the capture has no such column."""
        if name not in self.columns:
            return None
        at = self.columns.index(name)
        return [row[at] for row in (self.rows if rows is None else rows)]

    def part(self, measured: bool) -> list[tuple[float, ...]]:
        """The measured frames, or the warm-up's."""
        flags = self.column(MEASURED)
        if flags is None:
            raise ValueError(f"{self.path} has no {MEASURED} column, so it is not a capture of the benchmark")
        return [row for row, flag in zip(self.rows, flags, strict=True) if (flag == 1.0) == measured]


def rows_late(columns: Sequence[str], rows: Sequence[tuple[float, ...]]) -> int:
    """How many rows below its frame's costs a frame's length stands, 0 or 1: where the two agree better.

    UNREAL 5.8 WRITES THE LENGTH ONE ROW LATE. Read as it stands, a stop was explained with the costs of the frame after
    it. FOUND FROM THE RECORDING and not written down here, so that a version that writes it in its own row is read
    rightly too. The first row's length is left out: it can hold the time before the recording began.
    """
    length = columns.index("FrameTime")
    costs = [at for at, name in enumerate(columns) if name.startswith(WHOLE_FRAME)]
    if not costs or len(rows) < 2:
        return 0
    spent = [sum(row[at] for at in costs) for row in rows]

    def apart(late: int) -> float:
        return statistics.fmean(abs(rows[at][length] - spent[at - late]) for at in range(1, len(rows)))

    return min((0, 1), key=apart)


def read_capture(path: pathlib.Path) -> Capture:
    """Read the engine's CSV.

    EACH ROW THEN HOLDS ONE FRAME'S COSTS AND THAT FRAME'S LENGTH. When the engine wrote the lengths a row late
    (`rows_late`), the last frame is left out, because its length was never written. The render thread's and the GPU's
    times are a row late in Unreal 5.8 too; they stay, because nothing here compares them with costs row by row.

    THE LAST HEADER ROW IS THE ONE THAT COUNTS. A stat first seen part way
    through adds a column, so the engine writes the header again at the end, and
    rows from before it are shorter. What a short row is missing had not
    happened yet, so it is nought there.
    """
    with path.open(newline="", encoding="utf-8-sig", errors="replace") as handle:
        lines = [line for line in csv.reader(handle) if line]
    metadata: dict[str, str] = {}
    if lines and lines[-1][0].startswith("["):
        last = lines.pop()
        metadata = {key.strip("[]").lower(): value for key, value in zip(last[::2], last[1::2], strict=False)}
    headers = [index for index, line in enumerate(lines) if "FrameTime" in line]
    if not headers:
        raise ValueError(f"{path} has no FrameTime column, so it is not a CSV profile")
    columns = [name.strip() for name in lines[headers[-1]]]
    # THE EVENTS COLUMN HOLDS TEXT. Every other one is a number.
    keep = [index for index, name in enumerate(columns) if name and name.upper() != "EVENTS"]
    rows = []
    for index, line in enumerate(lines):
        if index in headers:
            continue
        rows.append(tuple(float(line[at]) if at < len(line) and line[at].strip() else 0.0 for at in keep))
    names = tuple(columns[at] for at in keep)
    if rows_late(names, rows):
        length = names.index("FrameTime")
        rows = [(*row[:length], below[length], *row[length + 1:]) for row, below in itertools.pairwise(rows)]
    return Capture(path, names, tuple(rows), metadata)


def percentile(values: Sequence[float], share: float) -> float:
    """The value `share` of the way up, between neighbours in proportion."""
    ordered = sorted(values)
    if not ordered:
        raise ValueError("no values")
    at = (len(ordered) - 1) * share
    low = int(at)
    high = min(low + 1, len(ordered) - 1)
    return ordered[low] + (ordered[high] - ordered[low]) * (at - low)


@dataclasses.dataclass(frozen=True)
class Figures:
    median: float
    p95: float
    p99: float
    worst: float

    @classmethod
    def of(cls, values: Sequence[float]) -> Figures:
        return cls(percentile(values, 0.5), percentile(values, 0.95), percentile(values, 0.99), max(values))


def headline(capture: Capture, measured: bool = True) -> dict[str, Figures | None]:
    """The figures of each headline column, None for one the capture does not have."""
    rows = capture.part(measured)
    if not rows:
        raise ValueError(f"{capture.path} has no {'measured' if measured else 'warm-up'} frames")
    found: dict[str, Figures | None] = {}
    for name, _ in HEADLINE:
        values = capture.column(name, rows)
        found[name] = None if values is None else Figures.of(values)
    return found


def costs(capture: Capture) -> list[tuple[str, float, float]]:
    """Every cost column as (name, mean, 99th percentile) over the measured frames, the largest mean first."""
    rows = capture.part(True)
    found = []
    for name in capture.columns:
        if name.startswith(COST_PREFIXES):
            values = capture.column(name, rows) or []
            found.append((name, statistics.fmean(values), percentile(values, 0.99)))
    return sorted(found, key=lambda cost: cost[1], reverse=True)


def stalls(capture: Capture, measured: bool = True) -> list[tuple[int, float, list[tuple[str, float]]]]:
    """Each frame over `STALL_MS`: its number, its length, and the three costs furthest above their own medians."""
    rows = capture.part(measured)
    frame_at = capture.columns.index("FrameTime")
    cost_at = [index for index, name in enumerate(capture.columns) if name.startswith("Exclusive/")]
    usual = {index: percentile([row[index] for row in rows], 0.5) for index in cost_at}
    found = []
    for number, row in enumerate(rows):
        if row[frame_at] > STALL_MS:
            over = sorted(((capture.columns[at], row[at] - usual[at]) for at in cost_at),
                          key=lambda cost: cost[1], reverse=True)
            found.append((number, row[frame_at], over[:3]))
    return found


def report(capture: Capture, most: int = 40) -> str:
    """Everything worth reading in one capture, as text."""
    out = [f"{capture.path}"]
    for measured, called in ((True, "MEASURED"), (False, "WARM-UP")):
        rows = capture.part(measured)
        if not rows:
            continue
        frame = capture.column("FrameTime", rows) or []
        over = sum(value > TARGET_MS for value in frame) / len(frame)
        out += ["", f"{called}: {len(rows)} frames, mean {1000.0 / statistics.fmean(frame):.1f} frames a second, "
                    f"{over:.1%} of frames over {TARGET_MS:.2f} ms",
                f"{'ms':<16}{'median':>9}{'95th':>9}{'99th':>9}{'worst':>9}"]
        for name, called_here in HEADLINE:
            figures = headline(capture, measured)[name]
            out.append(f"{called_here:<16}" + ("  not in this capture" if figures is None else
                                               f"{figures.median:>9.2f}{figures.p95:>9.2f}{figures.p99:>9.2f}"
                                               f"{figures.worst:>9.2f}"))
        for number, length, over_usual in stalls(capture, measured)[:10]:
            out.append(f"  stall: frame {number}, {length:.0f} ms; most above usual: "
                       + ", ".join(f"{name} +{extra:.1f}" for name, extra in over_usual))
    out += ["", f"{'cost, ms a frame':<60}{'mean':>9}{'99th':>9}{'frames':>9}{'in those':>9}"]
    for name, mean, p99 in costs(capture)[:most]:
        there = [value for value in capture.column(name, capture.part(True)) or [] if value > 0.0]
        out.append(f"{name:<60}{mean:>9.3f}{p99:>9.3f}{len(there):>9}{statistics.fmean(there) if there else 0.0:>9.3f}")
    return "\n".join(out)


def compare(before: Capture, after: Capture, most: int = 25) -> str:
    """What changed from one capture to the other: the headline figures, then the costs that moved most."""
    out = [f"before: {before.path}", f"after:  {after.path}", "",
           f"{'ms':<34}{'before':>9}{'after':>9}{'change':>9}{'percent':>9}"]

    def line(name: str, was: float, now: float) -> str:
        share = f"{(now - was) / was:>+9.1%}" if was else f"{'':>9}"
        return f"{name:<34}{was:>9.2f}{now:>9.2f}{now - was:>+9.2f}{share}"

    figures_before, figures_after = headline(before), headline(after)
    for name, called in HEADLINE:
        was, now = figures_before[name], figures_after[name]
        if was is None or now is None:
            out.append(f"{called:<34}  not in both captures")
            continue
        out += [line(f"{called}, median", was.median, now.median), line(f"{called}, 95th", was.p95, now.p95),
                line(f"{called}, 99th", was.p99, now.p99), line(f"{called}, worst", was.worst, now.worst)]
    old = {name: mean for name, mean, _ in costs(before)}
    new = {name: mean for name, mean, _ in costs(after)}
    moved = sorted(set(old) | set(new), key=lambda name: abs(new.get(name, 0.0) - old.get(name, 0.0)), reverse=True)
    out += ["", f"{'costs that moved most, mean ms':<60}{'before':>9}{'after':>9}{'change':>9}"]
    out += [f"{name:<60}{old.get(name, 0.0):>9.3f}{new.get(name, 0.0):>9.3f}"
            f"{new.get(name, 0.0) - old.get(name, 0.0):>+9.3f}" for name in moved[:most]]
    return "\n".join(out)


def capture_in(place: pathlib.Path) -> pathlib.Path:
    """The CSV a run left: `place` itself, or the one under it."""
    if place.is_file():
        return place
    found = sorted(place.rglob(CSV_NAME))
    if len(found) != 1:
        raise FileNotFoundError(f"{place} holds {len(found)} files called {CSV_NAME}, not one")
    return found[0]


def command_for(exe: pathlib.Path, folder: pathlib.Path, settings: Sequence[str] = (), trace: bool = False,
                project: pathlib.Path | None = None, weapon: str = "", quiet: bool = False,
                change_to: str = "", rest: int = 0, pack: int = 0, floor: str = "") -> list[str]:
    """The command line of one run. `project` when `exe` is the editor's, which plays the game without a package."""
    command = [str(exe)]
    if project is not None:
        command.append(str(project))
    command.append(MAP)
    if project is not None:
        command += ["-game", "-LiveCoding=false"]
    command += ["-CataclysmBenchmark=fight", "-FixedSeed", f"-CataclysmBenchmarkOut={folder.as_posix()}/",
                f"-UserDir={(folder / 'user').as_posix()}/", f"-ResX={WIDTH}", f"-ResY={HEIGHT}", "-unattended",
                "-nosplash", "-csvGpuStats"]
    if weapon:
        command.append(f"-CataclysmBenchmarkWeapon={weapon}")
    if change_to:
        command += [f"-CataclysmBenchmarkChangeTo={change_to}", f"-CataclysmBenchmarkRest={rest}"]
    if pack:
        command.append(f"-CataclysmBenchmarkPack={pack}")
    if floor:
        command.append(f"-CataclysmBenchmarkFloor={floor}")
    if quiet:
        command.append("-nosound")
    if settings:
        command.append("-dpcvars=" + ",".join(settings))
    if trace:
        # NAMED EVENTS COST TIME THEMSELVES, so a traced run says where time goes and never how long a frame is.
        command += ["-trace=cpu,gpu,frame,bookmark", "-statnamedevents", f"-tracefile={folder.as_posix()}/run.utrace"]
    return command


def same(one: str, other: str) -> bool:
    """Alike as numbers when both are: a console variable prints 0 as "0", "0.0" or "0.000000"."""
    try:
        return float(one) == float(other)
    except ValueError:
        return one == other


def wrong_settings(log: str) -> str | None:
    """Which settings were not the owner's, or None when all of them were."""
    found = re.search(r"FRAME BENCHMARK SETTINGS: (.*)", log)
    if not found:
        return "the log has no FRAME BENCHMARK SETTINGS line, so the scene was never built"
    drawn = dict(pair.split("=", 1) for pair in found[1].split() if "=" in pair)
    differ = [f"{name} was {drawn.get(name, 'not logged')} and not {wanted}"
              for name, wanted in OWNERS_SETTINGS.items() if not same(drawn.get(name, "not logged"), wanted)]
    return "the picture was not drawn as the owner's is: " + "; ".join(differ) if differ else None


def run_once(command: Sequence[str], folder: pathlib.Path, most_seconds: float = MOST_SECONDS_A_RUN) -> str | None:
    """Play one run into `folder`. None when it recorded what it should have, else what went wrong."""
    if folder.exists() and any(folder.iterdir()):
        return f"{folder} is not empty; a run needs a folder of its own"
    folder.mkdir(parents=True, exist_ok=True)
    try:
        code = subprocess.run(list(command), timeout=most_seconds, check=False).returncode
    except subprocess.TimeoutExpired:
        return f"the game was still running after {most_seconds:.0f} seconds and was stopped"
    logs = sorted((folder / "user").rglob("*.log"), key=lambda path: path.stat().st_mtime)
    log = logs[-1].read_text(encoding="utf-8", errors="replace") if logs else ""
    for line in log.splitlines():
        if "FRAME BENCHMARK" in line:
            print("  " + line[line.index("FRAME BENCHMARK"):])
    for why, times in collections.Counter(re.findall(r"The run record was written for ([^:]+):", log)).most_common():
        print(f"  saved {times} times for {why}")
    if code != 0:
        return f"the game exited with {code}"
    if "FRAME BENCHMARK DONE" not in log:
        return "the game exited with 0 and its log does not say the benchmark finished"
    return wrong_settings(log)


def run(args: argparse.Namespace) -> int:
    lock = unreal_lock.lock_path()
    taken, message = unreal_lock.acquire(LOCK_HOLDER, lock)
    print(message)
    if not taken:
        return 1
    try:
        done = []
        for number in range(1, args.runs + 1):
            folder = args.out.resolve() / f"run{number}"
            command = command_for(args.exe.resolve(), folder, args.set, args.trace, args.project, args.weapon, args.quiet,
                                  args.change_to, args.rest, args.pack, args.floor)
            print(f"run {number} of {args.runs}: {subprocess.list2cmdline(command)}", flush=True)
            started = time.monotonic()
            wrong = run_once(command, folder)
            if wrong:
                print(f"FAILED: {wrong}")
                return 1
            print(f"  took {time.monotonic() - started:.0f} seconds")
            done.append(read_capture(capture_in(folder)))
        for capture in done:
            print("\n" + report(capture, args.most))
        for later in done[1:]:
            print("\n" + compare(done[0], later))
        return 0
    finally:
        print(unreal_lock.release(LOCK_HOLDER, lock)[1])


def main(argv: Sequence[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = parser.add_subparsers(dest="command", required=True)
    play = sub.add_parser("run", help="play the benchmark and report it")
    play.add_argument("--exe", type=pathlib.Path, required=True,
                      help="the packaged game's Binaries/Win64/Cataclysm.exe, or UnrealEditor.exe with --project")
    play.add_argument("--project", type=pathlib.Path, help="Cataclysm.uproject, when --exe is the editor's")
    play.add_argument("--out", type=pathlib.Path, required=True, help="an empty folder for the runs")
    play.add_argument("--runs", type=int, default=2)
    play.add_argument("--weapon", default="", help="the weapon it is fought with, Demonic_Dagger for example, in place of the "
                                                   "Death staff; compare only runs with the same one")
    play.add_argument("--change-to", default="", help="a weapon that comes into the hand in the middle of the fight")
    play.add_argument("--rest", type=int, default=0, help="for how many frames its skills are left alone after that")
    play.add_argument("--pack", type=int, default=0, help="how many creatures fight the player at once; 0 is the usual 24")
    play.add_argument("--floor", default="", choices=["", "town", "field", "islands"],
                      help="the Void's town, War's field or Demonic's lava islands in place of the Halls")
    play.add_argument("--quiet", action="store_true", help="without sound; compare only runs that are alike in this")
    play.add_argument("--set", action="append", default=[], metavar="NAME=VALUE",
                      help="a console variable to start with, to price one thing by turning it off")
    play.add_argument("--trace", action="store_true", help="also record an Unreal Insights trace, which slows the game")
    play.add_argument("--most", type=int, default=40, help="how many costs to list")
    read = sub.add_parser("report", help="report one run already recorded")
    read.add_argument("capture", type=pathlib.Path)
    read.add_argument("--most", type=int, default=40)
    both = sub.add_parser("compare", help="compare two runs already recorded")
    both.add_argument("before", type=pathlib.Path)
    both.add_argument("after", type=pathlib.Path)
    args = parser.parse_args(argv)
    if args.command == "run":
        return run(args)
    if args.command == "report":
        print(report(read_capture(capture_in(args.capture)), args.most))
        return 0
    print(compare(read_capture(capture_in(args.before)), read_capture(capture_in(args.after))))
    return 0


if __name__ == "__main__":
    sys.exit(main())
