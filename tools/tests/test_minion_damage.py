"""What a minion is, stated in the design and checked against the data.

WHAT THIS USED TO ASSERT. Until issue #209 this file checked two numbers: that
`docs/Cataclysm_GDD_v2.md`, the main design document, stated a minion's attack
dealt 30% of its summoner's weapon damage once per second, and that
`game/Source/Cataclysm/AbilitySystem/CataclysmMinion.h` held the same two figures
in `DamagePercentOfSummoner` and `AttackIntervalSeconds`. It existed because
issue #165 found the code carried 25 with a comment admitting the number was a
judgement rather than a design figure.

**Both of those design figures have been reversed and the test could not survive
unchanged.** The project owner ruled that each minion skill gets its own stats,
that base scaling comes from a primary attribute rather than from the summoner's
weapon damage, and that minion affixes exist on gear.

WHY THE REPLACEMENT IS A STRONGER GUARD THAN WHAT IT REPLACES. The old test could
see two numbers in one paragraph. It could not see that the paragraph was already
false. The design justified its rule "for two skills", and
`game/Data/WeaponSkills.csv` holds SIX skills tagged `Type.Minion`. Two of those
six state their own health and attack rate in their descriptions -- a bolt turret
has 200 health and fires every 1.6 seconds, a ballista has 500 health and fires
every 2.1 seconds -- which the rule of "once per second, no stats of its own"
contradicted outright. Nothing noticed for a year.

So this file now checks the design against the data rather than against one
constant: the counts it claims, the two minion stat blocks it quotes, and the
enchantment it names as the one exception to the blocking rule.

WHAT HAS SINCE BEEN BUILT, AND WHAT HAS NOT. This file used to say the four
constants in `CataclysmMinion.h` were all behind the design and could not be
changed in the same work. Three of them were never behind it: `DefaultReachCm`,
`DefaultNoticeRadiusCm` and `DefaultAttackIntervalSeconds` are fallbacks that
`ACataclysmMinion::Spawn` overwrites from the minion type row. The fourth,
`DamagePercentOfSummoner`, was the rule, became a fallback for a minion
summoned with no type name, and was deleted on 2026-09-17 when the project
owner ruled that fallback a bug: a minion's blow carries the minion's own
numbers and none of its summoner's. A minion with no type row now deals
nothing, and the generator refuses a summoning row that names no type.

A minion now takes its own base health and damage from `game/Data/MinionTypes.csv`
and raises both by its summoner's level, which is the second of the three channels
the decision of 2026-08-06 allows. The third -- increased damage from one primary
attribute declared per minion type -- was built for issue #340 on 2026-11-02.
`test_a_minion_takes_its_own_health_and_damage_from_its_type_row` guards the
second and `test_the_attribute_channel_is_built` the third.
"""

from __future__ import annotations

import csv
import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DESIGN_DOC = REPO_ROOT / "docs" / "Cataclysm_GDD_v2.md"
MINION_HEADER = (
    REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmMinion.h"
)
MINION_SOURCE = (
    REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmMinion.cpp"
)
WEAPON_SKILLS = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"


def _without_comments(source: str) -> str:
    """C++ source with its comments removed, for a check that means "reads".

    A NAME IN A COMMENT IS NOT A READ. This file's attribute-channel test
    asks whether engine code loads and reads `MinionScaling.csv`, and several
    files name it in prose. Searching the raw text would find a reader in a
    comment that says the table is read, and pass with the read deleted.

    CRUDE ON PURPOSE. It does not understand strings that contain comment
    markers, and it does not need to: the asset path it looks for contains
    neither `//` nor `/*`, and a false ABSENCE here fails the test loudly
    rather than passing it.
    """
    without_blocks = re.sub(r"/\*.*?\*/", " ", source, flags=re.S)
    return re.sub(r"//[^\n]*", " ", without_blocks)


ENCHANTMENTS = REPO_ROOT / "game" / "Data" / "EnchantmentsPositive.csv"

#: The paragraph that opens the minion rules.
SECTION_START = "**Every minion type has its own stats.**"

#: Where the minion rules stop, so a match cannot wander into the next topic.
SECTION_ENDS_AT = "**The Shape column is deliberately separate"


