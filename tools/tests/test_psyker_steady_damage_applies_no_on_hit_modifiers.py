"""The Psyker's steady damage applies none of its on-hit modifiers, and a modifier's own blow is named in the hit log.

WHY THIS EXISTS. On 2026-12-05 the owner fought the Psyker on the packaged build of development `f601004b4`, died about
30 seconds in, and wrote "I got wrecked. Not entirely sure why". Its log shows five Infernal Brand explosions of 560
each, every 2 to 3 seconds, and a sixth taking the last 154. The brand's stacks were the pillar beams and Psychic
Pressure: hits that took about 2.2 health each, two or three a second. The hit log called each explosion "attack".

The coordinating session ruled the same day:

1. Psychic Pressure and the pillar beams apply no on-hit modifiers, through a field of their own on
   `FCataclysmHitDelivery`, set in `PulseSteadyDamage` and checked beside `!Hit.bIsDamageOverTime`; not
   `bIsDamageOverTime` itself. Issue #2874's reasoning: a tick is not a hit.
2. The hit log names a modifier's explosion by its source ("Infernal Brand explosion") instead of "attack".

WHY IT IS CHECKED FROM PYTHON AS WELL. Continuous integration compiles no C++, so the automation tests that prove these
(`Cataclysm.Psyker.ItsBeamsAndPressureBrandNothingAndMindLashStillDoes` and
`Cataclysm.HitLog.AnInfernalBrandExplosionIsNamedAndNotCalledAnAttack`) never run on a pull request. Reading the source
does. Whether the guards WORK is what the Unreal tests are for; this file checks each link is present, where it acts,
and not in a comment.
"""

from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
VITAL_SET = SOURCE / "AbilitySystem" / "CataclysmVitalAttributeSet.cpp"
SKILL_EFFECTS = SOURCE / "AbilitySystem" / "CataclysmSkillEffects.cpp"
SKILL_EFFECTS_HEADER = SOURCE / "AbilitySystem" / "CataclysmSkillEffects.h"
COMBAT_EVENTS = SOURCE / "AbilitySystem" / "CataclysmCombatEvents.cpp"
PSYKER = SOURCE / "Character" / "CataclysmPsykerCharacter.cpp"
ENEMY_MODIFIERS = SOURCE / "Character" / "CataclysmEnemyModifiers.cpp"
HIT_LOG = SOURCE / "Character" / "CataclysmHitLog.cpp"

# THE STRIKER'S FIVE: the on-hit enemy modifiers the attribute set calls for the creature that struck.
STRIKERS_MODIFIERS = ("BrandOnHit", "WitherOnHit", "TouchOfNothingOnHit", "MortalReminderOnHit", "HauntOnHit")


