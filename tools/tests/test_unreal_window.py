"""`tools/unreal_window.py`: what it refuses, what stops it, and what a window that passed keeps.

NOTHING HERE STARTS UNREAL OR TAKES THIS MACHINE'S LOCK. Each test works in a small repository of its own, in which the
branches `alpha` and `beta` are joined. `Desktop` answers every command the tool would run, and guard proofs are the real
`prove_cpp_guard` with a stand-in for the build and for the test run, so the breaks are really written and taken out.
"""

from __future__ import annotations

import dataclasses
import hashlib
import json
import pathlib
import shutil
import subprocess

import pytest
import unreal_build
import unreal_parallel
import unreal_window
from unreal_window import BadRegistration, read_registration

ALPHA_CPP = "game/Source/Cataclysm/CataclysmAlphaRules.cpp"
BETA_CPP = "game/Source/Cataclysm/CataclysmBeta.cpp"
OLD_TESTS = "game/Source/Cataclysm/Tests/CataclysmAlphaRuleTests.cpp"
TABLE, ASSET, RECORD = "game/Data/Things.csv", "game/Content/Data/DT_Things.uasset", "game/Data/datatable_asset_sources.json"

REACH = "Cataclysm.AlphaReach.ItReachesTwoAndAHalfMetres"
HITS = "Cataclysm.AlphaReach.ItStrikesThreeTimes"
SPEED = "Cataclysm.BetaSpeed.ItWalksFourMetresASecond"
OLD = "Cataclysm.AlphaOld.TheOldRuleHolds"
GAMMA = "Cataclysm.Gamma.AnotherSystemHolds"


def test_code(*names: str) -> str:
    return "".join(f'IMPLEMENT_SIMPLE_AUTOMATION_TEST(F{name.rsplit(".", 1)[1]}, "{name}", Flags)\n'
                   f"bool F{name.rsplit('.', 1)[1]}::RunTest(const FString&) {{ return true; }}\n\n" for name in names)


test_code.__test__ = False  # A helper, whatever its name says to pytest.


def git(root: pathlib.Path, *arguments: str) -> str:
    return subprocess.run(["git", *arguments], cwd=root, check=True, capture_output=True, text=True, encoding="utf-8").stdout.strip()


def write(root: pathlib.Path, files: dict[str, str]) -> None:
    for name, text in files.items():
        (root / name).parent.mkdir(parents=True, exist_ok=True)
        (root / name).write_text(text, encoding="utf-8", newline="\n")


def commit(root: pathlib.Path, message: str, files: dict[str, str] | None = None) -> str:
    write(root, files or {})
    git(root, "add", "-A")
    git(root, "commit", "-q", "--allow-empty", "-m", message)
    return git(root, "rev-parse", "HEAD")


def record_of(table: str) -> str:
    digest = hashlib.sha256(table.encode()).hexdigest()
    return json.dumps({"tables": [{"asset": "DT_Things", "csv": "Things.csv", "rows": 1, "csv_sha256": digest}]}) + "\n"


@dataclasses.dataclass(frozen=True)
class Made:
    """The repository every test copies, and its commits."""

    root: pathlib.Path
    base: str
    alpha: str
    beta: str
    joined: str


@pytest.fixture(scope="module")
def made(tmp_path_factory: pytest.TempPathFactory) -> Made:
    root = tmp_path_factory.mktemp("made")
    git(root, "init", "-q", "--template=", "-b", "development")
    for name, value in {"user.name": "A Test", "user.email": "test@example.invalid", "core.autocrlf": "false",
                        "commit.gpgsign": "false", "gc.auto": "0"}.items():
        git(root, "config", name, value)
    base = commit(root, "the start", {
        ".gitignore": "/game/Saved*/\n\n/game/Content/Pack/\n",
        ALPHA_CPP: "float Reach() { return 200.0f; }\nint Hits() { return 3; }\n",
        BETA_CPP: "float Speed() { return 300.0f; }\n",
        OLD_TESTS: test_code(OLD, "Cataclysm.AlphaOld.AnOlderOneHolds"),
        "game/Source/Cataclysm/Tests/CataclysmGammaTests.cpp": test_code(GAMMA),
        "tools/rebuild.py": "", "tools/record.py": "", "tools/pictures.py": "",
        TABLE: "Name,Worth\nThing,1\n", RECORD: record_of("Name,Worth\nThing,1\n"), ASSET: "built from 1\n"})
    git(root, "update-ref", "refs/remotes/origin/development", base)
    git(root, "checkout", "-q", "-b", "alpha")
    alpha = commit(root, "alpha reaches further\n\nCo-Authored-By: Some Model <model@example.invalid>", {
        ALPHA_CPP: "float Reach() { return 250.0f; }\nint Hits() { return 3; }\n",
        "game/Source/Cataclysm/Tests/CataclysmAlphaReachTests.cpp": test_code(REACH, HITS)})
    git(root, "checkout", "-q", "-b", "beta", base)
    beta = commit(root, "beta walks faster", {
        BETA_CPP: "float Speed() { return 400.0f; }\n", TABLE: "Name,Worth\nThing,2\n",
        "game/Source/Cataclysm/Tests/CataclysmBetaSpeedTests.cpp": test_code(SPEED)})
    git(root, "checkout", "-q", "-b", "joined", alpha)
    git(root, "merge", "-q", "--no-ff", "-m", "both", beta)
    return Made(root, base, alpha, beta, git(root, "rev-parse", "HEAD"))


