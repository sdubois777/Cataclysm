"""An effect that answers being struck answers hits only: not a damage over time tick, not an aura's pulse.

THE RULINGS. The project owner, 2026-12-16, for Thorns of Glass, chosen as "Hits only": "Your attacks and skills set it
off. Auras, burns, poison and other damage-over-time effects don't." The coordinating session the same day, under the
owner's consistency rule: the same holds for every effect that answers being struck, so Beguiling's charm and Funeral
Pyre too. The evidence was the owner's log at levels 1-10: 31% of damage taken was reflected (19,908 of 65,122), 97%
of it from Thorns of Glass, and Conflagration's pulses set off 52% of that.

WHY PYTHON READS C++ HERE. Continuous integration compiles no C++. `Cataclysm.AnswersHitsOnly.` holds the behaviour in
Unreal; these hold the shape where a pull request's checks can see it, so a call that drifts outside its condition
fails before a window does. `test_thorns_of_glass_strikes_back.py` holds the retaliation branch the same way.
"""

from __future__ import annotations

import csv
import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
VITAL = SOURCE / "AbilitySystem" / "CataclysmVitalAttributeSet.cpp"
SKILL_EFFECTS = SOURCE / "AbilitySystem" / "CataclysmSkillEffects.cpp"
ENEMY_MODIFIERS_CSV = REPO_ROOT / "game" / "Data" / "EnemyModifiers.csv"

HITS_ONLY = "Auras and damage over time do not set it off."
# THE BLOW'S OWN MARK since the owner's Masochist tree edit of 2026-12-21, which is set for an aura's pulse and for damage
# its dealer released as not a hit (`FCataclysmHitDelivery::NotAHit`). `test_the_mark_is_set_for_both` holds what sets it.
PULSE_TEST = "!Hit.bIsAnAurasPulse"


def without_comments(text: str) -> str:
    """The text with every `//` comment and `/* */` block taken out, by syntax. A copy of the suite's helper."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", "", text)


def vital() -> str:
    return without_comments(VITAL.read_text(encoding="utf-8"))


def test_an_auras_pulse_is_told_by_the_skill_on_the_blows_context():
    """By the skill's class, the shape, and not by its `Type.AOE.Aura` tag: Whirlwind of Steel is a Strike carrying
    the tag. THE FIRST ASSERTION SHOWS THE PARSE FOUND THE FUNCTION, so the second cannot pass on an empty match."""
    text = without_comments(SKILL_EFFECTS.read_text(encoding="utf-8"))
    found = re.search(r"bool UCataclysmSkillEffects::IsAnAurasPulse\(const FGameplayEffectContextHandle& Context\)"
                      r"\s*\{(.*?)\n\}", text, flags=re.DOTALL)
    assert found, "UCataclysmSkillEffects::IsAnAurasPulse was not found"
    assert re.fullmatch(r"\s*return Cast<const UCataclysmAuraSkill>\(Context\.GetAbilityInstance_NotReplicated\(\)\)"
                        r" != nullptr;\s*", found.group(1)), found.group(1)


def test_the_mark_is_set_for_both():
    """An aura's pulse and damage that is not a hit carry one mark, so whatever answers hits only refuses both."""
    text = vital()
    assert text.count("Hit.bIsAnAurasPulse =") == 1
    assert re.search(r"Hit\.bIsAnAurasPulse = UCataclysmSkillEffects::IsAnAurasPulse\(Data\.EffectSpec\.GetContext\(\)\)"
                     r"\s*\|\| UCataclysmSkillEffects::IsStampedNotAHit\(Data\.EffectSpec\);", text)


def test_beguiling_charms_only_for_a_blow_that_is_neither_a_tick_nor_an_auras_pulse():
    """Until 2026-12-16 the charm was asked for every blow that took health, so a burn tick charmed the player."""
    text = vital()
    assert text.count("UCataclysmEnemyModifiers::CharmWhoeverStruck(") == 1
    found = re.search(r"const bool bCharmAnswersThisBlow = !Hit\.bIsDamageOverTime\s*&&\s*"
                      + re.escape(PULSE_TEST) + r";\s*if \(bCharmAnswersThisBlow\)\s*\{\s*"
                      r"UCataclysmEnemyModifiers::CharmWhoeverStruck\(", text)
    assert found, "the charm is no longer asked under its own hits-only condition"


def test_funeral_pyre_is_raised_only_for_a_blow_that_is_not_an_auras_pulse():
    """A tick never reaches the call: it sits in the branch `!Hit.bIsDamageOverTime` opens. The pulse test is its own."""
    text = vital()
    assert text.count("UCataclysmEnemyModifiers::PyreWhenStruck(") == 1
    assert re.search(r"if \(" + re.escape(PULSE_TEST) + r"\)\s*\{\s*UCataclysmEnemyModifiers::PyreWhenStruck\(",
                     text), "the pyre is no longer asked under the aura condition"


@pytest.mark.parametrize("name", ["Thorns of Glass", "Beguiling", "Funeral Pyre"])
def test_the_generated_row_says_auras_and_damage_over_time_do_not_set_it_off(name):
    with ENEMY_MODIFIERS_CSV.open(encoding="utf-8-sig", newline="") as handle:
        rows = [row for row in csv.DictReader(handle) if row["ModifierName"] == name]
    assert len(rows) == 1, f"expected one {name} row in {ENEMY_MODIFIERS_CSV.name}, found {len(rows)}"
    # THORNS OF GLASS ENDS WITH ONE SENTENCE MORE since the rulings of 2026-12-21
    # (`tools/apply_thorns_cannot_kill_2026_12_21.py`); the hits-only sentence is still the one before it.
    after = " It cannot kill you, and its damage to you is never delayed or turned into Bleeding."
    after = after if name == "Thorns of Glass" else ""
    assert rows[0]["Description"].endswith(" " + HITS_ONLY + after), rows[0]["Description"]
