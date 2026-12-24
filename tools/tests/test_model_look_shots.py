"""The reading of the pictures that `tools/model_look_shots.py` takes: a look that stands outside the picture is said and left out."""
from __future__ import annotations

import importlib
import pathlib
import sys

import pytest

pytest.importorskip("PIL")
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
shots = importlib.import_module("model_look_shots")


def test_a_look_outside_the_picture_is_left_out_and_said(capsys):
    """The whole reading stopped at one in the turn of 2026-12-23, after all its pictures had been taken."""
    log = "MODEL LOOK AT: today ring 2659 718 2646 484\nMODEL LOOK AT: today arm 1075 537 1145 356\n"
    assert shots.boxes(log) == {("today", "arm"): (1035, 326, 1185, 567)}
    assert "today: ring stands outside the picture" in capsys.readouterr().out


def test_a_look_at_the_edge_is_cut_to_the_picture():
    assert shots.boxes("MODEL LOOK AT: dark ring -30 20 60 1100") == {("dark", "ring"): (0, 0, 100, 1080)}