class Desktop(unreal_window.Programs):
    """Answers for Unreal from the test's own tree. `did` holds what it was asked, in order."""

    def __init__(self) -> None:
        self.did: list[str] = []
        self.build = "Build: Succeeded - 4 actions, 1 file compiled: Module.Cataclysm.1.cpp"
        #: For each run, "first", "second", "whole" or "proof": the tests that fail in it, with their error lines.
        self.failing: dict[str, dict[str, list[str]]] = {}
        #: Which test notices which text in the source.
        self.notices = {"return 0.0f;": REACH, "return 1;": HITS, "Speed() { return 1.0f;": SPEED}
        self.left_out: dict[str, set[str]] = {}
        self.saves_left = 0
        #: What each script of an editor step writes.
        self.writes = {"rebuild": {ASSET: "built from 2\n", RECORD: record_of("Name,Worth\nThing,2\n")},
                       "record": {ALPHA_CPP: "float Reach() { return 250.0f; }\nint Hits() { return 3; }\n// recorded\n"}}
        self.on: list[str] = []
        #: The asset the step rebuilds, as each command found it.
        self.found: list[bool] = []

    def running(self) -> list[str]:
        return self.on

    def run(self, command, out: pathlib.Path) -> int:
        asked = list(command[3:])
        self.did.append(" ".join([out.stem if asked[:1] == ["tests"] else pathlib.Path(command[2]).stem, *asked]))
        text, code = "", 0
        if asked == ["build"]:
            text, code = self.build, int(not self.build.startswith("Build: Succeeded"))
        elif asked[:1] == ["tests"]:
            tests = self.tested(asked[3] if "--prefix" in asked else "Cataclysm", out.stem)
            text = (f"Tests: {tests.performed} tests performed, {len(tests.succeeded)} succeeded, {len(tests.failed)} failed\n"
                    f"Test saves: 5 written and deleted, {self.saves_left} left behind\n")
            code = int(bool(tests.failed))
        elif "pictures" in command[2]:
            text, code = "1 picture of 2\n", 3
        else:
            self.found.append((unreal_build.REPO_ROOT / ASSET).is_file())
            write(unreal_build.REPO_ROOT, self.writes[pathlib.Path(command[2]).stem])
        out.write_text(text, encoding="utf-8")
        return code

    def tested(self, filters: str, run: str) -> unreal_build.TestOutcome:
        """One test run: the log the engine would write, and what was read from it."""
        source = "".join(file.read_text(encoding="utf-8") for file in (unreal_build.GAME_DIR / "Source").rglob("*.cpp"))
        failing = {test: ["Expected 'the rule' to hold. [x.cpp(1)]"] for text, test in self.notices.items() if text in source}
        failing |= self.failing.get(run, {})
        lines, names = [], []
        for test in unreal_parallel.picked_by(unreal_build.declared_tests(), filters.split("+")):
            if test not in self.left_out.get(run, ()):
                names.append(test)
                lines += [f"LogAutomationController: Display: Test Completed. Result={{{'Fail' if test in failing else 'Success'}}} "
                          f"Name={{{test.rsplit('.', 1)[1]}}} Path={{{test}}}", f"LogAutomationController: BeginEvents: {test}",
                          *(f"LogAutomationController: Error: {error}" for error in failing.get(test, [])),
                          f"LogAutomationController: EndEvents: {test}"]
        unreal_build.TEST_LOG.parent.mkdir(parents=True, exist_ok=True)
        unreal_build.TEST_LOG.write_text("MEASURED: 226 frames\n" + "\n".join(lines) + "\n", encoding="utf-8")
        return unreal_build.TestOutcome(len(names), tuple(name for name in names if name not in failing),
                                        tuple(name.rsplit(".", 1)[1] for name in names if name in failing))

    def prove(self, edits, filters: str) -> unreal_build.CppGuardResult:
        self.did.append(f"proof {filters}")
        files = [pathlib.Path(name).name for name in edits]
        text = "Building X...\n" + "".join(f"[1/1] Compile [x64] {name}\n" for name in files) + "Result: Succeeded\n"
        halves = iter(["proof", "restored"])
        return unreal_build.prove_cpp_guard(
            edits, test_prefix=filters, tester=lambda prefix: self.tested(prefix, next(halves)),
            builder=lambda target: unreal_build.BuildOutcome(0, text, *unreal_build.parse_build_output(text)))


class Tree:
    """One test's own copy of the repository, with the registrations of both branches."""

    def __init__(self, made: Made, folder: pathlib.Path, monkeypatch: pytest.MonkeyPatch) -> None:
        self.made, self.root, self.folder = made, folder / "tree", folder / "windows"
        shutil.copytree(made.root, self.root)
        self.folder.mkdir()
        self.lock, self.desktop = folder / "editor.lock", Desktop()
        monkeypatch.setattr(unreal_build, "REPO_ROOT", self.root)
        monkeypatch.setattr(unreal_build, "GAME_DIR", self.root / "game")
        monkeypatch.setattr(unreal_build, "TEST_LOG", self.root / "game" / "Saved" / "Logs" / "Cataclysm.log")
        monkeypatch.setenv("CATACLYSM_UNREAL_LOCK", str(self.lock))
        self.alpha = {
            "COMMIT": made.alpha, "TITLE": "Alpha reaches further", "GROUPS": {"Cataclysm.AlphaReach.": 2}, "BROUGHT": 2,
            "PROOFS": [{"name": "it reaches nothing", "files": {ALPHA_CPP: [("return 250.0f;", "return 0.0f;")]},
                        "tests": "Cataclysm.AlphaReach.", "fails": ["ItReachesTwoAndAHalfMetres"]},
                       {"name": "it strikes once", "files": {ALPHA_CPP: [("return 3;", "return 1;")]},
                        "tests": "Cataclysm.AlphaReach.", "fails": [HITS]}]}
        self.beta = {
            "COMMIT": made.beta, "TITLE": "Beta walks faster", "GROUPS": {"Cataclysm.BetaSpeed.": 1}, "BROUGHT": 1,
            "EDITOR_STEPS": [{"run": ["tools/rebuild.py"], "changes": [ASSET, RECORD], "commit": "DT_Things is rebuilt"}],
            "PROOFS": [{"name": "it stands nearly still", "files": {BETA_CPP: [("return 400.0f;", "return 1.0f;")]},
                        "tests": "Cataclysm.BetaSpeed.", "fails": ["ItWalksFourMetresASecond"]}]}

    def ask(self, *more: str) -> int:
        """Run the tool on both registrations as they are now."""
        for tag, fields in (("alpha", self.alpha), ("beta", self.beta)):
            text = "".join(f"{name} = {value!r}\n" for name, value in fields.items())
            (self.folder / f"{tag}_window.py").write_text(text, encoding="utf-8")
        files = [str(self.folder / f"{tag}_window.py") for tag in ("alpha", "beta")]
        return unreal_window.main([*more, *files], self.desktop)

    def window(self, *more: str) -> int:
        return self.ask("--name", "a-session", "--commit", git(self.root, "rev-parse", "HEAD"), *more)

    @property
    def ran(self) -> list[str]:
        """The first word of everything the tool ran."""
        return [line.split()[0] for line in self.desktop.did]

    @property
    def kept(self) -> pathlib.Path:
        """The folder of the newest start."""
        return max((self.folder / "a-session_out").iterdir())

    @property
    def results(self) -> dict:
        return json.loads((self.kept / "results.json").read_text(encoding="utf-8"))


