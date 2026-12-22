"""`tools/effect_shots.py`: the list it plays, where it may write, and what it reads from pictures. No game is started."""
from __future__ import annotations

import pathlib
import re
import sys

from PIL import Image, ImageDraw

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import effect_shots  # noqa: E402

COMMAND = ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmEffectShots.cpp"


def test_the_pack_has_33_effects_and_each_is_played_twice():
    lines = effect_shots.pack_lines()
    assert len({line.split()[1] for line in lines}) == 33
    assert len({line.split()[0] for line in lines}) == len(lines) == 66
    assert all(len(line.split()) == 4 for line in lines), "the game reads at least four words of a line"


def test_pictures_may_not_go_into_the_repository(tmp_path):
    inside = ROOT / "game" / "Saved" / "a_folder_no_test_may_make"
    assert effect_shots.run(ROOT, inside, ["one /Game/A.A 1 -"], cost=False) == 2
    assert not inside.exists()
    assert effect_shots.outside_the_repository(tmp_path)


def test_a_folder_with_something_in_it_is_refused(tmp_path):
    (tmp_path / "old.png").write_bytes(b"")
    assert effect_shots.run(ROOT, tmp_path, ["one /Game/A.A 1 -"], cost=False) == 2


def test_the_script_and_the_game_take_pictures_at_the_same_moments():
    text = COMMAND.read_text(encoding="utf-8")
    listed = re.search(r"Moments\[\] = \{([^}]*)\}", text)
    assert listed and tuple(float(one.strip(" f")) for one in listed[1].split(",")) == effect_shots.MOMENTS


def test_a_size_is_read_from_what_differs_and_a_few_pixels_are_not_an_effect(tmp_path):
    size = (effect_shots.WIDTH, effect_shots.HEIGHT)
    nothing = Image.new("RGB", size, (90, 90, 90))
    nothing.save(tmp_path / "nothing.png")
    drawn = nothing.copy()
    ImageDraw.Draw(drawn).rectangle((1000, 300, 1239, 419), fill=(250, 90, 90))
    drawn.putpixel((5, 5), (255, 255, 255))
    assert effect_shots.seen(drawn, nothing) == (1000, 300, 1240, 420)
    assert effect_shots.seen(nothing, nothing) is None

    for n in range(len(effect_shots.MOMENTS)):
        (drawn if n == 2 else nothing).save(tmp_path / f"one_{n + 1}.png")
    (tmp_path / "list.txt").write_text("one /Game/A.A 1 -\ntwo /Game/B.B 1 -\n", encoding="utf-8")
    (tmp_path / "pictures.log").write_text("x: EFFECT SHOT one: ended after 0.45 s\n", encoding="utf-8")
    assert effect_shots.read(tmp_path) == 1, "the second has no pictures"
    table = (tmp_path / "table.md").read_text(encoding="utf-8")
    # 240 of 1920 pixels, and the camera sees 1,600 cm across at 800 cm.
    assert "| one | 200 | 0.3 | ended after 0.45 s |" in table
    assert "| two | 0 | never | nothing |" in table
