"""`tools/reapply_saboteur_rework_workbook.py`, run on copies of the real workbook and the Saboteur's tree file.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

WHAT IS HELD. The script is idempotent and refusing, and finds every cell by its key: so on a copy with the rework taken
out (by the script's own `take_out`, which refuses a copy not holding it), `--check` reports work pending; a run writes
it, and the result is byte for byte what `docs/` holds in every cell this slice touches; a second run writes nothing; a
cell or sentence holding some third value is refused with nothing saved; and rows moved by another branch are still
found. The committed CSVs are held to the rework's figures directly, so a workbook edit that never reached the
generator is caught.
"""

from __future__ import annotations

import csv
import pathlib
import shutil
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_heavy_no_cooldown_2026_12_16 as heavy  # noqa: E402
import apply_saboteur_tree_edit_2026_12_21 as tree_edit  # noqa: E402
import reapply_saboteur_rework_workbook as rework  # noqa: E402

DATA = REPO_ROOT / "game" / "Data"


def test_the_repository_holds_the_rework(tmp_path):
    """The committed workbook and tree file are already written: a check finds nothing to do. Checked against the
    workbook with the Heavy script of 2026-12-16 taken out (`before_heavy_no_cooldown.py`), which repriced the two Heavy
    traps this rework wrote, Gut Wire and Impaler, and with the owner's tree edit of 2026-12-21 taken out of the workbook
    and the tree files, which moved Tinkerer's threshold from 7 points to 6 and reworded nodes."""
    from before_heavy_no_cooldown import workbook

    docs = tmp_path / "docs"
    docs.mkdir()
    for file in (heavy.WORKBOOK, *rework.DOCS.glob("*_Class_Tree_*.json")):
        shutil.copyfile(file, docs / file.name)
    tree_edit.take_out(docs / heavy.WORKBOOK.name, docs)
    assert rework.apply(workbook(tmp_path, docs / heavy.WORKBOOK.name), docs, check_only=True)[-1] == (
        "everything is already written; nothing written")


def test_the_renamed_enchantment_keeps_its_old_name_as_an_alias():
    """The one row name that changes, computed by the generator's own `row_name`, and the alias pinned for saves."""
    assert rework.OLD_LONGER == "Positive_Gadgets_last_30_60_longer"
    assert rework.NEW_LONGER == "Positive_Gadgets_have_a_30_60_chance_to_silence_enemies"
    assert rework.SURVIVE == "Positive_Gadgets_that_survive_for_15_seconds_gain_a_perma"
    pins = (REPO_ROOT / "tools" / "tests" / "enchantment_row_names.txt").read_text(encoding="utf-8")
    assert f"{rework.OLD_LONGER} -> {rework.NEW_LONGER}" in pins.splitlines()


