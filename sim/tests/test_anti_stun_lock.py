"""The rule that stops a player being stunned repeatedly with no chance to act.

WHAT THIS IS FOR. Issue #216. The project owner's requirement was that crowd
control must not become tedious the way it is in many games in the genre, where
the smallest hit can stun and a player can be stun-locked until they die.

THE ANSWER, given 2026-08-05, is three rules and not one:

    1. A target with a lot of health is not stunned by small hits at all.
    2. A target that IS stunned cannot be stunned again for at least 5 seconds.
    3. Bosses are immune to stun outright.

BOTH OF THE FIRST TWO ARE NEEDED. A damage threshold alone still allows chain
stunning by large hits. An immunity window alone still allows constant
interruption by small ones.

WHAT IS TESTED HERE AND WHAT IS NOT. Rules 1 and 3 are arithmetic on one hit and
are enforced in `sim/cataclysm_sim/damage.py`, so they are tested. Rule 2 is
about time, and `damage.resolve` has no clock -- it resolves one hit. The
constant `STUN_IMMUNITY_SECONDS` records the figure so the game and the design
document cannot disagree about it, and the tests below check that the constant
says 5 and that the design document says the same. **Nothing here proves the
game enforces the window**, because nothing in this repository implements it yet.
That is stated plainly rather than left to be assumed.

WHY THE THRESHOLD IS 10%. The three surveyed games do not agree -- Last Epoch
uses 5% of maximum health, Path of Exile about 10%, Path of Exile 2 uses 15% --
and 10% is the middle. `damage.py` carries the full reasoning and the sources are
in `docs/DECISIONS.md`.
"""

from __future__ import annotations

import pytest

from cataclysm_sim import damage as dm

#: A defender with no mitigation at all, so the damage that lands is the damage
#: dealt and the threshold is the only thing being measured.
MAX_HEALTH = 10_000.0

#: The design document writes small counts as words, so a test comparing a count
#: read from the skill table against the document's prose has to spell it the
#: same way. Only the range the displacing-skill count could plausibly reach.
NUMBER_WORDS = {
    6: "six", 7: "seven", 8: "eight", 9: "nine", 10: "ten", 11: "eleven",
    12: "twelve", 13: "thirteen", 14: "fourteen", 15: "fifteen",
}

#: How a weapon skill's sentence says it knocks a target DOWN, which holds the
#: target and does not shove it: "knocked down", "knocking them down", "knocking
#: each down". One pattern for every test below that reads those sentences.
KNOCKS_DOWN = r"knock\w*\s+(?:(?:them|enemies|each)\s+)?down"


def defender(**kwargs) -> dm.Defender:
    kwargs.setdefault("health", MAX_HEALTH)
    return dm.Defender(**kwargs)


def certain_stun(damage: float, **kwargs) -> dm.Attacker:
    """An attacker that stuns on every eligible hit, so a failure to stun is the
    rule refusing rather than a dice roll."""
    return dm.Attacker(damage=damage, subtype="Blunt",
                       bonus_stun_chance=100.0, **kwargs)


def landed(attacker: dm.Attacker, target: dm.Defender) -> dm.Resolution:
    return dm.resolve(attacker, target, force_evade=False, force_block=False)


# --------------------------------------------------------------------------
# Rule 1: a small hit cannot stun a healthy target
# --------------------------------------------------------------------------

def test_the_threshold_is_a_share_of_maximum_health_not_a_flat_number():
    """A flat threshold would be trivial at high health and impossible at low,
    which is the opposite of the requirement."""
    assert dm.STUN_DAMAGE_THRESHOLD == 10.0
    small = defender(health=100.0)
    large = defender(health=100_000.0)
    assert dm.can_be_stunned(10.0, small)
    assert not dm.can_be_stunned(10.0, large)


@pytest.mark.parametrize("share,expected", [
    (0.0, False),
    (0.05, False),
    (0.099, False),
    (0.10, True),
    (0.50, True),
    (1.00, True),
])
def test_a_hit_stuns_only_once_it_takes_enough_of_the_health_bar(share,
                                                                expected):
    assert dm.can_be_stunned(MAX_HEALTH * share, defender()) is expected


def test_a_small_hit_does_not_stun_however_certain_the_attacker_is():
    """The requirement in one test. 100% chance to stun, and it still does not,
    because the hit was a scratch."""
    scratch = certain_stun(MAX_HEALTH * 0.05)
    result = landed(scratch, defender())
    assert result.dealt_to_health == pytest.approx(MAX_HEALTH * 0.05)
    assert not result.stunned
    assert result.stun_seconds == 0.0


def test_a_heavy_hit_from_the_same_attacker_does_stun():
    """The other half, or the test above would pass on an attacker that could
    never stun anything."""
    heavy = certain_stun(MAX_HEALTH * 0.20)
    assert landed(heavy, defender()).stunned


def test_the_threshold_reads_damage_dealt_rather_than_damage_swung():
    """A well defended character stops being interrupted by chip damage, which
    is the point of the rule. Two identical hits, one against a defender whose
    armour takes it below the threshold."""
    swung = certain_stun(MAX_HEALTH * 0.12)
    assert landed(swung, defender()).stunned

    armoured = defender(damage_reduction=50.0)
    result = landed(swung, armoured)
    assert result.dealt_to_health < MAX_HEALTH * dm.STUN_DAMAGE_THRESHOLD / 100
    assert not result.stunned


def test_a_defender_with_no_health_is_not_stunnable_rather_than_always():
    """Zero maximum health would make the threshold zero, so every hit would
    clear it. Refused instead."""
    assert not dm.can_be_stunned(1.0, defender(health=0.0))


