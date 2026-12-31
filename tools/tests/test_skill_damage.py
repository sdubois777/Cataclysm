"""The per-skill damage method of 2026-12-03 (`tools/skill_damage.py`) and the workbook script that writes it.

Each check that could pass by comparing nothing has a control beside it that shows the check reporting a fault.
"""

from __future__ import annotations

import csv
import dataclasses
import pathlib
import statistics
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "sim"))

import skill_costs as sc  # noqa: E402
import skill_damage as sd  # noqa: E402

#: How far a row's expected value at reference conditions may sit from its budget. Rounding to a whole percent and the
#: tie-break are what move it at all.
FIT_TOLERANCE = 0.015

#: The Heavy rows that are traps: their cost is the War session's ruled figure, so the cost scale leaves them out.
HEAVY_TRAPS = ("Gut Wire", "Impaler")


@pytest.fixture(scope="module")
def rows() -> list[sd.Row]:
    return sd.csv_rows()


@pytest.fixture(scope="module")
def ruled_rows(rows) -> list[sd.Row]:
    """`rows` without the Heavy skills written since 2026-12-16: `PINNED_SCALE` and `COST_SCALE` record what the 38 of
    that day gave, and a skill added later is priced by them and moves neither."""
    from before_heavy_no_cooldown import written_then

    return [row for row in rows if written_then(row.slot, row.name)]


@pytest.fixture
def the_share_of_that_day(monkeypatch) -> None:
    """The share of heavily armoured creatures on 2026-12-16, 5 of 14, and what a bleed was worth, half its ticks, for a
    test that replays that day's edit: the pin and the workbook's older cells were made with them. The Void's two creatures
    made the first 5 of 16 on 2026-12-22, and a bleed ticks at a standing target too since 2026-12-23."""
    monkeypatch.setattr(sd, "HEAVILY_ARMOURED", 5.0 / 14.0)
    monkeypatch.setattr(sd, "BLEED_WORTH_OF_MOVEMENT", 0.5)


@pytest.fixture(scope="module")
def heavy(rows) -> dict[str, sd.Figure]:
    return sd.figures(rows, "Heavy")


@pytest.fixture(scope="module")
def csv_by_name() -> dict[str, dict[str, str]]:
    with sd.WEAPON_SKILLS_CSV.open(encoding="utf-8", newline="") as handle:
        return {row["SkillName"]: row for row in csv.DictReader(handle) if row["SkillName"].strip()}


# ---------------------------------------------------------------------------------------------------------------------
# What the table holds is what the method gives.
# ---------------------------------------------------------------------------------------------------------------------

def written_wrong(figures: dict[str, sd.Figure], table: dict[str, dict[str, str]]) -> list[str]:
    """Every batch row whose generated row does not hold the method's figures."""
    wrong = []
    for name, figure in figures.items():
        row = table[name]
        params = sc.shape_params(row["ShapeParams"])
        stated = float(row["DamagePercent"])
        if figure.roll is not None:
            held = (sc.number(params, "DamageRollMin"), sc.number(params, "DamageRollMax"))
            if stated != -1.0 or held != figure.roll:
                wrong.append(f"{name}: states {stated:g} and rolls {held}; the method gives the roll {figure.roll}")
            continue
        if stated != figure.damage:
            wrong.append(f"{name}: states {stated:g}; the method gives {figure.damage}")
        if "MinDamagePercent" in params and sc.number(params, "MinDamagePercent") != figure.damage:
            wrong.append(f"{name}: its ramp starts at {params['MinDamagePercent']}; the method gives {figure.damage}")
        if figure.ramp_max is not None and sc.number(params, "MaxDamagePercent") != figure.ramp_max:
            wrong.append(f"{name}: its ramp tops at {params['MaxDamagePercent']}; the method gives {figure.ramp_max}")
    return wrong


def test_every_heavy_row_states_the_methods_figure(heavy, csv_by_name):
    wrong = written_wrong(heavy, csv_by_name)
    assert wrong == [], "rerun tools/reapply_skill_damage_workbook.py: " + "; ".join(wrong)


