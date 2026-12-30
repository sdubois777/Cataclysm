"""No asset of ours names a file of a bought effect pack. The packs are not in git, and two of their sellers forbid use with AI.

An asset that names one draws grey squares wherever the pack is missing, which is every worktree. Until 2026-12-23 eight files did:
the five general effects, two materials of theirs and the ground that hurts the player.
"""
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
PACKS = ("/Game/Vefects", "/Game/_SplineVFX", "/Game/SplineEffect2", "/Game/RPGEnvironmentVFX", "/Game/Knife_light")
POINTER = b"version https://git-lfs"


def packs_named(data: bytes) -> list[str]:
    """An asset keeps the paths it needs as plain text, of one byte a letter or of two. Whatever the case of a letter."""
    data = data.lower()
    return [pack for pack in PACKS if pack.lower().encode() + b"/" in data or (pack.lower() + "/").encode("utf-16-le") in data]


def ours(root: Path) -> list[Path]:
    """The assets git knows. The packs are not among them."""
    listed = subprocess.run(["git", "ls-files", "-z", "--", "game/Content"], cwd=root, capture_output=True, check=True).stdout.decode()
    return [root / name for name in listed.split("\0") if name.endswith((".uasset", ".umap")) and (root / name).is_file()]


def read(files: list[Path]) -> tuple[dict[str, list[str]], int]:
    """Which files name a pack, and how many could be read: a checkout without Git LFS holds notes in place of the assets."""
    found, count = {}, 0
    for path in files:
        data = path.read_bytes()
        if not data.startswith(POINTER):
            count += 1
            if packs := packs_named(data):
                found[path.name] = packs
    return found, count


def test_no_asset_of_ours_names_a_bought_pack():
    files = ours(ROOT)
    assert len(files) > 100
    found, count = read(files)
    assert found == {}
    if count < len(files):
        pytest.skip(f"only {count} of {len(files)} assets could be read: the others are Git LFS notes in this checkout")


def test_a_file_that_names_one_is_found(tmp_path):
    """The control: in one byte a letter, in two, and not in a note of Git LFS."""
    for name, data in {"One.uasset": b"\x00/Game/Vefects/Shared/A\x00", "Two.umap": "x/game/knife_light/B".encode("utf-16-le"),
                       "Clean.uasset": b"/Game/Effects/Vefects/A", "Note.uasset": POINTER + b" /Game/Vefects/A"}.items():
        (tmp_path / name).write_bytes(data)
    assert read(sorted(tmp_path.iterdir())) == ({"One.uasset": ["/Game/Vefects"], "Two.umap": ["/Game/Knife_light"]}, 3)
