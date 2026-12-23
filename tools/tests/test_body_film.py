"""The film of the Voidling's own body: how its pictures are joined, and that the body is not worn in play before it is judged."""
from __future__ import annotations

import pathlib
import re
import sys

import pytest
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import body_film  # noqa: E402

CHARACTER = ROOT / "game" / "Source" / "Cataclysm" / "Character"
FILM = (CHARACTER / "CataclysmBodyFilm.cpp").read_text(encoding="utf-8")
VOIDLING = (CHARACTER / "CataclysmVoidlingCharacter.cpp").read_text(encoding="utf-8")


def test_every_part_of_the_film_is_a_take_the_game_films() -> None:
    names = {name for takes, *_ in body_film.FILM for name in takes}
    assert names and all(f'TEXT("{name}")' in FILM for name in names)


def test_the_film_is_no_longer_than_twenty_seconds() -> None:
    """The coordinating session's limit for what the owner is shown, 2026-12-23."""
    assert sum(last - first for _, first, last, _ in body_film.FILM) <= 20.001


def test_a_part_of_the_film_is_no_longer_than_its_take() -> None:
    """A longer part would end early without a word, because the pictures run out."""
    lengths = {name: float(seconds) for name, seconds in re.findall(r'TEXT\("(\w+)"\), ([\d.]+)f', FILM)}
    for takes, _, last, _ in body_film.FILM:
        # A take from 5 m is a copy of the one from the game's 8 m and lasts as long.
        assert all(last <= lengths[name.removesuffix("_near")] for name in takes)


def test_the_general_effects_are_hidden_only_where_their_packs_are_absent(tmp_path: pathlib.Path) -> None:
    assert body_film.hides_effects(tmp_path)
    for pack in body_film.PACKS_OF_THE_EFFECTS:
        (tmp_path / "game" / "Content" / pack).mkdir(parents=True)
    assert not body_film.hides_effects(tmp_path)
    assert "fx.EnableNiagaraSpriteRendering 0" in body_film.WITHOUT_EFFECTS


def test_two_takes_stand_side_by_side_in_one_picture(tmp_path: pathlib.Path, monkeypatch: pytest.MonkeyPatch) -> None:
    for take, colour in (("a", "red"), ("b", "blue")):
        (tmp_path / take).mkdir()
        for k in range(3):
            Image.new("RGB", (192, 108), colour).save(tmp_path / take / f"{k:04d}.png")
    monkeypatch.setattr(body_film, "FILM", ((("a", "b"), 1 / 30, 1.0, ("", "")),))
    made = list(body_film.film_pictures(tmp_path, (128, 72)))
    assert len(made) == 2
    assert made[0].size == (128, 72)
    assert made[0].getpixel((10, 20)) == (255, 0, 0) and made[0].getpixel((118, 20)) == (0, 0, 255)


def test_the_own_body_is_not_worn_in_play_until_the_owner_has_judged_it() -> None:
    assert re.search(r'TEXT\("Cataclysm\.OwnBodies"\), 0,', VOIDLING)


def test_the_bodies_the_game_names_are_the_ones_the_import_makes() -> None:
    script = (ROOT / "tools" / "models" / "voidling_import.py").read_text(encoding="utf-8")
    seeds = re.search(r'"CATACLYSM_MODEL_SEEDS", "([\d ]+)"', script).group(1).split()
    assert re.findall(r"SK_Voidling_(\d)\.", VOIDLING) == seeds
    assert 'HERE = "/Game/Creatures/Voidling"' in script and "/Game/Creatures/Voidling/Clips" in VOIDLING


def test_every_movement_the_game_names_is_one_the_script_makes() -> None:
    np = pytest.importorskip("numpy")
    sys.path.insert(0, str(ROOT / "tools" / "models"))
    import voidling_rig

    own = VOIDLING[VOIDLING.index("ChooseItsOwnBody(int32 Which)\n"):VOIDLING.index("void ACataclysmVoidlingCharacter::StepItsOwnRules")]
    clinging = (CHARACTER / "CataclysmClingingVoidlings.cpp").read_text(encoding="utf-8")
    named = set(re.findall(r'TEXT\("([A-Z]\w+)"\)', own)) | set(re.findall(r'TEXT\("(Cling\w*)"\)', clinging))
    assert named == set(voidling_rig.CLIPS)
    # WHAT THE GAME DIVIDES ITS SPEED BY is what the run was made with, or the hands and feet would slide.
    assert np.isclose(voidling_rig.RUN_SPEED * voidling_rig.SIZE_IN_GAME, 650.0)


def test_each_rake_strikes_when_the_blow_falls() -> None:
    pytest.importorskip("numpy")
    sys.path.insert(0, str(ROOT / "tools" / "models"))
    import voidling_rig

    imp = (CHARACTER / "CataclysmImpCharacter.h").read_text(encoding="utf-8")
    a, d, e = (float(re.search(rf"Rend{k}StrikeSeconds = ([\d.]+)f", imp).group(1)) for k in "ADE")
    middle = (a + d + e) / 3
    assert [strike for strike, _ in voidling_rig.RAKES] == pytest.approx([a, middle, middle, d, e], abs=0.001)