def test_the_written_check_reports_a_row_one_off_its_figure(heavy, csv_by_name):
    """THE CONTROL for the check above: one figure moved by one, a roll moved, a ramp's top moved."""
    table = {name: dict(row) for name, row in csv_by_name.items()}
    table["Quench"]["DamagePercent"] = str(heavy["Quench"].damage + 1)
    table["Wild Lash"]["ShapeParams"] = table["Wild Lash"]["ShapeParams"].replace(
        f"DamageRollMax={heavy['Wild Lash'].roll[1]}", "DamageRollMax=450")
    table["Backswing"]["ShapeParams"] = table["Backswing"]["ShapeParams"].replace(
        f"MaxDamagePercent={heavy['Backswing'].ramp_max}", "MaxDamagePercent=350")
    wrong = written_wrong(heavy, table)
    assert [line.split(":")[0] for line in wrong] == sorted(["Quench", "Wild Lash", "Backswing"], key=list(heavy).index)


def test_the_batch_is_every_heavy_strike_and_projectile(heavy, rows):
    expected = {row.name for row in rows if row.slot == "Heavy" and row.shape in ("Strike", "Projectile")}
    assert set(heavy) == expected
    assert len(heavy) == 45


# ---------------------------------------------------------------------------------------------------------------------
# The method's own promises: every row fits its budget, no two rows share a figure, the middle keeps the slot's.
# ---------------------------------------------------------------------------------------------------------------------

def misfits(figures: dict[str, sd.Figure]) -> list[str]:
    return [f"{f.name} {f.fit:.4f}" for f in figures.values() if abs(f.fit - 1.0) > FIT_TOLERANCE]


def test_every_rows_expected_value_is_within_one_and_a_half_percent_of_its_budget(heavy):
    assert misfits(heavy) == []


def test_the_fit_check_reports_a_row_outside_one_and_a_half_percent(heavy, rows):
    """THE CONTROL the coordinating session asked for: a real row, its figure moved 3% off, is reported as failing."""
    figure = heavy["Sundering Arc"]
    row = next(r for r in rows if r.name == figure.name)
    slot_percent = sc.slot_damage_percents()
    terms = sd.terms(row, sd.cooldown_of(row, slot_percent), sd.status_rows())
    moved = round(figure.damage * 1.03)
    off = dataclasses.replace(figure, damage=moved, expected=terms.expected(moved, figure.budget))
    assert abs(off.fit - 1.0) > FIT_TOLERANCE
    assert misfits({**heavy, off.name: off}) == [f"Sundering Arc {off.fit:.4f}"]


def shared(figures: dict[str, sd.Figure], rows: list[sd.Row]) -> list[str]:
    """Figures held by two rows whose Shape Params differ."""
    params = {row.name: row.params_text for row in rows}
    holders: dict[int, list[str]] = {}
    for figure in figures.values():
        holders.setdefault(figure.damage, []).append(figure.name)
    return [f"{damage}: {', '.join(names)}" for damage, names in sorted(holders.items())
            if len({params[name] for name in names}) > 1]


def test_no_two_rows_that_do_different_things_share_a_figure(heavy, rows):
    assert shared(heavy, rows) == []


def test_rows_that_do_the_same_thing_may_share_a_figure_and_the_check_reports_rows_that_do_not(rows):
    """THE CONTROL: two rows with the same Shape Params share their figure and are not reported; the same two figures
    given to rows that differ are."""
    twin = dataclasses.replace(next(r for r in rows if r.name == "Quench"), name="Quench's Twin")
    figures = sd.figures([*rows, twin], "Heavy")
    assert figures["Quench's Twin"].damage == figures["Quench"].damage
    assert shared(figures, [*rows, twin]) == []
    clash = dataclasses.replace(figures["Hollow Cut"], damage=figures["Quench"].damage)
    assert shared({**figures, "Hollow Cut": clash}, [*rows, twin]) == [
        f"{figures['Quench'].damage}: Quench, Hollow Cut, Quench's Twin"]