def unwrapped(text: str) -> str:
    """One long line, so a matched sentence survives being re-wrapped."""
    return " ".join(text.split())


@pytest.fixture(scope="module")
def section() -> str:
    """The minion rules of the design document, and only those."""
    text = DESIGN_DOC.read_text(encoding="utf-8")
    start = text.find(SECTION_START)
    if start == -1:
        pytest.fail(
            f"{DESIGN_DOC.name} no longer contains a paragraph beginning "
            f"{SECTION_START!r}. The design must state what a minion is; see "
            f"issues #165 and #209."
        )
    end = text.find(SECTION_ENDS_AT, start)
    return text[start : end if end != -1 else len(text)]


@pytest.fixture(scope="module")
def minion_skills() -> list[dict]:
    """Every row of the weapon skill table tagged as producing a minion."""
    with WEAPON_SKILLS.open(encoding="utf-8-sig") as handle:
        return [row for row in csv.DictReader(handle)
                if "Type.Minion" in (row.get("Tags") or "")]


# --------------------------------------------------------------------------
# The rule the design now states
# --------------------------------------------------------------------------

def test_a_minion_has_its_own_stats(section):
    """The reversal itself. Issue #209."""
    collapsed = unwrapped(section)
    assert "Every minion type has its own stats" in collapsed
    assert "A minion is not a percentage of its summoner" in collapsed


def test_the_three_channels_are_named(section):
    """The inheritance split is the whole design. If the document stops naming
    all three, someone implementing it has to guess, which is what produced the
    30% figure this replaced.

    THE COUNT IS CHECKED AS WELL AS THE NAMES, because they can disagree: an
    edit that changes "three channels" to "two" while leaving the table of three
    intact is exactly the kind of half-done change that reads as deliberate.
    """
    collapsed = unwrapped(section)
    assert "exactly three channels" in collapsed, (
        f"{DESIGN_DOC.name} no longer says a minion reaches its summoner "
        f"through exactly three channels. Issue #209.")
    for channel in ("Its side", "the summoner's **level**",
                    "One **primary attribute**"):
        assert channel in collapsed, (
            f"{DESIGN_DOC.name} no longer names {channel!r} as one of the three "
            f"channels a minion reaches its summoner through. Issue #209.")


def test_everything_else_is_blocked(section):
    """A blocklist that stops naming what it blocks is not a rule. Weapon damage
    is the reversal itself and must be in the list.

    THE SENTENCE IS SLICED OUT FIRST. Searching the whole section for "weapon
    damage" passes on the paragraph that explains what was reversed, which
    quotes the old rule, so dropping weapon damage from the blocklist was not
    caught. The blocklist has to be checked against itself.
    """
    collapsed = unwrapped(section)
    opening = "**Everything else is blocked unless a modifier says"
    start = collapsed.find(opening)
    assert start != -1, (
        f"{DESIGN_DOC.name} no longer states that everything not named is "
        f"blocked. Issue #209.")
    blocklist = collapsed[start:collapsed.find(".", collapsed.find("does not", start))]
    for blocked in ("weapon damage", "attack speed", "critical strike",
                    "resistances", "cooldown reduction"):
        assert blocked in blocklist, (
            f"{DESIGN_DOC.name} no longer lists {blocked!r} among the things a "
            f"minion does not take from its summoner. The blocklist read:\n"
            f"{blocklist}\nIssue #209.")


def test_the_double_scaling_reason_is_stated(section):
    """WHY the attribute route was chosen, not only that it was. Without the
    reason, a later edit that puts minion damage back on weapon damage while
    keeping minion affixes would look harmless."""
    collapsed = unwrapped(section)
    assert "scaled them twice from one investment" in collapsed, (
        f"{DESIGN_DOC.name} no longer explains that scaling from an attribute "
        f"is what stops minions being scaled twice by one investment. That is "
        f"the reason the reversal is safe. Issue #209.")


def test_count_is_an_enchantment_and_never_an_affix(section):
    """The single highest-impact minion modifier in the genre. The design has to
    say where it lives and why, or it will be proposed as an affix."""
    collapsed = unwrapped(section)
    assert "It is never an affix" in collapsed
    assert "eight ring slots" in collapsed, (
        f"{DESIGN_DOC.name} no longer gives the reason count cannot be an "
        f"affix. There are eight ring slots, so a '+1 minion' suffix would be "
        f"eight from rings alone. Issue #209.")