# --------------------------------------------------------------------------
# A skill whose stated purpose is to stun ignores the threshold
# --------------------------------------------------------------------------

def test_a_designed_stun_ignores_the_damage_threshold():
    """Six shipped skills in `game/Data/WeaponSkills.csv` stun by design --
    Shield Bash, Shockwave Leap, Lunge and Whip Swing, and since issue #2580
    Hammer of Dawn and Heaven's Verdict. A threshold that made
    Shield Bash fail against a healthy target would leave the skill doing
    nothing it was written to do."""
    tiny = dm.Attacker(damage=MAX_HEALTH * 0.01, subtype="Blunt",
                       bonus_stun_chance=100.0, stun_is_designed=True)
    assert not dm.can_be_stunned(MAX_HEALTH * 0.01, defender())
    assert landed(tiny, defender()).stunned


def test_a_designed_stun_still_obeys_crowd_control_resistance():
    """It skips the threshold, not every defence. A character at 100 crowd
    control resistance cannot be stunned at all.

    THE STAT SHORTENS A DESIGNED STUN RATHER THAN MAKING IT MISS, which is the
    project owner's decision of 2026-09-05 and the reason the game gave for it:
    a designed stun has no chance to reduce, so a stat that reduced only the
    chance was worth nothing against the four skills built to stun. Issue #1950
    is where this model was found still reducing the chance."""
    # 90 FROM THE FLAG PLUS BLUNT'S OWN 10 IS EXACTLY 100, chosen so the stun is
    # certain with nothing left over to lengthen it. At 100 from the flag the
    # total is 110 and the tenth of overflow makes the duration 0.825 before
    # resistance, which is a true answer to a different question.
    tiny = dm.Attacker(damage=MAX_HEALTH * 0.01, subtype="Blunt",
                       bonus_stun_chance=90.0, stun_is_designed=True)

    # HALF THE RESISTANCE STILL LANDS IT, for half as long. Under the old rule
    # it landed only half the time, at its full length.
    tough = defender(crowd_control_resistance=50.0)
    assert landed(tiny, tough).stunned
    assert landed(tiny, tough).stun_seconds == pytest.approx(
        dm.INCIDENTAL_STUN_SECONDS / 2)

    immune = defender(crowd_control_resistance=100.0)
    assert dm.stun_against(tiny, immune) == (0.0, 0.0)
    assert not landed(tiny, immune).stunned


def test_full_resistance_holds_even_when_a_stun_is_forced():
    """`force_stun` exists so tests can pin the roll, and full crowd control
    resistance is not a roll -- it is a gate, the way boss immunity is.

    WITHOUT THE GATE this reports a stun of zero seconds, which is a stun that
    did not happen being counted as one. Issue #1950."""
    tiny = dm.Attacker(damage=MAX_HEALTH * 0.01, subtype="Blunt",
                       bonus_stun_chance=100.0, stun_is_designed=True)
    immune = defender(crowd_control_resistance=100.0)

    forced = dm.resolve(tiny, immune, force_evade=False, force_block=False,
                        force_stun=True)
    assert not forced.stunned
    assert forced.stun_seconds == 0.0

    # THE CONTROL: the same forced hit against a defender with no resistance
    # does stun, so the assertion above is the resistance and not the force flag
    # being ignored.
    assert dm.resolve(tiny, defender(), force_evade=False, force_block=False,
                      force_stun=True).stunned


def test_an_ordinary_attack_is_not_a_designed_stun_by_default():
    """The flag has to be opted into, or every Blunt swing would bypass the
    threshold and the rule would do nothing."""
    assert dm.Attacker(damage=1.0).stun_is_designed is False


# --------------------------------------------------------------------------
# Rule 3: a boss cannot be stunned
# --------------------------------------------------------------------------

def test_a_boss_cannot_be_stunned_by_a_heavy_hit():
    huge = certain_stun(MAX_HEALTH * 0.90)
    assert landed(huge, defender()).stunned
    assert not landed(huge, defender(is_boss=True)).stunned


def test_a_boss_cannot_be_stunned_by_a_designed_stun_either():
    """This is the half of the rule that the issue said had to be decided
    together: whatever stops the player being stun-locked is what stops the
    player chain-stunning a boss. A designed stun skips the threshold and does
    not skip this."""
    bash = dm.Attacker(damage=MAX_HEALTH * 0.90, subtype="Blunt",
                       bonus_stun_chance=100.0, stun_is_designed=True)
    assert landed(bash, defender()).stunned
    assert not landed(bash, defender(is_boss=True)).stunned


def test_boss_immunity_is_checked_before_the_threshold():
    assert not dm.can_be_stunned(MAX_HEALTH, defender(is_boss=True))


def test_a_defender_is_not_a_boss_by_default():
    assert dm.Defender(health=1.0).is_boss is False


# --------------------------------------------------------------------------
# Rule 2: the immunity window. Recorded, not enforced here.
# --------------------------------------------------------------------------

def test_the_immunity_window_is_five_seconds():
    """The project owner said "at least a 5 second stun immunity window".

    NOT ENFORCED IN THIS MODULE. `damage.resolve` resolves one hit and has no
    clock. This pins the number so the design document, the model and whatever
    the game eventually implements cannot disagree about it.
    """
    assert dm.STUN_IMMUNITY_SECONDS == 5.0


