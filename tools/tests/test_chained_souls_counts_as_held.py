"""Fervour counted as held: which readings of the amount held add Chained Souls' share, and which do not.

WHY THIS EXISTS. The Death trees' slice C3e (2026-11-25). Chained Souls says "8% per point of the Fervour your minions,
gadgets and traps hold back counts as Fervour you hold, for everything that counts Fervour held". The coordinating
session ruled that it counts for every reading of the amount held and NOT for whether the bar is full, nor for what
Phylactery spent (a spend deleted by the Soul Collector tree's slice 8a, 2026-12-20). The share is
`FCataclysmStatConditions::ClassResourceCountedAsHeld`, filled once a conditions fill from the reserve, and the
readings add it through `UCataclysmStatPipeline::FervourHeldCounted`.

AND LOW LIFE since the owner's Masochist tree edit of 2026-12-21: "the first 100 Fervour you hold count twice for
everything that counts the Fervour you hold. What you can spend, and when your Fervour is full, do not change." The same
field carries it, so what counts one counts both. Six readers of the amount held read the pool alone until then: the
complement of "above", the scale above half the bar, Carnage's kill, the share Colossus's cast deals, Blood for Blood, and
the skills that count Fervour.

WHAT IS ASSERTED. Read from the C++ with comments removed, because continuous integration compiles no C++: the
readings of the amount held and the Fervour thresholds use the counted figure; the full bar
reads the pool alone; the share is filled from the reserve, and Low Life's count after it.
`Cataclysm.FervourCounted.` and `Cataclysm.MasochistTreeEdit.` check the behaviour in the engine.
"""

from __future__ import annotations

import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem"


def code_only(text: str) -> str:
    """The source with block and line comments blanked, so a name in prose is not read as code."""
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    return re.sub(r"//[^\n]*", " ", text)


def read(name: str) -> str:
    return code_only((SOURCE / name).read_text(encoding="utf-8"))


def body_of(code: str, signature: str) -> str:
    start = code.index(signature)
    return code[start:code.index("\n}\n", start)]


def case_of(code: str, label: str) -> str:
    """The text of one `case` of `ConditionHolds`, up to the next `case`."""
    start = code.index(f"case ECataclysmStatCondition::{label}:")
    return code[start:code.index("case ECataclysmStatCondition::", start + 10)]


def scale_case_of(code: str, source: str) -> str:
    """The text of the one `case` of a scale that does something: a label that only shares the next label's body is not it."""
    label = f"case ECataclysmStatScale::{source}:"
    found = []
    start = code.find(label)
    while start >= 0:
        text = code[start + len(label):code.index("case ECataclysmStatScale::", start + len(label))]
        if text.strip():
            found.append(text)
        start = code.find(label, start + len(label))
    assert len(found) == 1, f"re-read this check: {len(found)} cases of the scale {source} have a body"
    return found[0]


COUNTED = "UCataclysmStatPipeline::FervourHeldCounted(State)"

#: Reading the pool itself. Asking only whether a character HAS the pool is no reading, which Carnage's kill does first.
READS_THE_POOL = re.compile(
    r"GetNumericAttribute\(\s*(?:Resource\b|UCataclysmClassResourceAttributeSet::GetClassResourceAttribute\(\))")


def test_every_reading_of_the_amount_held_counts_the_share():
    pipeline = read("CataclysmStatPipeline.cpp")
    for label in ("ClassResourceAbovePercent", "ClassResourceAtOrBelowPercent", "ClassResourcePointsAtLeast",
                  "ClassResourcePointsBelow"):
        assert COUNTED in case_of(pipeline, label), f"{label} reads the pool without Chained Souls' share"
    for source in ("PerPointOfClassResourceHeld", "PerPointOfClassResourceAboveHalf"):
        assert COUNTED in scale_case_of(pipeline, source), (
            f"the scale {source} reads the pool without Chained Souls' share")


#: Each function outside the pipeline that counts the Fervour held, by its file. `FervourCountedAsHeld` answers all of them.
COUNTING_READERS = (
    ("CataclysmStacks.cpp", "bool UCataclysmStacks::NoteEnemyKilled("),
    ("CataclysmAbilitySystemComponent.cpp", "float UCataclysmAbilitySystemComponent::ColossusShare("),
    ("CataclysmAbilitySystemComponent.cpp", "void UCataclysmAbilitySystemComponent::ReflectBloodForBlood("),
    ("CataclysmSkillTemplate.cpp", "float UCataclysmSkillTemplate::FervourHeldBy("),
)


