"""The Psyker's C++ constants must agree with its design.

`game/Source/Cataclysm/Character/CataclysmPsykerCharacter.h` hard-codes the figures
of the Psyker's fight on the ground (issue #3037, slice S4, pull request P1), in
the air (pull request P2) and in its finale, Mirror Split and Psychic Collapse
(pull request P3), and
`docs/Proposal_Psyker_Boss_Fight.md`, ruled by the project owner on 2026-12-04,
states them. Two copies of one number drift.

WHAT IS CHECKED AGAINST WHAT:

- every figure below against the proposal, which states them all;
- the figures the design document's subsection "The Psyker, the Demonic Cataclysm's
  boss" (`docs/Cataclysm_GDD_v2.md`, from pull request #3157) states as well --
  its phases' thresholds, Mind Lash's cone, Psychic Echo's 3 s, the anchors'
  count and 75%, the 31% floor, the conduits' 50%, Dive's line, Mind Rain's
  circles, The Fall's 50% for 6 seconds, Mirror Split's 20% and 20 seconds,
  Psychic Collapse's table by bodies killed, the pillars' 30% and the three
  sources of steady damage of 2026-12-05 -- against that subsection too, so
  the two documents cannot part either;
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
(Hurled Ruin's range, speed and cooldown, the anchors' ring; the conduits' ring,
the hover height, Dive's
length, speed, damage and cooldown, Mind Rain's spacing, damage and cooldown, and
The Fall's ring; the landing ring's size) are not in the document and are not
checked here; their reasons are in `docs/DECISIONS.md`.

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
    assert constant("HurledRuinRadiusCm") == pytest.approx(stated * CM_PER_METRE)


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
    ("PsykerAirHealthFloorFraction", r"its health stops at (\d+)% until the conduits break", 0.01),
    ("PsychicConduitsLessFraction", r"the conduits are one of (\d+)% while any stands", 0.01),
    ("DiveHalfWidthCm", r"Dive: a flight along a line (\d+(?:\.\d+)?) m wide", CM_PER_METRE / 2.0),
    ("MindRainRadiusCm", r"Mind Rain: three circles of (\d+(?:\.\d+)?) m", CM_PER_METRE),
    ("TheFallSeconds", r"taking \d+% more damage for (\d+) seconds", 1.0),
    ("MirrorSplitHealthFraction", r"At (\d+)% the Psyker becomes three bodies", 0.01),
    ("MirrorSplitHoldSeconds", r"After (\d+) seconds the bodies still standing join", 1.0),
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
    ("Psychic Collapse", "PsychicCollapseClipName"),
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
    ("PsychicCollapseClipName", "PsychicCollapseStrikeSeconds", "PsychicCollapseClipSeconds"),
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


# --------------------------------------------------------------------------
# Its air phase, pull request P2
# --------------------------------------------------------------------------

def test_the_conduits_take_half_while_any_stands_and_there_are_three():
    """"Three Psychic Conduits rise around the room. While any conduit stands, it takes 50% less damage"."""
    row = attack_row("Ascension")
    assert "Three Psychic Conduits rise" in row, "the design no longer raises three conduits"
    assert constant("PsychicConduitCount") == 3
    assert constant("PsychicConduitsLessFraction") == figure(row, r"it takes (\d+)% less damage") / 100.0


def test_its_health_stops_at_the_designed_floor_in_the_air():
    """"While it is in the air its health cannot fall below 31%"."""
    stated = figure(read(PROPOSAL), r"its health cannot fall below (\d+)%") / 100.0
    assert constant("PsykerAirHealthFloorFraction") == pytest.approx(stated)


def test_dive_is_the_designed_line_and_wind_up():
    """"The line marker, 9.6 m wide (radius 4.8 m; ...); proposed 1.5 s"."""
    row = attack_row("Dive")
    assert constant("DiveHalfWidthCm") == figure(row, r"\d+ m wide \(radius (\d+(?:\.\d+)?) m") * CM_PER_METRE
    assert constant("DiveHalfWidthCm") * 2 == figure(row, r"line marker, (\d+(?:\.\d+)?) m wide") * CM_PER_METRE
    assert constant("DiveWindUpSeconds") == figure(row, r"proposed (\d+(?:\.\d+)?) s")


def test_mind_rain_is_the_designed_circles_and_wind_up():
    """"Marks three circles of 4.4 m, one every 0.7 s, each where the player stands", "proposed 1.4 s"."""
    row = attack_row("Mind Rain")
    assert "three circles" in row, "the design no longer marks three circles"
    assert constant("MindRainCircleCount") == 3
    assert constant("MindRainRadiusCm") == pytest.approx(figure(row, r"circles of (\d+(?:\.\d+)?) m") * CM_PER_METRE)
    assert constant("MindRainWindUpSeconds") == figure(row, r"proposed (\d+(?:\.\d+)?) s")


def test_the_areas_on_the_player_follow_the_walk_out_rule():
    """"radius = 5.92 m/s x (warning - 0.3 s)", the proposal's section "The owner's sixth play, 2026-12-05" (4 m/s from
    the third play until then), each radius rounded down to the 10 cm, as the header's static_assert has it.

    Hurled Ruin's warning is its wind-up and its flight together, since its circle is drawn as the throw begins and
    the block lands as it runs out; Dive's radius is half its line's width.
    """
    assert "radius = 5.92 m/s x (warning - 0.3 s)" in re.sub(r"\s+", " ", read(PROPOSAL)), (
        "the proposal no longer states the rule these three sizes follow")
    speed_cm, reaction = 592.0, 0.3
    hurled_warning = constant("HurledRuinWindUpSeconds") + constant("HurledRuinFlightSeconds")
    assert figure(attack_row("Hurled Ruin"), r"and the flight, (\d+(?:\.\d+)?) s") == pytest.approx(hurled_warning)
    for name, warning in [
        ("HurledRuinRadiusCm", hurled_warning),
        ("MindRainRadiusCm", constant("MindRainWindUpSeconds")),
        ("DiveHalfWidthCm", constant("DiveWindUpSeconds")),
    ]:
        rule = speed_cm * (warning - reaction)
        assert rule - 10.0 < constant(name) <= rule + 1e-6, (
            f"{name} is {constant(name)}, and the rule gives {rule:.1f} for a warning of {warning} s, rounded down "
            f"to the 10 cm")


def test_the_fall_opens_the_designed_window():
    """"takes 50% more damage for 6 seconds"."""
    row = attack_row("The Fall")
    assert constant("TheFallDamageTakenMultiplier") == pytest.approx(
        1.0 + figure(row, r"takes (\d+)% more damage") / 100.0)
    assert constant("TheFallSeconds") == figure(row, r"more damage for (\d+) seconds")


@pytest.mark.parametrize("attack,clip,cpp_name", [
    ("Ascension", "FlyingUP", "AscensionClipName"),
    ("Dive", "Attack7_Flying", "DiveClipName"),
    ("Mind Rain", "Flying2", "MindRainClipName"),
    ("The Fall", "FlyingDN", "TheFallClipName"),
])
def test_each_air_attack_plays_the_clip_the_design_names(attack, clip, cpp_name):
    """The air rows name their clips in their last column, with others beside them, so the name is looked for."""
    last_column = attack_row(attack).rstrip().rstrip("|").rsplit("|", 1)[-1]
    assert re.search(rf"\b{re.escape(clip)}\b", last_column), f"the {attack} row no longer names {clip}"
    assert clip_name(cpp_name) == f"Anim_PsykerEpic_{clip}"


def test_dives_clip_is_timed_from_its_measured_lowest_point():
    """The asset notes: Attack7_Flying is 2.5 s and "its lowest point is at 1.125"."""
    length, _ = measured_clip("Attack7_Flying")
    assert constant("DiveClipSeconds") == pytest.approx(length, abs=0.0005)
    lowest = figure(psyker_section(), r"`Attack7_Flying`[^\n]*lowest point is at (\d+\.\d+)")
    assert constant("DiveLowestPointSeconds") == pytest.approx(lowest, abs=0.0005)


# --------------------------------------------------------------------------
# Its finale, pull request P3
# --------------------------------------------------------------------------

def mirror_split_section() -> str:
    """The proposal's section "Mirror Split", up to its next heading of that level."""
    match = re.search(r"^## Mirror Split\b.*?(?=^## |\Z)", read(PROPOSAL), flags=re.MULTILINE | re.DOTALL)
    if match is None:
        pytest.fail("docs/Proposal_Psyker_Boss_Fight.md has no section \"Mirror Split\".")
    return match.group(0)