def test_the_window_is_longer_than_any_stun_the_game_can_apply():
    """Otherwise a target could be stunned again before recovering, which is the
    thing the window exists to prevent. The longest stun in
    `game/Data/WeaponSkills.csv` and the enchantment tables is 3 seconds, from
    the Brute's Heart set bonus."""
    longest_designed_stun = 3.0
    assert dm.STUN_IMMUNITY_SECONDS > longest_designed_stun
    assert dm.STUN_IMMUNITY_SECONDS > dm.INCIDENTAL_STUN_SECONDS


# --------------------------------------------------------------------------
# The design document says the same
# --------------------------------------------------------------------------

def unwrapped(text: str) -> str:
    return " ".join(text.split())


#: The heading of the section that settles what offensive crowd control gear
#: exists. See `crowd_control_gear_section` for why one test needs it.
CROWD_CONTROL_GEAR_HEADING = (
    "### **Enemies displace the player, and the rule above applies with the "
    "player as the target**")


def gdd_path():
    import pathlib

    return (pathlib.Path(__file__).resolve().parents[2]
            / "docs" / "Cataclysm_GDD_v2.md")


@pytest.fixture(scope="module")
def gdd() -> str:
    path = gdd_path()
    if not path.is_file():
        pytest.skip("the design document is not present")
    return unwrapped(path.read_text(encoding="utf-8"))


def cut_section(text: str) -> str:
    """The crowd control gear section of `text`, cut at the next heading.

    WHY A SECTION AND NOT THE WHOLE FILE. Issue #789. The test that uses this
    used to assert that the phrase "not yet decided" appeared nowhere in the
    whole document, which is about 7,400 lines. That phrase is ordinary English
    in a document whose purpose is to record which questions are settled and
    which are open, so the document could not say a question was open, in those
    three words, in any section at all.

    IT HAD ALREADY DONE DAMAGE. On 2026-08-21 a new section describing what a
    dungeon floor is said "Which family each Cataclysm uses is not yet decided.
    That there is a choice to make is." The test failed. That sentence has
    nothing to do with stun, with crowd control or with gear, and it was
    reworded to get past a guard that was not aimed at it -- so a true sentence
    about a different subject was changed to suit this test. The failure message
    named crowd control affixes and issues #298 and #299, which is a false alarm
    with a misleading explanation.

    WHY THIS SECTION AND NOT THE STUN SECTION. Issue #789 proposes scoping to
    "the stun section's heading and the next heading". That does not work, and
    it was measured before this was written: the stun section runs from
    `### **Stun and the Anti-Stun-Lock Rule**` to the heading below it, and the
    sentence recording that this question was settled -- which the same test
    also asserts is present -- is not inside it. It is in this section, the one
    after. Scoping to the stun section would have made the second half of that
    test fail on a correct document.

    A FUNCTION AND NOT ONLY A FIXTURE, so the test that proves the scoping works
    can cut a section out of a modified copy of the document without writing to
    the file. See `test_a_deferred_question_elsewhere_does_not_fail_this_check`.
    """
    start = text.find(CROWD_CONTROL_GEAR_HEADING)
    assert start != -1, (
        "the design document no longer has the section headed "
        f"{CROWD_CONTROL_GEAR_HEADING!r}, which is where it settles what "
        "offensive crowd control gear exists. Issues #298, #299 and #789.")

    after = start + len(CROWD_CONTROL_GEAR_HEADING)
    ends = [position for position in (text.find("\n### ", after),
                                      text.find("\n## ", after),
                                      text.find("\n# ", after))
            if position != -1]
    return unwrapped(text[start:min(ends) if ends else len(text)])


@pytest.fixture(scope="module")
def crowd_control_gear_section() -> str:
    path = gdd_path()
    if not path.is_file():
        pytest.skip("the design document is not present")
    return cut_section(path.read_text(encoding="utf-8"))


def test_the_design_document_has_the_section():
    """Standalone and not using the fixture, so deleting the section fails by
    name rather than erroring every test that shares a fixture."""
    import pathlib

    root = pathlib.Path(__file__).resolve().parents[2]
    path = root / "docs" / "Cataclysm_GDD_v2.md"
    if not path.is_file():
        pytest.skip("the design document is not present")
    assert "### **Stun and the Anti-Stun-Lock Rule**" in path.read_text(
        encoding="utf-8"), (
        "the design document no longer has the section stating the rule that "
        "stops a player being stun-locked. Issue #216.")


def test_the_document_states_the_threshold_the_model_uses(gdd):
    import re

    found = re.search(
        r"at least (\d+)% of the target's maximum health", gdd)
    assert found, (
        "the design document no longer states how much of a target's maximum "
        "health a hit has to take before it can stun")
    assert float(found.group(1)) == pytest.approx(dm.STUN_DAMAGE_THRESHOLD)


def test_the_document_states_the_immunity_window_the_model_uses(gdd):
    import re

    found = re.search(r"cannot be stunned again for (\d+) seconds", gdd)
    assert found, (
        "the design document no longer states how long a target is immune to "
        "stun after being stunned")
    assert float(found.group(1)) == pytest.approx(dm.STUN_IMMUNITY_SECONDS)


def test_the_document_states_that_bosses_are_immune(gdd):
    assert "**A boss cannot be stunned at all.**" in gdd


def test_the_document_says_a_designed_stun_skips_the_threshold(gdd):
    """Without this a reader would conclude Shield Bash fails against a healthy
    target, which is the opposite of what the skill is for."""
    assert ("A skill whose stated effect is to stun ignores the damage "
            "threshold") in gdd