def test_the_slots_middle_skill_keeps_the_slots_figure(ruled_rows, the_share_of_that_day):
    """Ruled Q1: one scale per slot, set so the method moves damage between skills and does not cut the slot.

    ASKED OF THE HEAVY'S ROWS WITHOUT THEIR USE TIMES since 2026-12-16. Its scale is pinned at what this solve gives
    (`PINNED_SCALE`, ruling B that day), and each figure is then multiplied by its use time over its former cooldown,
    which moves the median with the use times; this proves the pin is the scale Q1 solves for."""
    slot = float(sd.slot_rows()["Heavy"]["DamagePercent"])
    untimed = [dataclasses.replace(row, use_time=None) for row in ruled_rows]
    heavy = sd.figures(untimed, "Heavy")
    assert abs(statistics.median(f.damage for f in heavy.values()) - slot) <= 1.0
    assert abs(statistics.median(f.raw for f in heavy.values()) - slot) < 1e-6
    assert sd.scale_of(untimed, "Heavy") == pytest.approx(sd.PINNED_SCALE["Heavy"], rel=1e-12)


def test_every_figure_is_inside_the_slots_band_and_none_is_held_at_an_end(heavy):
    """Ruled Q2: the Heavy band opens to 100, so no row the method sets has to be held at its floor."""
    band = sd.slot_rows()["Heavy"]
    assert (float(band["DamageLowest"]), float(band["DamageHighest"])) == (100.0, 350.0)
    assert [f.name for f in heavy.values() if f.held] == []


def test_a_roll_keeps_its_spread_and_a_ramp_its_ratio(heavy):
    """Ruled Q5. Wild Lash rolled 50 to 450 around 250 before the ruling, Backswing ramped 175 to 350, Grim Swath 200
    to 350: the ratios of those are kept around the new figures."""
    lash, backswing, swath = heavy["Wild Lash"], heavy["Backswing"], heavy["Grim Swath"]
    assert lash.roll == (round(lash.damage * 50 / 250), round(lash.damage * 450 / 250))
    assert backswing.ramp_max == round(backswing.damage * 350 / 175)
    assert swath.ramp_max == round(swath.damage * 350 / 200)


# ---------------------------------------------------------------------------------------------------------------------
# Each feature moves the figure the way it should: a skill that does more besides its hit gives up hit for it.
# ---------------------------------------------------------------------------------------------------------------------

BASE = "Radius=3; Angle=90"


def raw_figure(params_text: str) -> float:
    """A probe row's unrounded figure, with the slot's scale left at 1 so two probes compare directly."""
    row = sd.Row("Probe", "Heavy", "Strike", params_text)
    terms = sd.terms(row, sd.cooldown_of(row, sc.slot_damage_percents()), sd.status_rows())
    return terms.solve(sd.budget_before_scale("Heavy", "Strike", row.params, 250.0))


@pytest.mark.parametrize("added", [
    "MoreDamageFromBehind=40", "MoreAgainstHeavilyArmoured=20", "ArmourIgnored=40",
    "CritChanceAgainst=5; CritChanceAgainstMax=20", "GroundPercent=20; GroundRadius=2; GroundDuration=5",
    "Burn=1", "Ailment=Bleed", "Ailment=Poison", "Ailment=Necrosis", "Ailment=VoidSplinter",
    "WallImpactPercent=100; Knockback=3", "KillsBelowPercent=5",
    "OnDeath=Burst; BurstPercentOfMaximumHealth=10; OnDeathRange=4", "Knockback=3", "Stagger=1",
    "Stagger=1; StaggerAbovePercent=90", "StunSeconds=1", "Effect=Shred", "ArmourRemoved=20; ArmourRemovedDuration=6",
    "Effect=Cripple; EffectMagnitude=20; EffectDuration=3", "Detonates=1", "CommandStrike=1", "RefundsCooldown=Self",
    "OnDeath=Leap", "SpreadCurses=1", "ForcedMovement=Pin; ForcedMovementDuration=2; EffectMagnitude=30",
    "ScalingSource=HealthMissing; IncreasedDamagePer=1", "ScalingSource=Consume; MoreDamagePer=50; ConsumeBurn=1",
    "ScalingSource=Fervour; MoreDamagePer=0.5", "ChargeTime=2; MinDamagePercent=100; MaxDamagePercent=200",
])
def test_a_feature_that_adds_value_lowers_the_figure(added):
    assert raw_figure(f"{BASE}; {added}") < raw_figure(BASE)


