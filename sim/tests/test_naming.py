"""Tests for what a dropped item is called, in `sim/cataclysm_sim/naming.py`.

WHAT THESE GUARD:

1. The format the project owner asked for, on a real rolled item rather than a
   hand-built one.

2. That the name is stable. The same item must be called the same thing every
   time it is looked at, which needs a tie-break the obvious implementation does
   not have.

3. That an item with no suffix affix is named without a dangling "of".

4. That the module's import-time checks can actually fail.
"""

from __future__ import annotations

import random

import pytest

from cataclysm_sim import affixes as af
from cataclysm_sim import loot, naming


def an_item(slot="Chest", tier=8, magic_find=200.0, seed=1):
    return loot.roll_item(slot, tier, magic_find, random.Random(seed))


# --------------------------------------------------------------------------
# The format
# --------------------------------------------------------------------------

def test_a_name_reads_rarity_then_base_then_the_word():
    rng = random.Random(2026)
    for _ in range(300):
        item = loot.roll_item("Chest", tier=8, magic_find=200.0, rng=rng)
        name = naming.name_of(item)

        assert name.startswith(f"{item.rarity} {item.base.name}"), (
            f"{name!r} does not begin with its rarity and base")

        if naming.strongest_suffix(item) is None:
            assert name == f"{item.rarity} {item.base.name}"
        else:
            assert " of " in name


def test_an_item_with_no_suffix_affix_has_no_dangling_of():
    """An Everyday piece carries one affix and it may be a prefix.

    THE CASE THAT WOULD LOOK BROKEN IN PLAY. A name ending in "of" with nothing
    after it, or a bare "of None", is what the obvious implementation produces.
    """
    rng = random.Random(55)
    seen = False
    for _ in range(3000):
        item = loot.roll_item("Boots", tier=1, magic_find=0.0, rng=rng)
        if naming.strongest_suffix(item) is not None:
            continue
        seen = True
        name = naming.name_of(item)
        assert not name.endswith(" of")
        assert "None" not in name
        assert name == f"{item.rarity} {item.base.name}"

    assert seen, "no item without a suffix affix was rolled, so nothing was checked"


def test_a_cataclysmic_item_is_named_after_its_strongest_suffix():
    """Since the owner's 2026-12-09 ruling a Cataclysmic piece drops with four
    regular affixes beside its four enchantments, so it is named like any other
    piece: after its strongest suffix. Until then it carried no affix and was
    named with no word.

    THE WEIGHT TABLE IS SWAPPED RATHER THAN THE RARITY FORCED, so this still
    goes through `roll_item` and every step it takes, which is the point: a
    hand-built item would prove nothing about the code path.

    IT USED TO USE A MAGIC FIND NO CHARACTER COULD HAVE, relying on the top
    rung saturating at certainty. Issue #890 removed saturation deliberately --
    it was what made a Boss drop one rarity of item -- so magic find can no
    longer force a rarity, and at its ceiling a Cataclysmic is still only about
    one drop in 333.
    """
    top_heavy = dict.fromkeys(loot.RARITY_DROP_WEIGHT, 1.0)
    top_heavy["Cataclysmic"] = 10_000.0

    original = loot.RARITY_DROP_WEIGHT
    try:
        loot.RARITY_DROP_WEIGHT = top_heavy
        rng = random.Random(4242)
        seen = False
        for _ in range(200):
            item = loot.roll_item("Relic", tier=8, magic_find=0.0, rng=rng)
            if item.rarity != "Cataclysmic":
                continue
            seen = True
            assert len(item.affixes) == 4
            strongest = naming.strongest_suffix(item)
            assert strongest is not None
            assert naming.name_of(item) == (
                f"Cataclysmic {item.base.name} of {naming.word_for(strongest.affix.name)}")
    finally:
        loot.RARITY_DROP_WEIGHT = original

    assert seen, "no Cataclysmic item was rolled, so nothing was checked"


# --------------------------------------------------------------------------
# Which affix the name comes from
# --------------------------------------------------------------------------