def test_the_document_records_that_point_four_is_now_answered(
        crowd_control_gear_section):
    """The project owner answered three of the issue's four questions and
    deferred the fourth. The fourth was which crowd control affixes exist, and
    it was answered on 2026-08-16 by issues #298 and #299.

    THIS USED TO ASSERT "not yet decided" WAS IN THE DOCUMENT, which was right
    while it was true. A document that still deferred a settled question would
    send the next reader to re-ask it.

    AND IT USED TO SEARCH THE WHOLE DOCUMENT FOR IT. Issue #789. Both halves now
    read one section, the one that settles this question. See
    `crowd_control_gear_section` for what that cost and for why the stun
    section, which the issue proposed, is the wrong one.
    """
    assert "not yet decided" not in crowd_control_gear_section, (
        "the design document defers a crowd control gear question again, in "
        "the section that settles it. Both were answered on 2026-08-16: an "
        "affix grants a chance to stun (#298) and no affix lengthens a stun "
        "(#299, narrowed from \"scales a stun's duration\" on 2026-09-17).")
    assert "settled on 2026-08-16" in crowd_control_gear_section, (
        "the design document no longer records when the crowd control gear "
        "question was settled, so it reads as though it never was.")


def test_the_search_is_actually_scoped_to_one_section(
        gdd, crowd_control_gear_section):
    """The point of issue #789, stated as an assertion.

    WITHOUT THIS the narrowing above is cosmetic. A fixture that returned the
    whole document -- because a heading was reworded and the cut fell at the end
    of the file, say -- would satisfy every assertion in the test above and
    quietly restore the document-wide ban this change exists to remove.

    THE MARGIN IS DELIBERATELY LOOSE. This asserts that the section is a small
    part of the document, not that it is any particular size, because the
    section is prose and will grow.
    """
    assert crowd_control_gear_section in gdd, (
        "the section fixture is not reading the same document as the whole-file "
        "one")
    assert len(crowd_control_gear_section) < len(gdd) / 10, (
        f"the section the crowd control gear question is checked in is "
        f"{len(crowd_control_gear_section)} characters of a "
        f"{len(gdd)}-character document, which is not a section. The whole "
        "point of issue #789 is that this check reads one section and not the "
        "whole file.")


#: The sentence that was reworded on 2026-08-21 to get past the old check. It
#: is about which family a Cataclysm draws from and has nothing to do with stun,
#: with crowd control or with gear. Issue #789.
A_SENTENCE_ELSEWHERE = ("Which family each Cataclysm uses is not yet decided. "
                        "That there is a choice to make is.")


def test_a_deferred_question_elsewhere_does_not_fail_this_check():
    """The fault, reproduced, and then shown not to happen any more.

    HOW IT IS DONE WITHOUT EDITING THE DOCUMENT. The document is authoritative
    and this test does not write to it. It reads the file, adds the sentence to
    a copy held in memory, and cuts the section out of that copy with the same
    function the fixture uses.

    BOTH DIRECTIONS ARE CHECKED. The sentence inside the section still fails,
    because the check is worth keeping: a document that defers a settled
    question sends the next reader to re-ask it. The sentence outside it no
    longer does, which is the whole of issue #789.
    """
    path = gdd_path()
    if not path.is_file():
        pytest.skip("the design document is not present")
    text = path.read_text(encoding="utf-8")

    # Appended after everything, so it is plainly outside every section.
    outside = cut_section(text + "\n\n" + A_SENTENCE_ELSEWHERE)
    assert "not yet decided" not in outside, (
        "a sentence elsewhere in the design document still reaches the crowd "
        "control gear check. The search is not scoped. Issue #789.")

    heading_at = text.index(CROWD_CONTROL_GEAR_HEADING)
    put_inside = (text[:heading_at + len(CROWD_CONTROL_GEAR_HEADING)]
                  + "\n\n" + A_SENTENCE_ELSEWHERE
                  + text[heading_at + len(CROWD_CONTROL_GEAR_HEADING):])
    inside = cut_section(put_inside)
    assert "not yet decided" in inside, (
        "the same sentence written INSIDE the section is not seen either, so "
        "this check has stopped being able to fire at all. That is worse than "
        "the false alarm issue #789 reported.")


# --- What the rule covers, said once ----------------------------------------
#
# Issue #296. The section used to say both that a slow is not covered by this
# rule and that whether a slow is covered is open, four lines apart. Both cannot
# be true. The first is the surviving statement, because the reason behind it is
# used elsewhere in the document: Cripple's slow caps below total precisely
# because a full stop would be a stun, which only makes sense if the two are
# governed separately.


def test_the_document_says_a_slow_is_not_covered(gdd):
    assert "A slow is not a stun and is not covered by this rule." in gdd, (
        "the design document no longer states that the anti-stun-lock rule does "
        "not cover slows. Issue #296.")


def test_the_document_does_not_also_say_a_slow_is_open(gdd):
    """The contradiction itself. This is the check that fails if it comes back."""
    assert "knockback and slow carry the same threshold" not in gdd, (
        "the design document says a slow's position is open, four lines after "
        "saying it is settled and not covered. Both cannot be true. Issue #296.")


