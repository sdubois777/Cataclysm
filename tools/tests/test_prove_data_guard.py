"""`prove_data_guard` in `tools/unreal_build.py`, driven with stubs, so no editor or Unreal run is needed.

It breaks a data file, runs the editor step and the tests, restores the bytes, runs the editor step and the tests
again, and judges the two halves from the parsed `TestOutcome`s with `proved`, as `prove_cpp_guard` does. The case
these tests exist for most is the restored half failing: a test that fails whether or not the file is broken was never
sensitive to it, and must not read as a proof.
"""

from __future__ import annotations

import pathlib
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import unreal_build  # noqa: E402
from unreal_build import TestOutcome, prove_data_guard  # noqa: E402

ORIGINAL = b"Name,Slot\r\nShield_Bash_Throw,Slot.Heavy\r\nOther,Slot.Heavy\r\n"


def _break(text: str) -> str:
    return text.replace("Shield_Bash_Throw,Slot.Heavy", "Shield_Bash_Throw,Slot.Special")


@pytest.fixture
def data_file(tmp_path: pathlib.Path, monkeypatch: pytest.MonkeyPatch) -> pathlib.Path:
    """A CRLF data file outside the real repository, and a recovery file beside it."""
    monkeypatch.setattr(unreal_build, "REPO_ROOT", tmp_path)
    monkeypatch.setattr(unreal_build, "RECOVERY_FILE", tmp_path / "recovery" / "originals.json")
    path = tmp_path / "Data" / "Skills.csv"
    path.parent.mkdir()
    path.write_bytes(ORIGINAL)
    return path


class Steps:
    """Records each editor step and test run, with what the data file held at the time."""

    def __init__(self, path: pathlib.Path, *outcomes: TestOutcome, regenerate_fails_at: int | None = None):
        self.path = path
        self.outcomes = list(outcomes)
        self.regenerate_fails_at = regenerate_fails_at
        self.log: list[tuple[str, bytes]] = []

    def regenerate(self) -> None:
        self.log.append(("editor step", self.path.read_bytes()))
        if self.regenerate_fails_at == sum(1 for step, _ in self.log if step == "editor step"):
            raise RuntimeError("the editor step reported errors")

    def tester(self, prefix: str) -> TestOutcome:
        assert prefix == "Cataclysm.Enchantments."
        self.log.append(("tests", self.path.read_bytes()))
        return self.outcomes.pop(0)


def _run(steps: Steps):
    return prove_data_guard({"Data/Skills.csv": _break}, "Cataclysm.Enchantments.",
                            regenerate=steps.regenerate, tester=steps.tester)


BROKEN = ORIGINAL.replace(b"Shield_Bash_Throw,Slot.Heavy", b"Shield_Bash_Throw,Slot.Special")
CAUGHT = TestOutcome(3, ("A", "B"), ("ItThrowsTheShield",))
CLEAN = TestOutcome(3, ("A", "B", "ItThrowsTheShield"), ())


def test_it_proves_a_guard_that_fails_broken_and_passes_restored(data_file):
    steps = Steps(data_file, CAUGHT, CLEAN)
    result = _run(steps)
    assert result.proved, result.summary
    assert result.summary.startswith("PROVED: ")
    assert result.named_failures == ("ItThrowsTheShield",)
    assert steps.log == [("editor step", BROKEN), ("tests", BROKEN), ("editor step", ORIGINAL), ("tests", ORIGINAL)]
    assert data_file.read_bytes() == ORIGINAL, "restored byte for byte, CRLF and all"
    assert not unreal_build.RECOVERY_FILE.exists()


def test_it_is_not_a_proof_when_the_restored_half_fails_too(data_file):
    """The test that fails either way: the first half alone is identical to a proof."""
    steps = Steps(data_file, CAUGHT, CAUGHT)
    result = _run(steps)
    assert result.named_failures == ("ItThrowsTheShield",)
    assert not result.proved
    assert result.summary.startswith("NOT A PROOF: ItThrowsTheShield failed with the files RESTORED")
    assert data_file.read_bytes() == ORIGINAL


def test_it_is_not_a_proof_when_nothing_fails_with_the_break_in(data_file):
    result = _run(Steps(data_file, CLEAN, CLEAN))
    assert not result.proved
    assert result.summary.startswith("NOT A PROOF: nothing failed with the break in")


