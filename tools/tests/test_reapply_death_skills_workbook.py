"""`tools/reapply_death_skills_workbook.py` writes the Death weapon skills into the design workbook, and only those cells.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

WHY THIS EXISTS. Issue #2885: the owner approved the 40 drafted Death skills and five Death one-handed Crossbow skills
on 2026-11-24. The workbook is a binary git cannot merge, so the branch building them records its edit as a script that
redoes it on whatever workbook development holds (the coordinating session's instruction of 2026-11-24). These checks
hold the script to the generated table the game reads, run it on a copy of the workbook put back to the state before
the edit, and show it refusing a cell somebody else changed, so the real file is never touched.
"""

from __future__ import annotations

import csv
import pathlib
import sys


REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables as gen  # noqa: E402
import reapply_death_skills_workbook as script  # noqa: E402

SKILLS_CSV = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"
MINIONS_CSV = REPO_ROOT / "game" / "Data" / "MinionTypes.csv"


def csv_rows(path: pathlib.Path) -> dict[str, dict[str, str]]:
    with path.open(encoding="utf-8-sig", newline="") as handle:
        return {row["Name"]: row for row in csv.DictReader(handle)}


def number(cell: object) -> float:
    """A row's figure as the generator writes it: -1 for a figure the row does not state."""
    return gen.UNSTATED_SKILL_NUMBER if cell is None else float(cell)


# --------------------------------------------------------------------------
# The script's own data
# --------------------------------------------------------------------------

def test_the_rows_are_the_45_the_owner_approved():
    """40 for the nine Death weapons and five for the Crossbow, each weapon's five slots once."""
    script.check_rows()
    by_weapon: dict[str, set[str]] = {}
    for row in script.ROWS:
        by_weapon.setdefault(row.weapon, set()).add(row.slot)
    assert set(by_weapon) == {"Sword", "Greatsword", "Greataxe", "Staff", "Wand", "Fist", "Whip", "Spear",
                              "Crossbow"}
    assert all(slots == {"Support", "Heavy", "Special", "Movement", "Ultimate"} for slots in by_weapon.values())


def test_a_row_is_written_whole_exactly_when_what_it_needs_is_built():
    """`works` is the rule the whole script turns on, so it is checked against `BUILT` directly. Twelve rows needed only
    N22, C3 or nothing after slice DS1; slice DS2 built N1, N2, N3, N4, N11 and N16 and saw None Spared's range ruled,
    and ten more are whole; slice DS3 built N5, N6, N7, N8 and N10, and nine more are; slice DS4 built N9, N12, N13,
    N15, N17 and N21, and eight more are; slice DS5 built N14, N18, N19, C1 and C2, and five more are. The Death finish
    slice A (2026-11-26) built C4, and issue #1934 had built the deployable reserve, so the Effigy, the last, is whole."""
    assert script.BUILT <= script.KNOWN_PIECES
    for row in script.ROWS:
        assert row.works == (set(row.needs) <= script.BUILT), row.csv_name
        assert row.waits_on == tuple(piece for piece in row.needs if piece not in script.BUILT), row.csv_name
    assert sum(row.works for row in script.ROWS) == 45
    assert {row.name for row in script.ROWS if row.works} == {
        "Grave Muster", "Wailing Host", "Shallow Graves", "Grasping Dead", "Nightshade", "Soul Lash",
        "Gallows Chain", "Soul Herd", "Reaping Arc", "Pale Stride", "Pale Vault", "Parting Shot",
        # SLICE DS2.
        "Gravebell", "Barrow Guard", "Barrow Leap", "Exhume", "Open Grave", "Marrow Lance", "Bone Choir",
        "Grave Return", "Severing Rush", "None Spared",
        # SLICE DS3.
        "Cold Blood", "Danse Macabre", "Death Warrant", "Death Rattle", "Grim Swath", "Hungering Soul",
        "Restless Spirits", "Last Toll", "Pale Rider",
        # SLICE DS4.
        "Mercy Stroke", "Grave Mouth", "Soul Snare", "Requiem", "Quietus", "Hemlock", "Death Grip", "Grim Reach",
        # SLICE DS5.
        "Wraithwalk", "Gravetouch", "Soul Lance", "Carrion Crows", "Coffin Nail",
        # THE DEATH FINISH SLICE A.
        "Effigy"}