def test_the_open_questions_are_about_gear_and_not_about_slows(gdd):
    """What is open is which affixes exist, and nothing about what the rule covers.

    THIS USED TO ASSERT THAT KNOCKBACK WAS OPEN, when the only settled thing was
    that a slow is not covered. Issue #297 then settled knockback too, by
    splitting it: a knockdown is covered in full and a displacement is not.

    AND THE PARAGRAPH HAS NOTHING OPEN IN IT AT ALL SINCE 2026-08-16, when
    issues #298 and #299 settled which crowd control affixes exist. So this
    checks the paragraph states what those affixes ARE, where it used to check
    it stated that there were none.
    """
    assert "knockback carries the same threshold and window as stun" not in gdd, (
        "the design document says knockback's position is open. It was settled "
        "by issue #297: a knockdown is covered by the rule, a displacement is "
        "not.")
    assert "no affix grants a chance to stun" not in gdd, (
        "the design document says no affix grants a chance to stun. One does, "
        "added by issue #298 on 2026-08-16.")
    # NARROWED ON 2026-09-17 by the project owner, under issue #1950, from
    # "scales a stun's duration". Crowd control resistance became a lever on a
    # stun's duration that day and gear grants it, so the older wording was no
    # longer true. What #299 decided is that nothing LENGTHENS a stun except
    # chance past 100%.
    assert "There is no affix that lengthens a stun" in gdd, (
        "the design document no longer states that no affix lengthens a stun, "
        "which issue #299 decided on 2026-08-16 and the owner narrowed to this "
        "wording on 2026-09-17.")


def test_the_reason_a_slow_is_separate_is_still_in_the_document(gdd):
    """The cap on Cripple's slow is why a slow is governed separately.

    If this sentence goes, the surviving statement above loses its support and
    the question is genuinely open again rather than merely written twice.
    """
    assert ("Cripple's slow caps below total** because a full stop is a stun") in gdd, (
        "the design document no longer explains that Cripple's slow caps below "
        "total because a full stop would be a stun. That is the reason a slow "
        "is not covered by the anti-stun-lock rule. Issue #296.")


def test_the_open_questions_name_issues_that_are_not_the_closed_parent(gdd):
    """#270 was split into #296 to #300 and closed, so pointing at it is a dead end."""
    assert "Issue #270 carries it" not in gdd, (
        "the design document points at issue #270, which was split into #296, "
        "#297, #298, #299 and #300 and closed. Name the live children instead.")


# --- Knockdown is covered, displacement is not ------------------------------
#
# Issue #297. This project has two different effects under the one word
# "knockback". A knockdown stops the target acting for a stated number of
# seconds, which is what a stun does. A displacement moves it and lets it act on
# arrival. They get opposite answers, and the split is what the genre does:
# Diablo IV ships Knockback and Knock Down as separate effects.


def test_the_document_states_the_criterion_for_being_covered(gdd):
    """The project owner's rule, 2026-08-05: only hard stops are covered.

    Stated as a general test rather than as a list, so an effect added later has
    an answer without anyone having to decide it case by case.
    """
    assert ("An effect is covered when it completely stops the target operating "
            "any part of its character") in gdd, (
        "the design document no longer states the criterion for what the "
        "anti-stun-lock rule covers. Issue #297.")


def test_madness_takes_the_window_and_boss_immunity_but_not_the_threshold(gdd):
    """WHAT THIS USED TO ASSERT. Until 2026-08-14 this was
    test_madness_is_recorded_as_open_rather_than_decided_by_omission, and it
    checked that the document still said "Issue #303" -- that Madness's position
    was recorded as open rather than settled by leaving it out of the table.

    The project owner answered on 2026-08-06 with option C and it was applied on
    2026-08-14. A test that records an absence has to be rewritten when the
    absence is filled, or it fails for the right reason and gets deleted for the
    wrong one.

    WHY MADNESS IS THE ONE SPLIT CASE. The criterion is that an effect is covered
    when it completely stops the target operating any part of its character. A
    maddened target operates every part of itself, at full capability, but not
    for the side that owns it. So two of the three rules apply and one does not.
    """
    assert "Madness takes two of the three rules and not the third" in gdd, (
        "the design document no longer says how Madness sits under the "
        "anti-stun-lock rule. It takes the 5 second immunity window and boss "
        "immunity, and not the 10% damage threshold. Issue #303.")

    assert "| Madness | **Partly** |" in gdd, (
        "the coverage table no longer marks Madness as partly covered. Marking "
        "it Yes or No is wrong in both directions, and leaving it out of the "
        "table reads as No by omission. Issue #303.")


def test_madness_does_not_take_the_damage_threshold(gdd):
    """The half deliberately NOT applied, which is the whole of option C.

    The threshold exists to stop small hits interrupting constantly. Madness is
    a redirection rather than an interruption, so how hard the hit landed does
    not bear on it.
    """
    assert "it is a redirection" in gdd, (
        "the design document does not say why the damage threshold is the one "
        "rule Madness does not take. Without the reason the next reader makes it "
        "consistent by applying all three. Issue #303.")


def test_a_boss_cannot_be_maddened(gdd):
    """The half that closes a real hole, and the reason this was worth deciding.

    Madness is 3 seconds, the longest hold in the game, and the only one that is
    freely rollable: a 15% suffix on four gear slots. Without boss immunity a
    build stacking it could hold a boss out of its own fight indefinitely.
    """
    assert "A maddened boss is not fighting the player" in gdd, (
        "the design document does not say that a boss cannot be maddened. "
        "Without it a rollable affix removes a boss from its own fight, which is "
        "what this whole section exists to prevent. Issue #303.")

    assert "Subjugate therefore does nothing to a boss" in gdd, (
        "the design document makes bosses immune to Madness without saying what "
        "that costs. Subjugate is a Staff support skill whose whole effect is "
        "Madness, so it does nothing to a boss. Issue #303.")


def test_the_document_says_a_knockdown_is_covered(gdd):
    assert "A knockdown is a hard stop, so it carries all three parts" in gdd, (
        "the design document no longer says a knockdown is covered by the "
        "anti-stun-lock rule. Issue #297.")


