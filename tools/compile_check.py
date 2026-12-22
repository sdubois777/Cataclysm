"""Reads the project's C++ with the compiler, without a build and without the Unreal lock.

    python tools/compile_check.py                     what this branch changes since it left origin/development
    python tools/compile_check.py --since HEAD~1      what has changed since a commit
    python tools/compile_check.py --all               every file, some minutes
    python tools/compile_check.py --only ForgeTests   the groups that hold a source file with this in its path

WHEN TO USE IT. Before asking for a turn on the machine's one Unreal Engine. On 2026-12-21 four compile faults in new tests
cost two builds. The first time this read a joined tree it found a fifth, while another session had the engine, and the build
that followed passed at once.

WHAT IT DOES. It makes the generated headers with Unreal Header Tool in a folder of its own, puts the source files into the
same groups as UnrealBuildTool, and has cl.exe read each group with `/Zs`, which checks and writes nothing. It takes neither the
Unreal lock nor UnrealBuildTool's, starts no editor and changes no file git knows. Two compilers run at a time, at the lowest
priority, so that a build beside it goes first. One check runs at a time on this machine: a second one waits.

WHAT IT NEEDS. One checkout on this machine that has been built: its compiler options and its precompiled header of the engine
are read. This checkout's own build is taken when there is one, then the main checkout's, then the newest other one.

WHAT IT CANNOT SAY. Whether the project links: a function that is declared, called and never written passes here. And a module
added to a `Build.cs` is not on the include path until a build has made its options; it says so when a `Build.cs` differs.

THE EXIT CODE is 0 when nothing that was read has an error, 1 when something has, and 2 when nothing could be checked.
"""
from __future__ import annotations

import argparse
import concurrent.futures
import contextlib
import dataclasses
import json
import os
import pathlib
import re
import subprocess
import sys
import time
from collections.abc import Callable, Iterable, Iterator, Mapping, Sequence

import unreal_build

REPO_ROOT = unreal_build.REPO_ROOT
ENGINE = unreal_build.ENGINE_ROOT / "Engine"
MANIFEST = "game/Intermediate/Build/Win64/CataclysmEditor/CataclysmEditor.uhtmanifest"
OBJECTS = "game/Intermediate/Build/Win64/x64/UnrealEditor/Development"
HEADERS = "game/Intermediate/Build/Win64/UnrealEditor/Inc"

#: UnrealBuildTool's rules for its groups, read off the 83 groups of a build of 2026-12-21, which these reproduce.
FULL = 384 * 1024  # a group is closed by the file that takes it past this many bytes; a bigger file is a group of its own
GENERATED = 4096  # what a generated file counts, whatever its size
FEWEST = 32  # a module with fewer source files is not grouped

#: How often a check that waits for another one looks again.
WAIT_SECONDS = 5

#: The lowest priority, because a build's own compilers already run below normal; and without a window. Only Windows has both.
QUIET = getattr(subprocess, "IDLE_PRIORITY_CLASS", 0) | getattr(subprocess, "CREATE_NO_WINDOW", 0)

MARKUP = re.compile(r"^\s*(?:UCLASS|USTRUCT|UENUM|UINTERFACE|UDELEGATE)\b", re.M)
INCLUDE = re.compile(r'^\s*#\s*include\s+"([^"]+)"', re.M)
FAULT = re.compile(r": (?:fatal )?(error|warning) ")


class CannotCheck(Exception):
    """Something the check needs is not there. No statement about the source."""


@dataclasses.dataclass(frozen=True)
class Built:
    """A checkout that has been built, and what the check takes from it."""
    root: pathlib.Path
    modules: tuple[str, ...]
    precompiled: pathlib.Path
    compiler: pathlib.Path


@dataclasses.dataclass(frozen=True)
class Group:
    """Source files the compiler reads as one, as UnrealBuildTool would hand them over."""
    name: str
    files: tuple[pathlib.Path, ...]


@dataclasses.dataclass(frozen=True)
class Said:
    """What the compiler said about one group."""
    group: Group
    code: int
    seconds: float
    faults: tuple[str, ...]


