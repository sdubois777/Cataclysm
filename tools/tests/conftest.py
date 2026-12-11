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

import pathlib
import sys

HERE = str(pathlib.Path(__file__).resolve().parent)
if HERE not in sys.path:
    sys.path.insert(0, HERE)
