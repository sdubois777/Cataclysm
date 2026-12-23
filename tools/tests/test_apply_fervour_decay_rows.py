"""A sentence about Fervour decay reaches every class's decay, not one class's: the two enchantments about it
(`tools/apply_fervour_decay_rows_2026_12_21.py`) and the passive nodes.

WHY. The game has four kinds of Fervour decay, each a rate of its own, and until 2026-12-21 both enchantments about it had
a row for the Ravager's alone: "Your Fervour decays twice as fast" cost a Bulwark, a Berserker, a Soul Collector and a
Shadow nothing. Battle Cry, Siege of One, No Ground Given and Reaper's Due had the same fault, for a character with two
classes. Nothing failed, because each check on the rows reads one row at a time.

WHAT IS HELD, on the generated tables. An enchantment that names one rate names every one, once, with one kind and one
value. So does a node whose sentence speaks of decay in general; the sentences that do not are listed with why
(`NOT_GENERAL`). A general sentence that no row says is asked by the code, by each kind's own step (`STEPS`). The script's
list of rates is every rate the passive trees give a class, so a fifth kind of decay fails here until every such sentence
has it. The enchantment's removal holds out of combat and not in a fight. And the
repository's workbook holds the rows. The Unreal tests `Cataclysm.Enchantments.TheFervourDecayRowDoublesTheDecayANodeSupplies`
and `TheNoFervourDecayRowsRemoveEveryDecayOutOfCombatAndNoneInAFight` read the enchantments' worn.
"""

from __future__ import annotations

import csv
import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DATA = REPO_ROOT / "game" / "Data"
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import apply_fervour_decay_rows_2026_12_21 as script  # noqa: E402
from test_every_move_of_an_enemy_is_noted import functions  # noqa: E402

NO_DECAY, TWICE = (each.key for each in script.ENCHANTMENTS)

#: FERVOUR THAT IS LOST WITH TIME, BY ITSELF. "Drain" is not that: in these trees it is what a state or a node takes while
#: it runs. "Passive Fervour loss" is Battle Cry's wording.
ABOUT_DECAY = re.compile(r"\bFervour\b.*\bdecays?\b|\bpassive Fervour loss\b")

#: The one stat that starts every decay later: each kind asks it (`UCataclysmFervour::DecayStartsLaterBySeconds`).
STARTS_EVERY_DECAY_LATER = "fervour_decay_grace_seconds"

#: THE NODES AND OPTIONS WHOSE SENTENCE ABOUT DECAY IS NOT HELD TO THE RULE, each with why. Everything else is.
ITS_OWN_KIND = "it gives, or names, the decay of its own class"
BY_CODE = "it has no row: the game's code asks it for every kind"
NOT_GENERAL = {
    ("Berserker_trunk_000", 0): ITS_OWN_KIND,
    ("Bulwark_basic_trunk_000", 0): ITS_OWN_KIND,
    ("Bulwark_basic_trunk_005", 0): ITS_OWN_KIND,
    ("Necromancer_basic_spine_000", 0): ITS_OWN_KIND,
    ("Ravager_basic_spine_000", 0): ITS_OWN_KIND,
    ("Ravager_capstone_200", 1): BY_CODE,
    ("Ritualist_basic_spine_000", 0): ITS_OWN_KIND,
    ("Saboteur_basic_trunk_000", 0): ITS_OWN_KIND,
    ("Shadow_basic_spine_000", 0): ITS_OWN_KIND,
    ("Shadow_keystone_spine_001", 0): ITS_OWN_KIND,
    ("Singularity_basic_spine_000", 0): ITS_OWN_KIND,
    ("SoulCollector_basic_spine_000", 0): ITS_OWN_KIND,
    ("SoulCollector_basic_spine_004", 0): BY_CODE,
    ("SoulCollector_keystone_spine_002", 0): BY_CODE,
}

#: THE FUNCTIONS THAT RUN EACH KIND OF DECAY. The one after a kill is told how long it waits when the kill is noted.
STEPS = {
    "fervour_decay_per_second": ("UCataclysmFervour::DecayStep",),
    "fervour_decay_out_of_combat_per_second": ("FCataclysmWarFervour::OutOfCombatDecayStep",),
    "fervour_kill_decay_per_second": ("UCataclysmFervour::KillDecayStep", "UCataclysmFervour::NoteOwnKill"),
    "fervour_move_decay_per_second": ("UCataclysmFervour::MoveDecayStep",),
    "fervour_hunger_decay_per_second": ("UCataclysmFervour::HungerStep",),
}
#: WHAT EACH OF THEM ASKS FOR ITSELF, and the general sentences that rest on it.
ASKED_BY_EVERY_KIND = {
    "DecayStartsLaterBySeconds(": "Stoked and Afterglow",
    "NowhereToRun": "Nowhere to Run",
    "NoteFervourDecayed(-": "Unquiet Souls and Grave Patience",
    "ARunningBuffHoldsFervour(": "Cold Blood, the Sword's skill",
}


def _rows(name: str) -> list[dict[str, str]]:
    with (DATA / name).open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def _by_enchantment(effects: list[dict[str, str]]) -> dict[str, list[dict[str, str]]]:
    """Each enchantment's rows on a decay rate, for every enchantment that has one."""
    found: dict[str, list[dict[str, str]]] = {}
    for row in effects:
        if row["Stat"] in script.DECAY_RATES:
            found.setdefault(row["Enchantment"], []).append(row)
    return found


def _incomplete(effects: list[dict[str, str]]) -> list[str]:
    """The enchantments with a row on a decay rate that lack another rate, or state one twice or differently."""
    return [name for name, rows in _by_enchantment(effects).items()
            if sorted(row["Stat"] for row in rows) != sorted(script.DECAY_RATES)
            or len({(row["ValueKind"], row["ValueLow"], row["ValueHigh"]) for row in rows}) != 1]