def finale_row(killed: int) -> list[str]:
    """The cells of the proposal's finale table for `killed` bodies killed before the join."""
    for line in mirror_split_section().splitlines():
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if cells and cells[0] == str(killed):
            return cells
    pytest.fail(f"the proposal's finale table has no row for {killed} bodies killed.")


def test_mirror_split_is_once_at_the_designed_health_into_three_thirds():
    """Row 9: "3, once, at 20%", "three bodies, each holding two and a half times a third of its remaining health"
    (a third until the owner's sixth play, 2026-12-05)."""
    row = attack_row("Mirror Split")
    assert constant("MirrorSplitHealthFraction") == figure(row, r"3, once, at (\d+)%") / 100.0
    assert "three bodies, **each holding two and a half times a third of its remaining health**" in row, (
        "the design no longer gives each body two and a half times a third of the Psyker's health")
    assert constant("MirrorSplitBodyCount") == 3
    assert constant("MirrorSplitBodyHealthMultiplier") == 2.5


def test_the_split_bodies_hold_the_ruled_multiple_and_the_psyker_divides_by_it():
    """Ruled after the owner's sixth play: each body holds 2.5 times its third, and the Psyker's own health while
    split and at the join is what its bodies have left divided by that multiplier, through one function both call."""
    now = sixth_play_row("Each split body's health").rstrip().rstrip("|").rsplit("|", 1)[-1]
    assert constant("MirrorSplitBodyHealthMultiplier") == figure(now, r"(\d+(?:\.\d+)?) times that")
    assert constant("MirrorSplitBodyHealthMultiplier") == figure(
        design_section(), r"Each split body holds (\d+(?:\.\d+)?) times its third")
    header = without_comments(read(PSYKER_HEADER))
    assert re.search(r"HealthFromItsBodies\(float \w+\)\s*\{\s*return \w+ / MirrorSplitBodyHealthMultiplier;",
                     header), "HealthFromItsBodies no longer divides by the named multiplier"
    code = without_comments(read(PSYKER_SOURCE))
    assert "Health / MirrorSplitBodyCount * MirrorSplitBodyHealthMultiplier;" in code, (
        "the split no longer gives each body its third times the multiplier")
    for function in ("void ACataclysmPsykerCharacter::StepMirrorSplit", "void ACataclysmPsykerCharacter::FinishTheJoin"):
        start = code.index(function)
        body = code[start:code.index("\n}\n", start)]
        assert "HealthFromItsBodies(Sum)" in body, f"{function} no longer sets its health through HealthFromItsBodies"


