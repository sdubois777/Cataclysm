"""Every tag a skill can carry has a word for the end of its tooltip, or is named here as one that says nothing.

The owner, 2026-12-27: "We need to add the tags to the bottom of skill tooltips". `FCataclysmTagWords` turns the tags into
words from a table of its own, and leaves out a tag that table lacks. A skill given a new tag would then show a line with
that tag missing and nothing would say so; this says so.
"""
from __future__ import annotations

import csv
import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
WORDS_CPP = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Interface" / "CataclysmTagWords.cpp"
SKILLS_CSV = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"
TAGS_INI = REPO_ROOT / "game" / "Config" / "Tags" / "CataclysmTags.ini"

#: What a tooltip leaves out: the weapon, which the skill's place already says, and what the game reads for itself.
SAYS_NOTHING = ("Item.", "Stat.", "Trigger.", "Cooldown.", "Keyword.No", "Keyword.Regeneration")

#: The families a skill's own tags come from.
SKILL_FAMILIES = ("Element.", "Slot.", "Type.", "Keyword.")


def worded() -> dict[str, str]:
    text = WORDS_CPP.read_text(encoding="utf-8")
    entries = re.findall(r'\{TEXT\("([^"]+)"\), TEXT\("([^"]+)"\)\}', text)
    assert len(entries) > 30, f"read {len(entries)} entries of the table; it is written another way now"
    assert len({tag for tag, _ in entries}) == len(entries), "a tag is in the table twice"
    return dict(entries)


def test_every_tag_a_skill_carries_has_a_word() -> None:
    words = worded()
    missing: dict[str, list[str]] = {}
    with SKILLS_CSV.open(encoding="utf-8-sig", newline="") as handle:
        rows = list(csv.DictReader(handle))
    column = next(name for name in rows[0] if name == "Tags")
    read = 0
    for row in rows:
        for tag in filter(None, (each.strip() for each in row[column].split(","))):
            read += 1
            if tag not in words and not tag.startswith(SAYS_NOTHING):
                missing.setdefault(tag, []).append(next(iter(row.values())))
    assert read > 500, f"only {read} tags were read"
    assert not missing, f"tags with no word in CataclysmTagWords.cpp, and a skill that carries each: {missing}"


def test_every_skill_tag_of_the_game_has_a_word() -> None:
    """The vocabulary itself, so a tag is given its word when it is added and not when a skill first carries it."""
    words = worded()
    vocabulary = re.findall(r'Tag="([^"]+)"', TAGS_INI.read_text(encoding="utf-8"))
    assert len(vocabulary) > 50, f"read {len(vocabulary)} tags"
    parents = {tag for tag in vocabulary for other in vocabulary if other.startswith(tag + ".")}
    missing = [tag for tag in vocabulary if tag.startswith(SKILL_FAMILIES) and tag not in words
               and tag not in parents and not tag.startswith(SAYS_NOTHING)]
    assert not missing, f"tags of the vocabulary with no word in CataclysmTagWords.cpp: {missing}"


def test_no_word_is_for_a_tag_the_game_does_not_have() -> None:
    vocabulary = set(re.findall(r'Tag="([^"]+)"', TAGS_INI.read_text(encoding="utf-8")))
    unknown = [tag for tag in worded() if tag not in vocabulary]
    assert not unknown, f"words for tags that do not exist: {unknown}"