# --------------------------------------------------------------------------
# The design is checked against the data, which is what the old test could not do
# --------------------------------------------------------------------------

def test_the_document_no_longer_says_there_are_two_minion_skills(
        section, minion_skills):
    """THE CLAIM THAT MADE THE OLD RULE LOOK REASONABLE. It said a minion stat
    family was not wanted "for two skills". There are fourteen: five until the
    Death skills of issue #2885 were entered on 2026-11-24, nine of them Death's,
    each counted by its tags whether or not its shape is built yet."""
    assert len(minion_skills) == 14, (
        f"{WEAPON_SKILLS.name} now has {len(minion_skills)} skills tagged "
        f"Type.Minion rather than 14. The design document quotes the count; "
        f"update both together.")
    assert "There are fourteen" in unwrapped(section), (
        f"{DESIGN_DOC.name} no longer states how many minion skills there are. "
        f"The count is the evidence that the retired rule was wrong.")


@pytest.mark.parametrize(
    "skill_name,health,interval",
    [("Bolt Turret", 200, 1.6), ("Ballista", 500, 2.1)],
)
def test_the_two_stat_blocks_the_document_quotes_are_in_the_data(
        section, minion_skills, skill_name, health, interval):
    """The document says these two minions already had stats of their own, which
    is its evidence that the old rule was false. Read out of the skill table
    rather than trusted, because a quoted number is exactly what goes stale."""
    row = next((r for r in minion_skills if r["SkillName"] == skill_name), None)
    assert row is not None, (
        f"{WEAPON_SKILLS.name} no longer has a Type.Minion skill called "
        f"{skill_name!r}, which {DESIGN_DOC.name} quotes.")
    description = row["SkillDescription"]
    assert f"{health} HP" in description, (
        f"{skill_name} no longer states {health} health in "
        f"{WEAPON_SKILLS.name}. {DESIGN_DOC.name} quotes that figure as "
        f"evidence that minions already had stats of their own.")
    assert re.search(rf"every {interval:g} second", description), (
        f"{skill_name} no longer states an interval of {interval:g} seconds in "
        f"{WEAPON_SKILLS.name}.")

    collapsed = unwrapped(section)
    assert f"{health} health" in collapsed
    assert f"every {interval:g} seconds" in collapsed


def test_the_named_inheritance_exception_actually_exists(section):
    """THE TRAP THIS AVOIDS. A blanket zero-inheritance rule would contradict
    the enchantment table on the day it was written, because one enchantment
    already grants partial inheritance. The design names it as the exception, so
    the name has to be real."""
    quoted = "Summoned minions inherit 10%-25% of your armor and resistances"
    assert quoted in unwrapped(section), (
        f"{DESIGN_DOC.name} no longer names the one enchantment that is an "
        f"exception to the blocking rule. Without it the document and "
        f"{ENCHANTMENTS.name} disagree. Issue #209.")
    assert quoted in ENCHANTMENTS.read_text(encoding="utf-8"), (
        f"{ENCHANTMENTS.name} no longer contains {quoted!r}, which "
        f"{DESIGN_DOC.name} names as the single exception to the rule that "
        f"nothing crosses from summoner to minion.")


def test_the_reserve_enchantment_the_rule_depends_on_exists():
    """The design says gear changes how many minions a pool holds only through
    enchantments on the reserve. If none exist, that has no lever on gear at all
    and the rule is empty.

    IT ASKED FOR A COUNT ENCHANTMENT UNTIL ISSUE #2787, whose branch B carried
    out the owner's ruling of 2026-11-20: no count has a cap, and the count
    enchantment became "Your minions reserve 15%-30% reduced Fervour"."""
    text = ENCHANTMENTS.read_text(encoding="utf-8")
    found = [line for line in text.splitlines()
             if "Your minions reserve" in line and "reduced Fervour" in line]
    assert found, (
        f"{ENCHANTMENTS.name} has no enchantment that lowers what minions "
        f"reserve. {DESIGN_DOC.name} states gear changes how many minions a "
        f"pool holds only through enchantments on the reserve, so without one "
        f"the archetype cannot scale its numbers from gear at all.")


