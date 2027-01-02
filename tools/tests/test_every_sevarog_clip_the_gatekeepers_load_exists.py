"""Every Sevarog clip the Gatekeeper loads is a clip the pack has.

The Gatekeeper (`ACataclysmGatekeeperCharacter`) loads its clips by name from `/Game/ParagonSevarog/Characters/Heroes/Sevarog/Animations`. The pack is gitignored, so on a machine
without it every clip loads as null, a missing one and a present one alike, and no Unreal test run in a worktree can tell
them apart. That is how the Death boss came to load `Ultimate_Loop` and `Soul_Siphon_Loop`, which the pack does not have,
until the clip measurement of 2026-12-11 listed the pack's 144 clips. The coordinating session ruled the same day that
the two names be corrected and this check added.

`sevarog_clip_names.txt` beside this file is that listing, committed. This reads every clip name in its source
file -- each `...AnimationName` and `...AnimationNames` definition, and the four hit reactions passed to
`SetHitReactionClipsIn(AnimationFolder, ...)` -- and requires each to be in it.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
CHARACTER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character"
# DEATH'S BOSS LOADS NONE SINCE 2027-01-01: The Cursed Abomination has clips of its own, and those the Gatekeeper lends it until
# they are made are loaded here. The second and third files are read so a name written there is checked too.
SOURCES = [CHARACTER / "CataclysmGatekeeperCharacter.cpp", CHARACTER / "CataclysmGraveGatekeeperCharacter.cpp",
           CHARACTER / "CataclysmAbominationBody.cpp"]
LISTING = pathlib.Path(__file__).resolve().parent / "sevarog_clip_names.txt"
FOLDER = "/Game/ParagonSevarog/Characters/Heroes/Sevarog/Animations"

# `const TCHAR* AClass::NameAnimationName = TEXT("Clip");`, the array form `...AnimationNames [N] = { TEXT("A"), }`, and
# either split across lines.
DEFINITION = re.compile(r"::\w*AnimationNames?\s*(?:\[[^\]]*\])?\s*=\s*(\{[^}]*\}|TEXT\(\"[^\"]*\"\))", re.S)
HIT_REACTIONS = re.compile(r"SetHitReactionClipsIn\(\s*AnimationFolder\s*,([^;]*)\);", re.S)
LITERAL = re.compile(r"TEXT\(\"([^\"]*)\"\)")


def pack_clips() -> dict[str, float]:
    clips: dict[str, float] = {}
    for line in LISTING.read_text(encoding="utf-8").splitlines():
        if line.strip() and not line.startswith("#"):
            name, seconds = line.split()
            clips[name] = float(seconds)
    return clips


def loaded_clip_names() -> dict[str, set[str]]:
    """Each source file's clip names."""
    found: dict[str, set[str]] = {}
    for source in SOURCES:
        text = source.read_text(encoding="utf-8")
        names: set[str] = set()
        for match in DEFINITION.finditer(text):
            names.update(LITERAL.findall(match.group(1)))
        for match in HIT_REACTIONS.finditer(text):
            names.update(LITERAL.findall(match.group(1)))
        found[source.name] = names
    return found


def test_the_listing_is_the_whole_pack():
    clips = pack_clips()
    assert len(clips) == 144, f"the measurement listed 144 clips in {FOLDER}; the file holds {len(clips)}"


def test_the_gatekeepers_load_from_the_listed_folder():
    text = (CHARACTER / "CataclysmGatekeeperCharacter.cpp").read_text(encoding="utf-8")
    assert f'TEXT("{FOLDER}")' in text, f"the listing is of {FOLDER}; the Gatekeeper no longer loads from there"


def test_the_check_finds_the_names_it_is_meant_to_check():
    # A pattern that stopped matching would pass every name it never found, so the scope is stated and held.
    found = loaded_clip_names()
    assert {"Idle", "Ultimate_Swing_120fps", "Death_front", "Hitreact_Front"} <= found["CataclysmGatekeeperCharacter.cpp"]
    assert len(found["CataclysmGatekeeperCharacter.cpp"]) >= 10
    assert not found["CataclysmGraveGatekeeperCharacter.cpp"] and not found["CataclysmAbominationBody.cpp"]


def test_every_clip_the_gatekeepers_load_is_in_the_pack():
    clips = pack_clips()
    missing = sorted(f"{file}: {name}" for file, names in loaded_clip_names().items() for name in names
                     if name not in clips)
    assert missing == [], (
        f"these clip names are not among the 144 clips of {FOLDER}, so they load as null even with the pack: {missing}")