@pytest.fixture
def tree(made: Made, tmp_path: pathlib.Path, monkeypatch: pytest.MonkeyPatch) -> Tree:
    return Tree(made, tmp_path, monkeypatch)


# ---------------------------------------------------------------------------
# Reading a registration
# ---------------------------------------------------------------------------

GOOD = f'COMMIT = "{"a" * 40}"\nGROUPS = {{"Cataclysm.A.": 1}}\nBROUGHT = 1\n'


def registered(tmp_path: pathlib.Path, text: str) -> unreal_window.Registration:
    path = tmp_path / "some_window.py"
    path.write_text(text, encoding="utf-8")
    return read_registration(path)


def test_a_registration_may_name_a_value_and_join_texts(tmp_path: pathlib.Path) -> None:
    read = registered(tmp_path, '"""What this branch does."""\nS = "game/Source/"\nT = "Cataclysm.A."\n' + GOOD
                      + 'PROOFS = [{"name": "a break", "files": {S + "A.cpp": [("x", "y" + "z")]}, "tests": T + "+Cataclysm.B.",\n'
                        '           "fails": {"One", "Two"}}]\nFIRST_RUN_FAILS = {"One": "the words"}\nFIRST_RUN_MAY_FAIL = ["Three"]\n')
    (proof,) = read.proofs
    assert read.tag == read.title == "some"
    assert proof.files == {"game/Source/A.cpp": (("x", "yz"),)}
    assert proof.tests == ("Cataclysm.A.", "Cataclysm.B.") and set(proof.fails) == {"One", "Two"}
    assert read.fails == {"One": "the words"} and read.may_fail == {"Three": ""}


@pytest.mark.parametrize(("line", "said"), [
    ("import os", "only lines like NAME = value are read"),
    ("TITLE = open('x').read()", "only plain values are read, and this is not one: open('x').read()"),
    ("PROFS = []", "nothing reads PROFS"),
    ("BROUGHT = 2", "BROUGHT is set twice"),
    ("EDITOR_STEPS = [{'run': ['a'], 'run': ['b']}]", "'run' is stated twice"),
    ("PROOFS = [", "line 4"),
])
def test_a_registration_that_is_not_plain_values_is_refused_and_never_run(tmp_path: pathlib.Path, line: str, said: str) -> None:
    with pytest.raises(BadRegistration) as refused:
        registered(tmp_path, GOOD + line + "\n")
    assert said in str(refused.value) and str(refused.value).startswith("some_window.py: ")


def test_everything_wrong_with_a_registrations_form_is_said_at_once(tmp_path: pathlib.Path) -> None:
    proof = {"name": "p", "files": {"a.cpp": [("same", "same")]}, "tests": "Cataclysm.A.", "fails": [], "fail": ["One"]}
    with pytest.raises(BadRegistration) as refused:
        registered(tmp_path, "COMMIT = 'abc'\nGROUPS = {'BasicReach.': 0}\n" f"PROOFS = {[proof] * 4!r}\n"
                             "EDITOR_STEPS = [{'run': 'python x.py', 'changes': ['a'], 'delete_first': ['b']}]\nPRINTS = ['(']\n"
                             "COPY_FIRST = [{'from': 'C:/x'}]\nAFTERWARDS = ['a', ['b']]\n")
    for said in ("BROUGHT must be stated", "40 characters", "'BasicReach.' must start with Cataclysm.", "must be a number above 0",
                 "the two must differ", "predicts no failure", "has fail, which nothing reads", "4 guard proofs, and one change has 3",
                 "\"run\" must be a command as a list", "has no commit", "'(' is not a pattern",
                 "\"changes\" must name what is deleted as well: b", "COPY_FIRST, number 1, has no to",
                 "AFTERWARDS must be a command as a list"):
        assert said in str(refused.value), said


# ---------------------------------------------------------------------------
# The checks before a window
# ---------------------------------------------------------------------------


def test_a_check_says_what_will_run_and_changes_nothing(tree: Tree, capsys: pytest.CaptureFixture[str]) -> None:
    before = sorted(str(path) for path in tree.root.rglob("*"))
    assert tree.ask("--check") == 0
    printed = capsys.readouterr().out
    for line in ("alpha: " + tree.made.alpha[:9] + ", 2 tests more", "beta: " + tree.made.beta[:9] + ", 1 test more",
                 "Editor step: DT_Things is rebuilt",
                 "Groups, in one editor: 3 tests, 2 filters. Must fail in the first run: none",
                 "ROUND A: 2 breaks in 2 files; 2 of 3 tests must fail", "ROUND B: 1 break in 1 file; 1 of 2 tests must fail",
                 "Whole run: 6 tests", "The Unreal editor is free.", "CHECK PASSED"):
        assert line in printed, printed
    assert tree.desktop.did == [] and not tree.lock.exists()
    assert sorted(str(path) for path in tree.root.rglob("*")) == before
    assert sorted(path.name for path in tree.folder.iterdir()) == ["alpha_window.py", "beta_window.py"]


