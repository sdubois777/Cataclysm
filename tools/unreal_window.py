"""Run the Unreal window of one branch, or of several joined branches, from short registration files.

    python tools/unreal_window.py --check <registration>...
    python -u tools/unreal_window.py --name <session> --commit <full id> <registration>...

A WINDOW is the time in which one session has this desktop's only Unreal Engine to itself: the branch is built, its
editor steps are run, its own test groups run, its guard proofs are made, and the whole suite runs. Until 2026-12-21 every
session wrote a script of its own for that, and one session combined what six of them had registered by hand.

`--check` needs no Unreal. It takes no lock, starts nothing and writes nothing. It says what is wrong with the
registrations or the tree, what the window will do, and which older test groups the branches may have changed. Without it
the same checks run first, then the window, which STOPS AT THE FIRST DIFFERENCE from what was registered.

Run a window in the background, without a timeout (CLAUDE.md), and only when the waiting list of the machine says it is
your turn. It tests the tree this file lies in. It takes the Unreal lock and releases it however it ends. It commits what
the editor steps change. It pushes nothing.

After a stop, correct the fault, commit it, and start again with the options that the window printed at its end: it builds
and leaves out the parts that are done. `--groups A+B` runs those groups in place of the registered ones, and runs them
first when the window begins at the proofs or at the whole run. `--older` adds the tests that `--check` found the branches
change and no registration names, so that a fault in them shows before the guard proofs and not in the whole run.

`--whole-first` runs the whole suite where the groups would run. It is for MANY JOINED BRANCHES: their groups run in one
editor and the whole suite in four, so it costs little more time, and it shows every fault at once. It is not repeated at the
end when it passed and nothing was committed since.

## The registration: a Python file of plain values, `<tag>_window.py`

    COMMIT = "<the full id of the branch's last commit>"
    TITLE = "Clearing a Void dungeon takes Void stacks off its city"      # for the table of proofs; else the tag
    GROUPS = {"Cataclysm.VoidStackRemoval.": 6}                           # filter: tests it picks at COMMIT
    BROUGHT = 6                                                           # tests more than the tree had without the branch
    EDITOR_STEPS = [{"run": ["tools/run_editor_python.py", "tools/generate_datatable_assets.py"],
                     "changes": ["game/Content/Data/DT_CityUpgrades.uasset", "game/Data/datatable_asset_sources.json"],
                     "commit": "DT_CityUpgrades is rebuilt from its table"}]
    PROOFS = [{"name": "a clear takes no stacks off",
               "files": {"game/Source/CataclysmEmpire/Empire/CataclysmEmpireRun.cpp": [("the line", "its break")]},
               "tests": "Cataclysm.VoidStackRemoval.",                    # several filters are joined with +
               "fails": ["AClearedHollowTakesThreeOffAndNeverBelowNone"]}]

`COMMIT`, `GROUPS` and `BROUGHT` must be there. A name set further up may be used in a later value and texts may be joined
with +; nothing else is computed and nothing is run, so reading a registration starts nothing. A name nobody reads, a field
misspelt for example, is refused.

A TEST IS NAMED by its last part, or in full where two tests share the last part.

SOME BRANCHES HAVE TO SHOW A FAULT ON THE OLD ASSETS, or record figures from a run. Then the groups run twice:

| Field | What it says |
|---|---|
| `FIRST_RUN_FAILS` | The tests that must fail in the first run of the groups. All pass in the second |
| `FIRST_RUN_MAY_FAIL` | Tests that may fail there |
| a step's `"after_first_run": True` | The step runs between the two |
| a step's `"only_if_failed": "<test>"` | It runs only when that test failed in the first run |

Both lists of failures may be a dict, `{"TheTest": "words of its assertion"}`: then every error of that test must hold those
words. A test that fails in its own set-up is otherwise taken for the fault it was meant to show.

WHAT ELSE A BRANCH MAY NEED:

| Field | What it says |
|---|---|
| `COPY_FIRST` | Folders git ignores, copied into the tree before the build: `[{"from": "C:/...", "to": "game/Content/APack", "without": ["Maps"]}]`. One that is there already is left alone |
| a step's `"delete_first": [paths]` | Files to delete before the step runs, for a generator that leaves alone what is there |
| `PRINTS` | Patterns of lines in the groups' log to print and to keep, from where the pattern begins: what a test measured |
| `AFTERWARDS` | Commands to run when the whole run has passed and the window still has Unreal, to take pictures for example. One that fails is reported, and the window has passed all the same |

`run` and `AFTERWARDS` hold one command, or several as a list of lists. They may use `{log}`, the first run's log, `{commit}`,
the commit it ran on, `{date}`, and `{out}`, the folder this start of the window writes into.

## Several branches

The registrations of a joined branch are given together. Their groups run in one editor, each group once. Steps that run
the same commands become one, which must change what all of them name. Round A of the guard proofs holds the first proof
of each branch, round B the second, round C the third, so the rounds cost the builds of one branch. A proof goes to a
later round when it breaks a place another one breaks, or when both predict the same test.

What was committed on the joined branch itself, a fix for example, may have a registration of its own. Its `COMMIT` is the
joined branch's last commit, and `BROUGHT` counts only the tests that none of the others brings.
"""

from __future__ import annotations

import argparse
import ast
import dataclasses
import functools
import hashlib
import io
import itertools
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tarfile
import time
import traceback
from collections.abc import Collection, Iterable, Iterator, Mapping, Sequence

import unreal_build
import unreal_lock
import unreal_parallel

#: The owner's limit for one change, 2026-09-14.
MOST_PROOFS = 3

#: The parts of a window, in order. It may begin again at each after a stop, and always builds first.
STAGES = ("steps", "step-2", "step-3", "step-4", "step-5", "step-6", "first-run", "second-run", "proofs", "round-B", "round-C",
          "whole")

#: What must not run beside a window. The continuous integration runner compiles with the same engine. NOT THE COMPILER: a
#: session may have it read C++ without a build, and the tool's own build waits for another session's.
UNREAL_PROGRAM = re.compile(r"(Runner\.Worker|UnrealEditor|UnrealEditor-Cmd|UnrealBuildTool|ShaderCompileWorker|UbaHost|"
                            r"UbaAgent)\.exe$", re.IGNORECASE)

#: The lines of the `tests` command that a report quotes.
QUOTED = re.compile(r"^(?:Process \d|Tests: |Group |Test saves: |MCP server: |Declared: |FAILED|.*memory is free)")
PERFORMED = re.compile(r"^Tests: (\d+) tests? performed", re.MULTILINE)
COMPILE_ERROR = re.compile(r"error C\d|error LNK|fatal error|error:|Exception|Unable to build")

#: One test's lines in the log, which the engine writes when the test has ended.
EVENTS = re.compile(r"LogAutomationController: BeginEvents: (\S+)\n(.*?)LogAutomationController: EndEvents: \1$",
                    re.MULTILINE | re.DOTALL)
ERROR = re.compile(r"LogAutomationController: Error: (.*)")


class Stop(Exception):
    """The window ends here: something is not as it was registered."""


class BadRegistration(ValueError):
    """A registration that cannot be used, and every reason."""


# ---------------------------------------------------------------------------
# The registration
# ---------------------------------------------------------------------------


@dataclasses.dataclass(frozen=True)
class Step:
    """One editor step: its commands, the files it must change and no others, and the message they are committed with."""

    run: tuple[tuple[str, ...], ...]
    changes: frozenset[str]
    commit: str
    delete_first: frozenset[str] = frozenset()
    after_first_run: bool = False
    only_if_failed: str = ""

    @property
    def said(self) -> str:
        return " and ".join(f"`{' '.join(command)}`" for command in self.run)


@dataclasses.dataclass(frozen=True)
class Copy:
    """A folder git ignores that the window needs in the tree, an art pack for example."""

    source: str
    to: str
    without: tuple[str, ...] = ()


@dataclasses.dataclass(frozen=True)
class Proof:
    """One guard proof: what it breaks, the filters of the tests it runs, and the tests that must fail."""

    name: str
    files: Mapping[str, tuple[tuple[str, str], ...]]
    tests: tuple[str, ...]
    fails: tuple[str, ...]


@dataclasses.dataclass(frozen=True)
class Registration:
    """What one branch registered."""

    tag: str
    title: str
    commit: str
    groups: Mapping[str, int]
    brought: int
    steps: tuple[Step, ...] = ()
    #: Test: words every one of its errors must hold, or "".
    fails: Mapping[str, str] = dataclasses.field(default_factory=dict)
    may_fail: Mapping[str, str] = dataclasses.field(default_factory=dict)
    proofs: tuple[Proof, ...] = ()
    prints: tuple[str, ...] = ()
    copies: tuple[Copy, ...] = ()
    afterwards: tuple[tuple[str, ...], ...] = ()


