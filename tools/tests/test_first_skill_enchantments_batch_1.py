"""The first batch for skills that had no enchantment an item could roll, 2026-12-21.

Six code-built skill enchantments: Slipstream (DEM-DAG-P-2), Vesselstep (DEM-STF-M-6), The Gathering (DEM-WHP-U-2),
Whisper of Madness (DEM-WND-S-1), Phalanx Stance (WAR-SPR-P-1) and Pale Rider (DTH-SPR-U-2). What each does in play is
the Unreal group `Cataclysm.FirstSkillEnchantment.`; these check what Python can see: each stat is declared in code,
listed with the player's stats, probed by the stat-exemption table and bounded by the generator; the sentences are the
pool's verbatim; every site that asks for a rear hit from a use cast elsewhere also asks Slipstream's row; and the two
figures the code holds as constants are the ones the sentences state.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables as generator  # noqa: E402

SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
ABILITIES = SOURCE / "AbilitySystem"
POOL = REPO_ROOT / "docs" / "Skill_Enchantments.md"

#: Each stat, the file that declares it, the constant that names it in code, and the generator's bound.
STATS = {
    "buff_rear_hits_after_moving_seconds": (
        "CataclysmSkillTemplates.cpp", "BuffRearHitsAfterMovingSecondsStat", generator.CodeBuiltStat(above=0.0)),
    "swap_ground_follows_partner": (
        "CataclysmSkillTemplates.cpp", "SwapGroundFollowsPartnerStat", generator.CodeBuiltStat(exactly=1.0)),
    "gathers_at_aim_within_metres": (
        "CataclysmSkillTemplate.cpp", "GathersAtAimWithinMetresStat", generator.CodeBuiltStat(above=0.0)),
    "debuff_passes_to_more_enemies": (
        "CataclysmSkillTemplates.cpp", "DebuffPassesToMoreEnemiesStat", generator.CodeBuiltStat(above=0.0)),
    "buff_gadgets_volley_metres": (
        "CataclysmSkillTemplates.cpp", "BuffGadgetsVolleyMetresStat", generator.CodeBuiltStat(above=0.0)),
    "charge_extends_per_kill_metres": (
        "CataclysmSkillTemplates.cpp", "ChargeExtendsPerKillMetresStat", generator.CodeBuiltStat(above=0.0)),
}

#: The sentences as the pool states them, each the whole sentence cell of its row.
SENTENCES = {
    "DEM-DAG-P-2": "While Slipstream lasts, every hit you land in the 1 second after a movement skill counts as from "
                   "behind",
    "DEM-STF-M-6": "Vesselstep's burning ground follows the creature you traded with for its 4 seconds",
    "DEM-WHP-U-2": "The Gathering gathers the heap at the aimed point up to 12 meters away instead of at your feet",
    "DEM-WND-S-1": "Madness spreads: every 2 seconds it passes from a mad enemy to one more enemy within 4 meters, up "
                   "to 3",
    "WAR-SPR-P-1": "Your Phalanx Stance makes every gadget within 10 meters fire at every enemy in its range at once",
    "DTH-SPR-U-2": "Each enemy your Pale Rider kills adds 2 meters to the charge, up to 28 meters",
}


def _rows() -> dict[str, list[str]]:
    rows = {}
    for line in POOL.read_text(encoding="utf-8").splitlines():
        match = re.match(r"\| ((?:DEM|WAR|DTH)-[A-Z0-9]+-[A-Z]-\d) \|", line)
        if match:
            rows[match.group(1)] = [cell.strip() for cell in line.strip().strip("|").split("|")]
    return rows


def test_each_stat_is_declared_listed_probed_and_bounded():
    listed = (SOURCE / "Character" / "CataclysmPlayerClassStats.cpp").read_text(encoding="utf-8")
    probes = (SOURCE / "Tests" / "CataclysmStatExemptionTests.cpp").read_text(encoding="utf-8")
    for stat, (file, constant, bound) in STATS.items():
        declared = (ABILITIES / file).read_text(encoding="utf-8")
        assert re.search(rf'::{constant} =\s+TEXT\("{stat}"\);', declared), stat
        assert f'TEXT("{stat}"),' in listed, stat
        assert re.search(rf'\{{TEXT\("{stat}"\), &Probe\w+\}}', probes), stat
        assert generator.CODE_BUILT_STATS.get(stat) == bound, stat


def test_the_sentences_are_the_pool_s_verbatim():
    rows = _rows()
    for row_id, sentence in SENTENCES.items():
        assert rows[row_id][1] == sentence, row_id


def test_the_six_are_code_built_and_name_their_stats():
    rows = _rows()
    for row_id in SENTENCES:
        # CODE BUILT until a script writes its workbook row, and BUILT after, keeping "(the code 2026-12-21)".
        assert re.search(r"CODE BUILT 2026-12-21 as `|BUILT 20\d\d-\d\d-\d\d as `[^|]*\(the code 2026-12-21\)",
                         rows[row_id][4]), row_id
    named = " ".join(rows[row_id][4] for row_id in SENTENCES)
    for stat in STATS:
        assert f"`{stat}`" in named, stat


def test_every_rear_hit_judged_from_a_place_also_asks_the_attackers_own_skills():
    """`IsBehind` asks them itself: Slipstream's row after a move, and Grave Shroud's first seconds (issue #2885).
    `IsBehindFrom` is given a place and no attacker, so a player's hit judged by it must ask beside it, or a gadget's
    copy of a skill and a projectile cast from one would miss both. A deployable's blast on its own wearer is the one
    judged without it: the wearer is struck there and does not strike an enemy."""
    asks = "UCataclysmSkillEffects::CountsEveryHitAsFromBehind("
    effects = (ABILITIES / "CataclysmSkillEffects.cpp").read_text(encoding="utf-8")
    both = effects.split("bool UCataclysmSkillEffects::CountsEveryHitAsFromBehind(", 1)[1].split("\n}", 1)[0]
    assert "UCataclysmSelfBuffSkill::StrikesFromBehindAfterMoving(Attacker)" in both, both
    assert "UCataclysmAuraSkill::StrikesFromBehindAsItBegins(Attacker)" in both, both
    behind = effects.split("bool UCataclysmSkillEffects::IsBehind(", 1)[1].split("\n}", 1)[0]
    assert "if (CountsEveryHitAsFromBehind(Attacker))" in behind, behind
    template = (ABILITIES / "CataclysmSkillTemplate.cpp").read_text(encoding="utf-8")
    # FROM `CastOrigin()` FOR WHAT A USE STRIKES, since 2026-12-21: a use may start from a minion as well (Gathering Dark).
    judged = dict(re.findall(r"IsBehindFrom\((?:FreeRepeatOrigin|CastOrigin\(\)), (\w+)\)\s*(.{0,80})", template,
                             flags=re.S))
    assert sorted(judged) == ["Ally", "Target", "Wearer"], judged
    assert asks in judged["Target"] and asks in judged["Ally"], judged
    assert asks not in judged["Wearer"], judged
    shot = (ABILITIES / "CataclysmProjectile.cpp").read_text(encoding="utf-8")
    judged = re.findall(r"IsBehindFrom\(StrikesFromPoint, Target\)\s*(.{0,80})", shot, flags=re.S)
    assert len(judged) == 1 and asks in judged[0], judged


def test_the_figures_held_in_code_are_the_sentences():
    """The metres and seconds a sentence states beside its row's own value, which no row can move."""
    header = (ABILITIES / "CataclysmSkillTemplates.h").read_text(encoding="utf-8")
    for constant, value, words, row_id in (
            ("PassesOnEverySeconds", "2.0f", "every 2 seconds", "DEM-WND-S-1"),
            ("PassesOnWithinCm", "400.0f", "within 4 meters", "DEM-WND-S-1"),
            ("MostExtendedChargeCm", "2800.0f", "up to 28 meters", "DTH-SPR-U-2")):
        assert f"static constexpr float {constant} = {value};" in header, constant
        assert words in SENTENCES[row_id], constant