@pytest.fixture(scope="module")
def refused(made: Made, tmp_path_factory: pytest.TempPathFactory) -> tuple[str, Tree]:
    """What the tool prints for a window in a tree with everything wrong at once, and that tree."""
    with pytest.MonkeyPatch.context() as monkeypatch:
        tree = Tree(made, tmp_path_factory.mktemp("refused"), monkeypatch)
        commit(tree.root, "one more", {
            "game/Source/Cataclysm/Tests/CataclysmTwinTests.cpp": test_code(GAMMA, "Cataclysm.Twin.ItStrikesThreeTimes"),
            "game/Source/Cataclysm/CataclysmMixed.cpp": "one\r\ntwo\n",
            RECORD: record_of("Name,Worth\nThing,1\n").replace("]}", ', {"asset": "DT_Gone", "csv": "Gone.csv", "csv_sha256": ""}]}'),
            ".gitattributes": "*.bin filter=lfs -text\n",
            "game/Content/Big.bin": "version https://git-lfs.github.com/spec/v1\noid sha256:" + "0" * 64 + "\nsize 9\n"})
        write(tree.root, {ALPHA_CPP: "float Reach() { return 250.0f + 250.0f; }\n", "game/Source/Cataclysm/New.cpp": "",
                          ".git/cpp_guard_originals.json": "{}"})
        tree.alpha |= {"GROUPS": {"Cataclysm.AlphaReach.": 3, "Cataclysm.Nobody.": 1}, "BROUGHT": 5}
        tree.alpha["PROOFS"][0] |= {"fails": ["ItWalksFourMetresASecond"], "files": {
            "game/Source/Cataclysm/CataclysmMixed.cpp": [("one", "two")], "game/Source/None.cpp": [("a", "b")],
            BETA_CPP: [("return", "yield"), ("no such text", "x")], ALPHA_CPP: [("250.0f", "0.0f")]}}
        tree.alpha["PROOFS"][1] |= {"tests": "Cataclysm.AlphaReach.+Cataclysm.Twin.", "fails": ["ItStrikesThreeTimes"]}
        tree.beta |= {"COMMIT": "f" * 40, "FIRST_RUN_FAILS": ["ItWalksFourMetresASecond"], "EDITOR_STEPS": [
            {"run": ["tools/nothing.py"], "changes": ["game/Content/Data/DT_Other.uasset"], "commit": "m",
             "delete_first": ["game/Content/Data/DT_Other.uasset"], "only_if_failed": "ItIsNotPredicted"},
            {"run": [["tools/rebuild.py", "-x"], ["b"]], "changes": ["game/Content/Data/DT_Other.uasset"], "commit": "m"}],
            "COPY_FIRST": [{"from": str(tree.folder / "no-art"), "to": "game/Content/Art"}]}
        with pytest.MonkeyPatch.context() as output:
            lines: list[str] = []
            output.setattr("builtins.print", lambda *words, **_: lines.append(" ".join(map(str, words))))
            assert tree.ask("--name", "a-session", "--commit", made.joined) == 1
        return "\n".join(lines), tree


@pytest.mark.parametrize("said", [
    "HEAD is ", f"not committed: {ALPHA_CPP}", "Unreal would compile files git does not have: game/Source/Cataclysm/New.cpp",
    "a guard proof was interrupted", "1 git LFS files are here as pointers only: game/Content/Big.bin",
    "alpha: at its commit Cataclysm.AlphaReach. picks 2 tests, not 3", "alpha: it adds 2 tests and removes 0, so it brings 2, not 5",
    "beta: this tree does not hold its commit " + "f" * 40, f"declared twice, and the engine keeps one of each: {GAMMA}",
    "no test of this tree has Cataclysm.Nobody. in its name", "ItWalksFourMetresASecond is not a test that runs there",
    "there is no game/Source/None.cpp", "CataclysmMixed.cpp mixes line endings", "CataclysmBeta.cpp holds this 0 times and not once",
    "CataclysmAlphaRules.cpp holds this 2 times and not once",
    f"ItStrikesThreeTimes may mean {HITS} or Cataclysm.Twin.ItStrikesThreeTimes", "there is no tools/nothing.py",
    "a step that waits for a failure must have \"after_first_run\"", "a step waits for ItIsNotPredicted",
    "two editor steps change game/Content/Data/DT_Other.uasset: `tools/nothing.py` and `tools/rebuild.py -x` and `b`. State",
    "a test may fail in the first run and no step after it corrects that",
    f"older than their table, and no step rebuilds them: game/Content/Data/DT_Gone.uasset, {ASSET}",
    "as new as their table: game/Content/Data/DT_Other.uasset", "there is no game/Content/Data/DT_Other.uasset to delete",
    "no-art to copy", "git does not ignore game/Content/Art, so no copy goes there"])
def test_every_reason_not_to_start_is_said_at_once(refused: tuple[str, Tree], said: str) -> None:
    printed, _ = refused
    assert said in printed, printed


def test_a_tree_that_is_not_ready_starts_nothing(refused: tuple[str, Tree]) -> None:
    printed, tree = refused
    assert "Nothing was started." in printed and tree.desktop.did == [] and not tree.lock.exists()


def test_what_is_committed_on_the_joined_branch_itself_may_be_registered(tree: Tree) -> None:
    """It holds the tests of all the branches, and brings only the one that none of them has."""
    fixed = commit(tree.root, "a fault that only the joined branch has", {
        "game/Source/Cataclysm/Tests/CataclysmDeltaTests.cpp": test_code("Cataclysm.Delta.One")})
    group = {"Cataclysm.Delta.": 1}
    all_three = [unreal_window.Registration(tag, tag, commit_, groups, brought) for tag, commit_, groups, brought in (
        ("alpha", tree.made.alpha, {}, 2), ("beta", tree.made.beta, {}, 1), ("joined", fixed, group, 1))]
    said = [unreal_window.counts_line(one, "origin/development", all_three) for one in all_three]
    assert [more for _, *more in said] == [[[], ""]] * 3, said
    assert said[2][0] == f"joined: {fixed[:9]}, 1 test more"