FIELDS = ("COMMIT", "TITLE", "GROUPS", "BROUGHT", "COPY_FIRST", "EDITOR_STEPS", "FIRST_RUN_FAILS", "FIRST_RUN_MAY_FAIL",
          "PROOFS", "PRINTS", "AFTERWARDS")


def plain_value(node: ast.expr, named: Mapping[str, object], used: set[str]) -> object:
    """The value `node` states. Text, numbers, True and False, and lists, tuples, sets and dicts of them; a name already in
    `named`; and + between two of a kind."""
    def value(inner: ast.expr) -> object:
        return plain_value(inner, named, used)

    match node:
        case ast.Constant():
            return node.value
        case ast.Name() if node.id in named:
            used.add(node.id)
            return named[node.id]
        case ast.List() | ast.Tuple():
            return [value(one) for one in node.elts]
        case ast.Set():
            return {value(one) for one in node.elts}
        case ast.Dict() if None not in node.keys:
            stated = {}
            for key, inner in zip(node.keys, node.values, strict=True):
                if (said := value(key)) in stated:
                    raise BadRegistration(f"line {key.lineno}: {said!r} is stated twice")
                stated[said] = value(inner)
            return stated
        case ast.BinOp(op=ast.Add()):
            left, right = value(node.left), value(node.right)
            if type(left) is type(right) and isinstance(left, (str, list)):
                return left + right
    raise BadRegistration(f"line {node.lineno}: only plain values are read, and this is not one: {ast.unparse(node)[:90]}")


def stated_in(path: pathlib.Path) -> dict[str, object]:
    """Every field the file states. It is read and not run."""
    named: dict[str, object] = {}
    used: set[str] = set()
    for line in ast.parse(path.read_text(encoding="utf-8"), str(path)).body:
        match line:
            case ast.Expr(value=ast.Constant()):
                continue  # A comment written as a text.
            case ast.Assign(targets=[ast.Name(id=name)]):
                if name in named:
                    raise BadRegistration(f"line {line.lineno}: {name} is set twice")
                named[name] = plain_value(line.value, named, used)
            case _:
                raise BadRegistration(f"line {line.lineno}: only lines like NAME = value are read")
    if unread := [name for name in named if name not in FIELDS and name not in used]:
        raise BadRegistration(f"nothing reads {', '.join(unread)}. The fields are {', '.join(FIELDS)}")
    return {name: named[name] for name in named if name in FIELDS}


def read_registration(path: pathlib.Path) -> Registration:
    """The registration in `path`, or a `BadRegistration` that names the file and everything wrong with its form."""
    try:
        stated = stated_in(path)
    except SyntaxError as error:
        raise BadRegistration(f"{path.name}: line {error.lineno}: {error.msg}") from error
    except BadRegistration as error:
        raise BadRegistration(f"{path.name}: {error}") from error

    wrong: list[str] = []

    def is_text(value: object) -> bool:
        return isinstance(value, str) and bool(value.strip())

    def texts(value: object, what: str) -> tuple[str, ...]:
        if isinstance(value, (list, set)) and all(map(is_text, value)):
            return tuple(value)
        wrong.append(f"{what} must be a list of texts")
        return ()

    def table(value: object, what: str, keys: Collection[str], optional: Collection[str] = ()) -> dict:
        if not isinstance(value, dict):
            wrong.append(f"{what} must be a dict")
            return {}
        if missing := [key for key in keys if key not in value]:
            wrong.append(f"{what} has no {', '.join(missing)}")
        if unknown := [str(key) for key in value if key not in keys and key not in optional]:
            wrong.append(f"{what} has {', '.join(unknown)}, which nothing reads")
        return value

    def commands(value: object, what: str) -> tuple[tuple[str, ...], ...]:
        stated_ones = value if isinstance(value, list) and value and isinstance(value[0], list) else [value]
        if all(isinstance(one, list) and one and all(map(is_text, one)) for one in stated_ones):
            return tuple(map(tuple, stated_ones))
        wrong.append(f"{what} must be a command as a list of texts, or a list of those")
        return ()

    def tests_and_words(name: str) -> dict[str, str]:
        value = stated.get(name, [])
        if isinstance(value, dict):
            if all(is_text(test) and isinstance(words, str) for test, words in value.items()):
                return dict(value)
            wrong.append(f"{name} must name tests, each with words of its assertion")
            return {}
        return dict.fromkeys(texts(value, name), "")

    if missing := [name for name in ("COMMIT", "GROUPS", "BROUGHT") if name not in stated]:
        wrong.append(f"{' and '.join(missing)} must be stated")
    commit = stated.get("COMMIT", "")
    if "COMMIT" in stated and not (isinstance(commit, str) and re.fullmatch(r"[0-9a-f]{40}", commit)):
        wrong.append("COMMIT must be a full commit id, 40 characters")
    groups = stated.get("GROUPS", {})
    if not isinstance(groups, dict):
        wrong.append("GROUPS must be a dict of filters and counts")
        groups = {}
    for group, count in groups.items():
        if not (is_text(group) and group.startswith("Cataclysm.") and "+" not in group):
            wrong.append(f"GROUPS: {group!r} must start with Cataclysm. and name one group")
        if type(count) is not int or count < 1:
            wrong.append(f"GROUPS: the count of {group!r} must be a number above 0")
    brought = stated.get("BROUGHT", 0)
    if type(brought) is not int:
        wrong.append("BROUGHT must be a number")

    copies = []
    for number, one in enumerate(stated.get("COPY_FIRST", []), 1):
        what = f"COPY_FIRST, number {number},"
        said = table(one, what, ("from", "to"), ("without",))
        if not (is_text(said.get("from")) and is_text(said.get("to"))):
            wrong.append(f"{what} \"from\" and \"to\" must be folders")
        copies.append(Copy(str(said.get("from")), str(said.get("to")), texts(said.get("without", []), f"{what} \"without\"")))

    steps = []
    for number, one in enumerate(stated.get("EDITOR_STEPS", []), 1):
        what = f"EDITOR_STEPS, number {number},"
        said = table(one, what, ("run", "changes", "commit"), ("delete_first", "after_first_run", "only_if_failed"))
        run = commands(said.get("run"), f"{what} \"run\"")
        if not is_text(said.get("commit")):
            wrong.append(f"{what} \"commit\" must be the message")
        changes = frozenset(texts(said.get("changes"), f"{what} \"changes\""))
        delete_first = frozenset(texts(said.get("delete_first", []), f"{what} \"delete_first\""))
        if more := sorted(delete_first - changes):
            wrong.append(f"{what} \"changes\" must name what is deleted as well: {', '.join(more)}")
        steps.append(Step(run, changes, str(said.get("commit", "")), delete_first, said.get("after_first_run") is True,
                          str(said.get("only_if_failed") or "")))

    proofs = []
    for number, one in enumerate(stated.get("PROOFS", []), 1):
        what = f"PROOFS, number {number},"
        said = table(one, what, ("name", "files", "tests", "fails"))
        if not is_text(said.get("name")) or "\n" in str(said.get("name")):
            wrong.append(f"{what} \"name\" must say in one line what is broken")
        files = {}
        stated_files = said.get("files")
        if not (isinstance(stated_files, dict) and stated_files):
            wrong.append(f"{what} \"files\" must be a dict of paths")
            stated_files = {}
        for path_in_tree, pairs in stated_files.items():
            if not (isinstance(pairs, list) and pairs and all(
                    isinstance(pair, list) and len(pair) == 2 and all(isinstance(text, str) for text in pair)
                    and pair[0] and pair[0] != pair[1] for pair in pairs)):
                wrong.append(f"{what} {path_in_tree}: a list of (the text, its break) is needed, and the two must differ")
                continue
            files[path_in_tree] = tuple(tuple(pair) for pair in pairs)
        tests = said.get("tests")
        if not is_text(tests):
            wrong.append(f"{what} \"tests\" must be a filter, or several joined with +")
            tests = ""
        fails = texts(said.get("fails"), f"{what} \"fails\"")
        if not fails:
            wrong.append(f"{what} predicts no failure, so it proves nothing")
        proofs.append(Proof(str(said.get("name", "")), files, tuple(unreal_build.split_prefixes(tests)), fails))
    if len(proofs) > MOST_PROOFS:
        wrong.append(f"{len(proofs)} guard proofs, and one change has {MOST_PROOFS} at most")

    prints = texts(stated.get("PRINTS", []), "PRINTS")
    for pattern in prints:
        try:
            re.compile(pattern)
        except re.error as error:
            wrong.append(f"PRINTS: {pattern!r} is not a pattern: {error}")
    fails, may_fail = tests_and_words("FIRST_RUN_FAILS"), tests_and_words("FIRST_RUN_MAY_FAIL")
    afterwards = commands(stated["AFTERWARDS"], "AFTERWARDS") if "AFTERWARDS" in stated else ()
    if wrong:
        raise BadRegistration(f"{path.name}: " + "; ".join(wrong))
    tag = path.stem.removesuffix("_window")
    return Registration(tag, str(stated.get("TITLE", tag)), str(commit), groups, brought, tuple(steps), fails, may_fail,
                        tuple(proofs), prints, tuple(copies), afterwards)