def test_the_document_says_a_displacement_is_not_covered(gdd):
    assert "Displacement is not covered, because it does not hold the target still." in gdd, (
        "the design document no longer says displacement is outside the "
        "anti-stun-lock rule. Issue #297.")


def test_the_document_states_what_limits_repeated_displacement(gdd):
    """WHAT THIS USED TO ASSERT. Until 2026-08-05 this was
    test_the_document_does_not_leave_displacement_sounding_unlimited, and it
    checked that the document admitted displacement still needed a limit that
    nobody had chosen — the sentence "This does not mean it should be repeatable
    without limit", pointing at issue #302.

    #302 is answered, so the property to hold is the rule itself. The admission
    would now be a promise the document has already kept."""
    text = unwrapped(gdd)
    assert "limited instead by diminishing distance" in text, (
        "the design document no longer states what limits repeated "
        "displacement. Issue #302 answered it on 2026-08-05: each displacement "
        "within 5 seconds moves the target half as far as the one before.")
    assert "half as far as the one before" in text, (
        "the document names a limit on repeated displacement without saying "
        "what the limit is. The rule is halving. Issue #302.")


def test_the_displacement_rule_reuses_the_stun_immunity_window(gdd):
    """One number, not two. The section already has a 5 second window for stun
    immunity, and the displacement count resets on the same 5 seconds. Reusing
    it is deliberate and the document says so, because a reader who finds two
    5-second windows should know they are the same one rather than a
    coincidence that could drift apart."""
    text = unwrapped(gdd)
    assert "The 5 seconds is the same 5 seconds" in text, (
        "the design document states a 5 second window for the displacement "
        "rule without saying it is the stun immunity window. Two independent "
        "5s are two numbers that can drift. Issue #302.")
    assert f"{dm.STUN_IMMUNITY_SECONDS:.0f} seconds" in text, (
        f"the model's stun immunity window is "
        f"{dm.STUN_IMMUNITY_SECONDS} seconds and the document no longer says "
        f"so where the displacement rule reuses it.")


def test_the_displacement_rule_exempts_no_boss_and_says_why(gdd):
    """The one place this rule deliberately differs from the stun rule above it.
    A boss cannot be stunned at all, because a boss held still is not a fight. A
    boss pushed four meters is still fighting, so the reason does not carry
    across and the exemption is not repeated.

    Without the reason stated, the difference reads as an oversight and the next
    reader adds boss immunity for symmetry."""
    text = unwrapped(gdd)
    assert "no boss exemption" in text, (
        "the design document does not say whether a boss is exempt from the "
        "displacement rule. The stun rule two paragraphs above makes bosses "
        "immune, so silence here reads as an oversight. Issue #302.")
    assert "a boss pushed four meters is still fighting" in text, (
        "the document exempts no boss from the displacement rule without "
        "giving the reason, which is the only thing distinguishing it from the "
        "stun rule's boss immunity. Issue #302.")


def test_the_document_says_why_distance_rather_than_immunity(gdd):
    """CLAUDE.md requires a design decision to cite how the genre does it. Two
    shipped games solved this differently and the document takes the axis from
    one and the escalation from the other, so both belong in the text: Path of
    Exile 2 treats knockback distance as a scalar on both sides, Diablo IV
    escalates a hidden resistance to a hard immunity threshold."""
    text = unwrapped(gdd)
    assert "Why distance rather than immunity" in text, (
        "the design document states the halving rule without saying why it is "
        "a curve rather than the immunity threshold Diablo IV ships. That is "
        "the one real alternative and it needs answering. Issue #302.")
    for game in ("Path of Exile 2", "Diablo IV"):
        assert game in text, (
            f"the document's argument for diminishing distance no longer "
            f"cites {game}. The argument is that the genre has two answers and "
            f"this takes one axis from each.")


def test_the_document_shows_the_rule_prevents_the_failure_it_was_written_for(gdd):
    """A rule with no worked example is a rule nobody can check. The failure
    named on issue #302 was "a target held permanently at the far end of a
    room", and the document does the arithmetic that shows halving prevents
    it."""
    text = unwrapped(gdd)
    assert "cannot produce the failure it was written for" in text, (
        "the design document states the halving rule without showing it stops "
        "the thing it was written to stop. Issue #302 named that thing: a "
        "target held permanently at the far end of a room.")
    assert "4 meters, then 2, then 1" in text, (
        "the worked example is gone. Three displacements inside the window "
        "move a target seven meters in total, which is the arithmetic that "
        "makes the rule checkable. Issue #302.")