def test_a_branch_that_stood_on_one_that_has_landed_brings_only_its_own_tests(tree: Tree) -> None:
    """A branch lands as one new commit, so its own commits stay in the history of the branch made on top of it. On
    2026-12-21 a branch that brought 13 tests looked as if it brought 28 and had removed one."""
    git(tree.root, "checkout", "-q", "development")
    landed = commit(tree.root, "alpha, as one commit", {
        "game/Source/Cataclysm/Tests/CataclysmAlphaReachTests.cpp": test_code(REACH, HITS), OLD_TESTS: test_code(OLD)})
    git(tree.root, "update-ref", "refs/remotes/origin/development", landed)
    git(tree.root, "checkout", "-q", "-b", "on-top", tree.made.alpha)
    on_top = commit(tree.root, "on alpha", {OLD_TESTS: test_code(OLD),
                                            "game/Source/Cataclysm/Tests/CataclysmDeltaTests.cpp": test_code("Cataclysm.Delta.One")})
    registration = unreal_window.Registration("top", "top", on_top, {"Cataclysm.Delta.": 1}, 1)
    said = unreal_window.counts_line(registration, "origin/development", [registration])
    assert said == (f"top: {on_top[:9]}, 1 test more", [], "")


def test_a_test_that_the_branch_below_removed_is_not_removed_twice(tree: Tree) -> None:
    """On 2026-12-21 one branch took six tests out, and the branch on top of it looked as if it had taken them out too."""
    git(tree.root, "checkout", "-q", "-b", "below", tree.made.alpha)
    below = commit(tree.root, "an old test is gone", {OLD_TESTS: test_code(OLD)})
    on_top = commit(tree.root, "on it", {
        "game/Source/Cataclysm/Tests/CataclysmDeltaTests.cpp": test_code("Cataclysm.Delta.One")})
    both = [unreal_window.Registration("below", "below", below, {}, 1), unreal_window.Registration("top", "top", on_top, {}, 1)]
    said = [unreal_window.counts_line(one, "origin/development", both) for one in both]
    assert said == [(f"below: {below[:9]}, 1 test more; NO LONGER THERE: Cataclysm.AlphaOld.AnOlderOneHolds", [], ""),
                    (f"top: {on_top[:9]}, 1 test more", [], "")]


def test_the_sum_of_all_parts_must_be_what_the_tree_declares(tree: Tree, capsys: pytest.CaptureFixture[str]) -> None:
    """Of two branches that share work, only the sum says whether every test was counted once and none was lost."""
    tree.alpha["BROUGHT"], tree.beta["BROUGHT"] = 1, 2
    assert tree.ask("--check") == 0
    assert "NOTE: alpha: it adds 2 tests and removes 0, so it brings 2, not 1. The sum" in capsys.readouterr().out
    tree.beta["BROUGHT"] = 3
    assert tree.ask("--check") == 1
    printed = capsys.readouterr().out
    assert "WRONG: alpha: it adds 2 tests" in printed, printed
    assert "WRONG: origin/development had 3 tests and the parts bring 4, together 7, but this tree declares 6: " in printed, printed


def test_the_older_tests_the_branches_touch_are_named_and_run_when_asked(tree: Tree, capsys: pytest.CaptureFixture[str]) -> None:
    """`CataclysmAlphaRuleTests.cpp` tests `CataclysmAlphaRules.cpp`, which alpha changed. No branch registered its group."""
    text = (tree.root / "game/Source/Cataclysm/Tests/CataclysmGammaTests.cpp").read_text(encoding="utf-8")
    commit(tree.root, "a test of another system is edited",
           {"game/Source/Cataclysm/Tests/CataclysmGammaTests.cpp": text.replace("return true", "return 1 + 1 == 2")})
    assert tree.ask("--check") == 0
    printed = capsys.readouterr().out
    assert f"edited: 1 test, 0 s: {GAMMA}" in printed, printed
    assert "groups of changed source files: 2 tests, 0 s\n      CataclysmAlphaRuleTests.cpp: Cataclysm.AlphaOld.\n" in printed, printed
    assert "Groups, in one editor: 3 tests" in printed

    assert tree.window("--older") == 0
    first = next(line for line in tree.desktop.did if line.startswith("first"))
    assert first == f"first tests --no-build --prefix Cataclysm.AlphaReach.+Cataclysm.BetaSpeed.+{GAMMA}+Cataclysm.AlphaOld."


def test_a_proof_goes_to_a_later_round_when_it_does_not_fit_beside_the_others(tree: Tree, capsys: pytest.CaptureFixture[str]) -> None:
    """Beta's proof breaks the line alpha's first one breaks, and then expects what alpha's second one expects."""
    proof = tree.beta["PROOFS"][0]
    proof |= {"files": {ALPHA_CPP: [("return 250.0f;", "return 1.0f;")]}, "tests": "Cataclysm.AlphaReach.", "fails": [HITS]}
    assert tree.ask("--check") == 0
    printed = capsys.readouterr().out
    rounds = [line.split(";")[0] for line in printed.splitlines() if line.startswith("ROUND")]
    assert rounds == [f"ROUND {letter}: 1 break in 1 file" for letter in "ABC"], printed


# ---------------------------------------------------------------------------
# The window
# ---------------------------------------------------------------------------


