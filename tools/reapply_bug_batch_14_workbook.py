"""Bug batch 14 in the workbook, 2026-12-24: the Two-Handed Crossbow is drawn at 1.40 of its mesh, from 1.75.

    python tools/reapply_bug_batch_14_workbook.py            # write, then run tools/generate_datatables.py
    python tools/reapply_bug_batch_14_workbook.py --check    # say what would change, write nothing

WHY A SCRIPT, and how it finds and checks its cells: see `tools/reapply_bug_batch_13_workbook.py`, whose functions it uses.
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from reapply_bug_batch_13_workbook import main  # noqa: E402

CELLS = (("Weapon Meshes", "Base Name", "Two-Handed Crossbow", "Scale", 1.75, 1.4),)

if __name__ == "__main__":
    raise SystemExit(main(cells=CELLS, about=__doc__))
