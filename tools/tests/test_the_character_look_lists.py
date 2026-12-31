"""The lists of a character's look are the agreed ones, and Epic's own hairstyles by Epic's own names.

WHY THIS EXISTS. The owner, 2026-12-30: "Let's just do the sliders, give them a bunch of different hairstyles to pick from, skin tones,
eye color, hair color." The names of those lists stand once, in `CataclysmCharacterLook.cpp`; a save holds them and the files of
`/Game/PlayerBodies` are named by them, so a name changed there orphans both. `tools/character_look_lists.py` reads them for the
scripts that make those files, and this test holds its reading and the lists themselves.

WHAT IS NOT CHECKED: that a file exists for any name (git ignores `/Game/PlayerBodies`), and what anything looks like.
"""

from __future__ import annotations

import pathlib
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import character_look_lists  # noqa: E402
import unreal_build  # noqa: E402

BEARDS = ["None", "Stubble", "ShortFull", "LongFull", "Goatee", "MustacheAndGoatee", "MuttonChops", "LongMustache"]
HAIR_COLOURS = ["Black", "SoftBlack", "DarkBrown", "Brown", "LightBrown", "DarkBlond", "Blond", "Platinum", "Auburn", "Red", "GreyMixed",
                "White"]
SKIN_TONES = ["Tone{}".format(number) for number in range(1, 9)]
EYE_COLOURS = ["DarkBrown", "Brown", "Hazel", "Amber", "Green", "Grey", "Blue", "PaleBlue"]

#: Where Epic's tool keeps its hairstyles, one `WI_Hair_<name>` each.
EPICS_HAIR = (unreal_build.ENGINE_ROOT / "Engine" / "Plugins" / "MetaHuman" / "MetaHumanCharacter" / "Content" / "Optional" / "Grooms"
              / "Bindings" / "Hair")


def test_every_list_is_read_and_none_is_empty():
    lists = character_look_lists.look_lists()
    assert sorted(lists) == sorted(character_look_lists.LISTS)
    assert all(lists[name] for name in lists)


def test_the_reader_reads_every_entry_the_file_has():
    # A LINE THE PATTERN DOES NOT MATCH WOULD BE LEFT OUT WITHOUT A WORD: every `{TEXT(` of the file is one entry read.
    text = character_look_lists.LOOK_CPP.read_text(encoding="utf-8")
    read = sum(len(entries) for entries in character_look_lists.look_lists(text).values())
    assert read == text.count("{TEXT(")


def test_the_faces_are_sixteen_men_and_thirteen_women_shown_as_numbers():
    lists = character_look_lists.look_lists()
    # THE THREE OF EACH SEX THAT STOOD FIRST KEEP THEIR NAMES AND PLACES (a save holds a name); every face is shown as its number.
    assert [entry[:2] for entry in lists["MensFaces"]][:3] == [("ManA", "1"), ("ManB", "2"), ("ManC", "3")]
    assert [entry[:2] for entry in lists["WomensFaces"]][:3] == [("WomanA", "1"), ("WomanB", "2"), ("WomanC", "3")]
    for sex, count in (("Man", 16), ("Woman", 13)):
        entries = lists["WomensFaces" if sex == "Woman" else "MensFaces"]
        assert [shown for _, shown, *_ in entries] == [str(number) for number in range(1, count + 1)]
        assert sorted(name for name, *_ in entries) == [f"{sex}{letter}" for letter in "ABCDEFGHIJKLMNOP"[:count]]


def test_the_beards_and_the_colours_are_the_agreed_names_in_the_agreed_order():
    assert character_look_lists.names("AllBeards") == BEARDS
    assert character_look_lists.names("AllHairColours") == HAIR_COLOURS
    assert character_look_lists.names("AllSkinTones") == SKIN_TONES
    assert character_look_lists.names("AllEyeColours") == EYE_COLOURS


def test_a_colour_has_a_swatch_and_nothing_else_has():
    lists = character_look_lists.look_lists()
    for name in ("AllHairColours", "AllSkinTones", "AllEyeColours"):
        swatches = [entry[2] for entry in lists[name]]
        assert all(swatch is not None for swatch in swatches), name
        assert len(set(swatches)) == len(swatches), name
    for name in ("MensFaces", "WomensFaces", "AllHairstyles", "AllBeards"):
        assert all(entry[2] is None for entry in lists[name]), name


def test_no_name_and_no_shown_words_stand_twice_in_a_list():
    for name, entries in character_look_lists.look_lists().items():
        assert len({entry[0] for entry in entries}) == len(entries), name
        assert len({entry[1] for entry in entries}) == len(entries), name


#: Epic's hairstyles that are paint in the scalp alone, without cards: they are not in the list (2026-12-31).
ONLY_PAINT = ["S_360Waves", "S_BaldingStubble", "S_BuzzCut", "S_CoilBuzzCut"]


def test_the_bald_head_is_first_and_there_are_34_hairstyles_after_it():
    hair = character_look_lists.names("AllHairstyles")
    assert hair[0] == "None"
    assert len(hair) == 35
    assert not set(ONLY_PAINT) & set(hair)
    assert all(name[:2] in ("S_", "M_", "L_") for name in hair[1:])


def test_the_hairstyles_are_epics_own_by_its_own_names():
    if not EPICS_HAIR.is_dir():
        pytest.skip("Epic's hairstyles are not on this machine: no folder {}".format(EPICS_HAIR))
    epics = sorted(path.stem[len("WI_Hair_"):] for path in EPICS_HAIR.glob("WI_Hair_*.uasset"))
    assert sorted(character_look_lists.names("AllHairstyles")[1:] + ONLY_PAINT) == epics
