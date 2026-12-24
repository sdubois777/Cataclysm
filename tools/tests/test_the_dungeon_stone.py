"""The dungeons' own stone: the scripts that make it and the game code that wears it name the same files, and the pieces fit the walls' blocks.

How the stone looks was judged in pictures of the running game (`docs/DECISIONS.md`, 2026-12-23). None of these tests can see it.
"""

from __future__ import annotations

import pathlib
import re
import sys

import numpy as np
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools" / "models"))
import dungeon_wall_tops as tops  # noqa: E402
import stone_pictures  # noqa: E402

DUNGEON = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon"
GENERATOR = REPO_ROOT / "tools" / "generate_dungeon_stone.py"
STONE = REPO_ROOT / "game" / "Content" / "Models" / "Dungeon"


def test_everything_the_game_names_is_there():
    code = (DUNGEON / "CataclysmDungeonFloor.cpp").read_text(encoding="utf-8")
    named = set(re.findall(r"/Game/Models/Dungeon/(M_\w+)\.", code))
    assert named == {"M_Dungeon_Floor", "M_Dungeon_Wall"}
    for name in (*named, *(f"SM_Dungeon_{one}" for one in tops.CAPS)):
        assert (STONE / f"{name}.uasset").is_file(), name


def test_the_game_the_pieces_and_the_generator_count_the_same_models():
    header = (DUNGEON / "CataclysmDungeonFloor.h").read_text(encoding="utf-8")
    long_ones = int(re.search(r"LongWallTops = (\d+);", header).group(1))
    kinds = int(re.search(r"WallTopKinds = (\d+);", header).group(1))
    assert [name for name in tops.CAPS] == [f"cap_{k + 1}" for k in range(long_ones)] + [f"corner_{k + 1}" for k in range(kinds - long_ones)]
    made = re.search(r"^CAPS = (.+)$", GENERATOR.read_text(encoding="utf-8"), re.MULTILINE).group(1)
    assert list(eval(made)) == list(tops.CAPS)  # noqa: S307 -- our own file's one line


@pytest.mark.parametrize("name", tops.CAPS)
def test_a_piece_covers_its_block_and_no_more(name):
    long, wide, seed = tops.CAPS[name]
    at = np.array(tops.cap(long, wide, seed)[0].at)
    # ONE CENTIMETRE over the edge at the most, so no stone stands out of a wall's face. Low, so that nothing hides a body.
    assert np.all(np.abs(at[:, 0]) <= long / 2 + 1) and np.all(np.abs(at[:, 1]) <= wide / 2 + 1)
    assert np.ptp(at[:, 0]) >= long - 1 and np.ptp(at[:, 1]) >= wide - 1
    assert at[:, 2].max() <= 20


def test_the_fields_of_earth_go_round_at_the_edges_and_end_softly():
    dirt = stone_pictures.fields(256)[..., 1]
    steps = np.abs(np.diff(dirt, axis=1))
    assert np.abs(dirt[:, 0] - dirt[:, -1]).mean() < 2 * steps.mean() + 0.01
    # UNTIL 2026-12-23 the earth ended within 45 cm, and where such an edge happened to run straight it was seen as a cut.
    assert steps.max() < 0.4, "0.62 is what the cut had"


def test_no_slab_is_both_pale_and_yellow():
    colours = stone_pictures.slab_colours(np.random.default_rng(1), 20000)
    ordinary = np.array((0.176, 0.170, 0.160))
    yellow = colours[:, 0] / colours[:, 2] > 1.05 * ordinary[0] / ordinary[2]
    assert 0.02 < yellow.mean() < 0.5, "some slabs are still warmer than others"
    # Up to 1.20 was possible until 2026-12-24, when such a slab was seen to come back at even distances in a film.
    assert (colours[yellow].mean(1) / ordinary.mean()).max() < 1.10