def test_no_row_waits_after_the_death_finish_slice_a():
    """The rows still waiting and the pieces they wait on, so a slice that builds one sees exactly which rows move.
    Slice DS5 left the Effigy waiting on the Soul Collector's Siphon keystone (C4) and on a Death deployable's reserve.
    The Death finish slice A (2026-11-26) built C4, and issue #1934 made a placed machine hold its reserve on
    2026-11-25, so nothing waits. THE CONTROL is the Effigy's own `needs`, which still names both pieces: a `BUILT`
    without either would leave it waiting again."""
    waiting = {row.name: row.waits_on for row in script.ROWS if not row.works}
    assert waiting == {}
    effigy = next(row for row in script.ROWS if row.name == "Effigy")
    assert {"C4", "DeployableReserve"} <= set(effigy.needs)
    assert "SiphonsAround=1" in effigy.params and "MaxActive" not in effigy.params


def test_a_rising_curse_waits_with_the_summon_row_its_kind_is_read_from():
    """N5 READS WHAT RISES FROM THE ONE SUMMON ROW OF ITS DAMAGE TYPE RAISING THE KIND (`validate_risen_kinds`), so a
    curse stating `RisesAs` can be written whole only once that row is: Death Rattle's husk with Shallow Graves, Soul
    Snare's wisp with Grave Mouth. THE CONTROL that the rule binds: Soul Snare is whole only with Grave Mouth, whose N12
    it needs as well as N5, so a `BUILT` without N12 leaves both waiting together. Both are whole since slice DS4."""
    rows = {row.name: row for row in script.ROWS}
    for curse, raiser in (("Death Rattle", "Shallow Graves"), ("Soul Snare", "Grave Mouth")):
        kind = next(piece.split("=", 1)[1] for piece in (p.strip() for p in rows[curse].params.split(";"))
                    if piece.startswith("RisesAs="))
        assert f"Minions={kind}:" in rows[raiser].params, (curse, raiser)
        assert set(rows[raiser].needs) <= set(rows[curse].needs) | {"C3"}, (curse, raiser)
        if rows[curse].works:
            assert rows[raiser].works, (curse, raiser)
    assert "N12" in rows["Soul Snare"].needs and "N12" in rows["Grave Mouth"].needs
    assert rows["Death Rattle"].works and rows["Soul Snare"].works and rows["Grave Mouth"].works


def test_no_death_row_outranges_the_corrupted_sentinel():
    """THE COORDINATING SESSION'S RULING OF 2026-11-24, "Range: 14 m": no player attack may out-range the Corrupted
    Sentinel's reach (issue #352), so None Spared and Coffin Nail fell from 17 m and Soul Lance and Pale Rider from 16.
    `test_the_sentinel_reach_is_the_longest_range_any_player_attack_has` reads only the rows written whole; this reads
    every row the script holds, the waiting ones too, so a row cannot carry a longer range into the table later. THE
    CONTROL is that the four rows the ruling moved are among those read and state 14, in their numbers and sentences."""
    sys.path.insert(0, str(REPO_ROOT / "sim"))
    from cataclysm_sim.enemy_abilities import ATTACK_REACH

    reach = ATTACK_REACH["Corrupted Sentinel"]
    # READ AS TEXT AND NOT THROUGH THE GENERATOR'S PARSER, which refuses the keys a waiting row is waiting on. THE
    # ATTACKING SHAPES ONLY, as `player_attack_ranges` in tools/tests/test_enemy_abilities.py counts them: a Debuff and
    # a Summon are not what the Sentinel is struck from, so Death Warrant's 15 m curse is not one.
    ranges = {}
    for row in script.ROWS:
        if row.shape not in ("Projectile", "Strike", "Movement"):
            continue
        stated = [piece.split("=", 1)[1] for piece in (p.strip() for p in row.params.split(";"))
                  if piece.startswith("Range=")]
        ranges[row.name] = float(stated[0]) if stated else 0.0
    assert {name: metres for name, metres in ranges.items() if metres > reach} == {}
    for name in ("None Spared", "Coffin Nail", "Soul Lance", "Pale Rider"):
        assert ranges[name] == reach == 14.0, name
        description = next(row.description for row in script.ROWS if row.name == name)
        assert "14 meters" in description and "16 meters" not in description and "17 meters" not in description, name


def test_every_row_the_script_writes_whole_is_accepted_by_the_generator():
    """THE SCRIPT'S SHAPES ARE THE GENERATOR'S TO JUDGE. A row written whole with a key the generator refuses would
    stop generation; each is parsed here with the generator's own reader, one row at a time."""
    for row in script.ROWS:
        if row.works:
            gen.parse_shape_params(row.params, row.shape, row.csv_name)