# --------------------------------------------------------------------------
# The gap that is recorded rather than hidden
# --------------------------------------------------------------------------

def test_a_minion_takes_its_own_health_and_damage_from_its_type_row():
    """The half of the minion model that is now built, guarded so it cannot go
    back quietly.

    WHAT THIS REPLACES, AND WHY IT COULD NOT STAY. This was
    `test_the_code_is_recorded_as_behind_the_design`, and it recorded a gap
    rather than checking anything. Its stated reason was that the constants
    "cannot be changed in the same work, because `Build.bat` refuses to run
    while the Unreal editor is open". They have now been changed and compiled,
    so that reason is no longer true and the test could not be left saying it.

    IT ALSO CHECKED A NAME THAT WAS NEVER STALE. The old list was
    `DamagePercentOfSummoner` and `AttackIntervalSeconds`, and the second
    matched as a SUBSTRING of `DefaultAttackIntervalSeconds` -- a fallback that
    `ACataclysmMinion::Spawn` overwrites from the type row, and has for as long
    as the type table has existed. Half of what this test reported as behind the
    design was already correct when it was written.

    WHAT IS CHECKED NOW. `ACataclysmMinion::Spawn` reads all four scaling
    columns out of the minion type row, which is the second of the three
    channels the decision of 2026-08-06 (issue #209) allows a minion to reach
    its summoner through: "its base health and damage raised by the summoner's
    level".
    """
    source = MINION_SOURCE.read_text(encoding="utf-8")
    missing = [column for column in ("BaseHealth", "HealthPerLevel",
                                     "BaseDamage", "DamagePerLevel")
               if f"Type->{column}" not in source]
    assert not missing, (
        f"{MINION_SOURCE.name} no longer reads {', '.join(missing)} from the "
        f"minion type row, so a minion has stopped taking its own health or "
        f"damage from {WEAPON_SKILLS.parent.name}/MinionTypes.csv. The decision "
        f"of 2026-08-06 (issue #209) states a minion scales through its own "
        f"base figures raised by the summoner's level.")


#: The asset the attribute channel loads, as the engine names it.
MINION_SCALING_ASSET = "/Game/Data/DT_MinionScaling.DT_MinionScaling"

#: The Unreal tests that exercise the channel, in
#: `game/Source/Cataclysm/Tests/CataclysmMinionAttributeTests.cpp`. Named here
#: so that deleting one is noticed by a run that does not build the engine.
ATTRIBUTE_CHANNEL_TESTS = (
    "Cataclysm.MinionStats.SpiritRaisesAnImpsBlowByOnePercentAPoint",
    "Cataclysm.MinionStats.TheSummonersSpiritIsReadWithItsGearNotItsPointsAlone",
    "Cataclysm.MinionStats.SpiritAndIncreasedMinionDamageAddRatherThanMultiply",
    "Cataclysm.MinionStats.AgilityRaisesAMachineAndNotAnImp",
    "Cataclysm.MinionStats.SpiritRaisesAThrallsBlowAndItsExplosionAndAgilityDoesNot",
    "Cataclysm.MinionStats.TheMinionScalingTableGivesOneTagScopedIncreasePerRow",
)


