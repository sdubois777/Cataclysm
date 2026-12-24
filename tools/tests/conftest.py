"""Puts `tools/tests` itself on the import path, so a test file here can import a helper module beside it when run alone.

WHY. `tools/tests` has an `__init__.py`, so pytest's default import mode puts its parent, `tools`, on `sys.path` and not
`tools/tests`. A file that imports a helper beside it by its bare name, such as `from enchantment_scripts_in_order import
...`, then imports only because another test file collected earlier in the same run inserted `tools/tests` itself (36
files do). Run on its own, it stopped at collection with `ModuleNotFoundError`: on 2026-12-10 all 15
`test_apply_*.py` files that import `enchantment_scripts_in_order` gave "1 error" alone.

WHY HERE AND NOT IN EACH FILE. One insert covers every file in this directory, the 15 and any later one, and the files
that already insert it are unaffected: inserting a path that is already there changes which module a name finds only if
two directories hold the same name, and no module in `tools/tests` shares a name with one in `tools`, `sim` or the
standard library (checked the same day).
"""

from __future__ import annotations

import os
import pathlib
import sys

HERE = str(pathlib.Path(__file__).resolve().parent)
if HERE not in sys.path:
    sys.path.insert(0, HERE)

# NO TEST READS THE MACHINE'S ENGINE MARKER. `tools/unreal_lock.py` keeps the engine version the machine is on in a file
# in the shared git directory, and `unreal_build.refuse_a_different_engine` refuses a build, an editor or a package
# whose engine differs from it. Tests that call `build()` or `package_game.main` with stubs would otherwise pass or fail
# by what the coordinating session last wrote there. Pointed at a path that is never created; a test that wants a
# marker sets this variable to its own file.
os.environ["CATACLYSM_UNREAL_ENGINE_MARKER"] = str(
    pathlib.Path(__file__).resolve().parent / "no-engine-marker-is-read-by-tests.txt")


# NO TEST STARTS AN EDITOR THAT RUNS THE AUTOMATION TESTS, OR SEVERAL THAT RUN A SCRIPT. A test that calls
# `unreal_build.main(["tests"])`, `run_automation_tests` or `run_editor_shares.run` without its own stand-in would start
# one, or several, on the owner's desktop.
sys.path.insert(0, str(pathlib.Path(HERE).parent))
import run_editor_shares  # noqa: E402
import unreal_build  # noqa: E402
import unreal_parallel  # noqa: E402


def _anything_but_an_editor(start):
    """`start`, refusing an editor. Another program is let through, so a test can hold the two to what they return."""
    def guarded(command, *rest):
        if "UnrealEditor" in str(command[0]):
            raise AssertionError(f"a Python test started a real editor: {command[:1]}")
        return start(command, *rest)
    return guarded


unreal_parallel.start_editor = _anything_but_an_editor(unreal_parallel.start_editor)
run_editor_shares.start_editor = _anything_but_an_editor(run_editor_shares.start_editor)
unreal_build.run_editor = _anything_but_an_editor(unreal_build.run_editor)