# ---------------------------------------------------------------------------
# The tree
# ---------------------------------------------------------------------------


def git(*arguments: str) -> str:
    """What git prints, run in this tree."""
    return subprocess.run(["git", *arguments], cwd=unreal_build.REPO_ROOT, capture_output=True, text=True,
                          encoding="utf-8", errors="replace", check=True).stdout


def head() -> str:
    return git("rev-parse", "HEAD").strip()


def holds(commit: str, of: str) -> bool:
    """Whether the history of `of` holds `commit`. False as well when there is no such commit here."""
    return subprocess.run(["git", "merge-base", "--is-ancestor", commit, of], cwd=unreal_build.REPO_ROOT,
                          capture_output=True, check=False).returncode == 0


def changed_files() -> dict[str, str]:
    """Every file that differs from the last commit, new ones included, with git's two letters for it."""
    found = git("status", "--porcelain", "-z", "--untracked-files=all", "--no-renames")
    return {line[3:]: line[:2] for line in found.split("\0") if line}


@functools.lru_cache(maxsize=None)
def declared_at(commit: str) -> frozenset[str]:
    """The tests the source declares at `commit`, read out of git. Give an id and not a branch, because it is remembered."""
    packed = subprocess.run(["git", "archive", "--format=tar", commit, "game/Source"], cwd=unreal_build.REPO_ROOT,
                            capture_output=True, check=True).stdout
    names: set[str] = set()
    with tarfile.open(fileobj=io.BytesIO(packed)) as files:
        for one in files:
            if one.isfile() and one.name.endswith((".cpp", ".h")):
                names.update(unreal_build.DECLARED_TEST.findall(files.extractfile(one).read().decode("utf-8", "replace")))
    return frozenset(names)


def tree_text(path: str) -> str:
    """A file of this tree as an edit of a guard proof sees it, with "\\n" endings."""
    return (unreal_build.REPO_ROOT / path).read_text(encoding="utf-8")


def ignored(folder: str) -> bool:
    """Whether git ignores this folder of the tree, there or not. ASKED ABOUT A FILE IN IT: git cannot tell that a name with
    nothing behind it is a folder's, and a name that ends with / matches the empty lines of a .gitignore."""
    return subprocess.run(["git", "check-ignore", "-q", f"{folder}/a"], cwd=unreal_build.REPO_ROOT, capture_output=True,
                          check=False).returncode == 0


def pointer_files() -> list[str]:
    """Files git LFS keeps that are here as their pointers only. The editor would load an asset of 130 bytes."""
    found = []
    for name in git("ls-files", "-z", "--", ":(attr:filter=lfs)").split("\0"):
        path = unreal_build.REPO_ROOT / name
        if name and path.is_file():
            with path.open("rb") as file:
                if file.read(40).startswith(b"version https://git-lfs"):
                    found.append(name)
    return found


def stale_assets() -> set[str]:
    """The DataTable assets whose table has changed since they were built, by the record their generator writes."""
    data = unreal_build.GAME_DIR / "Data"
    record = data / "datatable_asset_sources.json"
    if not record.is_file():
        return set()
    stale = set()
    for one in json.loads(record.read_text(encoding="utf-8"))["tables"]:
        path = data / one["csv"]
        table = path.read_bytes().replace(b"\r\n", b"\n") if path.is_file() else b""  # As the generator's `csv_digest`.
        if hashlib.sha256(table).hexdigest() != one["csv_sha256"]:
            stale.add(f"game/Content/Data/{one['asset']}.uasset")
    return stale


# ---------------------------------------------------------------------------
# What will run
# ---------------------------------------------------------------------------


def last_part(name: str) -> str:
    return name.rsplit(".", 1)[-1]


def groups_of(tests: Iterable[str]) -> list[str]:
    """The filters that pick the groups of these tests: `Cataclysm.Brute.` for `Cataclysm.Brute.ItWalks`."""
    return sorted({test.rsplit(".", 1)[0] + "." for test in tests})


def meant(name: str, among: Iterable[str]) -> str:
    """The one test in `among` that `name` means, by its full name or its last part. `BadRegistration` when none or two do."""
    names = list(among)
    if name in names:
        return name
    found = [one for one in names if last_part(one) == name]
    if len(found) == 1:
        return found[0]
    raise BadRegistration(f"{name} is not a test that runs there" if not found else
                          f"{name} may mean {' or '.join(sorted(found))}")


def with_breaks(text: str, pairs: Iterable[tuple[str, str]], path: str) -> str:
    """`text` with every pair's first text replaced by its second. Each must be there exactly once."""
    for old, new in pairs:
        if (found := text.count(old)) != 1:
            raise BadRegistration(f"{path} holds this {found} times and not once: {old.strip()[:90]!r}")
        text = text.replace(old, new)
    return text


@dataclasses.dataclass
class Round:
    """Guard proofs of different branches whose breaks are in the source at the same time."""

    letter: str
    parts: list[tuple[Registration, Proof]] = dataclasses.field(default_factory=list)

    @property
    def filters(self) -> list[str]:
        return list(dict.fromkeys(one for _, proof in self.parts for one in proof.tests))

    @property
    def files(self) -> dict[str, tuple[tuple[str, str], ...]]:
        found: dict[str, tuple[tuple[str, str], ...]] = {}
        for _, proof in self.parts:
            for path, pairs in proof.files.items():
                found[path] = found.get(path, ()) + pairs
        return found

    def fails(self, declared: Sequence[str]) -> set[str]:
        """The tests this round must fail, by full name."""
        return {meant(test, unreal_parallel.picked_by(declared, proof.tests)) for _, proof in self.parts for test in proof.fails}

    def takes(self, registration: Registration, proof: Proof, declared: Sequence[str]) -> bool:
        """Whether `proof` can join: its branch has none here, no test is predicted twice, and the breaks fit together."""
        if any(one is registration for one, _ in self.parts):
            return False
        joined = Round(self.letter, [*self.parts, (registration, proof)])
        try:
            if len(joined.fails(declared)) != sum(len(one.fails) for _, one in joined.parts):
                return False
            for path, pairs in joined.files.items():
                with_breaks(tree_text(path), pairs, path)
        except BadRegistration:
            return False
        return True


def rounds_of(registrations: Sequence[Registration], declared: Sequence[str]) -> list[Round]:
    """The rounds: A holds each branch's first proof, B the second, C the third. One that does not fit goes later."""
    found: list[Round] = []
    for turn in range(MOST_PROOFS):
        for registration in registrations:
            if turn < len(registration.proofs):
                proof = registration.proofs[turn]
                place = next((one for one in found[turn:] if one.takes(registration, proof, declared)), None)
                if place is None:
                    place = Round(chr(ord("A") + len(found)))
                    found.append(place)
                place.parts.append((registration, proof))
    return found


def steps_of(registrations: Sequence[Registration]) -> list[Step]:
    """Every editor step once. Steps that run the same commands at the same point are one, which changes what all name."""
    found: dict[tuple, Step] = {}
    for step in (step for registration in registrations for step in registration.steps):
        key = step.run, step.after_first_run, step.only_if_failed
        old = found.get(key)
        found[key] = step if old is None else dataclasses.replace(
            old, changes=old.changes | step.changes, delete_first=old.delete_first | step.delete_first,
            commit=old.commit if step.commit in old.commit else f"{old.commit}\n\n{step.commit}")
    return list(found.values())


