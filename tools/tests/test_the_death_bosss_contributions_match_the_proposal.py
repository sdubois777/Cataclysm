"""The Death boss's contributions: its four ability levels and its Horde, against the proposal.

WHY THIS EXISTS. `docs/Proposal_Death_Cataclysm_Boss.md`, "What contributions raise": "every five contributions give an
ability level, to four", a table of what each level changes (Soul Siphon lasts 5 seconds; at most five Souls; a Risen
every 6 seconds; the Harvest every 18 seconds), and for Horde "one more headstone active when the fight begins ... and
one more Risen in the cap" for every four. The coordinating session ruled on 2026-12-11 that the level is worked out for
every arena boss and read by the Death boss alone (C1), and (ruling A) that the extra headstones are held to the
outer headstones the schedule leaves, 6, worked out in code, so the map never promises one the fight does not draw.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests never run on a pull
request. Reading the source as text does, and it compares the figures with the proposal's own words.

WHAT IS NOT: that the boss reads them in a fight. The automation tests `Cataclysm.BossFloor.TheDeathBossAtAbilityLevel...`,
`Cataclysm.BossFloor.EveryFourHordeContributions...` and `Cataclysm.ArenaContributions.EveryFiveContributions...` check
that.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
RULE_H = SOURCE / "Dungeon" / "CataclysmGraveyardHeadstones.h"
RULE_CPP = SOURCE / "Dungeon" / "CataclysmGraveyardHeadstones.cpp"
STRENGTH_H = SOURCE / "Dungeon" / "CataclysmArenaBossStrength.h"
PROPOSAL = REPO_ROOT / "docs" / "Proposal_Death_Cataclysm_Boss.md"


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def constant(path: pathlib.Path, name: str) -> float:
    """The value of `static constexpr <type> <name> = <value>;` in `path`, read once."""
    found = re.findall(rf"static constexpr \w+ {name} = ([0-9.]+)f?;", code(path))
    assert len(found) == 1, f"{path.name} declares {name} {len(found)} times"
    return float(found[0])


def section() -> str:
    """The proposal's "What contributions raise" section, to the next heading."""
    text = PROPOSAL.read_text(encoding="utf-8")
    start = text.index("## What contributions raise")
    end = text.index("\n## ", start + 1)
    return text[start:end]


def level_table() -> dict[int, str]:
    """The section's table, level to what changes."""
    return {
        int(m.group(1)): m.group(2).strip()
        for m in re.finditer(r"^\| (\d) \| (.+?) \|$", section(), re.MULTILINE)
    }


def test_the_proposal_still_gives_five_contributions_a_level_to_four():
    assert "every five contributions give an ability level, to four" in section()
    assert constant(STRENGTH_H, "ContributionsPerAbilityLevel") == 5
    assert constant(STRENGTH_H, "MostAbilityLevel") == 4
    assert sorted(level_table()) == [1, 2, 3, 4]


def test_each_level_s_figure_is_the_proposal_s():
    table = level_table()
    assert table[1] == "Soul Siphon lasts 5 seconds"
    assert constant(RULE_H, "SiphonChannelSecondsAtLevelOne") == 5
    assert constant(RULE_H, "SiphonChannelSeconds") == 4
    assert table[2] == "It holds at most five Souls: 75% less with five"
    assert constant(RULE_H, "MostSoulsAtLevelTwo") == 5
    assert (
        round(
            1.0
            - constant(RULE_H, "LessDamageTakenPerSoul") * constant(RULE_H, "MostSoulsAtLevelTwo"),
            6,
        )
        == 0.25
    )
    assert table[3] == "An active headstone raises a Risen every 6 seconds"
    assert constant(RULE_H, "RaiseEverySecondsAtLevelThree") == 6
    assert table[4] == "The Harvest comes every 18 seconds"
    assert constant(RULE_H, "IntervalSecondsAtLevelFour") == 18


def test_each_figure_is_picked_from_its_own_level_and_the_levels_add_up():
    """Each picker gives its level's figure at its level and above, so level 4 has all four."""
    rules = code(RULE_CPP)
    for picker, level, at_level, otherwise in (
        ("SiphonChannelSecondsAt", 1, "SiphonChannelSecondsAtLevelOne", "SiphonChannelSeconds"),
        ("MostSoulsAt", 2, "MostSoulsAtLevelTwo", "MostSouls"),
        ("RaiseEverySecondsAt", 3, "RaiseEverySecondsAtLevelThree", "RaiseEverySeconds"),
        ("IntervalSecondsAt", 4, "IntervalSecondsAtLevelFour", "IntervalSeconds"),
    ):
        pattern = rf"::{picker}\(int32 Level\)\s*\{{\s*return Level >= {level} \? {at_level} : {otherwise};\s*\}}"
        assert re.search(pattern, rules), f"{picker} no longer picks {at_level} from level {level}"


def test_the_horde_sentence_is_the_one_the_headstones_follow():
    words = " ".join(section().split())
    assert (
        'Horde dungeons give "one more of what it calls" for every four: here, one more headstone active when the '
        "fight begins, drawn as the others are, and one more Risen in the cap."
    ) in words
    assert constant(STRENGTH_H, "HordePerCreature") == 4
    rules = code(RULE_CPP)
    assert re.search(r"return FMath::Clamp\(Extra, 0, MostExtraAtTheStart\(\)\);", rules), (
        "the extra starting headstones are no longer held to the outer headstones the schedule leaves"
    )
    assert "Count - MostActive" not in rules, "the cap counts the four inner headstones again"
    assert re.search(r"return MostStanding \+ FMath::Max\(0, Extra\);", rules), (
        "the Risen cap no longer rises by one a step"
    )
