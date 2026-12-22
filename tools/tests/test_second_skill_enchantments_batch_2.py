"""The second batch for skills that had no enchantment an item could roll, 2026-12-21.

Six code-built skill enchantments: Ashen Edge (DEM-SW-P-1), Hex of Cinders (DEM-WND-P-6), Blood Frenzy (WAR-GAX-P-1),
Cold Blood (DTH-SW-P-4), Exhume (DTH-GAX-U-3) and Grim Reach (DTH-SPR-P-4). What each does in play is the Unreal group
`Cataclysm.SecondSkillEnchantment.`; these check what Python can see: each stat is declared in code, listed with the
player's stats, probed by the stat-exemption table and bounded by the generator; the sentences are the pool's verbatim;
the figures the code holds as constants are the ones the sentences state; and the generator accepts the rows as they
will be written and refuses the wrong ones.
"""

from __future__ import annotations

import csv
import re
import sys
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables as generator  # noqa: E402

SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
ABILITIES = SOURCE / "AbilitySystem"
POOL = REPO_ROOT / "docs" / "Skill_Enchantments.md"

EXHUME = "summon_health_and_damage"
EXHUME_SCOPE = "Item.Weapon.Greataxe, Element.Death, Slot.Ultimate"

#: Each stat and the constant that names it in `CataclysmSkillTemplates.cpp`. Blood Frenzy's row has no stat of its own.
STATS = {
    "buff_third_burning_hit_consumes_more_percent": "BuffThirdBurningHitConsumesStat",
    "debuff_burn_ticks_splash_percent": "DebuffBurnTicksSplashPercentStat",
    "buff_kills_add_seconds_not_fervour": "BuffKillsAddSecondsNotFervourStat",
    EXHUME: "SummonHealthAndDamageStat",
    "buff_end_quick_short_grip_seconds": "BuffEndQuickShortGripSecondsStat",
}

