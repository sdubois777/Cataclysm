"""W6, a self buff's `Grants`, and Battle Rage's refill, on the generator's side. Issue #2972, slice WS2.

The coordinating session's rulings of 2026-11-28: a SelfBuff row may state `Grants=stat:kind:value, ...`, the stats the
stat pipeline's own names (armor, attack_speed, evasion, block_chance, damage_reduction, damage_taken, damage) and the
kinds the passive table's `ValueKind` words (flat, increased, more); the parser refuses an unknown stat, an unknown
kind and a figure that is not a number. Battle Rage (`War_Axe_Support`) states `Grants=damage:increased:15,
attack_speed:increased:20` and `KillRefreshesDuration=1`, each kill putting the rage's time back to its whole.

EACH IS SHOWN BOTH WAYS, accepted and refused. The C++ reader holds the same two closed lists
(`GrantStatNames` and `GrantKindNames` in `CataclysmSkillShape.cpp`), compared here as text, and the Unreal tests read
Battle Rage's cell from `CataclysmWarSkillsTests.cpp`, compared here with the generated table's.
"""

from __future__ import annotations

import csv
import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables as gen  # noqa: E402

WHERE = "Weapon Skills row 262 (War Axe Support)"
PARSER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmSkillShape.cpp"
UNREAL_TESTS = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Tests" / "CataclysmWarSkillsTests.cpp"
WEAPON_SKILLS = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"

BATTLE_RAGE = "Duration=8; Grants=damage:increased:15,attack_speed:increased:20; KillRefreshesDuration=1"


def parse(text: str, shape: str = "SelfBuff") -> dict[str, str]:
    return gen.parse_shape_params(text, shape, WHERE)


def refused(text: str, shape: str = "SelfBuff") -> str:
    with pytest.raises(gen.DataError) as raised:
        parse(text, shape)
    return str(raised.value)


def test_battle_rages_cell_is_accepted_and_reads_its_two_grants():
    params = parse(BATTLE_RAGE)
    assert params["KillRefreshesDuration"] == "1"
    assert gen.parse_grants(params["Grants"], WHERE) == [
        ("damage", "increased", 15.0), ("attack_speed", "increased", 20.0)]


@pytest.mark.parametrize("grants", [
    "armor:flat:50",
    "damage_taken:more:-20",
    "evasion:increased:12.5, block_chance:flat:5",
    "damage_reduction:flat:+4",
])
def test_every_kind_and_a_signed_or_decimal_figure_is_accepted(grants):
    assert parse(f"Duration=6; Grants={grants}")["Grants"] == grants


@pytest.mark.parametrize(("grants", "says"), [
    ("strength:flat:5", "names stat 'strength'"),
    ("Armor:flat:5", "names stat 'Armor'"),
    ("armor:lots:5", "names kind 'lots'"),
    ("armor:removed:1", "names kind 'removed'"),
    ("armor:flat:five", "'five' is not a number"),
    ("armor:flat:1e3", "'1e3' is not a number"),
    ("armor:flat:nan", "'nan' is not a number"),
    ("armor:flat", "is not stat:kind:value"),
    # A FOURTH PART IS READ SINCE SLICE WS4a (`per=`, `when=` or `scope=`), so four parts that are none of those are
    # refused for that, and five for not being an entry at all.
    ("armor:flat:5:6", "its fourth part is not per=, when= or scope="),
    ("armor:flat:5:6:7", "is not stat:kind:value"),
    ("armor:flat:0", "grants nothing"),
    ("armor:flat:5, armor:flat:6", "names armor:flat twice"),
    (",", "names nothing"),
])
def test_a_bad_grant_is_refused_with_the_reason(grants, says):
    assert says in refused(f"Duration=6; Grants={grants}")


@pytest.mark.parametrize("shape", ["Strike", "Aura", "Debuff"])
def test_grants_and_the_refill_are_a_self_buffs_alone(shape):
    """Only the self buff template lays a grant and hears a kill to refill; elsewhere the key would do nothing."""
    assert "has no parameter 'Grants'" in refused("Radius=3; Duration=6; Grants=armor:flat:50", shape)
    assert "has no parameter 'KillRefreshesDuration'" in refused("Radius=3; Duration=6; KillRefreshesDuration=1",
                                                                  shape)


def test_a_refill_with_no_duration_or_beside_duration_per_is_refused():
    assert "no Duration above nought" in refused("Grants=armor:flat:50; KillRefreshesDuration=1")
    assert "and DurationPer" in refused(
        "Duration=8; MoreDamagePer=1; DurationPer=1; ScalingSource=Kill; KillRefreshesDuration=1")
    # THE CONTROLS: a refill switched off asks for nothing, and Butcher's Heat's own cell still reads.
    assert parse("Grants=armor:flat:50; KillRefreshesDuration=0")["KillRefreshesDuration"] == "0"
    assert parse("Duration=8; MoreDamagePer=1; DurationPer=1; ScalingSource=Kill")["DurationPer"] == "1"


def test_the_cpp_reader_holds_the_same_stats_and_kinds():
    source = PARSER.read_text(encoding="utf-8")
    stats_block = re.search(r"GrantStatNames\[\]\s*=\s*\{(.*?)\};", source, re.DOTALL)
    kinds_block = re.search(r"GrantKindNames\[\]\s*=\s*\{(.*?)\};", source, re.DOTALL)
    assert stats_block and kinds_block, f"the two Grants lists were not found in {PARSER.name}"
    stats = set(re.findall(r'TEXT\("([a-z_]+)"\)', stats_block.group(1)))
    kinds = set(re.findall(r'TEXT\("([a-z_]+)"\)', kinds_block.group(1)))
    assert stats == set(gen.GRANT_STATS), (
        f"the C++ only: {sorted(stats - gen.GRANT_STATS)}; the generator only: {sorted(gen.GRANT_STATS - stats)}")
    assert kinds == set(gen.GRANT_KINDS), (
        f"the C++ only: {sorted(kinds - gen.GRANT_KINDS)}; the generator only: {sorted(gen.GRANT_KINDS - kinds)}")
    # THE CONTROL: the kinds are the passive table's own words, less `removed`.
    assert set(gen.GRANT_KINDS) == set(gen.VALUE_KINDS) - {"removed"}


def test_the_generated_row_and_the_unreal_tests_state_battle_rages_cell():
    with WEAPON_SKILLS.open(encoding="utf-8", newline="") as handle:
        rows = {row["Name"]: row for row in csv.DictReader(handle)}
    rage = rows["War_Axe_Support"]
    assert (rage["SkillName"], rage["Shape"], rage["ShapeParams"]) == ("Battle Rage", "SelfBuff", BATTLE_RAGE)
    source = UNREAL_TESTS.read_text(encoding="utf-8")
    stated = re.search(r'BattleRageCell\s*=\s*TEXT\("([^"]*)"\)', source)
    assert stated, f"BattleRageCell was not found in {UNREAL_TESTS.name}"
    assert stated.group(1) == BATTLE_RAGE