def test_its_bodies_land_on_the_designed_circle_and_hold_for_the_designed_time():
    """"Three points on a circle of 13 m radius ..., 120° apart, so each pair is 22.5 m apart" and "after 20
    seconds (counted from the landing)"."""
    section = mirror_split_section()
    radius = figure(section, r"circle of (\d+(?:\.\d+)?) m radius")
    assert constant("MirrorSplitCircleRadiusCm") == radius * CM_PER_METRE
    apart = figure(section, r"each pair is (\d+(?:\.\d+)?) m apart")
    assert constant("MirrorSplitCircleRadiusCm") / CM_PER_METRE * 3 ** 0.5 == pytest.approx(apart, abs=0.05)
    assert constant("MirrorSplitHoldSeconds") == figure(section, r"after (\d+) seconds\*\* \(counted from the landing\)")


def test_its_bodies_jump_for_the_clips_the_design_names():
    """Row 9's last column: "Dodge, 1.208 s, then Jump, 2.042 s"."""
    row = attack_row("Mirror Split")
    assert constant("MirrorSplitDodgeSeconds") == figure(row, r"Dodge, (\d+\.\d+) s, then Jump")
    assert constant("MirrorSplitJumpSeconds") == figure(row, r"then Jump, (\d+\.\d+) s")
    assert clip_name("MirrorSplitDodgeClipName") == "Anim_PsykerEpic_Dodge"
    assert clip_name("MirrorSplitJumpClipName") == "Anim_PsykerEpic_Jump"


COLLAPSE_BY_KILLED = ("NoneKilled", "OneKilled", "TwoKilled")


@pytest.mark.parametrize("killed", [0, 1, 2])
def test_psychic_collapse_is_the_designed_table_by_bodies_killed(killed):
    """The finale table: "| 0 | 22 m | 3.1 s | 2600% of a hit |" and its rows for one and two. Its wind-up and damage
    by the bodies killed were ruled 2026-12-05; its radius is 22 m in every row since the owner's ruling of
    2026-12-06, "keep it at it's full size regardless of how many of them you kill"."""
    cells = finale_row(killed)
    which = COLLAPSE_BY_KILLED[killed]
    assert constant("PsychicCollapseRadiusCm") == pytest.approx(
        figure(cells[1], r"^(\d+(?:\.\d+)?) m$") * CM_PER_METRE)
    assert constant(f"PsychicCollapseWindUp{which}Seconds") == figure(cells[2], r"^(\d+(?:\.\d+)?) s$")
    assert constant(f"PsychicCollapseDamagePercent{which}") == figure(cells[3], r"^(\d+)% of a hit$")