# --------------------------------------------------------------------------
# The committed data holds what the script writes
# --------------------------------------------------------------------------

def test_the_committed_workbook_holds_the_edit(tmp_path):
    """Against the workbook with `tools/apply_heavy_no_cooldown_2026_12_16.py` taken out, which rewrote the Death
    Heavies' cooldown, mana, damage and Mercy Stroke's words after this script (ruling B of 2026-12-16,
    `before_heavy_no_cooldown.py`). The rows that script rewrote are held to its figures by the test below."""
    from before_heavy_no_cooldown import workbook

    assert script.check(workbook(tmp_path)), (
        "docs/All_Things_Cataclysm.xlsx, with the Heavy no-cooldown edit taken out, does not hold every cell the "
        "script writes; run it")


def test_the_generated_table_holds_every_row_as_the_script_writes_it():
    """The CSV the game reads, row by row: name, description, tags with the slot's added by the generator, the shape
    only for a row written whole, and every figure.

    A HEAVY ROW `tools/apply_heavy_no_cooldown_2026_12_16.py` rewrote since is held to that script's figures and words
    for the cells it rewrote, and to its Use Time (the owner's "No cooldown, slower swing (Recommended)")."""
    import apply_heavy_no_cooldown_2026_12_16 as heavy

    later = {row.name: row for row in heavy.HEAVY_ROWS}
    rows = csv_rows(SKILLS_CSV)
    rewritten = 0
    for death in script.ROWS:
        row = rows.get(death.csv_name)
        assert row is not None, f"{death.csv_name} is not in {SKILLS_CSV.name}"
        after = {column: cell[1] for column, cell in later[death.name].cells().items()} if death.name in later else {}
        rewritten += bool(after)
        assert row["SkillName"] == death.name
        assert row["SkillDescription"] == after.get("Skill Description", death.description)
        assert row["Tags"] == f"{death.tags}, Slot.{death.slot}"
        assert row["Shape"] == (death.shape if death.works else ""), death.csv_name
        assert row["ShapeParams"] == (after.get("Shape Params", death.params) if death.works else ""), death.csv_name
        for column, sheet_column, figure in (("CritChancePercent", None, death.crit),
                                             ("DamagePercent", "Damage Percent", death.damage),
                                             ("Cooldown", "Cooldown", death.cooldown),
                                             ("ManaCost", "Mana Cost", death.mana),
                                             ("FervourCost", None, death.fervour)):
            assert float(row[column]) == number(after.get(sheet_column, figure)), (death.csv_name, column)
        if after:
            assert float(row["UseTime"]) == later[death.name].use_time, death.csv_name
    assert rewritten > 0, "no Death row is a Heavy the later script rewrote, so the override above checks nothing"


def test_the_generated_minion_table_holds_the_kinds_the_script_writes():
    rows = csv_rows(MINIONS_CSV)
    header = {"Family": 1, "BaseHealth": 2, "HealthPerLevel": 3, "BaseDamage": 4, "DamagePerLevel": 5,
              "AttackIntervalSeconds": 6, "MoveSpeed": 7, "ThreatPercent": 8, "ReachCm": 9, "NoticeRadiusCm": 10,
              "TargetMode": 11, "Tags": 12, "ExplosionPercentOfOwnDamage": 13}
    for name, values in script.MINION_ROWS.items():
        row = rows.get(name)
        assert row is not None, f"{name} is not in {MINIONS_CSV.name}"
        for column, index in header.items():
            wanted = values[index]
            if isinstance(wanted, str):
                assert row[column] == wanted, (name, column)
            else:
                assert float(row[column]) == float(wanted), (name, column)


def test_the_shade_draws_no_attention_as_wailing_host_says():
    """A JUDGEMENT OF 2026-11-24, recorded in docs/DECISIONS.md: the draft gave the Shade a threat of 20, and since the
    owner's decision of 2026-11-01 (issue #2553) only nought makes the nearest-enemy search pass a minion over. Wailing
    Host's sentence says the enemies "pay them little attention"."""
    assert float(csv_rows(MINIONS_CSV)["Shade"]["ThreatPercent"]) == 0.0
    assert "pay them little attention" in csv_rows(SKILLS_CSV)["Death_Greatsword_Special"]["SkillDescription"]


# --------------------------------------------------------------------------
# The script, run on a copy
# --------------------------------------------------------------------------