def test_a_run_that_never_counted_its_tests_is_no_measurement_and_is_not_paired(data_file):
    steps = Steps(data_file, TestOutcome(None, (), ()))
    result = _run(steps)
    assert not result.proved
    assert result.tests_restored is None
    assert result.summary.startswith("NO MEASUREMENT")
    assert [step for step, _ in steps.log] == ["editor step", "tests", "editor step"]


def test_a_restored_run_that_never_counted_its_tests_is_no_measurement(data_file):
    result = _run(Steps(data_file, CAUGHT, TestOutcome(None, (), ())))
    assert not result.proved
    assert result.summary.startswith("NO MEASUREMENT of the second half")


def test_an_editor_step_that_fails_on_the_break_still_restores_and_reruns_it(data_file):
    steps = Steps(data_file, regenerate_fails_at=1)
    with pytest.raises(RuntimeError, match="the editor step reported errors"):
        _run(steps)
    assert steps.log == [("editor step", BROKEN), ("editor step", ORIGINAL)]
    assert data_file.read_bytes() == ORIGINAL
    assert not unreal_build.RECOVERY_FILE.exists()


def test_an_edit_that_changes_nothing_is_refused_before_anything_runs(data_file):
    steps = Steps(data_file)
    with pytest.raises(ValueError, match="changed nothing"):
        prove_data_guard({"Data/Skills.csv": lambda text: text}, "Cataclysm.Enchantments.",
                         regenerate=steps.regenerate, tester=steps.tester)
    assert steps.log == []
    assert data_file.read_bytes() == ORIGINAL


# THE BREAK KEEPS THE FILE'S OWN LINE ENDINGS, ON EVERY PLATFORM. Until 2026-12-10 the broken text was written with
# `write_text`, which writes each "\n" as the platform's line ending: on Linux a CRLF file was broken into an LF file,
# and on Windows an LF file into a CRLF one, so the break changed every line and not only what the edit changed.
# Development's Linux run of #3273 failed two tests above on it. Without the repair one case of each test below fails on
# Windows and the other on Linux.
@pytest.mark.parametrize("ending", [b"\r\n", b"\n"], ids=["crlf", "lf"])
def test_the_break_changes_only_what_the_edit_changes_whatever_the_line_endings(data_file, ending):
    original = ORIGINAL.replace(b"\r\n", ending)
    data_file.write_bytes(original)
    steps = Steps(data_file, CAUGHT, CLEAN)
    _run(steps)
    broken = original.replace(b"Shield_Bash_Throw,Slot.Heavy", b"Shield_Bash_Throw,Slot.Special")
    assert [seen for _, seen in steps.log] == [broken, broken, original, original]


@pytest.mark.parametrize("ending", [b"\r\n", b"\n"], ids=["crlf", "lf"])
def test_a_cpp_break_also_keeps_the_files_line_endings(tmp_path, monkeypatch, ending):
    """`prove_cpp_guard` wrote its break the same way, so it is held to the same."""
    monkeypatch.setattr(unreal_build, "REPO_ROOT", tmp_path)
    monkeypatch.setattr(unreal_build, "RECOVERY_FILE", tmp_path / "recovery" / "originals.json")
    source = tmp_path / "Thing.cpp"
    original = b"float Reach()\r\n{\r\n\treturn 250.0f;\r\n}\r\n".replace(b"\r\n", ending)
    source.write_bytes(original)
    built_from = []

    def builder(target):
        built_from.append(source.read_bytes())
        text = "Building X...\n[1/1] Compile [x64] Thing.cpp\nResult: Succeeded\n"
        return unreal_build.BuildOutcome(0, text, *unreal_build.parse_build_output(text))

    def tester(prefix):
        return CAUGHT if len(built_from) == 1 else CLEAN

    result = unreal_build.prove_cpp_guard({"Thing.cpp": lambda text: text.replace("250.0f", "0.0f")},
                                          builder=builder, tester=tester)
    assert result.proved, result.summary
    assert built_from == [original.replace(b"250.0f", b"0.0f"), original]
    assert source.read_bytes() == original


def test_a_file_that_mixes_line_endings_is_refused_before_anything_runs(data_file):
    """Which line had which ending cannot be put back from the text the edit sees, so it is not guessed."""
    mixed = b"Name,Slot\r\nShield_Bash_Throw,Slot.Heavy\nOther,Slot.Heavy\r\n"
    data_file.write_bytes(mixed)
    steps = Steps(data_file)
    with pytest.raises(ValueError, match="mixes line endings"):
        _run(steps)
    assert steps.log == []
    assert data_file.read_bytes() == mixed
