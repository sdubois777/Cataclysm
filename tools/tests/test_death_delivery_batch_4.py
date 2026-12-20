"""The Death delivery batch 4, accepted by the coordinating session 2026-12-19.

Three code-built skill enchantments (DTH-SW-U-4, DTH-GS-U-4, DTH-GS-S-5) whose workbook rows wait. What each does in
play is the Unreal group `Cataclysm.DeadMarch.`; these check what Python can see: each stat is declared in code, listed
with the player's stats, probed by the stat-exemption table and bounded by the generator; the ruled sentences are the
pool's verbatim; the rows the batch locks out say so; and Barrow Guard and Wailing Host share one minion charge, as ruled.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables as generator  # noqa: E402

SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
POOL = REPO_ROOT / "docs" / "Skill_Enchantments.md"

#: Each stat, the constant that names it in code, and the generator's bound.
STATS = {
    "movement_arrival_brings_a_minion": ("MovementArrivalBringsAMinionStat", generator.CodeBuiltStat(exactly=1.0)),
    "summon_charges_farthest_within_metres": (
        "SummonChargesFarthestWithinMetresStat", generator.CodeBuiltStat(above=0.0)),
    "summon_passes_through_enemies": ("SummonPassesThroughEnemiesStat", generator.CodeBuiltStat(exactly=1.0)),
}

#: The sentences as ruled, each the whole sentence cell of its pool row.
RULED = {
    "DTH-SW-U-4": "Your minions dance with you: at each arrival one of your minions appears beside the enemy you struck",
    "DTH-GS-U-4": "Your Barrow Guards charge the farthest enemy within 12 meters as they rise, with 100% Cripple chance "
                  "against everything in their path",
    "DTH-GS-S-5": "Shades of your Wailing Host pass through enemies, striking each one they pass, instead of stopping at "
                  "one",
}

BUILT = ("DTH-SW-U-4", "DTH-GS-U-4", "DTH-GS-S-5")
LOCKED = {
    "DTH-GS-S-1": "DTH-GS-S-5",
    "DTH-GS-S-6": "DTH-GS-S-5",
}


def _rows() -> dict[str, list[str]]:
    rows = {}
    for line in POOL.read_text(encoding="utf-8").splitlines():
        match = re.match(r"\| (DTH-[A-Z]+-[A-Z]-\d) \|", line)
        if match:
            rows[match.group(1)] = [cell.strip() for cell in line.strip().strip("|").split("|")]
    return rows


def test_each_stat_is_declared_listed_probed_and_bounded():
    templates = (SOURCE / "AbilitySystem" / "CataclysmSkillTemplates.cpp").read_text(encoding="utf-8")
    listed = (SOURCE / "Character" / "CataclysmPlayerClassStats.cpp").read_text(encoding="utf-8")
    probes = (SOURCE / "Tests" / "CataclysmStatExemptionTests.cpp").read_text(encoding="utf-8")
    for stat, (constant, bound) in STATS.items():
        assert re.search(rf'::{constant} =\s+TEXT\("{stat}"\);', templates), stat
        assert f'TEXT("{stat}"),' in listed, stat
        assert re.search(rf'\{{TEXT\("{stat}"\), &Probe\w+\}}', probes), stat
        assert generator.CODE_BUILT_STATS.get(stat) == bound, stat


def test_the_ruled_sentences_are_the_pool_s_verbatim():
    rows = _rows()
    for row_id, sentence in RULED.items():
        assert rows[row_id][1] == sentence, row_id


def test_the_three_are_code_built_and_name_their_stats():
    rows = _rows()
    for row_id in BUILT:
        # CODE BUILT until its workbook row was written by `apply_code_built_rows_batch10_2026_12_19.py`, and BUILT
        # after, keeping "(the code 2026-12-19)".
        assert re.search(r"CODE BUILT 2026-12-19 as `|BUILT 20\d\d-\d\d-\d\d as `[^|]*\(the code 2026-12-19\)",
                         rows[row_id][4]), row_id
    named = " ".join(rows[row_id][4] for row_id in BUILT)
    for stat in STATS:
        assert f"`{stat}`" in named, stat


def test_the_rows_the_batch_locks_out_say_so():
    rows = _rows()
    for row_id, by in LOCKED.items():
        assert f"LOCKED OUT 2026-12-19 by {by}" in rows[row_id][4], row_id
    # CONTROL: Wailing Host's other rows stay open; each works alongside passes.
    for open_row in ("DTH-GS-S-2", "DTH-GS-S-3", "DTH-GS-S-4", "DTH-GS-S-7"):
        assert "LOCKED OUT" not in rows[open_row][4], open_row


def test_barrow_guard_and_wailing_host_share_one_minion_charge():
    """Ruled 2026-12-19: the one mechanism for both rows, not two copies. Each row's code hands its minions to it."""
    templates = (SOURCE / "AbilitySystem" / "CataclysmSkillTemplates.cpp").read_text(encoding="utf-8")
    minion = (SOURCE / "AbilitySystem" / "CataclysmMinion.cpp").read_text(encoding="utf-8")
    body = templates.split("void UCataclysmSummonSkill::SendWhatRoseOnItsWay(", 1)[1].split("\n}\n", 1)[0]
    # The guards' charge and the shades' passes, which begin charges through `BeginNextPass`.
    assert "->BeginMinionCharge(" in body
    assert "->BeginPassesThroughEnemies(" in body
    passes = minion.split("bool ACataclysmMinion::BeginNextPass()", 1)[1].split("\n}\n", 1)[0]
    assert "BeginMinionCharge(" in passes
    # CONTROL: one definition of the charge's step, in the minion file and nowhere in the skill templates.
    assert minion.count("void ACataclysmMinion::StepMinionCharge(") == 1
    assert "StepMinionCharge" not in templates
