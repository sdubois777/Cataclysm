"""The Psyker's C++ constants must agree with its design.

`game/Source/Cataclysm/Character/CataclysmPsykerCharacter.h` hard-codes the figures
of the Psyker's fight on the ground (issue #3037, slice S4, pull request P1), and
`docs/Proposal_Psyker_Boss_Fight.md`, ruled by the project owner on 2026-12-04,
states them. Two copies of one number drift.

WHAT IS CHECKED AGAINST WHAT:

- every figure below against the proposal, which states them all;
- the figures the design document's subsection "The Psyker, the Demonic Cataclysm's
  boss" (`docs/Cataclysm_GDD_v2.md`, from pull request #3157) states as well --
  its phases' thresholds, Mind Lash's cone, Psychic Echo's 3 s and the anchors'
  count and 75% -- against that subsection too, so the two documents cannot part
  either;
- its body and the strikes its clips are lined up by against the measurement in
  `game/docs/enemy-source-assets.md`, "The Psyker".

WHICH IS AUTHORITATIVE. The design documents. When this file fails, the usual fix is
to change the C++.

WHY THE DOCUMENT AND NOT THE SIMULATION. The Psyker has no model in
`sim/cataclysm_sim/` (ruled E4, 2026-12-04): its chance of killing the player comes
from the arena formula's risk constant, not from a per-creature model, so the
document is the only other copy. The Gatekeeper's figures are pinned to its model
in `test_gatekeeper_matches_the_model.py`; these are pinned to the document.

ONLY WHAT THE DOCUMENT STATES IS PINNED. The figures the C++ labels as judgements
(Hurled Ruin's range, speed and cooldown, the anchors' health and ring, Psychic
Echo's 1 m half-width) are not in the document and are not checked here; their
reasons are in `docs/DECISIONS.md`.

ITS BODY AND ITS STRIKES ARE PINNED TO THE MEASUREMENT, not to the proposal: the
editor run of 2026-12-04 (`tools/measure_psyker_clips.py`) is recorded in
`game/docs/enemy-source-assets.md`, "The Psyker", and the C++ copies its figures.
"""

from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
PSYKER_HEADER = (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character"
                 / "CataclysmPsykerCharacter.h")
PSYKER_SOURCE = PSYKER_HEADER.with_suffix(".cpp")
PROPOSAL = REPO_ROOT / "docs" / "Proposal_Psyker_Boss_Fight.md"
DESIGN = REPO_ROOT / "docs" / "Cataclysm_GDD_v2.md"
ASSET_NOTES = REPO_ROOT / "game" / "docs" / "enemy-source-assets.md"

CM_PER_METRE = 100.0


def read(path: pathlib.Path) -> str:
    if not path.is_file():
        pytest.fail(f"{path.relative_to(REPO_ROOT)} does not exist")
    return path.read_text(encoding="utf-8", errors="replace")


def without_comments(text: str) -> str:
    """C++ with every comment removed, so prose quoting a figure is never read as code."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", "", text)


def constant(name: str) -> float:
    """A `static constexpr` of the Psyker's header, evaluated when it is plain arithmetic on literals."""
    code = without_comments(read(PSYKER_HEADER))
    match = re.search(rf"static\s+constexpr\s+(?:float|int32)\s+{name}\s*=\s*([^;]+);", code)
    assert match is not None, f"CataclysmPsykerCharacter.h no longer declares {name}."
    expression = re.sub(r"(\d)f\b", r"\1", match.group(1).strip())
    assert re.fullmatch(r"[\d.\s+\-*/()]+", expression), (
        f"{name} is `{match.group(1).strip()}`, which is not plain arithmetic on numbers, so this check cannot "
        f"read it.")
    return float(eval(expression))  # noqa: S307 -- digits and operators only, checked above


def clip_name(name: str) -> str:
    match = re.search(rf"ACataclysmPsykerCharacter::{name}\s*=\s*TEXT\(\"([^\"]+)\"\)",
                      without_comments(read(PSYKER_SOURCE)))
    assert match is not None, f"CataclysmPsykerCharacter.cpp no longer defines {name}."
    return match.group(1)


def attack_row(attack: str) -> str:
    """The proposal's row for `attack` in its attack table."""
    for line in read(PROPOSAL).splitlines():
        if re.match(rf"\|\s*\d+\s*\|\s*\*\*{re.escape(attack)}\*\*", line):
            return line
    pytest.fail(f"docs/Proposal_Psyker_Boss_Fight.md has no attack row for {attack}.")


