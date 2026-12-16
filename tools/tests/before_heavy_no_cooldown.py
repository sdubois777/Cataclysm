"""The design workbook as it stood before `tools/apply_heavy_no_cooldown_2026_12_16.py`, for the tests of the scripts
that wrote it earlier.

WHY. That script (the owner's "No cooldown, slower swing (Recommended)", 2026-12-16) rewrote the cooldown, mana,
damage, shape parameters and description of every built Heavy row, the Skill Slots Heavy row, and added the Use Time
columns. An earlier script's check that the workbook "holds its edit" compares cells the later script changed, so it
is run against a copy with the later script taken out: the coordinating session's ruling B of 2026-12-16, the same
pattern `enchantment_scripts_in_order.py` uses for the skill enchantment scripts.

THE COPY IS MADE ONCE PER TEST SESSION for a given workbook, and every caller gets a byte copy of it in its own
temporary folder, so a test that writes to its copy cannot change what the next test reads.
"""

from __future__ import annotations

import hashlib
import pathlib
import shutil
import sys
import tempfile

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_heavy_no_cooldown_2026_12_16 as heavy  # noqa: E402

#: The bytes of the workbook taken out, by the SHA-256 of the workbook they were taken out of.
_TAKEN_OUT: dict[str, bytes] = {}


def workbook(into: pathlib.Path, source: pathlib.Path = heavy.WORKBOOK) -> pathlib.Path:
    """A copy of `source` with the Heavy no-cooldown edit taken out, written to `into` / workbook.xlsx."""
    data = source.read_bytes()
    key = hashlib.sha256(data).hexdigest()
    if key not in _TAKEN_OUT:
        with tempfile.TemporaryDirectory() as folder:
            copy = pathlib.Path(folder) / "workbook.xlsx"
            shutil.copyfile(source, copy)
            heavy.take_out(copy)
            _TAKEN_OUT[key] = copy.read_bytes()
    into.mkdir(parents=True, exist_ok=True)
    path = into / "workbook.xlsx"
    path.write_bytes(_TAKEN_OUT[key])
    return path