@dataclasses.dataclass(frozen=True)
class Plan:
    """What the window will do."""

    registrations: Sequence[Registration]
    base: str
    begin: str = "steps"
    #: Filters given for a start after a stop, in place of the registered groups.
    only: tuple[str, ...] = ()
    #: Older tests to run with the groups.
    older: tuple[str, ...] = ()
    #: The whole suite runs in the place of the groups' first run.
    whole_first: bool = False

    @property
    def registered(self) -> list[str]:
        return list(dict.fromkeys(group for one in self.registrations for group in one.groups))

    @property
    def filters(self) -> list[str]:
        """What the run of the groups picks. From the proofs on, only what `--groups` and `--older` name."""
        registered = self.registered if STAGES.index(self.begin) <= STAGES.index("second-run") else []
        return list(dict.fromkeys([*(self.only or registered), *self.older]))

    @property
    def given(self) -> list[str]:
        """The filters, when they are not the registered groups."""
        return self.filters if self.only or STAGES.index(self.begin) > STAGES.index("second-run") else []

    @property
    def first_steps(self) -> list[tuple[str, Step]]:
        """The editor steps this start runs directly after the build, each with its name in `STAGES`."""
        steps = [step for step in steps_of(self.registrations) if not step.after_first_run]
        return list(zip(STAGES, steps, strict=False))[STAGES.index(self.begin):]

    @property
    def later_steps(self) -> list[Step]:
        """The steps that wait for the first run of the groups."""
        return [step for step in steps_of(self.registrations) if step.after_first_run]

    @property
    def copies(self) -> list[Copy]:
        return list(dict.fromkeys(one for registration in self.registrations for one in registration.copies))

    @property
    def afterwards(self) -> list[tuple[str, ...]]:
        return list(dict.fromkeys(one for registration in self.registrations for one in registration.afterwards))

    def in_the_groups(self, declared: Sequence[str]) -> list[str]:
        return unreal_parallel.picked_by(declared, self.filters) if self.filters else []

    def rounds(self, declared: Sequence[str]) -> list[tuple[str, Round]]:
        """The rounds of guard proofs this start makes, each with its name in `STAGES`."""
        if self.begin == "whole":
            return []
        names = STAGES[STAGES.index("proofs"):STAGES.index("whole")]
        every = [(names[min(number, len(names) - 1)], one) for number, one in enumerate(rounds_of(self.registrations, declared))]
        return every[max(0, STAGES.index(self.begin) - STAGES.index("proofs")):]

    def failures(self, declared: Sequence[str], allowed: bool = False) -> dict[str, str]:
        """The tests the first run must fail, or with `allowed` may fail, each with the words its errors must hold."""
        groups = self.in_the_groups(declared)
        everywhere = unreal_parallel.picked_by(declared, self.registered)
        found = {meant(test, everywhere): words for one in self.registrations
                 for test, words in (one.may_fail if allowed else one.fails).items()}
        return {test: words for test, words in found.items() if test in groups}


# ---------------------------------------------------------------------------
# The checks that need no Unreal
# ---------------------------------------------------------------------------


def problems_of_the_tree(commit: str) -> list[str]:
    """Why this tree is not ready for a window at `commit`."""
    found = []
    if (now := head()) != commit:
        found.append(f"HEAD is {now}, not {commit}")
    changed = changed_files()
    if tracked := [name for name, how in changed.items() if how != "??"]:
        found.append(f"not committed: {', '.join(tracked)}")
    if new := [name for name, how in changed.items() if how == "??" and name.startswith("game/Source/")]:
        found.append(f"Unreal would compile files git does not have: {', '.join(new)}")
    if unreal_build.recovery_file().exists():
        found.append(f"a guard proof was interrupted: {unreal_build.recovery_file()} is still there. "
                     "`python tools/unreal_build.py restore-proof` writes the files back")
    if pointers := pointer_files():
        found.append(f"{len(pointers)} git LFS files are here as pointers only: {', '.join(pointers[:5])}. "
                     "`git lfs pull` gets them")
    return found


def counts_line(registration: Registration, base: str, others: Sequence[Registration]) -> tuple[str, list[str], str]:
    """What the branch adds to the tree it was made from, what of that is wrong, and what may be: the tests it brings."""
    commit, tag = registration.commit, registration.tag
    if not holds(commit, "HEAD"):
        return f"{tag}: {commit[:9]}", [f"{tag}: this tree does not hold its commit {commit}"], ""
    wrong = []
    names = declared_at(commit)
    for group, count in registration.groups.items():
        if (here := len(unreal_parallel.picked_by(names, [group]))) != count:
            wrong.append(f"{tag}: at its commit {group} picks {here} tests, not {count}")
    # A BRANCH MADE ON TOP OF ANOTHER ONE does not count that one's tests as its own, nor the tests that one removed: the other
    # is given here as well, or it has landed. A landed branch is one new commit of `base`, which this branch's history does
    # not hold.
    below = [declared_at(git(*asked, base).strip()) for asked in (("merge-base", commit), ("rev-parse",))]
    below += [declared_at(other.commit) for other in others if other.commit != commit and holds(other.commit, commit)]
    added, removed = names.difference(*below), frozenset.intersection(*below) - names
    doubt = "" if (brings := len(added) - len(removed)) == registration.brought else (
        f"{tag}: it adds {len(added)} tests and removes {len(removed)}, so it brings {brings}, not {registration.brought}")
    line = f"{tag}: {commit[:9]}, {several(registration.brought, 'test')} more"
    return line + (f"; NO LONGER THERE: {', '.join(sorted(removed))}" if removed else ""), wrong, doubt


def problems_of(plan: Plan, declared: Sequence[str]) -> list[str]:
    """What does not fit between the registrations and this tree."""
    found = []

    def attempt(what: str, call) -> object:
        try:
            return call()
        except BadRegistration as error:
            found.append(f"{what}: {error}")
            return None

    if len(set(declared)) != len(declared):
        twice = sorted({name for name in declared if declared.count(name) > 1})
        found.append(f"declared twice, and the engine keeps one of each: {', '.join(twice)}")
    if len(plan.first_steps) > STAGES.index("first-run"):
        found.append(f"{len(plan.first_steps)} editor steps after the build, and `--from` can name {STAGES.index('first-run')}")
    for (_, one), (_, other) in itertools.combinations(plan.first_steps, 2):
        if both := sorted(one.changes & other.changes):
            # THE SECOND ONE WOULD FIND ITS WORK DONE, change nothing, and stop the window.
            found.append(f"two editor steps change {', '.join(both)}: {one.said} and {other.said}. State the same commands in "
                         "both, and they are one step")
    for group in dict.fromkeys([*plan.registered, *plan.filters]):
        if not unreal_parallel.picked_by(declared, [group]):
            found.append(f"no test of this tree has {group} in its name")
    for one in plan.registrations:
        for test in (*one.fails, *one.may_fail):
            attempt(one.tag, lambda test=test, one=one: meant(test, unreal_parallel.picked_by(declared, list(one.groups))))
        for proof in one.proofs:
            what = f"{one.tag}, \"{proof.name}\""
            for test in proof.fails:
                attempt(what, lambda test=test, proof=proof: meant(test, unreal_parallel.picked_by(declared, proof.tests)))
            for path, pairs in proof.files.items():
                if not (unreal_build.REPO_ROOT / path).is_file():
                    found.append(f"{what}: there is no {path}")
                    continue
                attempt(what, lambda path=path, pairs=pairs: with_breaks(tree_text(path), pairs, path))
                try:
                    unreal_build.line_ending_of(path, (unreal_build.REPO_ROOT / path).read_bytes())
                except ValueError as error:
                    found.append(f"{what}: {error}")
        for copy in one.copies:
            if not pathlib.Path(copy.source).is_dir():
                found.append(f"{one.tag}: there is no folder {copy.source} to copy")
            if not ignored(copy.to):
                found.append(f"{one.tag}: git does not ignore {copy.to}, so no copy goes there")
        for step in one.steps:
            if step.only_if_failed and not step.after_first_run:
                found.append(f"{one.tag}: a step that waits for a failure must have \"after_first_run\"")
            if step.only_if_failed and step.only_if_failed not in (*one.fails, *one.may_fail):
                found.append(f"{one.tag}: a step waits for {step.only_if_failed}, which is not predicted to fail")
            found += [f"{one.tag}: there is no {name} to delete" for name in sorted(step.delete_first)
                      if not (unreal_build.REPO_ROOT / name).is_file()]
        for command in (*(command for step in one.steps for command in step.run), *one.afterwards):
            found += [f"{one.tag}: there is no {word}" for word in command
                      if word.endswith(".py") and not (unreal_build.REPO_ROOT / word).is_file()]
        if (one.fails or one.may_fail) and not any(step.after_first_run for step in one.steps):
            found.append(f"{one.tag}: a test may fail in the first run and no step after it corrects that")

    # AN ASSET OLDER THAN ITS TABLE fails tests nobody predicted, and one that is already current is a step for nothing.
    registered = {path for _, step in plan.first_steps for path in step.changes if path.startswith("game/Content/Data/DT_")}
    stale = stale_assets()
    if missing := sorted(stale - registered):
        found.append(f"older than their table, and no step rebuilds them: {', '.join(missing)}")
    if current := sorted(registered - stale):
        found.append(f"a step rebuilds them, and they are as new as their table: {', '.join(current)}")

    # A PROOF NAMES ITS FAILURES BY THEIR LAST PARTS (`CppGuardResult.named_failures`), so those must tell its tests apart.
    for one in [] if found else rounds_of(plan.registrations, declared):
        short = [last_part(name) for name in unreal_parallel.picked_by(declared, one.filters)]
        for test in sorted(one.fails(declared)):
            if short.count(last_part(test)) > 1:
                found.append(f"round {one.letter} runs two tests named {last_part(test)}, and its result could not say which "
                             "failed")
    return found


