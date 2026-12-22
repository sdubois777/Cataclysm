"""docs/Audio_Design_Plan.md section 7 lists the sounds the game has: every one, with the files it plays.

The project owner judges the sounds from that table, and the game reads its own, in CataclysmSoundCues.cpp. A sound
changed in one and not the other would have the owner judging a file the game does not play.
"""
from __future__ import annotations

import pathlib
import re

import package_game

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
ROW = re.compile(r"^\| `(\w+)` \| \w+ \| [^|]+ \| (\w+): `(\w+)` ([\w, ]+?) \|", re.MULTILINE)


def test_the_plans_table_and_the_games_name_the_same_sounds_and_files():
    plan = (REPO_ROOT / "docs" / "Audio_Design_Plan.md").read_text(encoding="utf-8")
    listed = {name: [(pack, start + ending) for ending in endings.split(", ")]
              for name, pack, start, endings in ROW.findall(plan)}
    played = {name: [(path.split("/")[2], path.rsplit("/", 1)[1]) for path in paths]
              for name, paths in package_game.sound_files(REPO_ROOT / "game").items()}
    assert played, "no row of the game's table was read"
    assert listed == played
