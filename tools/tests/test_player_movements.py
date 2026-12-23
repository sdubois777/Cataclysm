"""The script that carries a pack's clips over onto the player states what it needs, and nothing it makes can reach git."""
from __future__ import annotations

import importlib.util
import json
import pathlib
import subprocess
import sys
from unittest import mock

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
LIST = json.loads((ROOT / "tools" / "player_movements.json").read_text(encoding="utf-8"))


def _load(name: str):
    spec = importlib.util.spec_from_file_location(name, ROOT / "tools" / f"{name}.py")
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    with mock.patch.dict(sys.modules, {"unreal": mock.MagicMock()}):
        spec.loader.exec_module(module)
    return module


MADE = _load("generate_player_movements")
BODY = {bone for _, bones, needed in MADE.CHAINS if needed for bone in bones}


def test_the_folder_of_the_made_clips_is_ignored_by_git():
    """A clip made from a pack is the pack's own movement, and this repository is public."""
    inside = "game/Content/" + MADE.FOLDER.removeprefix("/Game/") + "/PM_Any.uasset"
    assert subprocess.run(["git", "check-ignore", "-q", inside], cwd=ROOT, check=False).returncode == 0
    tracked = subprocess.run(["git", "ls-files", "game/Content"], cwd=ROOT, capture_output=True, text=True, check=True).stdout
    # OURS ARE IN GIT: `tools/own_movements.py` makes them from key poses and from no pack.
    assert "/PM_" not in tracked.replace("/PM_Own_", "/Own_")


@pytest.mark.parametrize("pack", LIST["packs"])
def test_every_clip_is_named_once_and_strikes_at_a_second_or_not_yet(pack):
    takes = LIST["packs"][pack]["take"]
    assert takes and len({take["clip"] for take in takes}) == len(takes)
    assert all(take["strike"] is None or take["strike"] >= 0.0 for take in takes)
    assert all(take["hand"] in ("right", "left", "both") and take["shows"] for take in takes)
    assert LIST["packs"][pack]["mesh"].startswith(f"/Game/Paragon{pack}/")


def test_a_spine_of_three_bones_and_one_of_five_give_the_same_chains():
    short = BODY - {"spine_04", "spine_05", "neck_02"}
    chains = {name: (first, last) for name, first, last in MADE.chains_for(short)}
    assert chains["Spine"] == ("spine_01", "spine_03")
    assert {name: last for name, _, last in MADE.chains_for(BODY)}["Spine"] == "spine_05"
    assert set(chains) == {name for name, _, _ in MADE.chains_for(BODY)}


def test_a_body_without_an_arm_is_refused_and_one_without_fingers_is_not():
    with pytest.raises(RuntimeError, match="Arm_r"):
        MADE.chains_for(BODY - {"upperarm_r"})
    assert not any(name.startswith("index") for name, _, _ in MADE.chains_for(BODY))


def test_the_hand_is_measured_from_the_body_and_not_across_the_floor():
    """The whole figure runs fast at the start; the hand strikes late. The late moment is the answer."""
    body = [(0.0, 100.0 * min(step, 3), 0.0) for step in range(11)]
    hand = [(0.0, place[1] + (30.0 if step >= 8 else 0.0), 0.0) for step, place in enumerate(body)]
    at, speed = MADE.fastest_at(hand, body, 1.0)
    assert at == pytest.approx(0.75)
    assert speed == pytest.approx(300.0)


def test_a_cut_connects_where_the_hand_is_furthest_in_front_of_the_body():
    """The body walks on all the time, so the hand's place in the world is no answer; its place before the body is."""
    body = [(0.0, 10.0 * step, 0.0) for step in range(11)]
    hand = [(0.0, place[1] + (60.0 if step == 4 else 5.0), 0.0) for step, place in enumerate(body)]
    assert MADE.furthest_forward_at(hand, body, 1.0) == (pytest.approx(0.4), pytest.approx(60.0))


def test_a_picture_holds_the_packs_figure_and_ours():
    pytest.importorskip("PIL")
    drawn = _load("draw_player_movements")
    figure = {bone: [(0.0, 0.0, 90.0)] * 3 for bone in MADE.DRAWN}
    reading = {"strike": 0.5, "ours": {"seconds": 1.0, "bones": figure}, "packs": {"seconds": 1.0, "bones": figure}}
    image = drawn.picture("PM_Test", reading)
    assert image.size == (3 * drawn.CELL, 4 * drawn.CELL + 24)
    assert {bone for line in drawn.LINES for bone in line[:2]} <= set(MADE.DRAWN)