def test_a_window_runs_its_steps_in_order_and_keeps_the_evidence(tree: Tree, capsys: pytest.CaptureFixture[str]) -> None:
    write(tree.folder, {"art/Model.uasset": "", "art/Maps/Big.umap": "", "art/Meshes/Maps/Small.uasset": ""})
    tree.alpha |= {"COPY_FIRST": [{"from": str(tree.folder / "art"), "to": "game/Content/Pack", "without": ["Maps"]}],
                   "AFTERWARDS": ["tools/pictures.py", "{out}"]}
    tree.beta["EDITOR_STEPS"][0]["delete_first"] = [ASSET]
    tree.beta["PRINTS"] = [r"MEASURED: \d+ frames"]
    assert tree.window() == 0, capsys.readouterr().out
    assert tree.desktop.did == [
        "unreal_build build", "rebuild", "first tests --no-build --prefix Cataclysm.AlphaReach.+Cataclysm.BetaSpeed.",
        "proof Cataclysm.AlphaReach.+Cataclysm.BetaSpeed.", "proof Cataclysm.AlphaReach.", "whole tests --no-build",
        f"pictures {tree.kept}"]
    assert not tree.lock.exists(), "the lock is given back"
    pack = tree.root / "game/Content/Pack"
    assert sorted(str(path.relative_to(pack).as_posix()) for path in pack.rglob("*.u*")) == ["Meshes/Maps/Small.uasset", "Model.uasset"]
    assert tree.desktop.found == [False], "the asset was deleted before the step"

    head = git(tree.root, "rev-parse", "HEAD")
    assert git(tree.root, "log", "-1", "--format=%P") == tree.made.joined, "one commit, for the one step"
    assert git(tree.root, "log", "-1", "--format=%B") == "DT_Things is rebuilt\n\nCo-Authored-By: Some Model <model@example.invalid>"
    assert git(tree.root, "show", "--name-only", "--format=").split() == [ASSET, RECORD]
    assert git(tree.root, "status", "--porcelain") == "", "every break is taken out"

    results = tree.results
    assert (results["outcome"], results["commit"], results["tested"]) == ("passed", tree.made.joined, head)
    evidence = (tree.kept / "evidence.md").read_text(encoding="utf-8")
    for line in (f"**Unreal, at `{head}`**\n", "- **Build:** Succeeded - 4 actions, 1 file compiled: Module.Cataclysm.1.cpp.",
                 f"- **Editor step:** DT_Things is rebuilt. 2 files, `{head[:9]}`.",
                 "- **The changed parts' own test groups, first run:** 3 tests, 3 passed, 0 failed.\n  - `MEASURED: 226 frames`\n",
                 "- **The whole run:** 6 tests, 6 passed, 0 failed. Test saves: 5 written and deleted, 0 left behind. Every test the "
                 "source declares ran.",
                 "- **Afterwards, `pictures.py`:** exit code 3.",
                 "**Guard proofs, in 2 rounds.**", "Each time exactly the predicted tests failed",
                 "| Alpha reaches further | it reaches nothing: 1 test | it strikes once: 1 test |",
                 "| Beta walks faster | it stands nearly still: 1 test |  |", "| **All** | **2 of 3** | **1 of 2** |"):
        assert line in evidence, evidence
    assert REACH in (tree.kept / "proof_A_broken.log").read_text(encoding="utf-8")
    assert f"WINDOW PASSED at {head}" in (tree.kept / "window.log").read_text(encoding="utf-8")


def test_a_fault_shown_in_the_first_run_is_corrected_and_the_groups_run_again(tree: Tree) -> None:
    """Alpha's step waits for a test that fails, and changes the source, so the tool builds again. Beta's waits for a test that
    passes, and does not run."""
    tree.desktop.failing = {"first": {REACH: ["Expected 'the drawn pairs' to be as recorded."],
                                      HITS: ["Expected 'three' to be 3."]}}
    tree.alpha |= {
        "FIRST_RUN_FAILS": {"ItReachesTwoAndAHalfMetres": "the drawn pairs"}, "FIRST_RUN_MAY_FAIL": [HITS],
        "EDITOR_STEPS": [
            {"run": ["tools/record.py", "{log}", "{commit}"], "changes": [ALPHA_CPP], "commit": "recorded", "after_first_run": True,
             "only_if_failed": HITS}]}
    tree.beta["FIRST_RUN_MAY_FAIL"] = [SPEED]
    tree.beta["EDITOR_STEPS"] += [{"run": ["tools/nobody.py"], "changes": [BETA_CPP], "commit": "no", "after_first_run": True,
                                   "only_if_failed": SPEED}]
    commit(tree.root, "the script exists", {"tools/nobody.py": ""})
    assert tree.window() == 0
    assert tree.ran == ["unreal_build", "rebuild", "first", "record", "unreal_build", "second", "proof", "proof", "whole"]
    assert tree.desktop.did[3] == f"record {tree.kept / 'first.log'} {git(tree.root, 'rev-parse', 'HEAD~1')[:9]}"
    evidence = (tree.kept / "evidence.md").read_text(encoding="utf-8")
    assert "first run:** 3 tests, 1 passed, 2 failed (`ItReachesTwoAndAHalfMetres`, `ItStrikesThreeTimes`), as predicted" in evidence


def test_the_whole_suite_may_run_where_the_groups_would_and_then_not_again(tree: Tree, capsys: pytest.CaptureFixture[str]) -> None:
    """For many joined branches: one run in several editors says of every test what the groups say of their own."""
    tree.beta["PRINTS"] = ["MEASURED:"]  # the start of the line, and the whole line is kept
    assert tree.ask("--check", "--whole-first") == 0
    printed = capsys.readouterr().out
    assert "Whole run, in place of the groups (3 tests, 2 filters): 6 tests. Must fail in the first run: none" in printed
    assert "Whole run: 6 tests, only if something is committed after the first one" in printed

    assert tree.window("--whole-first") == 0, capsys.readouterr().out
    assert tree.desktop.did == ["unreal_build build", "rebuild", "first tests --no-build",
                                "proof Cataclysm.AlphaReach.+Cataclysm.BetaSpeed.", "proof Cataclysm.AlphaReach."]
    assert "The whole suite passed at this commit before the proofs, and does not run again" in capsys.readouterr().out
    assert ("- **The whole run, before the guard proofs:** 6 tests, 6 passed, 0 failed. Test saves: 5 written and deleted, 0 left "
            "behind. Every test the source declares ran.\n  - `MEASURED: 226 frames`\n") in (
                tree.kept / "evidence.md").read_text(encoding="utf-8")


def test_a_whole_suite_that_ran_first_runs_again_when_something_was_committed_after_it(tree: Tree) -> None:
    and_(predicted, fails("first", REACH, error="Expected 'the drawn pairs' to be as recorded."))(tree)
    assert tree.window("--whole-first") == 0
    assert tree.ran == ["unreal_build", "rebuild", "first", "record", "unreal_build", "second", "proof", "proof", "whole"]
    assert tree.desktop.did[5].endswith("--prefix Cataclysm.AlphaReach."), "of the groups, only the one with a failure"
    evidence = (tree.kept / "evidence.md").read_text(encoding="utf-8")
    assert "- **The groups of what failed, again:** 2 tests, 2 passed, 0 failed.\n" in evidence
    assert "- **The whole run:** 6 tests, 6 passed, 0 failed." in evidence