def phase_row(number: int) -> str:
    for line in read(PROPOSAL).splitlines():
        if re.match(rf"\|\s*{number},\s*\w+\s*\|", line):
            return line
    pytest.fail(f"docs/Proposal_Psyker_Boss_Fight.md has no row for phase {number}.")


def figure(text: str, pattern: str) -> float:
    match = re.search(pattern, text)
    assert match is not None, f"the design no longer says `{pattern}` in: {text[:160]}"
    return float(match.group(1))


# --------------------------------------------------------------------------
# The phases
# --------------------------------------------------------------------------

def test_its_phases_begin_where_the_design_says():
    """"1, Grounded | 100% to 65%" and "2, Ascended | 65% to 30%"."""
    second = figure(phase_row(1), r"100% to (\d+)%") / 100.0
    third = figure(phase_row(2), r"\d+% to (\d+)%") / 100.0
    assert constant("PsykerSecondPhaseHealthFraction") == pytest.approx(second)
    assert constant("PsykerThirdPhaseHealthFraction") == pytest.approx(third)


# --------------------------------------------------------------------------
# Its attacks on the ground
# --------------------------------------------------------------------------

def test_mind_lash_is_the_designed_cone():
    row = attack_row("Mind Lash")
    assert constant("MindLashAngleDegrees") == figure(row, r"a (\d+)° cone")
    assert constant("MindLashRadiusCm") == figure(row, r"cone, (\d+(?:\.\d+)?) m out") * CM_PER_METRE


def test_mind_lash_is_warned_for_what_the_rule_gives_at_its_reach():
    """"The cone marker, 1.26 s (the rule at 3 m)", the rule being 0.4 s plus the radius in metres over 3.5."""
    stated = figure(attack_row("Mind Lash"), r"cone marker, (\d+\.\d+) s")
    assert constant("MindLashWindUpSeconds") == pytest.approx(stated, abs=0.005)
    assert constant("MindLashWindUpSeconds") == pytest.approx(
        0.4 + constant("MindLashRadiusCm") / CM_PER_METRE / 3.5)


def test_hurled_ruin_bursts_as_wide_as_the_design_says():
    stated = figure(attack_row("Hurled Ruin"), r"bursts (\d+(?:\.\d+)?) m where it stops")
    assert constant("HurledRuinRadiusCm") == stated * CM_PER_METRE


def test_psychic_echo_reads_glows_and_burns_for_the_designed_times():
    row = attack_row("Psychic Echo")
    assert constant("PsychicEchoPathSeconds") == figure(row, r"in the last (\d+(?:\.\d+)?) s")
    assert constant("PsychicEchoGlowSeconds") == figure(row, r"glows for (\d+(?:\.\d+)?) s")
    assert constant("PsychicEchoGroundSeconds") == figure(row, r"on the path for (\d+(?:\.\d+)?) s")


def test_there_are_three_soul_anchors_and_they_take_at_most_three_quarters():
    row = attack_row("Soul Anchors")
    assert "three anchors stand" in row, "the design no longer raises three anchors"
    assert constant("SoulAnchorCount") == 3
    assert constant("SoulAnchorsMostLessFraction") == figure(row, r"(\d+)% less with every anchor standing") / 100.0


# --------------------------------------------------------------------------
# The design document's subsection states the same figures
# --------------------------------------------------------------------------

def design_section() -> str:
    """`docs/Cataclysm_GDD_v2.md`'s subsection on the Psyker, up to the next heading of its level or above."""
    text = read(DESIGN)
    match = re.search(r"^### \*\*The Psyker, the Demonic Cataclysm's boss.*?(?=^#{1,3} |\Z)", text,
                      flags=re.MULTILINE | re.DOTALL)
    if match is None:
        pytest.fail("docs/Cataclysm_GDD_v2.md has no subsection \"The Psyker, the Demonic Cataclysm's boss\".")
    return match.group(0)


