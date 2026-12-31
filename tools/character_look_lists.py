"""The lists of a character's look, read out of the C++ that holds them.

`game/Source/Cataclysm/Character/CataclysmCharacterLook.cpp` is the one place the names stand: a save holds them, the new-character
screen shows them, and the files of `/Game/PlayerBodies` are named by them. A script that makes those files asks here for the names
and never writes its own list.

    from character_look_lists import look_lists
    look_lists()["AllHairstyles"]   # [("None", "Bald", None), ("S_CurlyFade", "Curly fade", None), ...]
    look_lists()["AllHairColours"]  # [("Black", "Black", (15, 13, 12)), ...]
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
LOOK_CPP = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character" / "CataclysmCharacterLook.cpp"

#: The C++ arrays, by the names they have in that file.
LISTS = ("MensFaces", "WomensFaces", "AllHairstyles", "AllBeards", "AllHairColours", "AllSkinTones", "AllEyeColours")

_ARRAY = re.compile(r"const FCataclysmLookChoice (\w+)\[\] = \{(.*?)\n\t\t\};", re.S)
_ENTRY = re.compile(r'\{TEXT\("([^"]+)"\), TEXT\("([^"]+)"\)(?:, FColor\((\d+), (\d+), (\d+)\))?\}')


def look_lists(text: str | None = None) -> dict[str, list[tuple[str, str, tuple[int, int, int] | None]]]:
    """Every list as (name, shown words, swatch or None), in the order the screen shows it."""
    text = LOOK_CPP.read_text(encoding="utf-8") if text is None else text
    found = {}
    for name, body in _ARRAY.findall(text):
        found[name] = [(entry[0], entry[1], tuple(int(part) for part in entry[2:]) if entry[2] else None)
                       for entry in _ENTRY.findall(body)]
    return found


def names(which: str) -> list[str]:
    """The names of one list, `None` included where it has it."""
    return [entry[0] for entry in look_lists()[which]]