def test_the_attribute_channel_is_built():
    """The third channel, built for issue #340, guarded so it cannot go back quietly.

    The decision of 2026-08-06 (issue #209) allows a minion to reach its
    summoner through three things and no others: its side, its base health and
    damage raised by the summoner's level, and INCREASED DAMAGE FROM ONE PRIMARY
    ATTRIBUTE DECLARED PER MINION TYPE. `game/Data/MinionScaling.csv` states the
    third -- Spirit for a `Minion.Creature`, Agility for a `Minion.Machine`, one
    percent a point -- and `UCataclysmPlayerClassStats::ApplyTo` turns each row
    into a tag-scoped increase on the summoner's `minion_damage` line.

    WHAT THIS REPLACES. It was `test_the_attribute_channel_is_recorded_as_still_missing`,
    a tripwire that passed while no engine code named the table and failed,
    asking to be rewritten, the day one did. That day was 2026-11-02.

    WHAT IS CHECKED. That engine code outside the tests loads the table's asset
    and reads its rows, in code rather than in a comment; and that the Unreal
    tests which measure the channel still exist. The behaviour itself is
    measured by those tests, which a Python run cannot execute; this keeps the
    wiring and the tests from being deleted by a change that never builds.
    """
    scaling = WEAPON_SKILLS.parent / "MinionScaling.csv"
    assert scaling.is_file() and scaling.read_text(encoding="utf-8").strip(), (
        f"{scaling.name} is missing or empty, so the attribute channel has no "
        f"data to read. Issue #340.")

    engine = REPO_ROOT / "game" / "Source"
    code = {
        path.relative_to(REPO_ROOT).as_posix(): _without_comments(
            path.read_text(encoding="utf-8", errors="replace"))
        for path in engine.rglob("*.cpp")
        if "/Tests/" not in path.as_posix()}

    loaders = sorted(name for name, text in code.items()
                     if MINION_SCALING_ASSET in text)
    assert loaders, (
        f"no engine file outside the tests names {MINION_SCALING_ASSET} in "
        f"code, so nothing loads game/Data/MinionScaling.csv and a summoner's "
        f"Spirit and Agility reach no minion. The third channel the decision "
        f"of 2026-08-06 (issue #209) allows has gone. Issue #340.")

    readers = sorted(name for name, text in code.items()
                     if "FCataclysmMinionScalingRow" in text)
    assert readers, (
        "no engine file outside the tests reads FCataclysmMinionScalingRow in "
        "code, so the table may be loaded but its rows are turned into "
        "nothing. Issue #340.")

    tests = (engine / "Cataclysm" / "Tests" / "CataclysmMinionAttributeTests.cpp")
    text = tests.read_text(encoding="utf-8") if tests.is_file() else ""
    missing = [name for name in ATTRIBUTE_CHANNEL_TESTS if f'"{name}"' not in text]
    assert not missing, (
        f"{tests.name} no longer registers {', '.join(missing)}, so nothing "
        f"measures that part of the attribute channel. Issue #340.")


def test_the_retired_rule_is_not_stated_as_current(section):
    """Kept out by the BOLD form it was written in, not by the words.

    The document quotes the retired rule in plain prose when it explains what
    was reversed, and it should: a reader needs to know what changed. What must
    not come back is the rule ASSERTED. It was asserted in bold -- "deals **30%
    of its summoner's weapon damage**, and it attacks **once per second**" --
    and the explanation of the reversal does not use bold, so the markers are
    what tell the two apart.
    """
    collapsed = unwrapped(section)
    for phrase in ("**30% of its summoner's weapon damage**",
                   "**once per second**",
                   "does not have and does not want"):
        assert phrase not in collapsed, (
            f"the reversed rule is stated as current in {DESIGN_DOC.name}: "
            f"{phrase!r}. Issue #209 replaced it. Quoting it in prose while "
            f"explaining the reversal is fine; asserting it is not.")


def test_the_reversal_says_what_it_reversed(section):
    """The other half of the test above. A document that silently drops a rule
    leaves anyone holding the old one with no way to find out."""
    collapsed = unwrapped(section)
    assert "This reverses the rule this document used to state" in collapsed
    assert "30% of its summoner's weapon damage" in collapsed, (
        f"{DESIGN_DOC.name} no longer says what the old rule was, so a reader "
        f"who knows the 30% figure cannot tell it has been replaced.")


# ---------------------------------------------------------------------------
# Which attribute a minion scales from. Issue #335.
# ---------------------------------------------------------------------------
#
# The project owner answered on 2026-08-14 with "that will depend on the
# minion", so the attribute is a per-type choice rather than one global one.
# Spirit for summoned creatures, Agility for deployed machines, 1.0% increased
# minion damage per point.


#: The two families and their attributes, as the design states them.
SCALING_ATTRIBUTES = {"Spirit": "Summoned creatures", "Agility": "Deployed machines"}

#: Attributes considered and rejected, with the stat that made each compound.
#: Named in the tests so a future change that quietly adopts one is caught.
REJECTED_ATTRIBUTES = ("Efficacy", "Ferocity")