def test_a_fault_the_whole_suite_shows_first_is_run_alone_after_its_correction(tree: Tree,
                                                                               capsys: pytest.CaptureFixture[str]) -> None:
    fails("first", GAMMA)(tree)
    assert tree.window("--whole-first") == 1
    printed = capsys.readouterr().out
    assert f"{GAMMA} failed (in no registration):" in printed
    assert "To go on after a correction: --from first-run --groups Cataclysm.Gamma.\n" in printed
    with pytest.raises(SystemExit):
        tree.window("--whole-first", "--from", "first-run", "--groups", "Cataclysm.Gamma.")

    # The failed run in several editors keeps their folders, which the next such run deletes by itself.
    write(tree.root, {"game/Saved_Tests1/Logs/One.log": ""})
    tree.desktop.failing, tree.desktop.did = {}, []
    assert tree.window("--from", "first-run", "--groups", "Cataclysm.Gamma.") == 0, capsys.readouterr().out
    assert tree.desktop.did[:2] == ["unreal_build build", "first tests --no-build --prefix Cataclysm.Gamma."]
    assert tree.ran[2:] == ["proof", "proof", "whole"]


def fails(run: str, *tests: str, error: str = "Expected 'x' to be true."):
    def change(tree: Tree) -> None:
        tree.desktop.failing = {run: dict.fromkeys(tests, [error])}
    return change


def predicted(tree: Tree) -> None:
    tree.alpha |= {"FIRST_RUN_FAILS": {"ItReachesTwoAndAHalfMetres": "the drawn pairs"}, "EDITOR_STEPS": [
        {"run": ["tools/record.py"], "changes": [ALPHA_CPP], "commit": "recorded", "after_first_run": True}]}


def and_(*changes):
    def change(tree: Tree) -> None:
        for one in changes:
            one(tree)
    return change


@pytest.mark.parametrize(("change", "last", "said"), [
    (lambda tree: setattr(tree.desktop, "build", "Build: Failed - 1 action\nx.cpp(1): error C2143: syntax error"),
     "unreal_build", ("the build failed", "x.cpp(1): error C2143: syntax error")),
    (lambda tree: tree.desktop.writes["rebuild"].update({BETA_CPP: "int Other;\n"}),
     "rebuild", ("nothing is committed", f"Changed besides: ['{BETA_CPP}']. Not changed: []")),
    (lambda tree: tree.desktop.writes["rebuild"].pop(ASSET), "rebuild", (f"Changed besides: []. Not changed: ['{ASSET}']",)),
    (fails("first", REACH), "first", (f"failed and was not predicted to: {REACH}", f"{REACH} failed (alpha):",
                                      "Expected 'x' to be true.", "To go on after a correction: --from first-run\n")),
    (predicted, "first", (f"was predicted to fail and did not: {REACH}",)),
    (and_(predicted, fails("first", REACH, error="Expected 'the set-up' to hold.")), "first",
     ("failed for another reason than registered",)),
    (lambda tree: tree.desktop.left_out.update(first={HITS}), "first", ("2 tests were performed, not 3", f"did not run: {HITS}")),
    (lambda tree: setattr(tree.desktop, "saves_left", 1), "first", ("save slots were left behind",)),
    (lambda tree: tree.desktop.notices.pop("return 0.0f;"), "proof",
     ("round A is not as predicted", "Did not fail: ['ItReaches", "--from proofs\n")),
    (lambda tree: tree.desktop.notices.pop("return 1;"), "proof", ("round B is not as predicted", "--from round-B\n")),
    (fails("proof", HITS), "proof", ("Failed besides: ['ItStrikesThreeTimes']", f"{HITS} failed (alpha):", "Expected 'x' to be true.")),
    (fails("restored", HITS), "proof", ("round A is not as predicted",)),
    (lambda tree: tree.desktop.left_out.update(restored={HITS}), "proof", ("Performed with the breaks and without: [3, 2], of 3",)),
    (fails("whole", GAMMA), "whole", (f"failed and was not predicted to: {GAMMA}", f"{GAMMA} failed (in no registration):",
                                      "To go on after a correction: --from whole --groups Cataclysm.Gamma.\n")),
], ids=["a build that fails", "a step that changes more", "a step that changes less", "an unpredicted failure",
        "a predicted failure that passed", "a failure for another reason", "a test that did not run", "a save left behind",
        "a break nothing notices", "one in the second round", "a break too much notices", "a failure without the break",
        "a proof that lost a test",
        "a failure in the whole run"])
def test_a_window_stops_at_the_first_difference(tree: Tree, capsys: pytest.CaptureFixture[str], change, last: str,
                                                said: tuple[str, ...]) -> None:
    change(tree)
    assert tree.window() == 1
    printed = capsys.readouterr().out
    assert tree.ran[-1] == last, tree.desktop.did
    for words in said:
        assert words in printed, printed
    assert tree.results["outcome"].startswith("stopped: ")
    assert "THE WINDOW DID NOT PASS" in (tree.kept / "evidence.md").read_text(encoding="utf-8")
    assert not tree.lock.exists(), "the lock is given back"


@pytest.mark.parametrize(("asked", "ran"), [
    ("first-run", ["first", "proof", "proof", "whole"]), ("first-run --groups Cataclysm.Gamma.", ["first", "proof", "proof", "whole"]),
    ("second-run", ["second", "proof", "proof", "whole"]), ("proofs", ["proof", "proof", "whole"]), ("round-B", ["proof", "whole"]),
    ("whole", ["whole"]), ("whole --groups Cataclysm.Gamma.", ["second", "whole"])])
def test_a_start_after_a_stop_builds_and_leaves_out_what_is_done(tree: Tree, asked: str, ran: list[str]) -> None:
    commit(tree.root, "DT_Things is rebuilt", tree.desktop.writes["rebuild"])
    assert tree.window("--from", *asked.split()) == 0
    assert tree.ran == ["unreal_build", *ran]
    groups = "Cataclysm.Gamma." if "Gamma" in asked else "Cataclysm.AlphaReach.+Cataclysm.BetaSpeed."
    assert all(line.endswith(f"--prefix {groups}") for line in tree.desktop.did if line.startswith(("first", "second")))
    if asked == "round-B":
        assert tree.desktop.did[1] == "proof Cataclysm.AlphaReach.", "round A was made before"