@pytest.mark.parametrize("name,pattern,scale", [
    ("PsykerSecondPhaseHealthFraction", r"\|\s*1, Grounded\s*\|\s*100% to (\d+)%", 0.01),
    ("PsykerThirdPhaseHealthFraction", r"\|\s*2, Ascended\s*\|\s*\d+% to (\d+)%", 0.01),
    ("MindLashAngleDegrees", r"Mind Lash: a (\d+)° cone", 1.0),
    ("MindLashRadiusCm", r"Mind Lash: a \d+° cone, (\d+(?:\.\d+)?) m out", CM_PER_METRE),
    ("PsychicEchoPathSeconds", r"walked in the last (\d+(?:\.\d+)?) seconds erupts", 1.0),
    ("SoulAnchorsMostLessFraction", r"The anchors are one multiplier of (\d+)% times the share", 0.01),
])
def test_the_design_documents_subsection_states_the_same_figure(name, pattern, scale):
    """The figures the design document's Psyker subsection states as well as the proposal."""
    assert constant(name) == pytest.approx(figure(design_section(), pattern) * scale)


def test_the_design_documents_subsection_raises_three_anchors():
    assert "Three Soul Anchors stand" in design_section(), "the design document no longer raises three anchors"
    assert constant("SoulAnchorCount") == 3


# --------------------------------------------------------------------------
# Its clips, chosen from the measured strike times
# --------------------------------------------------------------------------

@pytest.mark.parametrize("attack,cpp_name", [
    ("Mind Lash", "MindLashClipName"),
    ("Hurled Ruin", "HurledRuinClipName"),
    ("Psychic Echo", "PsychicEchoClipName"),
])
def test_each_attack_plays_the_clip_the_design_names(attack, cpp_name):
    """The last column of each row names its clip, as "Attack6, 1.625 s"."""
    designed = re.search(r"\|\s*(Attack\d+)[^|]*\|\s*$", attack_row(attack))
    assert designed is not None, f"the {attack} row no longer names its clip in its last column"
    assert clip_name(cpp_name) == f"Anim_PsykerEpic_{designed.group(1)}"


def psyker_section() -> str:
    """The asset notes' section on the Psyker, up to the next heading of its level or above."""
    text = read(ASSET_NOTES)
    match = re.search(r"^### The Psyker\b.*?(?=^#{1,3} |\Z)", text, flags=re.MULTILINE | re.DOTALL)
    if match is None:
        pytest.fail("game/docs/enemy-source-assets.md has no section \"### The Psyker\".")
    return match.group(0)


def measured_clip(clip: str) -> tuple[float, float]:
    """The length and strike, in seconds, the measurement table gives `clip`."""
    for line in psyker_section().splitlines():
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if cells and cells[0] == f"`{clip}`":
            return float(cells[1]), float(cells[2])
    pytest.fail(f"the Psyker's measurement table has no row for {clip}.")


@pytest.mark.parametrize("clip_constant,strike,length", [
    ("MindLashClipName", "MindLashStrikeSeconds", "MindLashClipSeconds"),
    ("HurledRuinClipName", "HurledRuinStrikeSeconds", "HurledRuinClipSeconds"),
])
def test_each_lined_up_strike_is_the_one_measured_on_its_clip(clip_constant, strike, length):
    """The strike a clip is lined up by is the measured one, read from the row of the clip it plays."""
    clip = clip_name(clip_constant).removeprefix("Anim_PsykerEpic_")
    measured_length, measured_strike = measured_clip(clip)
    assert constant(strike) == pytest.approx(measured_strike, abs=0.0005)
    assert constant(length) == pytest.approx(measured_length, abs=0.0005)


def test_its_capsule_is_as_tall_as_the_measured_mesh():
    """"Its capsule is a half height of 142.8 cm and a radius of 70 cm"."""
    section = psyker_section()
    assert constant("PsykerCapsuleHalfHeight") == figure(section, r"capsule is a half height of (\d+(?:\.\d+)?) cm")
    assert constant("PsykerCapsuleRadius") == figure(section, r"and a\s+radius of (\d+(?:\.\d+)?) cm")
    assert constant("PsykerCapsuleHalfHeight") == pytest.approx(
        figure(section, r"\*\*(\d+(?:\.\d+)?) cm tall\*\*") / 2.0, abs=0.05)


def test_the_constant_reader_really_reads_the_code_and_not_a_comment():
    """The negative control: a figure quoted only in a comment is not found."""
    assert without_comments("// static constexpr float X = 1.0f;\nint Y;") == "\nint Y;"
    assert without_comments("/* static constexpr float X = 1.0f; */int Y;") == "int Y;"