class TestTheDisplacementRuleMatchesTheSkillTable:
    """The rule's central argument is a fact about the skill list, so it is read
    from `game/Data/WeaponSkills.csv` rather than asserted.

    The argument is that a hard immunity threshold is unnecessary because no
    displacing skill can be repeated quickly: all of them are Heavy attacks,
    which are slow by design, or Movement skills, which go on cooldown. If a
    displacing skill ever appears in another slot that argument weakens, and
    `docs/DECISIONS.md` says outright that the decision should be re-read when
    it does. These tests are what makes that happen.
    """

    #: The slots a displacing skill may be in for the rule's argument to hold.
    SLOTS_THAT_CANNOT_BE_SPAMMED = {"Heavy", "Movement"}

    def _rows(self):
        import csv
        import pathlib

        root = pathlib.Path(__file__).resolve().parents[2]
        path = root / "game" / "Data" / "WeaponSkills.csv"
        if not path.is_file():
            pytest.skip("the generated weapon skill table is not present")
        with path.open(encoding="utf-8-sig") as handle:
            return list(csv.DictReader(handle))

    def _displacing(self) -> dict[str, str]:
        """Skill name to slot, for skills that push or shove a target.

        Three things say "knock" and are not a displacement, and each is
        excluded for its own reason. "cannot be knocked back" and "immune to"
        are a skill preventing displacement rather than applying it; "knocking
        their weapon aside" was Flaying Lash's disarm, which the War weapon
        skills' slice WS4a reworded to a Weaken (issue #2972), so no row says it
        now and its exclusion below matches nothing; `KNOCKS_DOWN` is the
        knockdown, which the rule above covers instead.
        """
        import re

        out: dict[str, str] = {}
        for row in self._rows():
            text = row["SkillDescription"]
            for found in re.finditer(r"knock\w*", text, re.I):
                before = text[max(0, found.start() - 40):found.start()]
                after = text[found.start():found.start() + 60]
                if re.search(r"cannot be|immune to", before, re.I):
                    continue
                if re.search(r"their weapon", after, re.I):
                    continue
                if re.match(KNOCKS_DOWN, after, re.I):
                    continue
                out[row["SkillName"]] = row["Slot"]
                break
        return out

    def test_some_skill_actually_displaces(self):
        """Guards every test below from passing on an empty set."""
        assert self._displacing(), (
            "no skill in game/Data/WeaponSkills.csv displaces a target any "
            "more, so the displacement rule in the design document governs "
            "nothing. Either a skill was reworded or the rule can go.")

    def test_every_displacing_skill_is_in_a_slot_that_cannot_be_spammed(self):
        """The load-bearing fact. The document argues no hard immunity is
        needed BECAUSE no displacing skill can be repeated quickly. A displacing
        skill in a fast slot makes that argument false, and the halving curve
        may then be too weak."""
        wrong = {name: slot for name, slot in self._displacing().items()
                 if slot not in self.SLOTS_THAT_CANNOT_BE_SPAMMED}
        assert not wrong, (
            f"these displacing skills are outside the Heavy and Movement "
            f"slots: {wrong}. docs/Cataclysm_GDD_v2.md argues that repeated "
            f"displacement needs no immunity threshold because every "
            f"displacing skill is either a slow Heavy attack or a Movement "
            f"skill on cooldown. That argument is now false, and "
            f"docs/DECISIONS.md says the decision should be re-read when it "
            f"is. Issue #302.")

    def test_the_document_states_the_number_of_displacing_skills_it_found(self):
        """The document says "all nine displacing skills". A count in prose goes
        stale silently, so it is checked. Changing the skill list means changing
        the sentence, which is the point."""
        import pathlib
        root = pathlib.Path(__file__).resolve().parents[2]
        gdd = (root / "docs" / "Cataclysm_GDD_v2.md").read_text(encoding="utf-8")
        count = len(self._displacing())
        assert f"all {NUMBER_WORDS[count]} displacing skills" in unwrapped(gdd), (
            f"game/Data/WeaponSkills.csv has {count} displacing skills and "
            f"docs/Cataclysm_GDD_v2.md does not say so. Issue #302.")

    def test_nothing_in_the_game_can_displace_the_player(self):
        """The document claims this, and it is the reason issue #310 exists. If
        an enemy modifier or status effect ever displaces the player, the
        sentence saying nothing does becomes false and #310 is answered."""
        import pathlib
        import re

        root = pathlib.Path(__file__).resolve().parents[2]
        found: dict[str, list[str]] = {}
        for name in ("EnemyModifiers.csv", "StatusEffects.csv"):
            path = root / "game" / "Data" / name
            if not path.is_file():
                continue
            with path.open(encoding="utf-8-sig") as handle:
                hits = [line for line in handle
                        if re.search(r"knock\w*\s+(?:back|aside)", line, re.I)]
            if hits:
                found[name] = hits
        assert not found, (
            f"something can now displace the player: {found}. "
            "docs/Cataclysm_GDD_v2.md says nothing in the game knocks the "
            "player back, which is why Living Pyre, Unstoppable Force and "
            "Forge Stance spend part of their text on immunity to it. Issue "
            "#310 is answered; update the document and delete this test.")


def test_the_decision_log_records_the_displacement_reasoning(gdd):
    """The design document states rules; the reasoning lives in the decision
    log. This one needs it more than most, because the argument rests on a fact
    about the current skill list and a later reader has to be able to see that
    and re-check it."""
    import pathlib
    root = pathlib.Path(__file__).resolve().parents[2]
    log = (root / "docs" / "DECISIONS.md").read_text(encoding="utf-8")
    heading = ("## 2026-08-05 — Repeated displacement is limited by halving its "
               "distance, not by immunity")
    assert heading in log, (
        "docs/DECISIONS.md has no entry for issue #302. The rule is in the "
        "design document; the reasoning belongs here.")
    entry = log[log.index(heading):]
    entry = entry[:entry.index("\n---", 1)] if "\n---" in entry[1:] else entry
    assert "What argues against it" in entry, (
        "the entry records only the case for diminishing distance. Diablo IV "
        "is the one game that actually solved this and it chose a hard "
        "threshold instead, which is a real argument the log should carry.")
    assert "should be re-read" in entry, (
        "the entry does not say under what condition the decision stops "
        "holding. It rests on every displacing skill being in a slow slot, so "
        "that is the condition. Issue #302.")
    assert entry.count("https://") >= 5, (
        "the entry makes claims about three shipped games and cites fewer than "
        "five sources.")
    assert "search result summaries" in entry, (
        "the entry presents its sources without saying none was fetched. "
        "Stating that is the project rule when the evidence is second-hand.")