def without_comments(text: str) -> str:
    """`text` with every line comment and every block comment removed, so prose naming a call does not pass for it."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return "\n".join(re.sub(r"//.*$", "", line) for line in text.splitlines())


def read_code(path: pathlib.Path) -> str:
    if not path.is_file():
        pytest.skip(f"{path.name} is not present")
    return without_comments(path.read_text(encoding="utf-8"))


def block_from(text: str, brace: int) -> str:
    """The text from the brace at `brace` to the brace that closes it, both included."""
    depth = 0
    for index in range(brace, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[brace:index + 1]
    raise AssertionError("an unbalanced brace: the source could not be read as blocks")


def body_of(path: pathlib.Path, signature: str) -> str:
    """The body of the function whose definition is `signature(`, comments removed."""
    text = read_code(path)
    opening = text.find(f"{signature}(")
    assert opening != -1, f"{path.name} no longer defines {signature}; if it was renamed, rename it here"
    return block_from(text, text.find("{", opening))


def position(body: str, needle: str, where: str) -> int:
    found = body.find(needle)
    assert found != -1, f"{where} no longer holds `{needle}` outside a comment"
    return found


def test_the_psykers_steady_damage_is_marked_as_applying_no_on_hit_modifiers() -> None:
    """`PulseSteadyDamage` sets the mark on the one delivery both its blows are sent with, before either is sent."""
    where = "ACataclysmPsykerCharacter::PulseSteadyDamage"
    body = body_of(PSYKER, f"int32 {where}")
    declared = re.search(r"FCataclysmHitDelivery\s+(\w+)\s*;", body)
    assert declared, f"{where} no longer declares a delivery of its own for its steady damage"
    name = declared.group(1)
    marked = position(body, f"{name}.bAppliesNoOnHitModifiers = true;", where)
    sends = [match.start() for match in re.finditer(rf"UCataclysmSkillEffects::ApplyHit\([^;]*\b{name}\)", body)]
    assert len(sends) == 2, (
        f"{where} should send two kinds of steady blow with `{name}`, Psychic Pressure's and the pillar beams'; "
        f"found {len(sends)}")
    assert all(marked < sent for sent in sends), (
        f"{where} must mark `{name}` before it sends a blow with it: the owner died on 2026-12-05 to five Infernal "
        "Brand explosions whose stacks were these beams")
    assert f"{name}.bIsDamageOverTime" not in body, (
        "ruled 2026-12-05: a mark of its own and not `bIsDamageOverTime`, which also changes the energy shield's "
        "rules, its refill wait, the damage over time multipliers and what the hit log calls the blow")


def test_the_mark_travels_to_the_target_as_a_stamp_on_the_blow() -> None:
    """`ApplyTypedSpec` stamps the mark under its own name when, and only when, the delivery carries it."""
    where = "UCataclysmSkillEffects::ApplyTypedSpec"
    body = body_of(SKILL_EFFECTS, f"void {where}")
    gate = position(body, "if (Delivery.bAppliesNoOnHitModifiers)", where)
    block = block_from(body, body.find("{", gate))
    assert "Spec.SetSetByCallerMagnitude(FName(AppliesNoOnHitModifiersDataName), 1.0f);" in block, (
        f"{where} checks the mark but no longer stamps `AppliesNoOnHitModifiersDataName` on the blow inside that check")
    definitions = re.findall(r'AppliesNoOnHitModifiersDataName\s*=\s*TEXT\("([^"]+)"\)', read_code(SKILL_EFFECTS))
    assert definitions == ["Cataclysm.AppliesNoOnHitModifiers"], definitions
    assert re.search(r"\bbool\s+bAppliesNoOnHitModifiers\s*=\s*false\s*;", read_code(SKILL_EFFECTS_HEADER)), (
        "FCataclysmHitDelivery::bAppliesNoOnHitModifiers must default to false, so every other blow is as it was")


def test_the_strikers_five_are_behind_the_mark_and_the_struck_characters_pyre_is_not() -> None:
    """Inside `if (!Hit.bIsDamageOverTime)`, the five calls for the striker sit inside `if (!bAppliesNoOnHitModifiers)`,
    whose flag is read from the stamp; Funeral Pyre, the struck character's own answer, sits outside it."""
    text = read_code(VITAL_SET)
    gate = position(text, "if (!bAppliesNoOnHitModifiers)", VITAL_SET.name)
    gated = block_from(text, text.find("{", gate))
    gate_start = text.find("{", gate)
    for call in STRIKERS_MODIFIERS:
        calls = [match.start() for match in re.finditer(rf"UCataclysmEnemyModifiers::{call}\(", text)]
        assert len(calls) == 1, f"{VITAL_SET.name} calls {call} {len(calls)} times; it should call it once"
        assert gate_start < calls[0] < gate_start + len(gated), (
            f"{call} is the striker's on-hit modifier and must sit inside `if (!bAppliesNoOnHitModifiers)`: ruled "
            "2026-12-05, the Psyker's steady damage applies none of them")

    pyre = position(text, "UCataclysmEnemyModifiers::PyreWhenStruck(", VITAL_SET.name)
    assert not gate_start < pyre < gate_start + len(gated), (
        "Funeral Pyre is the STRUCK character's answer, not its striker's modifier, and was left as it was")

    flag = re.search(r"const\s+bool\s+bAppliesNoOnHitModifiers\s*=([^;]+);", text[:gate])
    assert flag, f"{VITAL_SET.name} no longer declares the flag its gate reads"
    assert "UCataclysmSkillEffects::AppliesNoOnHitModifiersDataName" in flag.group(1), (
        "the flag must be read from the stamp `ApplyTypedSpec` writes")
    assert "GetSetByCallerMagnitude" in flag.group(1)

    outer = text.rfind("if (!Hit.bIsDamageOverTime)", 0, gate)
    assert outer != -1, "the new gate is no longer inside `if (!Hit.bIsDamageOverTime)`"
    outer_start = text.find("{", outer)
    outer_block = block_from(text, outer_start)
    assert outer_start < gate < outer_start + len(outer_block), (
        "ruled 2026-12-05: checked BESIDE `!Hit.bIsDamageOverTime`, inside it, so a tick still applies none either")


