"""The blows the first-hit drawback treats as marking an enemy are the blows the vital attribute set marks it for.

"Your first hit against each enemy deals no damage", the new-code drawbacks' slice 6 (D2-2), 2026-12-18.
`UCataclysmSkillEffects::ApplyHit` refuses the wearer's first hit on an enemy and marks the enemy itself, because the
refused blow never reaches `UCataclysmVitalAttributeSet`, where every other blow that gets through is marked
(`NoteStruckBy`). The vital set leaves seven kinds of blow unmarked, each ruled there; the drawback must leave the same
seven alone, or a blow the vital set would not count as a first hit would use the wearer's first hit up, or the reverse.

The two lists are read in different forms: the vital set reads stamps on the effect (`bARowsAnswerToAnEvent` and its
siblings, set from them just above), and `ApplyHit` reads the delivery the stamps are written from, through
`FCataclysmHitDelivery::MayMarkItsTarget`. The coordinating session ruled on 2026-12-18 (F3) that the two stay apart and
this test keeps them equal. `PAIRS` says which delivery field each vital-set name is stamped from. An eighth exclusion
added to either side, or one removed, fails here until the other side and `PAIRS` say the same.

WHAT IT DOES NOT CHECK: that each vital-set name is really read from the stamp its delivery field writes. Those seven are
each defined a few lines above the expression this reads, and each names its stamp.

Comments are stripped first, so a comment naming a flag cannot stand in for reading it.
"""

import re
from pathlib import Path

SOURCE = Path(__file__).resolve().parents[2] / "game" / "Source" / "Cataclysm" / "AbilitySystem"

#: Each name the vital set's "is this blow marked" expression reads, and the delivery field it is stamped from.
PAIRS = {
    "bConsequenceOfADeath": "bIsConsequenceOfADeath",
    "bARowsAnswerToAnEvent": "bIsARowsAnswerToAnEvent",
    "bExplosionAtAnAilmentsEnd": "bIsAnExplosionAtAnAilmentsEnd",
    "bShareOfAnAllysDamage": "bIsAShareOfDamageDoneToAnAlly",
    "bAreaSkillShareOnAnAlly": "AreaSkillShareOnAnAllyPercent",
    "Hit.bIsConvertedDamage": "bIsConvertedDamage",
    # The novas of the Masochist tree: "It is not a hit." The owner's edit of 2026-12-21.
    "bNotAHit": "bIsNotAHit",
}


def _without_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", "", text)


def _source(name: str) -> str:
    return _without_comments((SOURCE / name).read_text(encoding="utf-8"))


def _vital_set_names() -> set[str]:
    """The names in the condition that decides whether a blow that got through marks its target."""
    text = _source("CataclysmVitalAttributeSet.cpp")
    found = re.findall(r"UCataclysmAbilitySystemComponent\*\s+Struck\s*=(.*?)\?\s*nullptr", text, flags=re.DOTALL)
    assert len(found) == 1, f"expected one marking condition in the vital set, found {len(found)}"
    return set(re.findall(r"[A-Za-z_][A-Za-z0-9_]*(?:\.[A-Za-z_][A-Za-z0-9_]*)?", found[0]))


def _delivery_names() -> set[str]:
    """The fields `FCataclysmHitDelivery::MayMarkItsTarget` reads."""
    text = _source("CataclysmSkillEffects.h")
    found = re.findall(r"bool\s+MayMarkItsTarget\(\)\s*const\s*\{(.*?)\}", text, flags=re.DOTALL)
    assert len(found) == 1, f"expected one MayMarkItsTarget, found {len(found)}"
    return set(re.findall(r"\b[A-Za-z_][A-Za-z0-9_]*\b", found[0])) - {"return"}


def test_the_vital_set_leaves_exactly_the_seven_blows_unmarked() -> None:
    assert _vital_set_names() == set(PAIRS)


def test_may_mark_its_target_reads_exactly_the_seven_fields_they_are_stamped_from() -> None:
    assert _delivery_names() == set(PAIRS.values())


def test_apply_hit_asks_whether_it_is_a_hit_before_it_refuses_a_first_hit() -> None:
    text = _source("CataclysmSkillEffects.cpp")
    check = text.index("FirstHitDealsNoDamageStat), SkillTags")
    asked = text.rfind("Delivery.IsAHitOfItsDealer()", 0, check)
    # IN THE SAME GUARD: the call comes before the stat is read, with no other block's return between them.
    assert asked != -1 and "return" not in text[asked:check], (
        "the first-hit check no longer asks IsAHitOfItsDealer, so it can refuse a blow the vital set would not count"
    )


def test_both_sides_leave_the_same_blows_out_of_what_a_hit_is() -> None:
    """ONE MEANING OF A FIRST HIT, ruled 2026-12-23: the delivery and the effect's stamps say the same."""
    header = _source("CataclysmSkillEffects.h")
    delivery = re.findall(r"bool\s+IsAHitOfItsDealer\(\)\s*const\s*\{(.*?)\}", header, flags=re.DOTALL)
    assert len(delivery) == 1
    for name in ("!bIsDamageOverTime", "MayMarkItsTarget()", "!bIsRetaliation || !bCannotCriticallyStrike"):
        assert name in delivery[0], name
    vital = _source("CataclysmVitalAttributeSet.cpp")
    start = vital.index("bool IsAHitOfItsDealer(")
    body = vital[start : vital.index("\n\t}\n", start)]
    for name in (
        "Hit.bIsDamageOverTime",
        "Hit.bIsConvertedDamage",
        "IsStampedNotAHit",
        "UCataclysmAllyDamageShare::IsAShare",
        "UCataclysmAreaShareOnAllies::IsAShare",
        "ConsequenceOfADeathDataName",
        "RowsAnswerToAnEventDataName",
        "ExplosionAtAnAilmentsEndDataName",
        "RetaliationDataName",
        "IsReturnedAsAHit",
    ):
        assert name in body, name