@pytest.mark.parametrize("added", ["Requires=Burning", "HealthCostPercent=5"])
def test_a_setup_or_a_cost_to_its_user_raises_the_figure(added):
    assert raw_figure(f"{BASE}; {added}") > raw_figure(BASE)


def test_a_wider_reach_lowers_the_figure_and_a_single_target_raises_it():
    assert raw_figure("Radius=5; Angle=180") < raw_figure(BASE) < raw_figure(f"{BASE}; MaxTargets=1")
    assert raw_figure("Range=14; Radius=1; Pierce=2") < raw_figure("Range=14; Radius=1")


def test_more_damage_for_each_enemy_a_shot_ran_through_lowers_the_figure():
    """The Void Spear's Lance of Nothing. THE CONTROL: the same growth on a shot that stops at its first enemy."""
    through = "Range=14; Radius=1; Speed=2600; Pierce=99"
    grows = "MoreDamagePer=20; ScalingSource=Pierced"
    assert raw_figure(f"{through}; {grows}") < raw_figure(through)
    stops = "Range=14; Radius=1; Speed=2600"
    assert raw_figure(f"{stops}; {grows}") == raw_figure(stops)


def test_a_feature_that_adds_value_is_counted_even_on_a_single_target():
    single = "Radius=2.5; Angle=60; MaxTargets=1"
    assert raw_figure(f"{single}; MoreDamageFromBehind=40") < raw_figure(single)


# ---------------------------------------------------------------------------------------------------------------------
# Every key a batch row carries is valued, or says why it is not.
# ---------------------------------------------------------------------------------------------------------------------

def unaccounted(rows: list[sd.Row]) -> set[str]:
    return {key for row in rows if sd.in_batch(row.slot, row.shape) for key in row.params
            if key not in sd.VALUED_KEYS and key not in sd.NO_DAMAGE_VALUE}


def test_every_key_a_batch_row_carries_is_valued_or_has_a_reason(rows):
    assert unaccounted(rows) == set()
    assert sd.VALUED_KEYS.isdisjoint(sd.NO_DAMAGE_VALUE)


def test_the_key_check_reports_a_key_nobody_valued(rows):
    """THE CONTROL: a batch row given a key the method has never seen is reported."""
    stray = sd.Row("Probe", "Heavy", "Strike", f"{BASE}; Frobnicates=1")
    assert unaccounted([*rows, stray]) == {"Frobnicates"}


# ---------------------------------------------------------------------------------------------------------------------
# The reference figures are the simulation's, and the pinned figures are what they are recomputed to.
# ---------------------------------------------------------------------------------------------------------------------

def test_the_reference_figures_are_the_simulations():
    from cataclysm_sim import damage, enemy_stats, player_damage

    assert sd.REFERENCE_HIT == pytest.approx(player_damage.damage_per_hit(sd.REFERENCE_TIER), abs=0.05)
    assert sd.REFERENCE_INCREASED == pytest.approx(player_damage.breakdown(sd.REFERENCE_TIER).increased, abs=0.005)
    assert sd.REFERENCE_ELITE_HEALTH == pytest.approx(
        enemy_stats.stats_on_floor("Elite", sd.REFERENCE_TIER).health, abs=0.05)
    assert sd.REFERENCE_ARMOUR == pytest.approx(enemy_stats.stats_on_floor("Common", sd.REFERENCE_TIER).armor, abs=0.05)
    assert sd.ARMOUR_CONSTANT_PER_TIER == damage.ARMOR_CONSTANT_PER_TIER


def test_the_heavily_armoured_share_is_read_from_the_creatures():
    assert sd.HEAVILY_ARMOURED == sd.heavily_armoured_share()


