"""Every Unreal automation test is inside `#if WITH_AUTOMATION_TESTS`. Issue #3256.

`CataclysmBossFloorTests.cpp` closed its guard and then went on for several more tests, because a later change added its
section after the file's last line instead of before it. Nothing failed: the editor and the packaged game are both
Development builds, which compile automation tests, so the guard is never closed in a build this project makes today. A
Shipping build would compile what sits outside the guard without the includes that are inside it.

This reads the text of every `.cpp` under `game/Source`. It follows `#if`, `#ifdef`, `#ifndef`, `#else`, `#elif` and
`#endif`, and asks of each line that registers a test whether an automation-test guard is open there. It does not
evaluate a condition: any `#if` that names `WITH_AUTOMATION_TESTS`, `WITH_DEV_AUTOMATION_TESTS` or
`WITH_AUTOMATION_WORKER` without a `!` counts as the guard.
"""
from __future__ import annotations

import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = ROOT / "game" / "Source"

REGISTERS = re.compile(r"^\s*(?:IMPLEMENT_\w*AUTOMATION_TEST\w*|BEGIN_DEFINE_SPEC|DEFINE_SPEC)\s*\(")
DIRECTIVE = re.compile(r"^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b(.*)")
GUARD = re.compile(r"(?<!!)\bWITH_(?:DEV_)?AUTOMATION_(?:TESTS|WORKER)\b")


def outside_the_guard(source: str) -> tuple[int, list[int]]:
    """How many lines register a test, and the numbers of those with no automation-test guard open."""
    open_blocks: list[bool] = []
    registered = 0
    outside: list[int] = []
    for number, line in enumerate(source.splitlines(), start=1):
        directive = DIRECTIVE.match(line)
        if directive:
            word, condition = directive.groups()
            condition = condition.split("//")[0]
            if word in ("if", "ifdef"):
                open_blocks.append(bool(GUARD.search(condition)))
            elif word == "ifndef":
                open_blocks.append(False)
            elif word == "elif":
                open_blocks[-1] = bool(GUARD.search(condition))
            elif word == "else":
                open_blocks[-1] = False
            else:
                open_blocks.pop()
        elif REGISTERS.match(line):
            registered += 1
            if not any(open_blocks):
                outside.append(number)
    return registered, outside


def test_every_unreal_test_is_inside_its_guard() -> None:
    files = 0
    tests = 0
    wrong: list[str] = []
    for path in sorted(SOURCE.rglob("*.cpp")):
        registered, outside = outside_the_guard(path.read_text(encoding="utf-8", errors="replace"))
        if registered:
            files += 1
            tests += registered
        wrong += [f"{path.relative_to(ROOT).as_posix()}:{line}" for line in outside]
    assert files > 300 and tests > 2000, f"only {tests} tests in {files} files were read, so this checked too little"
    assert not wrong, (
        f"{len(wrong)} Unreal tests are registered outside `#if WITH_AUTOMATION_TESTS`. Move that file's `#endif` to its "
        f"end: {', '.join(wrong[:20])}")


def test_a_test_after_the_endif_is_found() -> None:
    """The control: the shape issue #3256 records, and the same file with its `#endif` at the end."""
    test = 'IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOne, "Cataclysm.One", 0)'
    assert outside_the_guard(f"#if WITH_AUTOMATION_TESTS\n{test}\n#endif\n{test}\n") == (2, [4])
    assert outside_the_guard(f"#if WITH_AUTOMATION_TESTS\n{test}\n{test}\n#endif\n") == (2, [])


def test_an_else_branch_and_a_negated_guard_are_outside() -> None:
    test = 'IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOne, "Cataclysm.One", 0)'
    assert outside_the_guard(f"#if WITH_AUTOMATION_TESTS\n#else\n{test}\n#endif\n") == (1, [3])
    assert outside_the_guard(f"#if !WITH_AUTOMATION_TESTS\n{test}\n#endif\n") == (1, [2])