def test_knockdown_and_stun_share_one_immunity_window(gdd):
    """One each would allow the alternation the window exists to stop."""
    assert "share one window rather than one each" in gdd, (
        "the design document no longer says stun and knockdown share a single "
        "immunity window. Two 3 second holds taken in turn is the failure the "
        "window exists to prevent. Issue #297.")


class TestTheDocumentMatchesTheSkillTable:
    """The split is only right if the skills really do divide that way.

    Read from `game/Data/WeaponSkills.csv`, the generated table of weapon
    skills, so a skill added later with a knockdown longer than the document
    claims makes this fail rather than quietly making the document wrong.
    """

    def _skills(self):
        import csv
        import pathlib

        root = pathlib.Path(__file__).resolve().parents[2]
        path = root / "game" / "Data" / "WeaponSkills.csv"
        if not path.is_file():
            pytest.skip("the generated weapon skill table is not present")
        with path.open(encoding="utf-8-sig") as handle:
            return list(csv.DictReader(handle))

    def _durations(self, pattern: str) -> dict[str, float]:
        import re

        out: dict[str, float] = {}
        for row in self._skills():
            found = re.search(pattern, row["SkillDescription"], re.I)
            if found:
                out[row["SkillName"]] = float(found.group(1))
        return out

    def test_some_skill_actually_knocks_down(self):
        """Guards every test below from passing on an empty set."""
        assert self._durations(KNOCKS_DOWN + r" for ([\d.]+) second"), (
            "no skill in game/Data/WeaponSkills.csv knocks down any more, so "
            "the knockdown half of the anti-stun-lock rule covers nothing. "
            "Either a skill was renamed or the rule can be simplified.")

    def test_the_longest_knockdown_is_longer_than_every_skill_stun(self):
        """The document's argument rests on this, so it is checked, not asserted.

        If every knockdown were shorter than the stuns, leaving it outside the
        rule would be arguable. It is not: the longest hold in the game is a
        knockdown, which is what "the longest hold in the game is the one
        nothing limits" says.

        THIS ASKED FOR THE SHORTEST KNOCKDOWN UNTIL 2026-11-24, when the Death
        skills (issue #2885) brought Open Grave's 1 second and Last Toll's 1.5,
        no longer than Shield Bash's 1.5 second stun. The rule covers them as it
        covers a stun of the same length, and the document says so beside the
        Ultimates; the shortest is still held to the 0.75 second floor by the
        test below.
        """
        knockdowns = self._durations(KNOCKS_DOWN + r" for ([\d.]+) second")
        stuns = self._durations(r"stun\w*[^.]*?for ([\d.]+) second")
        assert stuns, "no skill states a stun duration any more"
        assert max(knockdowns.values()) > max(stuns.values()), (
            f"knockdowns run {sorted(knockdowns.values())} and skill stuns run "
            f"{sorted(stuns.values())}. The design document argues a knockdown "
            "must be covered by the anti-stun-lock rule because it is the "
            "longest hold in the game. That is no longer true. Issue #297.")

    def test_the_document_names_every_ultimate_whose_knockdown_outlasts_the_stuns(
            self, gdd):
        """The document lists them, and a list in prose goes stale silently: it
        named two until 2026-12-21, when the table held four and the two Void
        Ultimates made six. Read from the cell and not from the sentence,
        because The Gathering's says "cannot rise for 2 seconds"."""
        import re

        longest_stun = max(self._durations(
            r"stun\w*[^.]*?for ([\d.]+) second").values())
        outlasting = {}
        for row in self._skills():
            cell = dict(part.split("=", 1) for part in
                        (row["ShapeParams"] or "").replace("; ", ";").split(";")
                        if "=" in part)
            seconds = float(cell.get("ForcedMovementDuration", 0))
            if (row["Slot"] == "Ultimate" and seconds > longest_stun
                    and "Knockdown" in cell.get("ForcedMovement", "")):
                outlasting[row["SkillName"]] = seconds
        assert outlasting, "no Ultimate knocks down for longer than a stun"

        said = re.search(r"([A-Z]\w+) Ultimates knock down for longer than every "
                         r"stun any skill grants.*?(?=\. )", unwrapped(gdd))
        assert said, "the document no longer lists the longest knockdowns"
        count = len(outlasting)
        assert said.group(1).lower() == NUMBER_WORDS.get(count, str(count)), (
            f"the document says {said.group(1)} and the table has {outlasting}")
        missing = [name for name in outlasting if name not in said.group(0)]
        assert not missing, (
            f"docs/Cataclysm_GDD_v2.md lists the Ultimates whose knockdown is "
            f"longer than every stun and does not name {missing}.")

    def test_no_knockdown_is_shorter_than_the_blunt_sub_type_stun(self):
        """0.75s is the shortest designed hold. A knockdown under it would be a
        different kind of effect and would need its own paragraph."""
        knockdowns = self._durations(KNOCKS_DOWN + r" for ([\d.]+) second")
        assert min(knockdowns.values()) >= dm.INCIDENTAL_STUN_SECONDS

    def test_displacement_and_knockdown_are_different_skills(self):
        """If one skill did both, the document would need to say which wins."""
        import re

        both = [row["SkillName"] for row in self._skills()
                if re.search(KNOCKS_DOWN + " for", row["SkillDescription"], re.I)
                and re.search(r"knock\w*\s+(?:them\s+|enemies\s+)?back",
                              row["SkillDescription"], re.I)]
        assert not both, (
            "these skills both displace and knock down, and the design document "
            f"treats those as separate effects with opposite rules: {both}. "
            "Issue #297.")