def git(*asked: str) -> str:
    return subprocess.run(["git", *asked], cwd=REPO_ROOT, capture_output=True, text=True, encoding="utf-8", check=True).stdout


@contextlib.contextmanager
def only_one() -> Iterator[None]:
    """Hold this machine's one place for a check. Windows takes the file away when the process ends, however it ends."""
    place = pathlib.Path(git("rev-parse", "--path-format=absolute", "--git-common-dir").strip(), "cataclysm-compile-check")
    waiting = False
    while True:
        try:
            held = os.open(place, os.O_CREAT | os.O_EXCL | os.O_WRONLY | getattr(os, "O_TEMPORARY", 0))
            break
        except OSError:  # there already, or held open by the process that made it
            if not waiting:
                print("Another compile check runs on this machine. Waiting for its end.", flush=True)
            waiting = True
            time.sleep(WAIT_SECONDS)
    try:
        yield
    finally:
        os.close(held)
        place.unlink(missing_ok=True)


def modules_of(root: pathlib.Path) -> tuple[str, ...]:
    return tuple(sorted(path.parent.name for path in (root / "game/Source").glob("*/*.Build.cs")))


def read_built(root: pathlib.Path) -> Built | None:
    """What the check needs from `root`'s last build, or None when it is not all there."""
    modules = modules_of(root)
    if not modules or not (root / MANIFEST).is_file():
        return None
    shared = [root / OBJECTS / module / f"{module}.Shared.rsp" for module in modules]
    if not all(path.is_file() for path in shared):
        return None
    try:
        precompiled = pathlib.Path(re.search(r'^/Fp"([^"]+)"', sample(root, modules[0]), re.M)[1])
        tools = re.search(r'"([^"]*/MSVC/[^"/]+)/include"', shared[0].read_text(encoding="utf-8"), re.I)[1]
    except (StopIteration, TypeError):
        return None
    compiler = pathlib.Path(tools, "bin/Hostx64/x64/cl.exe")
    return Built(root, modules, precompiled, compiler) if precompiled.is_file() and compiler.is_file() else None


def sample(root: pathlib.Path, module: str) -> str:
    """The options of one written source file of a module, or of one group."""
    return next(path for path in sorted((root / OBJECTS / module).glob("*.cpp.obj.rsp")) if ".gen." not in path.name).read_text(
        encoding="utf-8")


def find_built(checkouts: Iterable[pathlib.Path]) -> Built:
    """This checkout's own build, then the main checkout's, then the newest of the others. Git lists the main one first."""
    checkouts = list(checkouts)
    for root in [REPO_ROOT, *checkouts[:1]]:
        if built := read_built(root):
            return built
    if others := [built for root in checkouts[1:] if (built := read_built(root))]:
        return max(others, key=lambda built: (built.root / MANIFEST).stat().st_mtime)
    raise CannotCheck("no checkout on this machine has been built, so there are no compiler options and no precompiled header "
                      "to read. Give one with --built, or build once.")


def checkouts_of(listed: str) -> list[pathlib.Path]:
    """The folders in what `git worktree list --porcelain` printed."""
    return [pathlib.Path(line.removeprefix("worktree ")) for line in listed.splitlines() if line.startswith("worktree ")]


def changed_since(commit: str) -> set[str]:
    """Paths under game/Source that differ from `commit` now, deleted ones and files git does not know included."""
    changed = git("diff", "--name-only", commit, "--", "game/Source").splitlines()
    return {*changed, *git("ls-files", "--others", "--exclude-standard", "--", "game/Source").splitlines()}


def reached(changed: Iterable[str], sources: Mapping[str, str], modules: Sequence[str]) -> set[str]:
    """`changed`, and every file of `sources` that includes one of them, directly or through others. A deleted header reaches
    the files that still include it."""
    includers: dict[str, set[str]] = {}
    for name, text in sources.items():
        for included in INCLUDE.findall(text):
            for folder in [name.rsplit("/", 1)[0], *(f"game/Source/{module}" for module in modules)]:
                includers.setdefault(f"{folder}/{included}", set()).add(name)
    found, new = set(changed), set(changed)
    while new:
        new = {name for one in new for name in includers.get(one, ())} - found
        found |= new
    return found