def _csv(name: str) -> list[dict[str, str]]:
    with (DATA / name).open(encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


def test_the_generated_weapon_skills_carry_the_rework():
    """The two Heavy traps' mana and cooldown are the Heavy script's of 2026-12-16 (every Heavy lost its cooldown, the
    traps included, by the owner's "Players shouldn't have to test and figure out every little thing"); the rest are
    this rework's, and what bug batch 10 of 2026-12-23 added to three of them: Ballista's pin, Iron Fortress's ring and
    Gut Wire's line."""
    rows = {row["Name"]: row for row in _csv("WeaponSkills.csv")}
    later = {row.name: row for row in heavy.HEAVY_ROWS}
    for name, params in (("War_Crossbow_Special", "Count=1; Minions=BoltTurret:1; FervourReserve=15; Effect=Bleed"),
                         ("War_Spear_Special", "Count=1; Minions=Ballista:1; FervourReserve=20; ForcedMovement=Pin; "
                                               "ForcedMovementDuration=1"),
                         ("War_Spear_Ultimate", "Minions=Ballista:2, SpikeTrap:3; RingRadius=2.5; FervourReserve=20; "
                                                "TrapFervourReserve=5; HealthPercent=150")):
        assert rows[name]["ShapeParams"] == params, name
        assert "; Duration=" not in f"; {rows[name]['ShapeParams']}", name
    for name, mana, cooldown in (("War_Dagger_Special", 8, 0.5),
                                 ("War_Dagger_Heavy", later["Gut Wire"].mana[1], later["Gut Wire"].cooldown[1]),
                                 ("War_Spear_Heavy", later["Impaler"].mana[1], later["Impaler"].cooldown[1]),
                                 ("War_2H_Crossbow_Special", 10, 1), ("War_Whip_Special", 10, 2)):
        assert (float(rows[name]["ManaCost"]), float(rows[name]["Cooldown"])) == (mana, cooldown), name
        assert "PlacesTrap=1" in rows[name]["ShapeParams"], name
        # THE RULED CLAUSE, the coordinating session's of 2026-12-02, at the end of each trap skill's sentence, once.
        assert rows[name]["SkillDescription"].endswith(" Each trap it places reserves 5 Fervour while it stands."), name
        assert rows[name]["SkillDescription"].count("reserves 5 Fervour") == 1, name


def test_the_replaced_enchantment_silences_on_a_gadgets_hit_and_keeps_its_weight_and_tags():
    """"Gadgets last 30%-60% longer" became a chance to silence on a gadget's hit: `apply_status` "Silence" on
    `deployable_hit`, 30 to 60, on `Type.Gadget`. Its benefit row keeps the Weight and Tags it had ("Change the text
    and the effect rows only. Never its Weight or Tags"): 4.0 and `Type.Deployable`, as the base held them."""
    (effect,) = [row for row in _csv("EnchantmentEffects.csv") if row["Enchantment"] == rework.NEW_LONGER]
    assert (effect["Stat"], effect["Action"], effect["ActionEvent"], effect["Ailment"]) == (
        "", "apply_status", "deployable_hit", "Silence")
    assert (float(effect["ValueLow"]), float(effect["ValueHigh"]), effect["RequiredTags"]) == (30.0, 60.0, "Type.Gadget")
    (benefit,) = [row for row in _csv("EnchantmentsPositive.csv") if row["Name"] == rework.NEW_LONGER]
    assert benefit["Effect"] == "Gadgets have a 30%-60% chance to silence enemies they hit"
    # THE TAGS THE WORKBOOK HOLDS, without the `Item.Slot.*` tags the generator derives from them since slot-specific
    # enchantments (2026-12-17, `tools/enchantment_slots.py`).
    authored = ", ".join(tag.strip() for tag in benefit["Tags"].split(",") if not tag.strip().startswith("Item.Slot."))
    assert (benefit["EnchantmentType"], float(benefit["Weight"]), authored) == ("Generic", 4.0, "Type.Deployable")
    names = {row["Enchantment"] for row in _csv("EnchantmentEffects.csv")}
    assert rework.OLD_LONGER not in names and "Positive_Your_gadgets_have_30_60_increased_HP" not in names


def test_the_slot_defaults_are_not_touched():
    """The owner's words: "Do NOT change the slot defaults". THE HEAVY'S MOVED ON 2026-12-16, by a later ruling of the
    owner's and not by this rework: "No cooldown, slower swing (Recommended)" took its 15 mana and 1.5 s to 12 and none
    (`tools/apply_heavy_no_cooldown_2026_12_16.py`)."""
    slots = {row["Slot"]: (float(row["ManaCost"]), float(row["Cooldown"])) for row in _csv("SkillSlots.csv")}
    assert slots["Heavy"] == (12.0, 0.0)
    assert slots["Special"] == (40.0, 5.0)


def test_the_generated_passive_rows_carry_the_rework():
    rows = [row for row in _csv("PassiveEffects.csv") if row["Node"] in (rework.TINKERER, rework.THIN_AIR, rework.OATH)]
    thin_air = {(row["Stat"], row["ValueKind"], float(row["ValuePerPoint"]), row["Condition"])
                for row in rows if row["Node"] == rework.THIN_AIR}
    assert thin_air == {("evasion", "flat", 15.0, "while_moving"),
                        ("cannot_be_targeted_beyond_metres_while_moving", "flat", 10.0, "")}
    # SIX POINTS SINCE THE OWNER'S TREE EDIT OF 2026-12-21, seven as this rework wrote it.
    tinkerer = [(row["Stat"], float(row["ValuePerPoint"]), row["MinPoints"], row["PerPointFrom"])
                for row in rows if row["Node"] == rework.TINKERER and row["MinPoints"] != "0"]
    assert tinkerer == [("minion_health", 8.0, "6", "6")]
    assert [row["ActionEvent"] for row in rows if row["Node"] == rework.OATH and row["Option"] == "2"] == [
        "gadget_destroyed"]