def test_the_design_documents_subsection_states_the_same_finale():
    """"Psychic Collapse's radius is 22 m whatever number of its bodies are killed" and "With none, one and two of
    its bodies killed it strikes at 2600%, 1740% and 860% of a hit, warned for 3.1, 4.6 and 9.3 seconds"."""
    number = r"(\d+(?:\.\d+)?)"
    section = re.sub(r"\s+", " ", design_section())
    radius = re.search(rf"Psychic Collapse's radius is {number} m whatever number of its bodies are killed", section)
    assert radius is not None, "the design document's Psyker subsection no longer states Psychic Collapse's radius"
    assert constant("PsychicCollapseRadiusCm") == pytest.approx(float(radius.group(1)) * CM_PER_METRE)
    match = re.search(
        rf"With none, one and two of its bodies killed it strikes at {number}%, {number}% and {number}% of a hit, "
        rf"warned for {number}, {number} and {number} seconds",
        section)
    assert match is not None, "the design document's Psyker subsection no longer states Psychic Collapse's table"
    stated = [float(value) for value in match.groups()]
    for killed, which in enumerate(COLLAPSE_BY_KILLED):
        assert constant(f"PsychicCollapseDamagePercent{which}") == stated[killed]
        assert constant(f"PsychicCollapseWindUp{which}Seconds") == pytest.approx(stated[3 + killed])


def bodies_and_blows_row(change: str) -> str:
    """A row of the table in the proposal's section "The damage, the bodies and the finale, 2026-12-05"."""
    match = re.search(r"^## The damage, the bodies and the finale, 2026-12-05\b.*?(?=^## |\Z)", read(PROPOSAL),
                      flags=re.MULTILINE | re.DOTALL)
    if match is None:
        pytest.fail("docs/Proposal_Psyker_Boss_Fight.md has no section \"The damage, the bodies and the finale, "
                    "2026-12-05\".")
    for line in match.group(0).splitlines():
        if line.startswith(f"| {change} |"):
            return line
    pytest.fail(f"that section has no row for {change}.")


@pytest.mark.parametrize("change,names", [
    ("Hurled Ruin, and each Mind Rain circle", ("HurledRuinDamagePercent", "MindRainDamagePercent")),
    ("Dive", ("DiveDamagePercent",)),
    ("Psychic Nova", ("PsychicNovaDamagePercent",)),
])
def test_its_largest_blows_strike_as_hard_as_ruled(change, names):
    """"| Hurled Ruin, and each Mind Rain circle | 150% of a hit | 450% |", Dive's 600% and Psychic Nova's 1200%."""
    now = figure(bodies_and_blows_row(change).rstrip().rstrip("|").rsplit("|", 1)[-1], r"(\d+)%")
    for name in names:
        assert constant(name) == now


def test_each_split_body_attacks_on_the_designed_timers():
    """"Psychic Bolt out to 100 m, two seconds apart; Hurled Ruin on a 6-second timer of its own, first 0, 0.3 or
    0.6 s after it lands" (an 8-second timer, first 1, 3.5 or 6 s, until the owner's sixth play)."""
    row = bodies_and_blows_row("Each split body")
    assert constant("PsykerAirReachCm") == figure(row, r"Psychic Bolt out to (\d+) m") * CM_PER_METRE
    assert constant("MirrorSplitBodyAttackIntervalSeconds") == WORDS[
        re.search(r"Psychic Bolt out to \d+ m, (\w+) seconds apart", row).group(1)]
    assert constant("HurledRuinCooldownSeconds") == figure(row, r"Hurled Ruin on an? (\d+)-second timer of its own")
    first = re.search(r"first (\d+(?:\.\d+)?), (\d+(?:\.\d+)?) or (\d+(?:\.\d+)?) s after it lands", row)
    assert first is not None, "the row no longer says when each body first throws"
    assert [constant(f"MirrorSplitFirstRuinSeconds{which}") for which in ("First", "Second", "Third")] == [
        float(value) for value in first.groups()]