def test_every_reader_outside_the_pipeline_counts_what_counts_as_held():
    for name, signature in COUNTING_READERS:
        body = body_of(read(name), signature)
        assert "FervourCountedAsHeld()" in body, f"{signature} does not count what counts as held"
        assert not READS_THE_POOL.search(body), f"{signature} reads the pool alone"


def test_the_check_above_knows_a_reading_of_the_pool():
    """THE CONTROL: the two ways the readers were written until 2026-12-21."""
    assert READS_THE_POOL.search("AbilitySystem->GetNumericAttribute(Resource)\n\t\t<= CarnageClassResourceAbove")
    assert READS_THE_POOL.search(
        "GetNumericAttribute(\n\tUCataclysmClassResourceAttributeSet::GetClassResourceAttribute())")
    assert not READS_THE_POOL.search("AbilitySystem->HasAttributeSetForAttribute(Resource)")


def test_the_full_bar_and_phylactery_read_the_pool_alone():
    """THE CONTROL, and the ruling's other half."""
    pipeline = read("CataclysmStatPipeline.cpp")
    # THE CASE IN `ConditionHolds`, found by the line that works out what the bar can hold: the label's first two
    # occurrences are in `ConditionTakesAValue` and `WhatConditionDependsOn`.
    fillable = pipeline.index("const float Fillable")
    start = pipeline.rindex("case ECataclysmStatCondition::ClassResourceAtMaximum:", 0, fillable)
    full = pipeline[start:pipeline.index("case ECataclysmStatCondition::", fillable)]
    assert "FervourHeldCounted" not in full, "the full bar counts Chained Souls' share"
    assert "State.ClassResourceHeld >= Fillable" in full, "re-read this check: the full bar's comparison moved"
    # PHYLACTERY'S OLD SAVE, which spent the pool alone, was deleted by the Soul Collector tree's slice 8a
    # (2026-12-20); this half checked it until then, and the name is kept because docs/DECISIONS.md cites it. Its
    # revival asks `FervourBarIsFull`, the full bar Full Lantern also asks, which reads the pool alone too: the reserve
    # shortens the bar, and the share is not added to what is held.
    asc = read("CataclysmAbilitySystemComponent.cpp")
    bar = body_of(asc, "bool UCataclysmAbilitySystemComponent::FervourBarIsFull(")
    assert "FervourHeldCounted" not in bar and "ReservedFervourCountedAsHeld" not in bar, (
        "FervourBarIsFull counts Chained Souls' share, so Phylactery and Full Lantern fill the bar early")
    assert "Held >= Fillable" in bar, "re-read this check: FervourBarIsFull's comparison moved"


def test_the_share_is_filled_from_the_reserve_and_tolling_count_counts_it():
    asc = read("CataclysmAbilitySystemComponent.cpp")
    fill = body_of(asc, "FCataclysmStatConditions UCataclysmAbilitySystemComponent::CurrentConditions(")
    assert "State.ClassResourceCountedAsHeld = ReservedFervourCountedAsHeld(State.ClassResourceReserved)" in fill
    assert fill.index("State.ClassResourceReserved =") < fill.index("State.ClassResourceCountedAsHeld ="), (
        "the share is worked out before the reserve it is a share of")
    # TOLLING COUNT (issue #2951) READS THE CONDITIONS' OWN ANSWER, which the fill above works out on the Fervour counted
    # as held, so Chained Souls' share counts for it. Long Shadow's record, which this checked until then, was retired.
    raised = body_of(asc, "int32 UCataclysmAbilitySystemComponent::RaiseFervourThresholdsReached(")
    assert "CurrentConditions().FervourThresholdsReached" in raised, "Tolling Count does not count Chained Souls' share"
    # LOW LIFE'S COUNT IS ADDED AFTER THE SHARE AND BEFORE THE THRESHOLDS, and evaluated on the readings in hand: asking for
    # the stat there would fill the conditions again, without end.
    twice = fill.index("StatInputs.Find(FName(FervourCountsTwiceStat))")
    assert fill.index("State.ClassResourceCountedAsHeld =") < twice < fill.index("State.FervourThresholdsReached ="), (
        "Low Life's count is not between Chained Souls' share and the thresholds that count both")
    assert "FervourCountsTwiceStat), FGameplayTagContainer()" not in fill, "Low Life's stat is asked while filling"
    share = body_of(asc, "float UCataclysmAbilitySystemComponent::ReservedFervourCountedAsHeld(")
    assert "StatWithNoReading(" in share and "StatForSkill(" not in share, (
        "Chained Souls' stat is asked through the pipeline while the conditions are filled")
