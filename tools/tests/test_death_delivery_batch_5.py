"""The Death delivery batch 5, accepted by the coordinating session 2026-12-19.

Two code-built skill enchantments (DTH-WHP-U-4, DTH-FST-H-1) whose workbook rows wait. What each does in play is the
Unreal group `Cataclysm.LastTollAndGravetouch.`; these check what Python can see: each stat is declared in code, listed
with the player's stats, probed by the stat-exemption table and bounded by the generator; the ruled sentences are the
pool's verbatim; and the burst lays the wound before its damage, which is what lets a burst's kill burst in turn.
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

#: Each stat, the file that declares it, the constant that names it in code, and the generator's bound.
STATS = {
    "strike_hauls_one_at_a_time_seconds": (
        "CataclysmSkillTemplates.cpp", "StrikeHaulsOneAtATimeSecondsStat", generator.CodeBuiltStat(above=0.0)),
    "burst_opens_the_wound": (
        "CataclysmWoundBurst.cpp", "BurstOpensTheWoundStat", generator.CodeBuiltStat(exactly=1.0)),
}

#: The sentences as ruled, each the whole sentence cell of its pool row.
RULED = {
    "DTH-WHP-U-4": "Your Last Toll drags the enemies it catches one at a time, nearest first, over 2 seconds, striking "
                   "each for 350% as it reaches your feet",
    "DTH-FST-H-1": "Gravetouch's burst opens the same wound on every enemy it hits, so one burst can set off the next",
}


def _rows() -> dict[str, list[str]]:
    rows = {}
    for line in POOL.read_text(encoding="utf-8").splitlines():
        match = re.match(r"\| (DTH-[A-Z0-9]+-[A-Z]-\d) \|", line)
        if match:
            rows[match.group(1)] = [cell.strip() for cell in line.strip().strip("|").split("|")]
    return rows


def test_each_stat_is_declared_listed_probed_and_bounded():
    listed = (SOURCE / "Character" / "CataclysmPlayerClassStats.cpp").read_text(encoding="utf-8")
    probes = (SOURCE / "Tests" / "CataclysmStatExemptionTests.cpp").read_text(encoding="utf-8")
    for stat, (file, constant, bound) in STATS.items():
        declared = (SOURCE / "AbilitySystem" / file).read_text(encoding="utf-8")
        assert re.search(rf'::{constant} =\s+TEXT\("{stat}"\);', declared), stat
        assert f'TEXT("{stat}"),' in listed, stat
        assert re.search(rf'\{{TEXT\("{stat}"\), &Probe\w+\}}', probes), stat
        assert generator.CODE_BUILT_STATS.get(stat) == bound, stat


def test_the_ruled_sentences_are_the_pool_s_verbatim():
    rows = _rows()
    for row_id, sentence in RULED.items():
        assert rows[row_id][1] == sentence, row_id


def test_the_two_are_code_built_and_name_their_stats():
    rows = _rows()
    for row_id in RULED:
        # CODE BUILT until its workbook row was written by `apply_code_built_rows_batch11_2026_12_20.py`, and BUILT
        # after, keeping "(the code 2026-12-19)".
        assert re.search(r"CODE BUILT 2026-12-19 as `|BUILT 20\d\d-\d\d-\d\d as `[^|]*\(the code 2026-12-19\)",
                         rows[row_id][4]), row_id
    named = " ".join(rows[row_id][4] for row_id in RULED)
    for stat in STATS:
        assert f"`{stat}`" in named, stat


def test_the_burst_opens_the_wound_before_its_damage():
    """An enemy the burst kills must already carry the wound when it dies, or the chain stops at the first burst."""
    burst = (SOURCE / "AbilitySystem" / "CataclysmWoundBurst.cpp").read_text(encoding="utf-8")
    body = burst.split("int32 UCataclysmWoundBurst::BurstFromDying(AActor* Dying)", 1)[1].split("\n}\n", 1)[0]
    laid = body.index("LayTheWoundOn(")
    struck = body.index("ApplyDirectDamage(Caster, Near")
    assert laid < struck
    # CONTROL: the damage call is inside the same loop over the caught enemies, after the laying.
    loop = body.index("for (AActor* Near : Caught)")
    assert loop < laid