@pytest.mark.parametrize(("signature", "spoken"), [
    ("float UCataclysmEnemyModifiers::BrandOnHit", "Infernal Brand explosion"),
    ("int32 EnemyModifiersLandArtilleryShells", "Artillery Barrage shell"),
    ("int32 UCataclysmEnemyModifiers::PyreStep", "Funeral Pyre explosion"),
])
def test_a_modifiers_own_blow_names_itself_before_it_is_sent(signature: str, spoken: str) -> None:
    """Each enemy modifier's blow sets `BlowName` on its delivery before `ApplyDirectDamage` sends it."""
    body = body_of(ENEMY_MODIFIERS, signature)
    named = re.search(rf'(\w+)\.BlowName = FName\(TEXT\("{re.escape(spoken)}"\)\);', body)
    assert named, f"{signature} no longer names its blow {spoken!r}"
    sent = re.search(rf"UCataclysmSkillEffects::ApplyDirectDamage\([^;]*\b{named.group(1)}\)", body)
    assert sent and named.start() < sent.start(), (
        f"{signature} must name `{named.group(1)}` before it sends a blow with it, or the hit log says \"attack\"")


def test_the_blows_name_reaches_the_hit_logs_words() -> None:
    """Delivery to effect, effect to announcement, announcement to words: each link present and in that order."""
    direct = body_of(SKILL_EFFECTS, "bool UCataclysmSkillEffects::ApplyDirectDamage")
    assert "Effect->BlowName = Delivery.BlowName;" in direct, (
        "ApplyDirectDamage no longer copies the delivery's BlowName onto the blow's effect")

    note = body_of(COMBAT_EVENTS, "void UCataclysmCombatEvents::NoteBlow")
    assert re.search(r"Cast<UCataclysmRuntimeEffect>\(Data\.EffectSpec\.Def\.Get\(\)\)", note), (
        "NoteBlow no longer reads the blow's own runtime effect")
    assert "Notice.BlowName = Runtime->BlowName;" in note, "NoteBlow no longer puts the blow's name on the announcement"

    what = body_of(HIT_LOG, "FString FCataclysmHitLog::WhatText")
    said = position(what, "return Notice.BlowName.ToString();", "WhatText")
    skill = position(what, "return Skill;", "WhatText")
    attack = position(what, 'return TEXT("attack");', "WhatText")
    assert skill < said < attack, (
        "WhatText must say a blow's own name after the skill's and before the kinds of blow, \"attack\" among them: "
        "the owner died on 2026-12-05 to five explosions this line called \"attack\"")
    for kind in ("spell", "ranged attack", "melee attack"):
        assert said < position(what, f'return TEXT("{kind}");', "WhatText"), f"the blow's name must come before {kind!r}"