def test_the_attribute_is_chosen_per_minion_type(section):
    """The answer itself, and the part a reader would otherwise get wrong.

    Everything else about minions in this design is uniform across types, so a
    single global attribute is the assumption somebody arrives with.
    """
    assert "chosen per minion type, not once for all minions" in section, (
        "the minion section does not say whether the scaling attribute is one "
        "choice for all minions or one per type. It is per type. Issue #335.")

    # THE TABLE ROW, NOT THE BARE WORD. Proving this guard showed that checking
    # for "Agility" alone could not fail: the section names it again in the
    # paragraph explaining why it was chosen, and again in the unsettled-list
    # paragraph, so deleting the table row left the test passing.
    for family, types, attribute in (
            ("Summoned creatures", "Lesser imp, mote of living fire", "Spirit"),
            ("Deployed machines", "Bolt turret, ballista, spike trap", "Agility")):
        row = f"| {family} | {types} | **{attribute}** |"
        assert row in section, (
            f"the minion section's scaling table has no row giving {family.lower()} "
            f"the attribute {attribute}. Expected: {row}  Issue #335.")


def test_the_rate_is_stated_and_derived(section):
    """A number with no derivation beside it gets retuned by guess."""
    # THE WHOLE SENTENCE. Proving this guard showed that the bare phrase appears
    # twice in the section -- once here and once in the paragraph recording that
    # the question is answered -- so deleting one copy left the test passing.
    # That is the same trap that has caught a check in this project before.
    assert "**Each grants 1.0% increased minion damage per point**" in section, (
        "the minion section names the scaling attributes without stating what a "
        "point is worth in the sentence that defines it. It is 1.0% increased "
        "minion damage per point. Issue #335.")

    assert "no critical strike layer to compound with" in section, (
        "the minion section states 1.0% per point without the reasoning that "
        "put it at the top of the band between Ferocity and Efficacy. A rate "
        "with no derivation is a rate somebody changes by feel. Issue #335.")


def test_the_test_that_picked_them_is_stated(section):
    """Otherwise the choice reads as flavour and the next attribute is picked
    by flavour too."""
    assert "whether the attribute's existing stats *multiply* the new one" in section, (
        "the minion section names two attributes without saying what test chose "
        "them. It is whether the attribute's existing stats multiply minion "
        "damage. Issue #335.")

    for rejected in REJECTED_ATTRIBUTES:
        assert rejected in section, (
            f"the minion section does not record that {rejected} was considered "
            f"and rejected. Both were rejected for compounding, and a reader who "
            f"does not know that will propose one of them again. Issue #335.")


def test_the_slot_cost_is_stated_rather_than_discovered(section):
    """Both attributes roll on defensive and mobility slots, so a minion build
    cannot get its scaling attribute on an offensive piece. That is deliberate
    and the document has to say so, or it reads as an oversight."""
    assert "archetype's cost" in section, (
        "the minion section does not say that a minion build gets its scaling "
        "attribute only on defensive and mobility slots. That is the trade the "
        "archetype makes and it looks like a mistake if unstated. Issue #335.")

    assert "neither slot list is being widened" in section, (
        "the minion section does not rule out widening Spirit's or Agility's "
        "slot lists, which would hand every energy shield and evasion build new "
        "offensive slots to serve six skills. Issue #335.")


def test_the_unsettled_list_no_longer_carries_the_answered_questions(section):
    """A tracked-open list that keeps a settled item teaches people to skim it.

    Two remain: the minion affixes (#337) and the deployable skill rows (#338).
    Two have left it. The attribute question was answered first (#335), and the
    per-type base health and damage went into `game/Data/MinionTypes.csv` with
    issue #336.
    """
    assert "Two numbers are not settled" in section, (
        "the minion section still says three or four numbers are unsettled. "
        "The attribute question and the per-type stat blocks are both "
        "answered, so two remain. Issues #335 and #336.")

    assert "are now answered rather than dropped" in section, (
        "the minion section dropped items from its unsettled list without "
        "saying they were answered, so a reader cannot tell whether they were "
        "decided or lost. Issues #335 and #336.")

    assert "MinionTypes.csv" in section, (
        "the minion section says the per-type numbers are settled without "
        "naming the generated table that holds them. Issue #336.")