def grouped(module: str, generated: Sequence[pathlib.Path], written: Sequence[pathlib.Path],
            size: Callable[[pathlib.Path], int] = lambda path: path.stat().st_size) -> list[Group]:
    """A module's files in the groups UnrealBuildTool makes of them."""
    generated, written = (sorted(files, key=lambda path: str(path).lower()) for files in (generated, written))
    if len(written) < FEWEST:
        return [*([Group(f"Module.{module}.gen", tuple(generated))] if generated else []),
                *(Group(path.name, (path,)) for path in written)]
    counted: list[tuple[pathlib.Path | None, int]] = [(path, GENERATED) for path in generated]
    counted.append((None, GENERATED))  # its own PerModuleInline.gen.cpp, which holds nothing to check and takes up room
    counted += [(path, size(path)) for path in written]
    groups: list[list[pathlib.Path | None]] = [[]]
    room = FULL
    for path, count in counted:
        if count > FULL:
            continue
        groups[-1].append(path)
        room -= count
        if room < 0:
            groups.append([])
            room = FULL
    groups += [[path] for path, count in counted if count > FULL]
    files = [tuple(path for path in group if path) for group in groups]
    return [Group(f"Module.{module}.{number}", group) for number, group in enumerate((group for group in files if group), 1)]


def windows(path: pathlib.Path | str) -> str:
    return str(path).replace("/", "\\")


def make_headers(built: Built, out: pathlib.Path) -> tuple[int, str]:
    """Make this checkout's generated headers in `out`/Inc, from the built checkout's own instructions to Unreal Header Tool."""
    manifest = json.loads((built.root / MANIFEST).read_text(encoding="utf-8-sig"))
    manifest["ExternalDependenciesFile"] = windows(out / "check.deps")
    theirs, ours = windows(built.root), windows(REPO_ROOT)
    for one in manifest["Modules"]:
        if one["Name"] in built.modules and one["BaseDirectory"].lower().startswith(theirs.lower() + "\\"):
            folder = REPO_ROOT / "game/Source" / one["Name"]
            inc = out / "Inc" / one["Name"] / "UHT"
            inc.mkdir(parents=True, exist_ok=True)
            one["BaseDirectory"] = windows(folder)
            one["IncludePaths"] = [path.replace(theirs, ours) for path in one["IncludePaths"]]
            one["OutputDirectory"] = windows(inc)
            one["GeneratedCPPFilenameBase"] = windows(inc / f"{one['Name']}.gen")
            one["PrivateHeaders"] = sorted(windows(path) for path in folder.rglob("*.h")
                                           if MARKUP.search(path.read_text(encoding="utf-8", errors="replace")))
    own = out / "check.uhtmanifest"
    own.write_text(json.dumps(manifest, indent=1), encoding="utf-8")
    dotnet = next((ENGINE / "Binaries/ThirdParty/DotNet").glob("*/win-x64/dotnet.exe"), None)
    if dotnet is None:
        raise CannotCheck(f"no .NET under {ENGINE}, so Unreal Header Tool cannot run")
    # -NoLog: its log file is the one a build at this moment is writing.
    done = subprocess.run([str(dotnet), str(ENGINE / "Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll"), "-Mode=UnrealHeaderTool",
                           windows(REPO_ROOT / "game/Cataclysm.uproject"), windows(own), "-NoLog", "-NoGoWide"],
                          capture_output=True, text=True, encoding="utf-8", errors="replace", creationflags=QUIET,
                          cwd=ENGINE / "Source")
    return done.returncode, done.stdout + done.stderr