def test_a_row_that_keeps_its_damage_is_within_five_percent_of_the_methods(rows, monkeypatch):
    kept = sd.KEPT_DAMAGE
    monkeypatch.setattr(sd, "KEPT_DAMAGE", {})
    method = sd.figures(rows, "Heavy")
    for name, (at_share, damage) in kept.items():
        assert at_share == sd.HEAVILY_ARMOURED, f"{name}: the share has moved, so ask anew what it deals"
        assert method[name].damage != damage, f"{name} needs no entry"
        assert abs(method[name].damage / damage - 1.0) < 0.05, (name, method[name].damage, damage)


def test_every_ailment_and_debuff_the_method_reads_is_a_row_of_the_status_table():
    status = sd.status_rows()
    for name in [*sd.AILMENT_ROWS.values(), sd.SHRED_ROW]:
        assert name in status, name


def test_the_median_spread_is_the_slots(rows):
    spreads = [h * a for h, a in (sd.spread(r.shape, r.params) for r in rows if sd.in_batch(r.slot, r.shape))]
    assert statistics.median(spreads) == pytest.approx(sd.S_MID["Heavy"])


def test_the_cost_scale_holds_the_slots_average_cost_where_3081_put_it(ruled_rows):
    """Ruled Q3. #3081 priced each Heavy damage row from V, the row's damage x hits x area with all of its ground; the
    scale is that V's mean over the mean budget, across the rows that are not traps. #3081 read each row's damage
    from the figures before this ruling: the slot's 250%, or the four the rows stated (`STATED_BEFORE`).

    THE PIN IS A RECORD, NOT A MEASUREMENT OF THE ROWS AS THEY STAND: it is #3081's average, held so each Heavy's cost
    stays where #3081 put it. So this reads each row's Shape Params as #3081 priced them. They are the rows' own, except
    Molten Cleave's since 2026-12-18 (`apply_molten_cleave_line_across_arc_2026_12_18`): #3081 priced its round 4 m
    patch, and read with its 1.5 m line this average is 1.2936, not 1.3067. The pin is not moved; moving it would
    re-price every Heavy's cost for one row's ground."""
    import apply_molten_cleave_line_across_arc_2026_12_18 as molten
    import reapply_skill_damage_workbook as script

    slot_damage = sc.slot_damage_percents()
    priced = [r for r in ruled_rows if sd.in_batch(r.slot, r.shape) and r.name not in HEAVY_TRAPS]
    assert len(priced) == 36
    priced_by_3081 = {molten.SKILL: sc.shape_params(molten.PARAMS_BEFORE)}
    before = [sc.value_of(r.slot, r.shape, script.STATED_BEFORE.get(r.name), priced_by_3081.get(r.name, r.params),
                          slot_damage, ground_occupancy=1.0) for r in priced]
    budgets = [sd.budget_before_scale(r.slot, r.shape, r.params, slot_damage[r.slot]) for r in priced]
    assert statistics.mean(before) / statistics.mean(budgets) == pytest.approx(sd.COST_SCALE["Heavy"], abs=5e-5)


def test_a_batch_rows_cost_does_not_depend_on_its_damage():
    """Ruled Q3: equal value costs the same, so what a skill gives up in hit for its other effects it does not also
    save in mana. THE CONTROL is a Special row, which the method does not set yet and which #3081 prices from V."""
    slot_damage = sc.slot_damage_percents()
    low = sc.price("Probe", "Heavy", "Strike", 100.0, BASE, slot_damage)
    high = sc.price("Probe", "Heavy", "Strike", 300.0, BASE, slot_damage)
    assert (low.mana, low.cooldown) == (high.mana, high.cooldown)
    assert sc.price("Probe", "Special", "Strike", 100.0, BASE, slot_damage).mana != sc.price(
        "Probe", "Special", "Strike", 300.0, BASE, slot_damage).mana


# ---------------------------------------------------------------------------------------------------------------------
# The workbook script.
# ---------------------------------------------------------------------------------------------------------------------