def subject_of(file: str) -> str:
    """The name a source file and its test file share: CataclysmSaveRecords.h and CataclysmSaveRecordTests.cpp."""
    return re.sub(r"s?(Tests?)?$", "", pathlib.PurePosixPath(file).stem)


def older_tests(plan: Plan, declared: Sequence[str], commit: str) -> tuple[list[str], dict[str, str]]:
    """What the branches change and no registration runs: the tests they edited, and the groups of the changed source files,
    each with the name of its test file.

    FOR THE WRITER OF THE WINDOW TO DECIDE (`--older`). The whole run covers them, at its end; in the first run a fault shows
    before the proofs. The first joined window, 2026-12-21, had changed a saved struct, and no branch had named
    `Cataclysm.SaveRecords.`.
    """
    already = set(unreal_parallel.picked_by(declared, [*plan.registered, *plan.only]))
    #: Every changed file with the lines that are new in it, first and last.
    changed: dict[str, list[tuple[int, int]]] = {}
    for line in git("diff", "-U0", "--diff-filter=d", f"{plan.base}...{commit}", "--", "game/Source").splitlines():
        if line.startswith("+++ b/"):
            lines = changed.setdefault(line[len("+++ b/"):], [])
        elif found := re.match(r"@@ -\S+ \+(\d+)(?:,(\d+))? @@", line):
            lines.append((int(found[1]), int(found[1]) + int(found[2] or 1)))

    edited: list[str] = []
    for path, spans in changed.items():
        text = tree_text(path)
        places = [(1 + text.count("\n", 0, found.start()), found[1]) for found in unreal_build.DECLARED_TEST.finditer(text)]
        # A TEST REACHES FROM ITS NAME TO THE NEXT ONE'S.
        for (first, name), (after, _) in itertools.pairwise([*places, (sys.maxsize, "")]):
            if name not in already and any(begin < after and end >= first for begin, end in spans):
                edited.append(name)

    subjects = {subject_of(path) for path in changed if not re.search(r"Tests?\.\w+$", path)}
    groups: dict[str, str] = {}
    for file in sorted((unreal_build.GAME_DIR / "Source").rglob("*Test*.cpp")):
        if subject_of(file.name) in subjects:
            for name in unreal_build.DECLARED_TEST.findall(file.read_text(encoding="utf-8", errors="replace")):
                if name not in already:
                    groups.setdefault(name.rsplit(".", 1)[0] + ".", file.name)
    return sorted(edited), groups


def unreal_in(listed: str) -> list[str]:
    """The programs of Unreal's, or of the continuous integration runner's job, in what `tasklist /fo csv` prints."""
    names = {line.split('","')[0].strip('"') for line in listed.splitlines() if line.startswith('"')}
    return sorted(name for name in names if UNREAL_PROGRAM.match(name))


# ---------------------------------------------------------------------------
# The window
# ---------------------------------------------------------------------------


class Programs:
    """Everything in this file that starts something of Unreal's. The tests put a stand-in in its place."""

    def run(self, command: Sequence[str], out: pathlib.Path) -> int:
        """Run a command in this tree until it ends, its output into `out`. NO TIMEOUT (CLAUDE.md)."""
        with out.open("ab") as file:
            return subprocess.run(command, cwd=unreal_build.REPO_ROOT, stdout=file, stderr=subprocess.STDOUT, check=False,
                                  env={**os.environ, "PYTHONIOENCODING": "utf-8"}).returncode

    def prove(self, edits: Mapping, filters: str) -> unreal_build.CppGuardResult:
        return unreal_build.prove_cpp_guard(edits, test_prefix=filters)

    def running(self) -> list[str]:
        """What of Unreal's runs on this machine now."""
        return unreal_in(subprocess.run(["tasklist", "/fo", "csv", "/nh"], capture_output=True, text=True, errors="replace",
                                        check=True).stdout)


def several(count: int, what: str) -> str:
    return f"{count:,} {what}{'' if count == 1 else 's'}"


def as_time(seconds: float) -> str:
    return f"{seconds:.0f} s" if seconds < 60 else f"{int(seconds) // 60} min {int(seconds) % 60} s"


def errors_of(log: str) -> dict[str, list[str]]:
    """Each test's error lines in a log, by the test's full name."""
    return {test: found for test, lines in EVENTS.findall(log) if (found := ERROR.findall(lines))}


def new_folder(path: pathlib.Path) -> pathlib.Path:
    """`path`, made; or the first of `path`_2, _3 and so on that is not there yet. Two starts can fall in one second."""
    for number in itertools.count(1):
        one = path if number == 1 else path.with_name(f"{path.name}_{number}")
        try:
            one.mkdir(parents=True)
        except FileExistsError:
            continue
        return one