def test_the_word_comes_from_the_highest_tier_suffix():
    # NO MAGIC FIND, AND A MIDDLING TIER. This seed and count were chosen when
    # magic find pushed drops toward a Cataclysmic with no regular affixes; since
    # 2026-12-09 every rarity from Masterful up carries four, so they are kept
    # only because they still check more than 20 items.
    rng = random.Random(9)
    checked = 0
    for _ in range(1500):
        item = loot.roll_item("Ring", tier=4, magic_find=0.0, rng=rng)
        suffixes = [r for r in item.affixes
                    if naming.word_for(r.affix.name) is not None]
        if len(suffixes) < 2:
            continue
        checked += 1
        chosen = naming.strongest_suffix(item)
        assert chosen.tier == max(r.tier for r in suffixes)
    assert checked > 20, (
        f"only {checked} items carried two suffix affixes, so the comparison "
        "barely ran")


def test_the_same_item_is_always_called_the_same_thing():
    """THE TIE-BREAK IS WHY THIS EXISTS. Affixes are stored in the order they
    were drawn, and two can share a tier and a roll. Without a final tie-break on
    position the name would depend on how the list was iterated."""
    item = an_item(seed=77)
    assert len({naming.name_of(item) for _ in range(50)}) == 1


def test_a_prefix_affix_never_supplies_the_word():
    rng = random.Random(303)
    for _ in range(300):
        item = loot.roll_item("Chest", tier=8, magic_find=200.0, rng=rng)
        chosen = naming.strongest_suffix(item)
        if chosen is None:
            continue
        assert chosen.affix.position == "suffix"


def test_a_prefix_affix_has_no_word_at_all():
    assert naming.word_for("Flat maximum health") is None


# --------------------------------------------------------------------------
# The word table
# --------------------------------------------------------------------------

def test_every_suffix_affix_in_the_pool_has_a_word():
    """Derived from the pool rather than counted, so a new affix is caught."""
    for slot in af.GEAR_SLOTS:
        for affix in af.everything_for(slot, "suffix"):
            assert naming.word_for(affix.name) is not None, (
                f"{affix.name} can roll on {slot} and has no name word")


def test_no_two_affixes_share_a_word():
    """A player reading "of Warding" should find one thing when they look it up."""
    words = list(naming.AFFIX_NAME_WORD.values())
    assert len(words) == len(set(words))


def test_no_word_is_empty_or_padded():
    for affix_name, word in naming.AFFIX_NAME_WORD.items():
        assert word == word.strip() and word, f"{affix_name} has the word {word!r}"


# --------------------------------------------------------------------------
# That the module's own import-time checks can fail
# --------------------------------------------------------------------------

def test_that_the_missing_word_check_actually_fires():
    original = naming.AFFIX_NAME_WORD
    try:
        naming.AFFIX_NAME_WORD = {"Chance to burn": "Cinders"}
        with pytest.raises(AssertionError, match="no name word"):
            naming._check_every_suffix_affix_has_a_word()
    finally:
        naming.AFFIX_NAME_WORD = original


def test_that_the_prefix_word_check_actually_fires():
    original = naming.AFFIX_NAME_WORD
    try:
        naming.AFFIX_NAME_WORD = dict(original)
        naming.AFFIX_NAME_WORD["Flat maximum health"] = "the Boar"
        with pytest.raises(AssertionError, match="PREFIX affixes carry"):
            naming._check_no_prefix_affix_has_a_word()
    finally:
        naming.AFFIX_NAME_WORD = original


def test_that_the_unknown_affix_check_actually_fires():
    original = naming.AFFIX_NAME_WORD
    try:
        naming.AFFIX_NAME_WORD = dict(original)
        naming.AFFIX_NAME_WORD["Chance to explode"] = "the Bang"
        with pytest.raises(AssertionError, match="not an affix"):
            naming._check_the_table_names_nothing_that_is_not_an_affix()
    finally:
        naming.AFFIX_NAME_WORD = original


def test_that_the_shared_word_check_actually_fires():
    original = naming.AFFIX_NAME_WORD
    try:
        naming.AFFIX_NAME_WORD = dict(original, **{"Chance to burn": "Venom"})
        with pytest.raises(AssertionError, match="is used by"):
            naming._check_no_two_affixes_share_a_word()
    finally:
        naming.AFFIX_NAME_WORD = original
