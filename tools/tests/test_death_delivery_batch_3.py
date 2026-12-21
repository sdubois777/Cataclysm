"""The Death delivery batch 3, accepted by the coordinating session 2026-12-19.

Five code-built skill enchantments (DTH-STF-S-6, DTH-SW-S-2, DTH-FST-P-3, DTH-WHP-P-6, DTH-GS-P-6) whose workbook rows
wait. What each does in play is the Unreal group `Cataclysm.GraveCalls.`; these check what Python can see: each stat is
declared in code, listed with the player's stats, probed by the stat-exemption table and bounded by the generator; the
ruled sentences are the pool's verbatim; and the rows the batch locks out say so.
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
    "debuff_signed_on_within_metres": ("DebuffSignedOnWithinMetresStat", generator.CodeBuiltStat(above=0.0)),
    "buff_set_on_enemy_within_metres": ("BuffSetOnEnemyWithinMetresStat", generator.CodeBuiltStat(above=0.0)),
    "blows_throw_instead_of_drag_metres": ("BlowsThrowInsteadOfDragMetresStat", generator.CodeBuiltStat(above=0.0)),
    "thrown_into_wall_damage_percent": ("ThrownIntoWallDamagePercentStat", generator.CodeBuiltStat(above=0.0)),
    "summon_released_by_your_hits": ("SummonReleasedByYourHitsStat", generator.CodeBuiltStat(exactly=1.0)),
    "aura_becomes_one_call": ("AuraBecomesOneCallStat", generator.CodeBuiltStat(exactly=1.0)),
}

#: The sentences as ruled, each the whole sentence cell of its pool row.
RULED = {
    "DTH-STF-S-6": "Your Grave Mouth opens in your staff instead of on the ground: for 4 seconds each of your hits lets a "
                   "wisp out at the enemy struck, up to 8",
    "DTH-SW-S-2": "Your Death Warrant is signed on every enemy within 4 meters of its target, up to 4",
    "DTH-FST-P-3": "Hemlock can be flicked onto an enemy within 8 meters instead: for 6 seconds every blow that lands on "
                   "it, from you, your minions or your allies, rolls 100% Poison chance on it",
    "DTH-WHP-P-6": "While Death Grip lasts, your blows throw what they hit 1 meter away instead, each throw within 5 "
                   "seconds of the last on the same enemy going half as far, and an enemy thrown into a wall or obstacle "
                   "takes 100% weapon damage",
    "DTH-GS-P-6": "Your Grave Muster becomes one call: it Cripples every enemy within 8 meters by 40% for 4 seconds at "
                  "once, and each minion within it carries the 25% increased damage for 8 seconds wherever it goes",
    "DTH-WHP-P-1": "While Death Grip lasts, every enemy within 4 meters of the one you hit is dragged or thrown with it, "
                   "half as far",
    "DTH-WHP-P-2": "While Death Grip lasts, an enemy your blows move to within 1.5 meters of you is Pinned there until "
                   "Death Grip ends",
    "DTH-WHP-P-4": "While Death Grip lasts, an enemy dragged or thrown into another enemy deals 50% weapon damage to both",
    "DTH-WHP-P-5": "While Death Grip lasts, repeat drags or throws on an enemy do not go half as far; instead each one "
                   "rolls 100% Necrosis chance on it",
    "DTH-GS-P-2": "Timed minions you raise while your Grave Muster lasts reserve no Fervour, and every one of them "
                  "crumbles when it ends",
    "DTH-GS-P-3": "When your Grave Muster ends, every minion of yours holding its damage increase explodes",
    "DTH-GS-P-4": "Your minions holding Grave Muster's damage increase turn every enemy within 3 meters of them on "
                  "themselves; Bosses are not fooled",
}

BUILT = ("DTH-STF-S-6", "DTH-SW-S-2", "DTH-FST-P-3", "DTH-WHP-P-6", "DTH-GS-P-6")
LOCKED = {
    "DTH-WHP-P-3": "DTH-WHP-P-6",
    "DTH-GS-P-5": "DTH-GS-P-6",
    "DTH-GS-P-7": "DTH-GS-P-6",
    "DTH-STF-S-2": "DTH-STF-S-6",
    "DTH-FST-P-1": "DTH-FST-P-3",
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
        assert re.search(rf'::{constant} = TEXT\("{stat}"\);', templates), stat
        assert f'TEXT("{stat}"),' in listed, stat
        assert re.search(rf'\{{TEXT\("{stat}"\), &Probe\w+\}}', probes), stat
        assert generator.CODE_BUILT_STATS.get(stat) == bound, stat


def test_the_ruled_sentences_are_the_pool_s_verbatim():
    rows = _rows()
    for row_id, sentence in RULED.items():
        assert rows[row_id][1] == sentence, row_id


def test_the_five_are_code_built_and_name_their_stats():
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
    # CONTROL: rows the batch keeps open are not locked, a reworded one and one ruled to combine (DTH-SW-S-1).
    assert "LOCKED OUT" not in rows["DTH-WHP-P-2"][4]
    assert "LOCKED OUT" not in rows["DTH-SW-S-1"][4]


def test_no_pin_row_says_bosses_are_spared():
    """Pins have no boss exemption (`ApplyPin`, #1149), so the ruling of 2026-12-19 took the clause off DTH-WHP-P-2."""
    rows = _rows()
    assert "Bosses are not" not in rows["DTH-WHP-P-2"][1]
    # CONTROL: the taunt row keeps its clause, which the code honours (`CataclysmTaunt.cpp`).
    assert rows["DTH-GS-P-4"][1].endswith("Bosses are not fooled")
