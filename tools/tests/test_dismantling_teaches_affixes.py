"""Crafting slice 3, issue #2919: dismantling teaches affixes, and the forge's affix crafts read what is learned.

The owner's rulings of 2026-12-16 and the coordinating session's of 2026-12-17 are recorded in `docs/DECISIONS.md`
("Dismantling teaches affixes, the chosen-affix craft adds only a learned affix at tier 1, ..."). The Unreal group
`Cataclysm.LearnedAffixes.` measures them; these checks hold the statements those tests reach, so an edit that
moves one is seen without a build.
"""
from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
FORGE_CPP = SOURCE / "Items" / "CataclysmForge.cpp"
CRAFT_CPP = SOURCE / "Player" / "CataclysmForgeCraft.cpp"
WIDGET_CPP = SOURCE / "Interface" / "CataclysmForgeWidget.cpp"
RECORDS_H = SOURCE / "Save" / "CataclysmSaveRecords.h"
GATHER_CPP = SOURCE / "Save" / "CataclysmSaveGather.cpp"
APPLY_CPP = SOURCE / "Save" / "CataclysmSaveApply.cpp"
FIXTURES = REPO_ROOT / "game" / "Tests" / "SaveFixtures"


def code(path: pathlib.Path) -> str:
    return path.read_text(encoding="utf-8")


def body(text: str, signature: str) -> str:
    """The braces after `signature`, which must appear once."""
    assert text.count(signature) == 1, f"{signature} appears {text.count(signature)} times"
    start = text.index("{", text.index(signature))
    depth, index = 0, start
    while True:
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        index += 1
        if depth == 0:
            return text[start:index]


def test_a_dismantle_teaches_one_more_tier_or_the_affixs_own_at_most_seven() -> None:
    rule = body(code(FORGE_CPP), "int32 UCataclysmForge::TierTaughtByDismantling(")
    assert "FMath::Min(UCataclysmItemValues::MaxAffixTier, FMath::Max(Known + 1, AffixTier))" in rule, (
        "the dismantling rule is no longer max(known + 1, the affix's tier), at most 7")
    every = body(code(FORGE_CPP), "TArray<FCataclysmAffixTaught> UCataclysmForge::TaughtByDismantling(")
    # EVERY AFFIX: the four and, since empire tree slices 6 and 7, the Rough Draft affix in its own slot (`AffixesThatCount`).
    assert "for (const FCataclysmRolledAffix& Rolled : Item.AffixesThatCount())" in every, (
        "a dismantle no longer reads every affix, the Rough Draft affix included")
    assert "Now.Add(Rolled.Affix, To);" in every, "a row twice on one piece is not taught from where the first left it"


def test_the_dismantle_plans_what_it_teaches_and_learns_it_once_done() -> None:
    craft = code(CRAFT_CPP)
    plan = body(craft, "FCataclysmForgeDismantle UCataclysmForgeCraft::DismantlePlanFor(")
    assert "Plan.Teaches = UCataclysmForge::TaughtByDismantling(*Item, LearnedAffixTiersFor(WorldContext));" in plan
    dismantle = body(craft, "ECataclysmForgeResult UCataclysmForgeCraft::Dismantle(")
    learned = dismantle.find("LearnWhatTheForgeTaught(WorldContext, Done.Teaches, Done.TeachesEnchantments);")
    assert learned != -1, "a dismantle no longer learns what it teaches"
    assert dismantle.find("PutEverythingBack();") < learned, "a dismantle learns before its last way to fail"


def test_raise_tier_is_refused_past_the_tier_learned_before_its_material() -> None:
    rule = body(code(FORGE_CPP), "FCataclysmForgeAffixWork UCataclysmForge::AffixWorkOf(")
    gate = rule.find("if (Craft == ECataclysmForgeAffixCraft::UpgradeTier && Rolled.Tier + 1 > Known)")
    assert gate != -1, "Raise Tier is no longer refused past the tier learned"
    assert gate < rule.find("if (Out.MaterialHeld < 1)"), "a raise past the tier learned asks for its material first"


def test_the_chosen_affix_craft_offers_learned_affixes_only() -> None:
    craft = code(CRAFT_CPP)
    offered = body(craft, "TArray<FName> UCataclysmForgeCraft::LearnedAddableAffixesFor(")
    assert "UCataclysmForge::KnownTierIn(Learned, Row) < 1" in offered, "an affix not learned is offered"
    widget = code(WIDGET_CPP)
    assert "AddableAffixes = UCataclysmForgeCraft::LearnedAddableAffixesFor(Context(), *Item);" in widget, (
        "the screen offers affixes that are not learned")
    assert "AddAffixTier" not in widget, "the screen still chooses a tier for the chosen affix (ruling 3(a))"


def test_both_records_save_the_learning_and_the_character_carries_its_own() -> None:
    records = code(RECORDS_H)
    declared = re.findall(r"UPROPERTY\(SaveGame[^)]*\)\s*TMap<FName, int32> LearnedAffixTiers;", records)
    assert len(declared) == 2, f"{len(declared)} records save LearnedAffixTiers; the account and the character do"
    assert "Record.LearnedAffixTiers = State->GetOwnLearnedAffixTiers();" in code(GATHER_CPP)
    assert "State->SetOwnLearnedAffixTiers(Record.LearnedAffixTiers);" in code(APPLY_CPP)


def test_the_fixtures_hold_the_field_with_the_key_the_engine_writes() -> None:
    """The engine lower-cases a map key's first letter when it writes JSON (`Run_v23.json` holds `"demonic"` for
    `ECataclysmType::Demonic`), and the fixture rule writes a fixture back and compares it exactly."""
    for name in ("Account_v8.json", "Character_v19.json"):
        text = (FIXTURES / name).read_text(encoding="utf-8")
        block = re.search(r'"LearnedAffixTiers": \{([^}]*)\}', text)
        assert block, f"{name} has no LearnedAffixTiers"
        keys = re.findall(r'"(\w+)":', block.group(1))
        assert keys and all(key.startswith("stat_") for key in keys), (name, keys)