def test_two_starts_in_one_second_keep_their_output_apart(tree: Tree, monkeypatch: pytest.MonkeyPatch) -> None:
    monkeypatch.setattr(unreal_window.time, "strftime", lambda *_: "2026-12-21_220000")
    assert tree.window() == 0
    first = (tree.kept / "window.log").read_text(encoding="utf-8")
    assert tree.window("--from", "whole") == 0
    assert tree.window("--from", "whole") == 0
    folders = sorted((tree.folder / "a-session_out").iterdir())
    assert [one.name for one in folders] == ["2026-12-21_220000", "2026-12-21_220000_2", "2026-12-21_220000_3"]
    assert (folders[0] / "window.log").read_text(encoding="utf-8") == first
    assert all((one / "results.json").is_file() for one in folders)


def test_a_corrected_test_runs_before_the_proofs_are_begun_again(tree: Tree, capsys: pytest.CaptureFixture[str]) -> None:
    """It fails once more, so the next start is told to run it again."""
    commit(tree.root, "DT_Things is rebuilt", tree.desktop.writes["rebuild"])
    fails("second", GAMMA)(tree)
    assert tree.window("--from", "round-B", "--groups", "Cataclysm.Gamma.") == 1
    assert tree.ran == ["unreal_build", "second"]
    assert "To go on after a correction: --from round-B --groups Cataclysm.Gamma.\n" in capsys.readouterr().out
    assert "- **`Cataclysm.Gamma.`:** 1 test, 0 passed, 1 failed" in (tree.kept / "evidence.md").read_text(encoding="utf-8")


def test_a_build_that_fails_after_a_step_does_not_send_the_writer_back_to_that_step(
        tree: Tree, capsys: pytest.CaptureFixture[str]) -> None:
    """The step is committed by then, and would change nothing a second time."""
    tree.alpha["EDITOR_STEPS"] = [{"run": ["tools/record.py"], "changes": [ALPHA_CPP], "commit": "recorded"}]

    def run(command, out: pathlib.Path, plain=tree.desktop.run) -> int:
        if tree.ran[-1:] == ["rebuild"]:
            tree.desktop.build = "Build: FAILED"
        return plain(command, out)
    tree.desktop.run = run
    assert tree.window() == 1
    assert tree.ran == ["unreal_build", "record", "rebuild", "unreal_build"]
    assert "To go on after a correction: --from first-run\n" in capsys.readouterr().out


def test_a_stop_says_how_to_go_on_and_that_start_does_no_step_again(tree: Tree, capsys: pytest.CaptureFixture[str]) -> None:
    """Two editor steps, and the second one writes nothing at first. The first one is committed by then."""
    screen = "game/Content/Interface/WBP_Screen.uasset"
    tree.alpha["EDITOR_STEPS"] = [{"run": ["tools/record.py"], "changes": [screen], "commit": "the screen is made"}]
    tree.desktop.writes["record"] = {screen: "drawn\n"}
    written, tree.desktop.writes["rebuild"] = tree.desktop.writes["rebuild"], {}
    assert tree.window("--out", str(tree.folder / "one")) == 1
    assert tree.ran == ["unreal_build", "record", "rebuild"]
    assert "To go on after a correction: --from step-2\n" in capsys.readouterr().out

    tree.desktop.writes["rebuild"] = written
    tree.desktop.did.clear()
    assert tree.window("--out", str(tree.folder / "two"), "--from", "step-2") == 0
    assert tree.ran == ["unreal_build", "rebuild", "first", "proof", "proof", "whole"]


def test_a_window_does_not_start_while_unreal_runs_or_the_lock_is_taken(tree: Tree, capsys: pytest.CaptureFixture[str]) -> None:
    tree.desktop.on = ["Runner.Worker.exe"]
    assert tree.window() == 1
    assert "NOT STARTED: running now: Runner.Worker.exe" in capsys.readouterr().out and not tree.lock.exists()

    tree.desktop.on = []
    tree.lock.write_text(json.dumps({"holder": "another-session", "taken": "2026-12-21T20:00:00+00:00"}), encoding="utf-8")
    assert tree.window() == 1
    assert "held by another-session" in capsys.readouterr().out
    assert "another-session" in tree.lock.read_text(encoding="utf-8"), "another session's lock is left alone"
    assert tree.desktop.did == []


@pytest.mark.parametrize("error", [RuntimeError("the disk is full"), KeyboardInterrupt()], ids=["an error", "an interrupt"])
def test_an_error_or_an_interrupt_takes_the_breaks_out_and_gives_the_lock_back(tree: Tree, error: BaseException) -> None:
    def tested(filters: str, run: str, really=tree.desktop.tested) -> unreal_build.TestOutcome:
        if run == "proof":
            assert "return 0.0f;" in (tree.root / ALPHA_CPP).read_text(encoding="utf-8"), "set-up: the break is in the source"
            raise error
        return really(filters, run)
    tree.desktop.tested = tested
    if isinstance(error, Exception):
        assert tree.window() == 1
    else:
        with pytest.raises(KeyboardInterrupt):
            tree.window()
    assert not tree.lock.exists() and git(tree.root, "status", "--porcelain") == ""
    assert tree.results["outcome"].startswith(f"stopped by {type(error).__name__}")


def test_the_programs_of_unreal_and_of_the_runner_are_known_by_name() -> None:
    listed = "".join(f'"{name}","1234","Console","1","1,000 K"\n' for name in (
        "UnrealEditor-Cmd.exe", "UnrealEditor.exe", "Runner.Worker.exe", "Runner.Listener.exe", "cl.exe", "claude.exe", "python.exe"))
    assert unreal_window.unreal_in(listed) == ["Runner.Worker.exe", "UnrealEditor-Cmd.exe", "UnrealEditor.exe"]