#: The sentences as the pool states them, each the whole sentence cell of its row.
SENTENCES = {
    "DEM-SW-P-1": "While Ashen Edge lasts, every third hit you land on a burning enemy consumes its fire for 50% more "
                  "damage",
    "DEM-WND-P-6": "Each burn tick on a hexed enemy splashes 20% of its damage to enemies within 3 meters",
    "WAR-GAX-P-1": "Casting Blood Frenzy rolls 100% bleed chance on every enemy within 15 metres",
    "DTH-SW-P-4": "While Cold Blood lasts your kills give no Fervour; instead each adds 1 second to Cold Blood, up to "
                  "12 seconds",
    "DTH-GAX-U-3": "Exhume raises 2 Bone Reapers for the Fervour of one, each with 40% less health and damage",
    "DTH-SPR-P-4": "When Grim Reach ends, your grip slides back: for 5 seconds your attacks reach 2 meters less and are "
                   "40% faster",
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
    declared = (ABILITIES / "CataclysmSkillTemplates.cpp").read_text(encoding="utf-8")
    for stat, constant in STATS.items():
        assert re.search(rf'::{constant} =\s+TEXT\("{stat}"\);', declared), stat
        assert f'TEXT("{stat}"),' in listed, stat
        assert re.search(rf'\{{TEXT\("{stat}"\), &Probe\w+\}}', probes), stat
        if stat == EXHUME:
            assert stat in generator.CODE_BUILT_STATS_WITH_THEIR_OWN_REFUSAL
        else:
            assert generator.CODE_BUILT_STATS.get(stat) == generator.CodeBuiltStat(above=0.0), stat


def test_the_sentences_are_the_pool_s_verbatim():
    rows = _rows()
    for row_id, sentence in SENTENCES.items():
        assert rows[row_id][1] == sentence, row_id


def test_the_six_are_code_built_and_name_what_gives_them():
    rows = _rows()
    for row_id in SENTENCES:
        # CODE BUILT until a script writes its workbook row, and BUILT after, keeping "(the code 2026-12-21)".
        assert re.search(r"CODE BUILT 2026-12-21 as (?:a )?`|BUILT 20\d\d-\d\d-\d\d as (?:a )?`[^|]*"
                         r"\(the code 2026-12-21\)", rows[row_id][4]), row_id
    named = " ".join(rows[row_id][4] for row_id in SENTENCES)
    for name in [*STATS, "roll_skill_ailments"]:
        assert f"`{name}`" in named, name


def test_the_figures_held_in_code_are_the_sentences():
    """The counts, seconds, metres and percents a sentence states beside its row's own value, which no row can move."""
    header = (ABILITIES / "CataclysmSkillTemplates.h").read_text(encoding="utf-8")
    for kind, constant, value, words, row_id in (
            ("int32", "BurningHitsToConsume", "3", "every third hit", "DEM-SW-P-1"),
            ("float", "BurnTickSplashWithinCm", "300.0f", "within 3 meters", "DEM-WND-P-6"),
            ("float", "MostSecondsWithKills", "12.0f", "up to 12 seconds", "DTH-SW-P-4"),
            ("float", "ShortGripLessReachCm", "200.0f", "reach 2 meters less", "DTH-SPR-P-4"),
            ("float", "ShortGripIncreasedAttackSpeed", "40.0f", "are 40% faster", "DTH-SPR-P-4")):
        assert f"static constexpr {kind} {constant} = {value};" in header, constant
        assert words in SENTENCES[row_id], constant


def _exhume_row(**changed) -> dict:
    return {"Name": "Positive_Test#1", "Stat": EXHUME, "ValueKind": "more", "ValueLow": -40.0, "ValueHigh": -40.0,
            "RequiredTags": EXHUME_SCOPE, "Action": "", **changed}


def _exhume_refused(row: dict) -> list[str]:
    return generator.refuse_a_summon_health_and_damage_row_the_game_cannot_read("EnchantmentEffects", [row])


def test_exhume_s_row_passes_as_it_will_be_written():
    assert _exhume_refused(_exhume_row()) == []
    # CONTROL: the refusal reads only its own stat.
    assert _exhume_refused(_exhume_row(Stat="shape_count", ValueKind="flat", RequiredTags="")) == []


@pytest.mark.parametrize("wrong", [
    {"ValueKind": "flat"},
    {"Action": "hit_dealt"},
    {"RequiredTags": ""},
    {"ValueLow": 0.0, "ValueHigh": 0.0},
    {"ValueLow": -100.0},
], ids=["a flat row", "an action row", "an unscoped row", "a row at nought", "a row leaving nothing"])
def test_exhume_s_row_is_refused_where_the_game_would_read_it_wrongly(wrong):
    refused = _exhume_refused(_exhume_row(**wrong))
    assert len(refused) == 1 and EXHUME in refused[0], refused


def _reserve_refused(tags: str) -> list[str]:
    return generator.refuse_a_reserve_percent_row_the_game_cannot_read("EnchantmentEffects", [
        {"Name": "Positive_Test#3", "Stat": "minion_reserve_percent_less", "ValueKind": "flat", "ValueLow": 50.0,
         "ValueHigh": 50.0, "RequiredTags": tags, "Action": ""}])


def test_exhume_s_half_reserve_passes_and_another_skill_s_does_not():
    """Exhume asks for its reserve with its own tags, which hold the row's three; the scope is one skill's, a Summon row
    that states a reserve. A skill the generator does not name is still refused."""
    assert generator.EXHUME_SCOPE == EXHUME_SCOPE
    assert _reserve_refused(EXHUME_SCOPE) == []
    refused = _reserve_refused("Item.Weapon.Crossbow, Element.War, Slot.Special")
    assert len(refused) == 1 and "under the required tags" in refused[0], refused
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        rows = list(csv.DictReader(handle))
    wanted = {tag.strip() for tag in EXHUME_SCOPE.split(",")}
    named = [row for row in rows if wanted <= {tag.strip() for tag in row["Tags"].split(",")}]
    assert [row["SkillName"] for row in named] == ["Exhume"], named
    assert named[0]["Shape"] == "Summon" and "FervourReserve=15;" in named[0]["ShapeParams"], named


def test_blood_frenzy_s_fifteen_metres_are_the_furthest_a_row_may_roll():
    """The skill's own radius, so the row reaches exactly the enemies the buff then counts."""
    skills = (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").read_text(encoding="utf-8-sig")
    frenzy = next(line for line in skills.splitlines() if ",Blood Frenzy," in line)
    assert "Radius=15;" in frenzy
    assert "within 15 metres" in SENTENCES["WAR-GAX-P-1"]
    assert generator.MAX_ROLL_SKILL_AILMENTS_METRES == 15.0


def test_every_payment_for_a_kill_is_marked_as_one():
    """Cold Blood's kills give no Fervour by any way that pays for a kill. `GainOnOwnKill`, the `kill` rows and the row
    for a death nearby ask the buff themselves; a skill's own `KillFervour` and its like go through `GainStated`, which
    asks only when it is told the payment is for a kill. So every caller paying a kill must say so."""
    paid = []
    for path in sorted(SOURCE.rglob("*.cpp")):
        if path.parent.name == "Tests":
            continue
        text = path.read_text(encoding="utf-8")
        # A call, and not the function's own definition, which has its return type in front.
        for match in re.finditer(r"(?<!^float )UCataclysmFervour::GainStated\(((?:[^()]|\((?:[^()]|\([^()]*\))*\))*)\)", text,
                                 flags=re.M):
            paid.append((path.name, " ".join(match.group(1).split())))
    # CONTROL: the reader finds the calls it is meant to.
    assert len(paid) >= 4, paid
    kills = [call for call in paid if re.search(r"Kill", call[1])]
    assert kills, paid
    unmarked = [call for call in kills if not re.search(r"true\s*$", call[1])]
    assert not unmarked, unmarked