def sixth_play_row(change: str) -> str:
    """A row of the table in the proposal's section "The owner's sixth play, 2026-12-05"."""
    match = re.search(r"^## The owner's sixth play, 2026-12-05\b.*?(?=^## |\Z)", read(PROPOSAL),
                      flags=re.MULTILINE | re.DOTALL)
    if match is None:
        pytest.fail("docs/Proposal_Psyker_Boss_Fight.md has no section \"The owner's sixth play, 2026-12-05\".")
    for line in match.group(0).splitlines():
        if line.startswith(f"| {change} |"):
            return line
    pytest.fail(f"that section has no row for {change}.")


def test_its_cooldowns_are_those_ruled_after_the_sixth_play():
    """Ruled after the owner's sixth play, 2026-12-05: Hurled Ruin every 6 s, Psychic Echo 8, Mind Rain 4, Dive 8,
    Psychic Collapse unchanged. The design document's pace bullet states the four, the proposal's table the three that
    changed, and each ability the brain is given takes its cooldown from the constant, so a figure here is the game's."""
    stated = re.search(r"Hurled Ruin is cast every (\d+) seconds, Psychic Echo every (\d+), Mind Rain every\s+(\d+) "
                       r"and Dive every (\d+)", design_section())
    assert stated is not None, "the design document's pace bullet no longer states the four cooldowns"
    names = ("HurledRuinCooldownSeconds", "PsychicEchoCooldownSeconds", "MindRainCooldownSeconds",
             "DiveCooldownSeconds")
    assert [constant(name) for name in names] == [float(value) for value in stated.groups()]
    for change, name in (("Hurled Ruin", "HurledRuinCooldownSeconds"), ("Mind Rain", "MindRainCooldownSeconds"),
                         ("Psychic Echo", "PsychicEchoCooldownSeconds")):
        now = sixth_play_row(change).rstrip().rstrip("|").rsplit("|", 1)[-1]
        assert constant(name) == figure(now, r"every (\d+) s\b"), f"the proposal's row for {change}: {now}"
    code = without_comments(read(PSYKER_SOURCE))
    for ability, name in (("Ruin", "HurledRuinCooldownSeconds"), ("Echo", "PsychicEchoCooldownSeconds"),
                          ("Rain", "MindRainCooldownSeconds"), ("Dive", "DiveCooldownSeconds"),
                          ("Collapse", "PsychicCollapseCooldownSeconds")):
        assert f"\t{ability}.CooldownSeconds = {name};" in code, f"{ability} no longer takes its cooldown from {name}"


def test_psychic_bolt_is_chosen_only_when_nothing_before_it_is_ready():
    """Ruled after the owner's sixth play: Psychic Bolt is cast only when nothing threatening is ready. The brain takes
    the first ability in its order that is in range and off cooldown, so the Bolt is last of the attacks; only Psychic
    Nova follows it, and the Nova is chosen only while it is due, when nothing else is."""
    code = without_comments(read(PSYKER_SOURCE))
    order = re.search(r"TArray<FCataclysmEnemyAbility> Abilities = \{([^}]*)\};", code)
    assert order is not None, "EnemyAbilities no longer lists its abilities in one braced list"
    assert [name.strip() for name in order.group(1).split(",")] == [
        "Echo", "Ruin", "Lash", "Rain", "Dive", "Collapse", "Bolt", "Nova"]
    header = without_comments(read(PSYKER_HEADER))
    assert re.search(r"PsychicBoltAbility = 6,\s*PsychicNovaAbility = 7,", header), (
        "the header's indices no longer put Psychic Bolt sixth and Psychic Nova last")
    assert "\tBolt.CooldownSeconds = 0.0f;" in code, "the Bolt is the filler and has no cooldown of its own"


def test_psychic_collapse_is_cast_every_designed_interval():
    """Row 10: "cast from the room's middle as the bodies join and every 20 seconds after". Its damage is in the
    finale table, checked by `test_psychic_collapse_is_the_designed_table_by_bodies_killed`."""
    assert constant("PsychicCollapseCooldownSeconds") == figure(attack_row("Psychic Collapse"),
                                                                r"every (\d+) seconds after")