def options(built: Built, module: str, out: pathlib.Path) -> list[str]:
    """The options a build gives the module's files, with this checkout's source and generated headers in place of the built
    one's, and `/Zs` in place of an object file."""
    shared = (built.root / OBJECTS / module / f"{module}.Shared.rsp").read_text(encoding="utf-8")
    for one in built.modules:
        shared = shared.replace(f"{(built.root / HEADERS).as_posix()}/{one}/UHT", f"{out.as_posix()}/Inc/{one}/UHT")
    shared = shared.replace(f"{built.root.as_posix()}/game/Source", f"{REPO_ROOT.as_posix()}/game/Source")
    own = out / f"{module}.Shared.rsp"
    own.write_text(shared, encoding="utf-8")
    kept = [line for line in sample(built.root, module).splitlines()
            if line.startswith(("/FI", "/Yu", "/Fp", "/nologo", "/TP", "/GR", "/std", "/wd", "/we"))]
    return [f'@"{own.as_posix()}"', *kept, "/Zs"]


def faults_in(text: str) -> tuple[str, ...]:
    """The lines of the compiler's that name an error or a warning, each once."""
    return tuple(dict.fromkeys(line.strip() for line in text.splitlines() if FAULT.search(line)))


def is_error(line: str) -> bool:
    return FAULT.search(line)[1] == "error"


def read_group(built: Built, group: Group, asked: Sequence[str], out: pathlib.Path) -> Said:
    """Have the compiler read one group. What it said in full is kept beside the group's file."""
    unity = out / f"{group.name}.unity.cpp"
    unity.write_text("".join(f'#include "{path.as_posix()}"\n' for path in group.files), encoding="utf-8")
    rsp = out / f"{group.name}.rsp"
    rsp.write_text("\n".join([f'"{unity.as_posix()}"', *asked]), encoding="utf-8")
    began = time.monotonic()
    done = subprocess.run([str(built.compiler), f"@{rsp.as_posix()}"], capture_output=True, text=True, encoding="utf-8",
                          errors="replace", creationflags=QUIET, cwd=ENGINE / "Source")
    text = done.stdout + done.stderr
    (out / f"{group.name}.said.txt").write_text(text, encoding="utf-8")
    faults = faults_in(text)
    if done.returncode and not any(map(is_error, faults)):
        raise CannotCheck(f"the compiler ended with {done.returncode} on {group.name} and named no error:\n{text[-1500:]}")
    return Said(group, done.returncode, time.monotonic() - began, faults)


def sources_of(root: pathlib.Path) -> dict[str, str]:
    return {path.relative_to(root).as_posix(): path.read_text(encoding="utf-8", errors="replace")
            for path in (root / "game/Source").rglob("*") if path.suffix in (".h", ".cpp", ".inl")}


def other_rules(built: Built) -> list[str]:
    """The `Build.cs` files that are not the ones the built checkout was built with."""
    names = {path.relative_to(root).as_posix() for root in (REPO_ROOT, built.root)
             for path in (root / "game/Source").glob("*/*.Build.cs")}
    return sorted(name for name in names if len({(root / name).read_bytes().replace(b"\r\n", b"\n") if (root / name).is_file()
                                                 else b"" for root in (REPO_ROOT, built.root)}) > 1)


def check(asked: argparse.Namespace) -> int:
    modules = modules_of(REPO_ROOT)
    wanted: Callable[[pathlib.Path], bool]
    if asked.all:
        wanted = lambda path: True  # noqa: E731
        print("Reading every file")
    elif asked.only:
        wanted = lambda path: re.search(asked.only, path.as_posix(), re.I) is not None  # noqa: E731
        print(f"Reading the groups that hold a file with {asked.only!r} in its path")
    else:
        since = asked.since or git("merge-base", "origin/development", "HEAD").strip()
        changed = changed_since(since)
        names = reached(changed, sources_of(REPO_ROOT), modules)
        # A header's generated file includes the header, so it is reached with it.
        paths = {name for name in names if name.endswith(".cpp")}
        made = {pathlib.PurePosixPath(name).stem + ".gen.cpp" for name in names if name.endswith(".h")}
        wanted = lambda path: path.name in made or (  # noqa: E731
            path.is_relative_to(REPO_ROOT) and path.relative_to(REPO_ROOT).as_posix() in paths)
        print(f"{len(changed)} files of game/Source differ from {since[:9]}; {len(names)} files are reached by them")
        if not changed:
            print("Nothing to check.")
            return 0

    built = read_built(asked.built.resolve()) if asked.built else find_built(checkouts_of(git("worktree", "list", "--porcelain")))
    if built is None:
        raise CannotCheck(f"{asked.built} has not been built, or not completely")
    print(f"Compiler options and precompiled header: the build of {built.root}")
    if rules := other_rules(built):
        print(f"NOTE: {', '.join(rules)} differ from the ones of that build. A module added there is not on the include path here, "
              "and what is said about it may be wrong.")
    with only_one():
        return read(built, modules, wanted, asked)