class Window:
    """One start of a window: what it did, in order, printed as it goes and kept in `results.json`."""

    def __init__(self, plan: Plan, name: str, commit: str, out: pathlib.Path, programs: Programs):
        self.plan, self.name, self.out, self.programs = plan, name, new_folder(out.resolve()), programs
        #: The part it is at, where a start after a stop would go on.
        self.at = plan.begin
        self.failed: set[str] = set()
        self.results: dict = {
            # `tested` moves on with each editor step's commit; every step below keeps the one it ran on.
            "session": name, "commit": commit, "tested": commit, "outcome": "not finished", "began": self.now(),
            "given": plan.given,
            "registrations": [{"tag": one.tag, "title": one.title, "commit": one.commit} for one in plan.registrations],
            "steps": []}

    @staticmethod
    def now() -> str:
        return time.strftime("%Y-%m-%d %H:%M:%S")

    def say(self, line: str = "") -> None:
        print(line, flush=True)
        with (self.out / "window.log").open("a", encoding="utf-8", newline="\n") as file:
            file.write(line + "\n")

    def begin(self, what: str) -> float:
        self.say(f"=== {self.now()[11:]} {what}")
        return time.monotonic()

    def end(self, began: float, kind: str, **facts: object) -> None:
        """Keep one step's result and say how long it took."""
        seconds = time.monotonic() - began
        self.results["steps"].append({"kind": kind, "seconds": round(seconds, 1), "tested": self.results["tested"], **facts})
        self.save()
        self.say(f"    took {as_time(seconds)}")

    def save(self) -> None:
        (self.out / "results.json").write_text(json.dumps(self.results, indent=1, ensure_ascii=False) + "\n",
                                               encoding="utf-8", newline="\n")

    def must_be_clean(self, when: str) -> None:
        if left := [name for name, how in changed_files().items() if how != "??"]:
            raise Stop(f"{when} these files are changed: {', '.join(left)}")

    def build(self) -> None:
        number = 1 + sum(one["kind"] == "build" for one in self.results["steps"])
        began = self.begin(f"BUILD {number}")
        out = self.out / f"build{number}.out"
        code = self.programs.run([sys.executable, "-u", "tools/unreal_build.py", "build"], out)
        text = out.read_text(encoding="utf-8", errors="replace")
        # THE LAST SUCH LINE: a build that waits for the continuous integration runner says so in one like it.
        line = next((line for line in reversed(text.splitlines()) if line.startswith("Build: ")), "")
        self.say(line[:400])
        if code or not line.startswith("Build: Succeeded"):
            self.say_errors_of_a_build(text)
            raise Stop(f"the build failed, exit code {code}; {out.name} has all of it")
        self.end(began, "build", line=line.removeprefix("Build: "))

    def say_errors_of_a_build(self, text: str) -> None:
        """Print the compiler's error lines, each once."""
        for error in list(dict.fromkeys(line.strip() for line in text.splitlines() if COMPILE_ERROR.search(line)))[:60]:
            self.say("  " + error[:400])

    def copy(self, one: Copy) -> None:
        """Copy a folder into the tree, unless it is there. It has its name only once it is whole, so that a copy cut short is
        not taken for one."""
        target = unreal_build.REPO_ROOT / one.to
        if target.is_dir():
            self.say(f"{one.to} is there already, and is not copied")
            return
        began = self.begin(f"COPY {one.source} TO {one.to}" + (f", without {', '.join(one.without)}" if one.without else ""))
        source, part = pathlib.Path(one.source), target.with_name(target.name + "_part")
        shutil.copytree(source, part, dirs_exist_ok=True,
                        ignore=lambda folder, names: one.without if pathlib.Path(folder) == source else ())
        part.rename(target)
        self.end(began, "copy", to=one.to)

    def command(self, command: Sequence[str]) -> list[str]:
        """A registered command as it is run: its placeholders filled in, and Python before a Python file."""
        ran_on = next((one["tested"] for one in self.results["steps"] if one.get("run") == "first"), self.results["tested"])
        given = {"{log}": str(self.out / "first.log"), "{commit}": ran_on[:9], "{date}": self.now()[:10], "{out}": str(self.out)}
        filled = [functools.reduce(lambda text, pair: text.replace(*pair), given.items(), word) for word in command]
        return [sys.executable, "-u", *filled] if filled[0].endswith(".py") else filled

    def step(self, step: Step) -> None:
        """Run one editor step and commit what it changed, which must be exactly what was registered."""
        number = 1 + sum(one["kind"] == "editor step" for one in self.results["steps"])
        began = self.begin(f"EDITOR STEP {number}: {step.commit.splitlines()[0]}")
        out = self.out / f"step{number}.out"
        before = changed_files()
        for name in sorted(step.delete_first):
            (unreal_build.REPO_ROOT / name).unlink()
        for command in step.run:
            if code := self.programs.run(self.command(command), out):
                for line in out.read_text(encoding="utf-8", errors="replace").splitlines()[-20:]:
                    self.say("  " + line[:400])
                raise Stop(f"{' '.join(command)[:200]} ended with exit code {code}")
        changed = {name for name, how in changed_files().items() if before.get(name) != how}
        self.say(f"changed: {', '.join(sorted(changed)) or 'nothing'}")
        if changed != step.changes:
            raise Stop(f"the step did not change the registered files, and nothing is committed. Changed besides: "
                       f"{sorted(changed - step.changes)}. Not changed: {sorted(step.changes - changed)}")
        # THE NEWEST SUCH LINE OF THE HISTORY, so that this tool names no model of its own.
        author = git("log", "-1", "--grep=^Co-Authored-By: ", "--format=%(trailers:key=Co-Authored-By)").strip()
        git("add", "--", *sorted(changed))
        git("commit", "-q", "-m", step.commit + (f"\n\n{author.splitlines()[-1]}" if author else ""))
        self.results["tested"] = head()
        self.say(f"committed: {self.results['tested']}")
        self.must_be_clean("after the step")
        self.end(began, "editor step", message=step.commit.splitlines()[0], changed=sorted(changed))

    def tests(self, run: str, title: str, filters: Sequence[str], names: Sequence[str], must: Mapping[str, str],
              may: Mapping[str, str]) -> set[str]:
        """Run tests and return those that failed. Stops unless exactly `names` ran, `must` failed, and at most `may` besides."""
        began = self.begin(f"{title}: {several(len(names), 'test')}")
        out = self.out / f"{run}.out"
        command = [sys.executable, "-u", "tools/unreal_build.py", "tests", "--no-build"]
        code = self.programs.run(command + (["--prefix", "+".join(filters)] if filters else []), out)
        text = out.read_text(encoding="utf-8", errors="replace")
        log_text = ""
        if unreal_build.TEST_LOG.is_file():
            log = pathlib.Path(shutil.copyfile(unreal_build.TEST_LOG, out.with_suffix(".log")))
            log_text = log.read_text(encoding="utf-8", errors="replace")
        quoted = [line for line in text.splitlines() if QUOTED.match(line)]
        for line in quoted:
            # NOT EVERY LINE OF A RUN OF THE GROUPS: a line for each group, and one with thousands of tests outside them.
            if not filters or not line.startswith(("Group ", "Declared: ")):
                self.say(line[:700])
        patterns = [re.compile(one) for registration in self.plan.registrations for one in registration.prints if run != "whole"]
        printed = sorted({line[found.start():] for line in log_text.splitlines() for one in patterns
                          if (found := one.search(line))} if patterns else ())
        for line in printed:
            self.say("  " + line[:600])

        results = {path: result for result, _, path in unreal_build.COMPLETED_RESULT_PATH.findall(log_text)}
        self.failed = failed = {path for path, result in results.items() if result != "Success"}
        errors = errors_of(log_text) if failed else {}
        wrong = []
        performed = PERFORMED.search(text)
        if performed is None:
            wrong.append("the run did not say how many tests it performed")
        elif int(performed[1]) != len(names):
            wrong.append(f"{performed[1]} tests were performed, not {len(names)}")
        if missing := sorted(set(names) - set(results)):
            wrong.append(f"did not run: {', '.join(missing[:20])}{' and more' if len(missing) > 20 else ''}")
        if besides := sorted(set(results) - set(names)):
            wrong.append(f"ran and was not expected: {', '.join(besides[:20])}")
        if unexpected := sorted(failed - set(must) - set(may)):
            wrong.append(f"failed and was not predicted to: {', '.join(unexpected)}")
        if passed := sorted(set(must) - failed):
            wrong.append(f"was predicted to fail and did not: {', '.join(passed)}")
        for test, words in {**may, **must}.items():
            if test in failed and words and not all(words in error for error in errors.get(test, [""])):
                wrong.append(f"{test} failed for another reason than registered, which was {words!r}")
        if not any(re.match(r"Test saves: \d+ written and deleted, 0 left behind", line) for line in quoted):
            wrong.append("save slots were left behind, or no line says how many")
        if any(line.startswith("FAILED") for line in quoted):
            wrong.append("a line starts with FAILED")
        if code and not failed:
            wrong.append(f"the command ended with exit code {code}")
        self.say_why(failed, errors)
        self.end(began, "tests", run=run, whole=not filters, performed=int(performed[1]) if performed else None,
                 failed=sorted(failed), predicted=sorted(must), quoted=[line[:2000] for line in quoted], printed=printed,
                 not_as_registered=wrong)
        if wrong:
            raise Stop(f"{title}: " + "; ".join(wrong))
        self.must_be_clean("after the tests")
        return failed

    def say_why(self, failed: Iterable[str], errors: Mapping[str, Sequence[str]]) -> None:
        """Print each failed test, whose it is, and the first of its error lines, the assertions before the others."""
        for test in sorted(failed):
            whose = [one.tag for one in self.plan.registrations
                     if one.groups and unreal_parallel.picked_by([test], list(one.groups))]
            self.say(f"  {test} failed ({', '.join(whose) or 'in no registration'}):")
            lines = dict.fromkeys(errors.get(test) or ["the log has no error line of it"])
            for error in sorted(lines, key=lambda line: not line.startswith("Expected"))[:6]:
                self.say(f"      {error[:400]}")

    def groups(self, run: str, predicted: bool) -> set[str]:
        declared = unreal_build.declared_tests()
        must = self.plan.failures(declared) if predicted else {}
        may = self.plan.failures(declared, allowed=True) if predicted else {}
        if self.plan.whole_first and run == "first":
            return self.tests(run, "THE WHOLE SUITE IN PLACE OF THE GROUPS", (), declared, must, may)
        if self.plan.whole_first and self.failed:
            # ONLY THE GROUPS OF WHAT FAILED: the whole suite runs once more at the end, because a step was committed.
            filters = groups_of(self.failed)
            return self.tests(run, f"THE GROUPS OF WHAT FAILED, {run} run", filters, unreal_parallel.picked_by(declared, filters),
                              must, may)
        whose = "GIVEN" if self.plan.given else f"OF {several(len(self.plan.registrations), 'registration').upper()}"
        return self.tests(run, f"THE GROUPS {whose}, {run} run", self.plan.filters, self.plan.in_the_groups(declared), must, may)

    def proofs(self) -> None:
        """The guard proofs, round by round. Each must fail exactly the predicted tests, and pass all with the breaks out."""
        declared = unreal_build.declared_tests()
        for part, one in self.plan.rounds(declared):
            self.at = part
            names = unreal_parallel.picked_by(declared, one.filters)
            expected = {last_part(test) for test in one.fails(declared)}
            began = self.begin(f"GUARD PROOFS, ROUND {one.letter}: {several(len(one.parts), 'break')}, {len(expected)} of "
                               f"{several(len(names), 'test')} must fail")
            for registration, proof in one.parts:
                self.say(f"  {registration.tag}: {proof.name}: {len(proof.fails)}")
            result = self.programs.prove({path: functools.partial(with_breaks, pairs=pairs, path=path)
                                          for path, pairs in one.files.items()}, "+".join(one.filters))
            self.say(result.summary[:3000])
            broken = self.out / f"proof_{one.letter}_broken.log"
            for kept, log in ((broken, result.break_log), (self.out / f"proof_{one.letter}_restored.log", unreal_build.TEST_LOG)):
                if log is not None and log.is_file():
                    shutil.copyfile(log, kept)
            named = {last_part(test) for test in result.named_failures}
            ran = [half.performed if half else None for half in (result.tests, result.tests_restored)]
            fine = result.proved and named == expected and ran == [len(names)] * 2
            self.end(began, "proof", round=one.letter, performed=ran[0], restored=ran[1], failed=sorted(named),
                     extra=sorted(named - expected), missing=sorted(expected - named), as_predicted=fine,
                     parts=[{"tag": registration.tag, "proof": proof.name, "fails": len(proof.fails)}
                            for registration, proof in one.parts])
            if not fine:
                if not result.build.succeeded:
                    self.say_errors_of_a_build(result.build.stdout)
                errors = errors_of(broken.read_text(encoding="utf-8", errors="replace")) if broken.is_file() else {}
                self.say_why([test for test in names if last_part(test) in named - expected], errors)
                raise Stop(f"round {one.letter} is not as predicted. Failed besides: {sorted(named - expected)}. Did not fail: "
                           f"{sorted(expected - named)}. Performed with the breaks and without: {ran}, of {len(names)}")
            self.must_be_clean(f"after round {one.letter}")

    def go(self) -> None:
        """The parts of the window in order."""
        plan = self.plan

        def build_after(steps: Iterable[Step]) -> None:
            if any(path.startswith("game/Source/") for step in steps for path in step.changes):
                self.build()

        for one in plan.copies:
            self.copy(one)
        self.build()
        for part, step in plan.first_steps:
            self.at = part
            self.step(step)
        if plan.first_steps:
            self.at = "first-run"
            build_after(step for _, step in plan.first_steps)
        if plan.filters:
            again = STAGES.index(plan.begin) >= STAGES.index("second-run")
            if not again:
                self.at = "first-run"
                failed = self.groups("first", predicted=True)
                names = {last_part(test) for test in failed} | failed
                due = [step for step in plan.later_steps if not step.only_if_failed or step.only_if_failed in names]
                for step in due:
                    self.step(step)
                self.at = "second-run"
                build_after(due)
                again = bool(due or failed)
            if again:
                self.groups("second", predicted=False)
        self.proofs()
        self.at = "whole"
        if any(one.get("whole") and not one["failed"] and one["tested"] == self.results["tested"] for one in self.results["steps"]):
            self.say("The whole suite passed at this commit before the proofs, and does not run again")
        else:
            self.tests("whole", "THE WHOLE RUN", (), unreal_build.declared_tests(), {}, {})
        for command in plan.afterwards:
            self.afterwards(command)

    def afterwards(self, command: Sequence[str]) -> None:
        """Run a command for which the window is not over yet. THE TESTS HAVE PASSED, and nothing it does can undo that."""
        number = 1 + sum(one["kind"] == "afterwards" for one in self.results["steps"])
        began = self.begin(f"AFTERWARDS {number}: {' '.join(command)[:200]}")
        out = self.out / f"afterwards{number}.out"
        try:
            ended = f"exit code {self.programs.run(self.command(command), out)}"
        except OSError as error:
            ended = f"not started: {error}"
        for line in out.read_text(encoding="utf-8", errors="replace").splitlines()[-20:] if out.is_file() else []:
            self.say("  " + line[:400])
        self.say(ended)
        if changed := [name for name, how in changed_files().items() if how != "??"]:
            self.say(f"IT CHANGED FILES OF THE TREE, and nothing is committed: {', '.join(changed)}")
        self.end(began, "afterwards", command=pathlib.PurePath(command[0]).name, ended=ended, changed=changed)

    def how_to_go_on(self) -> str:
        """The options of a start after this stop. A test that failed in a whole run, or in a proof, is given, so that it runs
        first; the registered groups do not run again for it."""
        early = STAGES.index(self.at) < STAGES.index("proofs")
        groups = [] if early and not self.plan.whole_first else groups_of(self.failed)
        if 0 < len(groups) <= 10:
            return f"--from {self.at} --groups {'+'.join(groups)}"
        return f"--from {self.at}" + (" --whole-first" if early and self.plan.whole_first else "")