def test_psychic_nova_is_the_designed_timer_channel_and_damage():
    """Row 14 and the GDD's table: "Every 20 seconds", "channels for 2.0 s", "1200% of a hit" (2026-12-05)."""
    row = attack_row("Psychic Nova")
    assert constant("PsychicNovaIntervalSeconds") == figure(row, r"Every (\d+) seconds")
    assert constant("PsychicNovaChannelSeconds") == figure(row, r"channels for (\d+(?:\.\d+)?) s")
    assert constant("PsychicNovaDamagePercent") == figure(row, r"at (\d+)% of a hit")
    design_row = next((line for line in read(DESIGN).splitlines() if line.startswith("| Psychic Nova:")), None)
    assert design_row is not None, "docs/Cataclysm_GDD_v2.md's Psyker table has no Psychic Nova row."
    assert constant("PsychicNovaIntervalSeconds") == figure(design_row, r"every (\d+) seconds")
    assert constant("PsychicNovaChannelSeconds") == figure(design_row, r"after a (\d+(?:\.\d+)?) s channel")
    assert constant("PsychicNovaDamagePercent") == figure(design_row, r"at (\d+)% of a hit")


def test_the_constant_reader_really_reads_the_code_and_not_a_comment():
    """The negative control: a figure quoted only in a comment is not found."""
    assert without_comments("// static constexpr float X = 1.0f;\nint Y;") == "\nint Y;"
    assert without_comments("/* static constexpr float X = 1.0f; */int Y;") == "int Y;"


# --------------------------------------------------------------------------
# After the owner's play, 2026-12-05: pillars, areas, the cap, and damage that lands
# --------------------------------------------------------------------------

DUNGEON_MODE_HEADER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmDungeonGameMode.h"
GATEKEEPER_HEADER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character" / "CataclysmGatekeeperCharacter.h"
CONTROLLER_SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character" / "CataclysmEnemyController.cpp"
PLAYER_SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character" / "CataclysmPlayerCharacter.cpp"

WORDS = {"two": 2, "three": 3, "four": 4, "five": 5, "six": 6, "seven": 7, "eight": 8, "nine": 9, "ten": 10}


@pytest.mark.parametrize("attack,name", [
    ("Soul Anchors", "SoulAnchorHealthFraction"),
    ("Ascension", "PsychicConduitHealthFraction"),
])
def test_each_pillar_holds_the_designed_share_of_its_health(attack, name):
    """Rows 4 and 5: "Each holds 30% of the Psyker's maximum health (5% until 2026-12-05)"."""
    stated = figure(attack_row(attack), r"Each holds (\d+)% of the Psyker's maximum health") / 100.0
    assert constant(name) == pytest.approx(stated)


def test_the_design_documents_subsection_gives_each_pillar_the_same_share():
    """"Soul Anchors, each holding 30% of its maximum health" and the conduits' row, in the GDD's table."""
    found = re.findall(r"each holding (\d+)% of its maximum health", design_section())
    assert len(found) == 2, f"the GDD's Psyker table should give the anchors and the conduits a share, found {found}"
    for share in found:
        assert constant("SoulAnchorHealthFraction") == pytest.approx(float(share) / 100.0)
        assert constant("PsychicConduitHealthFraction") == pytest.approx(float(share) / 100.0)


def test_psychic_echos_path_is_as_wide_as_the_design_says():
    """Row 3: "The path, 4 m wide since 2026-12-05 (a 2 m half-width; 1 m before)"."""
    row = attack_row("Psychic Echo")
    assert constant("PsychicEchoHalfWidthCm") == figure(row, r"\(a (\d+(?:\.\d+)?) m half-width") * CM_PER_METRE
    assert constant("PsychicEchoHalfWidthCm") * 2 == figure(row, r"The path, (\d+(?:\.\d+)?) m wide") * CM_PER_METRE


def test_its_smaller_attacks_strike_as_hard_as_ruled_after_the_sixth_play():
    """Ruled after the owner's sixth play, 2026-12-05: Mind Lash 150% of a hit, Psychic Echo 250%, Psychic Bolt 60%
    and Psychic Pressure 40% a second. The proposal's rows 1 and 3 and the design document's pace bullet say the
    two the attack tables give no percentage for; the Bolt's and Pressure's are read below from both tables."""
    assert constant("MindLashDamagePercent") == figure(attack_row("Mind Lash"), r"One heavy hit, (\d+)% of a hit")
    assert constant("PsychicEchoDamagePercent") == figure(attack_row("Psychic Echo"), r"Damage, (\d+)% of a hit")
    stated = re.search(r"So Mind Lash is (\d+)% of a hit \(\d+% until then\), Psychic Echo (\d+)%\s+\(\d+%\), "
                       r"Psychic Bolt (\d+)% \(\d+%\) and Psychic Pressure (\d+)% a second", design_section())
    assert stated is not None, "the design document's pace bullet no longer states the four percentages"
    assert [constant(name) for name in ("MindLashDamagePercent", "PsychicEchoDamagePercent",
                                        "PsychicBoltDamagePercent", "PsychicPressurePercentPerSecond")] == [
        float(value) for value in stated.groups()]


