"""The game shows an enumeration's name as the packaged game has it. `UEnum::GetDisplayNameText...` gives the DisplayName only in an editor and
the bare name of the entry in a package, which said "Ring1" for "Ring 1" until 2026-12-24. No Unreal test sees that: they run in an editor."""
from __future__ import annotations

import pathlib
import re

SOURCE = pathlib.Path(__file__).resolve().parents[2] / "game" / "Source"
ASKS = re.compile(r"GetDisplayName(?:TextBy(?:Value|Index)|ValueAsText|StringBy(?:Value|Index))\b")
OF_AN_ENUM = re.compile(r"StaticEnum<(\w+)>")
ENTRY = re.compile(r"^\s*(\w+)[^,\n]*?UMETA\([^)\n]*DisplayName\s*=\s*\"([^\"]*)\"", re.MULTILINE)


def played(suffix: str) -> dict[pathlib.Path, str]:
    return {path: path.read_text(encoding="utf-8") for path in SOURCE.rglob(f"*{suffix}")
            if "Tests" not in path.parts and "CataclysmEditor" not in path.parts}


def shown_otherwise(headers: list[str]) -> dict[str, list[str]]:
    """The entries of each enumeration whose DisplayName is not their name."""
    found: dict[str, list[str]] = {}
    for text in headers:
        for match in re.finditer(r"enum class (\w+)[^{;]*\{(.*?)\n\s*\};", text, re.DOTALL):
            found[match[1]] = [f"{name}: {shown}" for name, shown in ENTRY.findall(match[2]) if name != shown]
    return found


def test_the_entries_of_an_enumeration_are_read() -> None:
    assert shown_otherwise(['enum class EOne : uint8\n{\n\tRing1\tUMETA(DisplayName = "Ring 1"),\n\tHead = 2 UMETA(DisplayName = "Head"),\n};']) == {
        "EOne": ["Ring1: Ring 1"]}


def test_no_shown_name_is_one_that_only_an_editor_has() -> None:
    otherwise = shown_otherwise([*played(".h").values(), *played(".cpp").values()])
    assert otherwise["ECataclysmGearSlot"], "the slots of the rings are written Ring1 and shown as Ring 1"
    asking = 0
    for path, text in played(".cpp").items():
        code = re.sub(r"//[^\n]*", "", text)
        if ASKS.search(code):
            asking += 1
            # EVERY ENUMERATION OF THE FILE, because the one that is asked may stand in a variable above.
            wrong = {name: otherwise[name] for name in OF_AN_ENUM.findall(code) if otherwise.get(name)}
            assert not wrong, f"{path.name} shows a name that the packaged game does not have: {wrong}"
    assert asking >= 4, "the search finds the places that ask"