def evidence(results: Mapping) -> str:
    """The lines a pull request's text quotes, from what the window kept."""
    lines = [f"**Unreal, at `{results['tested']}`**" + ("" if results["outcome"] == "passed" else
                                                       f" (THE WINDOW DID NOT PASS: {results['outcome']})")]
    first = any(one.get("whole") and one["run"] == "first" for one in results["steps"])
    names = {"first": "The whole run, before the guard proofs" if first else "The changed parts' own test groups, first run",
             "second": "The groups of what failed, again" if first else "The same groups, second run", "whole": "The whole run"}
    if given := results["given"]:
        names |= dict.fromkeys(("second",) if first else ("first", "second"), ", ".join(f"`{one}`" for one in given[:5])
                               + (f" and {several(len(given) - 5, 'more filter')}" if len(given) > 5 else ""))
    for one in results["steps"]:
        if one["kind"] == "build":
            lines.append(f"- **Build:** {one['line']}.")
        elif one["kind"] == "editor step":
            lines.append(f"- **Editor step:** {one['message']}. {several(len(one['changed']), 'file')}, `{one['tested'][:9]}`.")
        elif one["kind"] == "tests" and one["performed"] is not None:
            line = f"- **{names[one['run']]}:** {several(one['performed'], 'test')}, " \
                   f"{one['performed'] - len(one['failed']):,} passed, {len(one['failed'])} failed"
            if one["failed"]:
                line += f" ({', '.join(f'`{last_part(test)}`' for test in one['failed'])})"
            if one["not_as_registered"]:
                line += f". NOT AS REGISTERED: {'; '.join(one['not_as_registered'])}"
            elif one["failed"]:
                line += ", as predicted"
            if one["whole"]:
                line += "".join(f". {said[0]}" for said in map(re.compile(r"\d+ skipped part of what they check").search,
                                                               one["quoted"]) if said)
                line += "".join(f". {said.rstrip('.')}" for said in one["quoted"] if said.startswith("Test saves:"))
                line += "" if one["not_as_registered"] else ". Every test the source declares ran"
            lines.append(line + ".")
            lines.extend(f"  - `{printed}`" for printed in one["printed"] if one["run"] != "whole")
        elif one["kind"] == "afterwards":
            lines.append(f"- **Afterwards, `{one['command']}`:** {one['ended']}.")
    proofs = [one for one in results["steps"] if one["kind"] == "proof"]
    if proofs:
        bad = [one["round"] for one in proofs if not one["as_predicted"]]
        lines += ["", f"**Guard proofs, in {several(len(proofs), 'round')}.** A round puts one break of "
                      "every part into the source at once, runs the tests, takes the breaks out and runs them again. "
                  + (f"ROUND {' AND '.join(bad)} IS NOT AS PREDICTED." if bad else
                     "Each time exactly the predicted tests failed, and all passed with the breaks out."), "",
                  "| Part | " + " | ".join(f"Round {one['round']}" for one in proofs) + " |", "|---" * (len(proofs) + 1) + "|"]
        for part in results["registrations"]:
            cells = ["; ".join(f"{said['proof']}: {several(said['fails'], 'test')}" for said in one["parts"]
                               if said["tag"] == part["tag"]) for one in proofs]
            if any(cells):
                lines.append(f"| {part['title']} | " + " | ".join(cells) + " |")
        lines.append("| **All** | " + " | ".join(f"**{len(one['failed'])} of {one['performed']}**" for one in proofs) + " |")
    return "\n".join(lines) + "\n"


# ---------------------------------------------------------------------------
# The command
# ---------------------------------------------------------------------------