def test_an_enchantment_about_fervour_decay_names_every_kind_of_it():
    effects = _rows("EnchantmentEffects.csv")
    assert set(_by_enchantment(effects)) == {NO_DECAY, TWICE}
    assert _incomplete(effects) == []


def test_that_check_names_an_enchantment_missing_one_kind_or_stating_it_differently():
    """THE CONTROL, on the real rows with one of them changed."""
    effects = _rows("EnchantmentEffects.csv")
    (last,) = [row for row in effects if row["Enchantment"] == TWICE and row["Stat"] == script.DECAY_RATES[-1]]
    assert _incomplete([row for row in effects if row is not last]) == [TWICE]
    assert _incomplete([{**row, "ValueLow": "50.0"} if row is last else row for row in effects]) == [TWICE]


def _about_decay() -> set[tuple[str, int]]:
    """Every passive node (option 0) and capstone option one of whose sentences is about decay."""
    found = set()
    for row in _rows("PassiveNodes.csv"):
        texts = {0: row["Description"], **{number: row[f"Option{number}Description"] for number in (1, 2, 3)}}
        found |= {(row["Name"], number) for number, text in texts.items()
                  if any(ABOUT_DECAY.search(sentence) for sentence in re.split(r"(?<=[.!?])\s+", text))}
    return found


def _nodes_short_of_a_rate(effects: list[dict[str, str]]) -> list[tuple[str, int]]:
    """The general sentences whose rows neither start every decay later nor say one thing about every rate."""
    short = []
    for key, option in sorted(_about_decay() - set(NOT_GENERAL)):
        rows = [row for row in effects if (row["Node"], int(row["Option"] or 0)) == (key, option)
                and re.fullmatch(r"fervour\w*decay\w*", row["Stat"])]
        stats = sorted(row["Stat"] for row in rows)
        alike = len({tuple(value for column, value in row.items() if column not in ("Name", "Stat")) for row in rows}) == 1
        if stats != [STARTS_EVERY_DECAY_LATER] and not (alike and stats == sorted(script.DECAY_RATES)):
            short.append((key, option))
    return short


def test_a_node_that_speaks_of_decay_in_general_reaches_every_kind_of_it():
    about = _about_decay()
    assert set(NOT_GENERAL) <= about, "NOT_GENERAL lists a sentence that is no longer about decay"
    assert about - set(NOT_GENERAL) == {
        ("Berserker_trunk_007", 0), ("Ravager_basic_spine_009", 0), ("Ravager_keystone_d_kC", 0), ("Shadow_basic_b_c1", 0),
        ("Singularity_basic_spine_009", 0), ("SoulCollector_capstone_25", 2)}
    assert _nodes_short_of_a_rate(_rows("PassiveEffects.csv")) == []


def test_that_check_names_a_node_missing_one_kind_or_stating_it_differently():
    """THE CONTROL, on the real rows with one of them changed or a node's rows gone."""
    effects = _rows("PassiveEffects.csv")
    battle_cry = [row for row in effects if row["Node"] == "Berserker_trunk_007"]
    last = battle_cry[-1]
    named = [("Berserker_trunk_007", 0)]
    assert _nodes_short_of_a_rate([row for row in effects if row is not last]) == named
    assert _nodes_short_of_a_rate([{**row, "ValuePerPoint": "-0.1"} if row is last else row for row in effects]) == named
    assert _nodes_short_of_a_rate([row for row in effects if row not in battle_cry]) == named


def _kinds_that_do_not_ask(bodies: dict[str, str]) -> list[tuple[str, str]]:
    """Each kind of decay whose functions do not ask what a general sentence rests on, with that sentence."""
    return [(rate, whose) for rate, names in STEPS.items() for asked, whose in ASKED_BY_EVERY_KIND.items()
            if not any(asked in bodies[name] for name in names)]


def test_every_kind_of_decay_asks_what_the_general_sentences_with_no_row_rest_on():
    bodies = functions()
    assert set(STEPS) == set(script.DECAY_RATES)
    assert _kinds_that_do_not_ask(bodies) == []
    # THE CONTROL: the War classes' step without its count, which it lacked until 2026-12-21.
    step = "FCataclysmWarFervour::OutOfCombatDecayStep"
    silent = {**bodies, step: bodies[step].replace("NoteFervourDecayed(", "")}
    assert _kinds_that_do_not_ask(silent) == [
        ("fervour_decay_out_of_combat_per_second", "Unquiet Souls and Grave Patience")]


def test_the_rates_are_every_one_the_passive_trees_give_a_class():
    given = {row["Stat"] for row in _rows("PassiveEffects.csv")
             if re.fullmatch(r"fervour\w*decay\w*per_second", row["Stat"]) and row["ValueKind"] == "flat"
             and float(row["ValuePerPoint"]) > 0}
    assert given == set(script.DECAY_RATES)


def test_the_removal_holds_out_of_combat_only():
    """The Bulwark's and the Berserker's decay runs only out of combat, so its row needs no condition."""
    conditions = {row["Stat"]: row["Condition"] for row in _by_enchantment(_rows("EnchantmentEffects.csv"))[NO_DECAY]}
    assert conditions == {"fervour_decay_per_second": "out_of_combat", "fervour_decay_out_of_combat_per_second": "",
                          "fervour_kill_decay_per_second": "out_of_combat", "fervour_move_decay_per_second": "out_of_combat",
                          "fervour_hunger_decay_per_second": "out_of_combat"}


def test_the_repository_workbook_holds_the_rows():
    assert script.apply(check_only=True) == ["everything is already written; nothing written"]