openpyxl = pytest.importorskip("openpyxl")


def test_the_committed_workbook_holds_the_edit(tmp_path, the_share_of_that_day):
    """Against the workbook with `tools/apply_heavy_no_cooldown_2026_12_16.py` taken out, which rewrote every Heavy's
    damage after this script (ruling B of 2026-12-16, `before_heavy_no_cooldown.py`)."""
    import reapply_skill_damage_workbook as script
    from before_heavy_no_cooldown import workbook

    assert script.check(workbook(tmp_path))


def test_todays_workbook_holds_the_methods_figures(tmp_path):
    """Read with each Heavy's Use Time and weapon, which the script did not hand over until 2026-12-23: it refused Quench's
    right 241% for the 247% of a Quench with a cooldown."""
    import shutil

    import reapply_skill_damage_workbook as script

    assert script.check(pathlib.Path(shutil.copy(script.WORKBOOK, tmp_path / "today.xlsx")))


#: Cells put back to what they held before the ruling, on a copy: (sheet, skill or slot, column, value before).
PUT_BACK = (
    ("Skill Slots", "Heavy", "Damage Lowest", 175),
    ("Weapon Skills", "Quench", "Damage Percent", None),
    ("Weapon Skills", "Quench", "Mana Cost", 14),
    ("Weapon Skills", "Quench", "Cooldown", 1.4),
    ("Weapon Skills", "Mercy Stroke", "Damage Percent", 300),
    ("Weapon Skills", "Mercy Stroke", "Skill Description",
     "One slow, deliberate stroke at a single enemy for 300% weapon damage. If the stroke kills, the sword is ready to "
     "strike again at once."),
    ("Weapon Skills", "Wild Lash", "Shape Params", "Radius=5; Angle=45; DamageRollMin=50; DamageRollMax=450"),
)


def cell_of(book, sheet: str, key: str, column: str):
    sheet_ = book[sheet]
    header = [cell.value for cell in sheet_[1]]
    key_column = header.index("Slot" if sheet == "Skill Slots" else "Skill Name")
    [row] = [cells for cells in sheet_.iter_rows(min_row=2) if cells[key_column].value == key]
    return row[header.index(column)]


@pytest.fixture
def put_back(tmp_path, the_share_of_that_day) -> pathlib.Path:
    """A copy of the workbook as this script found it: `tools/apply_heavy_no_cooldown_2026_12_16.py` taken out (ruling B
    of 2026-12-16), then the cells in `PUT_BACK` put back."""
    from before_heavy_no_cooldown import workbook

    copy = workbook(tmp_path)
    book = openpyxl.load_workbook(copy)
    for sheet, key, column, value in PUT_BACK:
        cell_of(book, sheet, key, column).value = value
    book.save(copy)
    return copy


def test_it_rewrites_exactly_the_cells_put_back_and_then_holds_the_edit(put_back):
    import reapply_skill_damage_workbook as script

    written = script.apply(put_back)
    assert sorted((w.sheet, w.label) for w in written) == sorted(
        (sheet, f"{key}, {column}") for sheet, key, column, _ in PUT_BACK)
    assert script.check(put_back)
    assert script.apply(put_back) == []


@pytest.mark.parametrize(("sheet", "key", "column", "value", "said"), [
    ("Skill Slots", "Heavy", "Damage Lowest", 150, "neither 175"),
    ("Weapon Skills", "Mercy Stroke", "Damage Percent", 123, "neither empty"),
    ("Weapon Skills", "Reaping Arc", "Skill Description", "Sweep the spear for 199% weapon damage.", "holds neither"),
    ("Weapon Skills", "Wild Lash", "Damage Percent", 250, "a rolled row states none"),
])
def test_it_refuses_a_cell_somebody_else_changed(put_back, sheet, key, column, value, said):
    import reapply_skill_damage_workbook as script

    book = openpyxl.load_workbook(put_back)
    cell_of(book, sheet, key, column).value = value
    book.save(put_back)
    with pytest.raises(script.ApplyError, match=said):
        script.apply(put_back)