def what_it_will_do(plan: Plan, declared: Sequence[str]) -> Iterator[str]:
    """The prediction, for the message in which a session registers its window."""
    first_run = STAGES.index(plan.begin) <= STAGES.index("first-run")
    for one in plan.copies:
        yield f"Copied first: {one.source} to {one.to}" + (f", without {', '.join(one.without)}" if one.without else "")
    for _, step in plan.first_steps:
        yield f"Editor step: {step.commit.splitlines()[0]}: {', '.join(sorted(step.changes))}"
    if plan.filters:
        groups = f"{several(len(plan.in_the_groups(declared)), 'test')}, {several(len(plan.filters), 'filter')}"
        line = f"Whole run, in place of the groups ({groups}): {several(len(declared), 'test')}" if plan.whole_first else (
            f"Groups, in one editor: {groups}")
        if first_run:
            must, may = plan.failures(declared), plan.failures(declared, allowed=True)
            line += f". Must fail in the first run: {', '.join(map(last_part, sorted(must))) or 'none'}"
            line += f". May fail there: {', '.join(map(last_part, sorted(may)))}" if may else ""
        yield line
    for step in plan.later_steps if first_run else []:
        yield (f"Step after the first run: {step.commit.splitlines()[0]}: {', '.join(sorted(step.changes))}"
               + (f" (only if {step.only_if_failed} failed)" if step.only_if_failed else ""))
    for _, one in plan.rounds(declared):
        tests = unreal_parallel.picked_by(declared, one.filters)
        yield (f"ROUND {one.letter}: {several(len(one.parts), 'break')} in {several(len(one.files), 'file')}; "
               f"{len(one.fails(declared))} of {several(len(tests), 'test')} must fail")
        for registration, proof in one.parts:
            yield f"    {registration.tag}: {proof.name}: {', '.join(sorted(proof.fails))}"
    yield f"Whole run: {several(len(declared), 'test')}" + (
        ", only if something is committed after the first one" if plan.whole_first else "")
    for command in plan.afterwards:
        yield f"Afterwards: {' '.join(command)}"


def parse_arguments(argv: Sequence[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0],
                                     epilog="The top of this file says what a registration holds.")
    parser.add_argument("registrations", nargs="+", type=pathlib.Path, metavar="registration", help="a file <tag>_window.py")
    parser.add_argument("--check", action="store_true", help="only the checks that need no Unreal; nothing is changed or started")
    parser.add_argument("--name", help="your session's name, for the Unreal lock")
    parser.add_argument("--commit", help="the full id of the commit to test; needed without --check")
    parser.add_argument("--out", type=pathlib.Path,
                        help="where to keep the output; without it, a folder <name>_out beside the first registration")
    parser.add_argument("--from", dest="begin", choices=STAGES, default=STAGES[0], metavar="PART",
                        help=f"after a stop, begin at this part: what came before is done and committed. {', '.join(STAGES)}")
    parser.add_argument("--groups", default="", help="run only these filters, joined with +, as the groups")
    parser.add_argument("--older", action="store_true",
                        help="run the older tests that --check names with the groups")
    parser.add_argument("--whole-first", action="store_true",
                        help="run the whole suite in place of the groups, for many joined branches")
    parser.add_argument("--base", default="origin/development", help="what the branches were made from")
    asked = parser.parse_args(argv)
    if asked.whole_first and (asked.groups or STAGES.index(asked.begin) > STAGES.index("first-run")):
        parser.error("--whole-first is for a start that runs the registered groups for the first time")
    if not asked.check and not (asked.name and asked.commit):
        parser.error("a window needs --name and --commit")
    return asked


def main(argv: Sequence[str] | None = None, programs: Programs | None = None) -> int:
    """Check, and unless told to stop there, run the window. Returns 0 only when everything was as registered."""
    asked = parse_arguments(list(sys.argv[1:] if argv is None else argv))
    programs = programs or Programs()
    try:
        registrations = [read_registration(path) for path in asked.registrations]
    except (BadRegistration, OSError) as error:
        print(f"NOT STARTED: {error}")
        return 1
    if len({one.tag for one in registrations}) != len(registrations):
        print("NOT STARTED: two registrations have the same name")
        return 1
    plan = Plan(registrations, asked.base, asked.begin, tuple(unreal_build.split_prefixes(asked.groups)),
                whole_first=asked.whole_first)
    commit = asked.commit or head()

    declared = unreal_build.declared_tests()
    wrong = problems_of_the_tree(commit)
    print(f"Commit {commit}, engine {unreal_build.ENGINE_ROOT}")
    doubts = []
    for one in registrations:
        line, more, doubt = counts_line(one, plan.base, registrations)
        print(f"  {line}")
        wrong += more
        doubts += [doubt] if doubt else []
    # THE SUM DECIDES. Whose a test is cannot always be said: a branch may hold an early commit of another one. The sum of all
    # parts is right only when each was counted once and no merge lost one.
    came = len(declared_at(git("merge-base", "HEAD", plan.base).strip()))
    if (added_up := came + sum(one.brought for one in registrations)) != len(declared):
        wrong += [*doubts, f"{plan.base} had {came} tests and the parts bring {added_up - came}, together {added_up}, but this "
                  f"tree declares {len(declared)}: a registration counts wrongly, or a merge lost or doubled a test"]
    else:
        for doubt in doubts:
            print(f"  NOTE: {doubt}. The sum of all parts is right, so another part counts the rest")
    if behind := int(git("rev-list", "--count", f"HEAD..{plan.base}")):
        print(f"  NOTE: {plan.base} has {several(behind, 'commit')} this tree does not hold")
    edited, groups = older_tests(plan, declared, commit)
    if edited or groups:
        times = unreal_parallel.read_times()

        def cost(filters: Collection[str]) -> str:
            tests = unreal_parallel.picked_by(declared, list(filters)) if filters else []
            return f"{several(len(tests), 'test')}, {sum(map(times.of, tests)):.0f} s"
        print("  IN NO REGISTRATION, AND THE BRANCHES CHANGE WHAT THEY TEST. "
              + ("--older runs them with the groups:" if asked.older else
                 "The whole run covers them; --older runs them with the groups, before the proofs:"))
        print(f"    edited: {cost(edited)}: {', '.join(edited) or 'none'}")
        print(f"    groups of changed source files: {cost(groups)}")
        for file in sorted(set(groups.values())):
            print(f"      {file}: {', '.join(sorted(group for group, its in groups.items() if its == file))}")
    if asked.older:
        plan = dataclasses.replace(plan, older=(*edited, *groups))
    wrong += problems_of(plan, declared)
    if not wrong:
        for line in what_it_will_do(plan, declared):
            print(line)
    if asked.check:
        print(f"\n{unreal_lock.status(unreal_lock.lock_path())} "
              f"Running now: {', '.join(programs.running()) or 'nothing of Unreal'}.")
    for line in wrong:
        print(f"WRONG: {line}")
    if wrong:
        print(f"NOT READY: {several(len(wrong), 'thing')} to correct. Nothing was started.")
        return 1
    if asked.check:
        print("CHECK PASSED: nothing was locked, built or started.")
        return 0

    if busy := programs.running():
        print(f"NOT STARTED: running now: {', '.join(busy)}")
        return 1
    lock = unreal_lock.lock_path()
    taken, said = unreal_lock.acquire(asked.name, lock)
    print(said)
    if not taken:
        return 1
    out = asked.out or asked.registrations[0].resolve().parent / f"{asked.name}_out"
    try:
        window = Window(plan, asked.name, commit, out / time.strftime("%Y-%m-%d_%H%M%S"), programs)
        window.say(f"Output: {window.out}")
        began = time.monotonic()
        try:
            window.go()
            window.results["outcome"] = "passed"
        except Stop as reason:
            window.results["outcome"] = f"stopped: {reason}"
        except BaseException as error:
            # AN INTERRUPT AS WELL: the lock is released and the results kept, then it goes on its way.
            window.results["outcome"] = f"stopped by {type(error).__name__}: {error}"
            window.say(traceback.format_exc())
            if not isinstance(error, Exception):
                raise
        finally:
            window.results["ended"] = window.now()
            window.save()
            (window.out / "evidence.md").write_text(evidence(window.results), encoding="utf-8", newline="\n")
        passed = window.results["outcome"] == "passed"
        window.say(f"=== {window.now()[11:]} " + (f"WINDOW PASSED at {window.results['tested']}" if passed else
                                                f"STOP: {window.results['outcome'][:3000]}"))
        window.say(f"    all of it took {as_time(time.monotonic() - began)}. "
                   f"The text for the pull request: {window.out / 'evidence.md'}")
        if not passed:
            window.say(f"To go on after a correction: {window.how_to_go_on()}")
        return 0 if passed else 1
    finally:
        print(unreal_lock.release(asked.name, lock)[1], flush=True)


if __name__ == "__main__":
    # A LINE OF A COMPILER OR OF A LOG MUST NOT END THE WINDOW because the output's encoding has no such character.
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    raise SystemExit(main())