def test_psychic_bolt_is_the_designed_quick_cast():
    """Row 11: "beyond Mind Lash's 3 m", "at 60% of a hit", "a quick cast of 0.5 s with a 0.5 m radius at 14 m a
    second"; and the GDD's quick cast table has its row, its dodge distance worked out by the quick cast rule."""
    row = attack_row("Psychic Bolt")
    assert constant("PsychicBoltDamagePercent") == figure(row, r"at (\d+)% of a hit")
    assert constant("PsychicBoltDamagePercent") == figure(
        design_section(), r"Psychic Bolt: a quick cast at a target beyond \d+ m, at (\d+)% of a hit")
    assert constant("PsychicBoltRadiusCm") == figure(row, r"with a (\d+(?:\.\d+)?) m radius") * CM_PER_METRE
    assert constant("PsychicBoltSpeedCmPerSecond") == figure(row, r"at (\d+(?:\.\d+)?) m a second") * CM_PER_METRE
    assert constant("MindLashRadiusCm") == figure(row, r"beyond Mind Lash's (\d+(?:\.\d+)?) m") * CM_PER_METRE
    assert "PsychicBoltMinimumRangeCm = MindLashRadiusCm;" in without_comments(read(PSYKER_HEADER))

    from cataclysm_sim.enemy_abilities import PLAYER_BODY_RADIUS, QUICK_CAST_SECONDS, REACTION_ALLOWANCE, WALK_OUT_SPEED
    radius = constant("PsychicBoltRadiusCm") / CM_PER_METRE
    speed = constant("PsychicBoltSpeedCmPerSecond") / CM_PER_METRE
    dodge = speed * (REACTION_ALLOWANCE + (radius + PLAYER_BODY_RADIUS) / WALK_OUT_SPEED - QUICK_CAST_SECONDS)
    table_row = (f"| The Psyker's Psychic Bolt | {QUICK_CAST_SECONDS:.1f} s | {radius:.1f} m "
                 f"| {int(constant('PsychicBoltSpeedCmPerSecond'))} cm/s | {dodge:.2f} m |")
    assert table_row in read(DESIGN), f"docs/Cataclysm_GDD_v2.md has no quick cast row {table_row!r}."
    assert constant("MindLashRadiusCm") / CM_PER_METRE >= dodge, (
        "Psychic Bolt could not be stepped around at its nearest, which the quick cast rule requires.")


def test_psychic_pressure_and_the_pillar_shots_are_the_designed_steady_damage():
    """Rows 12 and 13, and the GDD's table: "within 6 m of it ... at 40% of a hit", once a second; a shot "once every
    6 seconds, at 30% of a hit". The beams became shots after the owner's second play, 2026-12-05, every 2 seconds
    at 10%, Pressure at 10% a second; the figures now are those ruled after the sixth play the same day."""
    pressure = attack_row("Psychic Pressure")
    assert constant("PsychicPressureRadiusCm") == figure(pressure, r"within (\d+(?:\.\d+)?) m of it") * CM_PER_METRE
    assert constant("PsychicPressurePercentPerSecond") == figure(pressure, r"at (\d+)% of a hit")
    shots = attack_row("Pillar shots")
    assert constant("PillarShotDamagePercent") == figure(shots, r"at (\d+)% of a hit")
    assert constant("PillarShotIntervalSeconds") == figure(shots, r"once every (\d+) seconds")
    assert "once a second" in pressure
    assert constant("SteadyDamageIntervalSeconds") == 1.0
    section = design_section()
    assert constant("PsychicPressureRadiusCm") == figure(
        section, r"Psychic Pressure: an aura striking everything within (\d+(?:\.\d+)?) m") * CM_PER_METRE
    assert constant("PsychicPressurePercentPerSecond") == figure(
        section, r"within \d+ m of it once a second, at (\d+)% of a hit")
    assert constant("PillarShotDamagePercent") == figure(
        section, r"fires a shot at where the nearest player stands once every \d+ seconds, at (\d+)% of a hit")
    assert constant("PillarShotIntervalSeconds") == figure(
        section, r"fires a shot at where the nearest player stands once every (\d+) seconds")


def arena_table(code, name):
    """The eight figures of one of the game mode's arena tables, tier 1 first."""
    match = re.search(r"static\s+constexpr\s+float\s+" + name + r"\[8\]\s*=\s*\{([^}]*)\}", code)
    assert match is not None, f"CataclysmDungeonGameMode.h no longer declares {name}[8]."
    return [float(cell.strip().rstrip("f")) for cell in match.group(1).split(",")]