def read(built: Built, modules: Sequence[str], wanted: Callable[[pathlib.Path], bool], asked: argparse.Namespace) -> int:
    """Make the headers, have the compiler read every group that holds a wanted file, and say what it found."""
    began = time.monotonic()
    out = asked.out or REPO_ROOT / "game/Intermediate/CompileCheck"
    out.mkdir(parents=True, exist_ok=True)
    for old in [*out.glob("Inc/*/UHT/*"), *out.glob("*.said.txt")]:
        old.unlink()
    code, text = make_headers(built, out)
    if code:
        print(text[-4000:])
        print(f"COMPILE CHECK FAILED: Unreal Header Tool ended with {code}, and no file was read.")
        return 1

    work, every = [], 0
    for module in modules:
        groups = grouped(module, list((out / "Inc" / module / "UHT").glob("*.gen.cpp")),
                         list((REPO_ROOT / "game/Source" / module).rglob("*.cpp")))
        every += len(groups)
        chosen = [group for group in groups if any(map(wanted, group.files))]
        if chosen:
            said = options(built, module, out)
            work += [(group, said) for group in chosen]
    if not work:
        raise CannotCheck(f"none of the {every} groups holds a file that was asked for")
    print(f"{len(work)} of {every} groups to read, {asked.workers} at a time", flush=True)

    errors = warnings = 0
    with concurrent.futures.ThreadPoolExecutor(asked.workers) as pool:
        for said in pool.map(lambda one: read_group(built, one[0], one[1], out), work):
            wrong = sum(map(is_error, said.faults))
            errors += wrong
            warnings += len(said.faults) - wrong
            if said.faults:
                print(f"{said.group.name}: {len(said.group.files)} files, {said.seconds:.0f} s", flush=True)
                for line in said.faults[:asked.most]:
                    print("  " + line)
                if len(said.faults) > asked.most:
                    print(f"  and {len(said.faults) - asked.most} more, in {out / (said.group.name + '.said.txt')}")
    print(f"COMPILE CHECK {'FAILED' if errors else 'PASSED'}: {len(work)} of {every} groups read, {errors} errors, {warnings} "
          f"warnings, {time.monotonic() - began:.0f} s. Linking is not checked.")
    return 1 if errors else 0


def main(argv: Sequence[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="compile_check.py", description=__doc__.splitlines()[0])
    what = parser.add_mutually_exclusive_group()
    what.add_argument("--since", metavar="COMMIT", help="read what has changed since this commit, and what includes it")
    what.add_argument("--all", action="store_true", help="read every file")
    what.add_argument("--only", metavar="REGEX", help="read the groups that hold a file with this in its path")
    parser.add_argument("--built", type=pathlib.Path, metavar="FOLDER", help="the built checkout to take the options from")
    parser.add_argument("--out", type=pathlib.Path, metavar="FOLDER", help="where it writes, instead of game/Intermediate/CompileCheck")
    parser.add_argument("--workers", type=int, default=2, help="compilers at a time")
    parser.add_argument("--most", type=int, default=20, help="lines shown of one group")
    try:
        return check(parser.parse_args(argv))
    except CannotCheck as reason:
        print(f"NOTHING WAS CHECKED: {reason}")
        return 2


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.exit(main())