def test_every_arena_boss_holds_the_designed_multiple_of_its_health():
    """The GDD, "The arenas": every arena's boss holds 1.75 times the health its rung gives at tier 1 (the owner's
    ruling of 2026-12-18), 1.89 times at tier 2 (the coordinating session's of 2026-12-19), and six figures at tiers 3
    to 8, scaled from tier 2 on 2026-12-21 (five at each until then)."""
    health = arena_table(without_comments(read(DUNGEON_MODE_HEADER)), "CataclysmArenaBossHealthMultiplierByTier")
    stated = re.search(r"Every arena's boss holds (\d+(?:\.\d+)?) times the health its rung gives at tier 1, "
                       r"(\d+(?:\.\d+)?) times at tier 2, and ([\d.,\s]+?) and (\d+(?:\.\d+)?) times at tiers 3 to 8",
                       " ".join(read(DESIGN).split()))
    assert stated is not None, "the GDD no longer says how many times its rung's health every arena boss holds"
    later = [float(cell) for cell in stated.group(3).replace(",", " ").split()] + [float(stated.group(4))]
    assert health == pytest.approx([float(stated.group(1)), float(stated.group(2))] + later)


def test_every_arena_boss_strikes_for_the_designed_multiple_of_its_damage():
    """The GDD, "The arenas": every arena boss's attack damage is multiplied by 0.053 at tier 1 (the owner's ruling of
    2026-12-18), by 0.00807 at tier 2 (the coordinating session's end-of-tier rule of 2026-12-19, held at the same plain hit when tier
    2's ordinary damage rose 11.7 times on 2026-12-20), and at tiers 3 to 8 by six figures scaled from tier 2 on
    2026-12-21 (by nothing until then)."""
    damage = arena_table(without_comments(read(DUNGEON_MODE_HEADER)), "CataclysmArenaBossDamageMultiplierByTier")
    stated = re.search(r"attack damage is multiplied by (\d+(?:\.\d+)?) at tier 1, (\d+(?:\.\d+)?) at tier 2, and "
                       r"([\d.,\s]+?) and (\d+(?:\.\d+)?) at tiers 3 to 8", " ".join(read(DESIGN).split()))
    assert stated is not None, "the GDD no longer says what multiplies an arena boss's damage at each tier"
    later = [float(cell) for cell in stated.group(3).replace(",", " ").split()] + [float(stated.group(4))]
    assert damage == pytest.approx([float(stated.group(1)), float(stated.group(2))] + later)


def test_a_critical_1200_percent_blow_lands_about_85_percent_of_the_measured_character_at_tier_1():
    """The owner's ruling of 2026-12-18, "Keep crits, and lower damage so even a critical big hit lands about 85%",
    recomputed from the figures DECISIONS.md derives it from: the owner's character held 708 health and energy shield
    and let 0.915 of a blow through, and a hit of 100% sent 415 at tier 1 before the arena's damage multiple. The
    Gatekeeper row's critical multiplier and the bosses' biggest blow, 1200%, are read from their sources."""
    damage = arena_table(without_comments(read(DUNGEON_MODE_HEADER)), "CataclysmArenaBossDamageMultiplierByTier")
    crit = float(re.search(r"DesignedCritMultiplierPercent\s*=\s*([\d.]+)f",
                           read(GATEKEEPER_HEADER)).group(1)) / 100.0
    biggest = 1200.0 / 100.0
    pool, let_through, hit_of_100 = 708.0, 0.915, 415.0
    critical = hit_of_100 * damage[0] * biggest * crit * let_through / pool
    normal = critical / crit
    assert 0.83 <= critical <= 0.87, f"a critical 1200% blow lands {critical:.1%} of the pool, not about 85%"
    assert normal * 2 < 1.0 < normal * 3, f"a normal 1200% blow lands {normal:.1%}: three should kill, two not"


def test_the_brain_says_each_ability_it_begins_and_the_player_says_each_blow_on_its_minions():
    """The two log lines added for the next play, called where they are said: the enemy brain on both of its paths,
    an ability with a wind-up and one without, and the player's character on a blow on one of its minions."""
    assert without_comments(read(CONTROLLER_SOURCE)).count("FCataclysmHitLog::AbilityStartLine(") == 2
    assert without_comments(read(PLAYER_SOURCE)).count("FCataclysmHitLog::MinionStruckLine(") == 1
