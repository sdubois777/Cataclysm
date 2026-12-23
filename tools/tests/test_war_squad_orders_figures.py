"""A War squad's orders: their figures are the coordinating session's rulings of 2026-12-13, and the brain uses them.

War creature squads slice S4a (2026-12-13), from `docs/Proposal_War_Creatures.md`, "The leader's orders", and the
coordinating session's rulings F1 to F6 of 2026-12-13 under the owner's delegation of unstated numbers
(`docs/DECISIONS.md`). Every figure is a prototype figure and a judgement, to be moved by play, except the warning,
which is derived by Artillery Barrage's rule.

WHY A SOURCE-TEXT TEST: continuous integration never builds the C++, so an automation test cannot run on a pull
request. The `Cataclysm.WarOrders.` automation tests check the same rules in the built game.
"""
from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
CHARACTER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character"
RULES_H = CHARACTER / "CataclysmWarFormation.h"
CONTROLLER_CPP = CHARACTER / "CataclysmEnemyController.cpp"
WAR_CREATURE_CPP = CHARACTER / "CataclysmWarCreatureCharacter.cpp"
DECISIONS = REPO_ROOT / "docs" / "DECISIONS.md"

# THE RULINGS OF 2026-12-13, by the constant that holds each.
RULED = {
    "OrderIntervalSeconds": 8.0,  # F1: an order every 8 s
    "FirstOrderSeconds": 3.0,  # F2: the first 3 s after the squad forms
    "VolleyRadiusCm": 400.0,  # F3: one circle of 4 m
    "VolleyWarningSeconds": 2.0,  # F4: it lands 2.0 s after the call
    "VolleyArcherHits": 1.5,  # F5: 1.5 of each living Archer's hits
    "OrderReachCm": 2000.0,  # F6: only with the target within 20 m
    # SLICE S4b, the rulings F1 to F8 of 2026-12-13 for Hold the line and Advance.
    "HoldSeconds": 4.0,  # F1: the hold lasts 4 s
    "HoldCrowdControlResistance": 100.0,  # F2: Unyielding's figure
    "AdvanceDepthCm": 300.0,  # F3: the lane 3 m deep
    "AdvanceSideMarginCm": 100.0,  # F4: the line's width plus 1 m each side
    "AdvanceWarningSeconds": 1.0,  # F5: derived 0.75 s, rounded up
    "AdvancePushCm": 400.0,  # F6: pushed 4 m
    "AdvanceShieldbearerHits": 1.0,  # F7: once per target, 1.0 of one Shieldbearer's hit
    "AdvanceStepCm": 200.0,  # the centre point steps 2 m forward
    # SLICE S4c, the rulings G4 and G5 of 2026-12-13 for Focus.
    "FocusReachCm": 1000.0,  # G4: a minion within 10 m of the formation's centre point
    "FocusSeconds": 6.0,  # G5: the ranged members keep to it for 6 s
}

# THE BASE WALK SPEED that Artillery Barrage's warning rule is written against, in centimetres a second.
BASE_WALK_CM_PER_SECOND = 400.0


def order_rules() -> dict[str, float]:
    text = RULES_H.read_text(encoding="utf-8")
    start = text.index("struct CATACLYSM_API FCataclysmWarOrderRules")
    body = text[start:text.index("\n};", start)]
    return {name: float(value) for name, value in
            re.findall(r"static constexpr float (\w+) = ([\d.]+)f;", body)}


def test_the_order_rules_hold_exactly_the_ruled_figures() -> None:
    assert set(order_rules()) == set(RULED)


@pytest.mark.parametrize(("name", "ruled"), sorted(RULED.items()))
def test_each_figure_is_the_ruling(name: str, ruled: float) -> None:
    assert order_rules().get(name) == ruled, f"{name} is {order_rules().get(name)}, ruled {ruled}"


def test_the_warning_is_twice_the_walk_out_of_the_circle_from_its_middle() -> None:
    # ARTILLERY BARRAGE'S RULE (2026-11-25): twice the time a player at the base walk speed takes to walk out of the
    # circle from its middle.
    rules = order_rules()
    assert rules["VolleyWarningSeconds"] == 2.0 * rules["VolleyRadiusCm"] / BASE_WALK_CM_PER_SECOND


def think_body() -> str:
    text = CONTROLLER_CPP.read_text(encoding="utf-8")
    start = text.index("ECataclysmBrainAction ACataclysmEnemyController::Think()")
    return text[start:text.index("\nbool ACataclysmEnemyController::AbilityNeedsFacing(", start)]


def test_an_archer_drawing_a_volley_skips_its_abilities_and_swing() -> None:
    # THE VOLLEY HAS A VISIBLE CAUSE: the Archers start no other attack until it lands, so the check comes before both.
    think = think_body()
    check = think.index("const bool bDrawsAVolley = Volleying && Volleying->DrawsAVolley();")
    gate = think.index("if (!bDrawsAVolley)", check)
    abilities = think.index("UseAbilitiesOn(Driven, Target, Distance)")
    swing = think.index("SwingAtWhatIsInReach(Driven, Target)")
    assert check < gate < abilities < swing


def test_the_decisions_entry_states_each_figure_and_the_cover_judgement() -> None:
    text = DECISIONS.read_text(encoding="utf-8")
    start = text.index("## 2026-12-13 — War creature squads slice S4a")
    entry = text[start:text.index("\n## ", start + 1)]
    for figure in ("every 8 s", "3 s after", "20 m", "4 m", "2.0 s", "1.5 of its own hits", "No cover"):
        assert figure in entry, f"the S4a entry does not state {figure}"


def test_the_advance_warning_is_the_walk_out_of_its_lane_rounded_up() -> None:
    # ARTILLERY BARRAGE'S RULE gives 0.75 s for a 3 m deep lane (twice half its depth at the base walk speed); the
    # coordinating session rounded it up to 1.0 s, a judgement.
    rules = order_rules()
    derived = 2.0 * (rules["AdvanceDepthCm"] / 2.0) / BASE_WALK_CM_PER_SECOND
    assert derived == 0.75
    assert rules["AdvanceWarningSeconds"] == 1.0 >= derived


def test_the_rotation_is_volley_then_advance_then_hold_then_focus() -> None:
    # F8: A FIXED ROTATION, in this order; G7 put Focus last (slice S4c).
    text = RULES_H.read_text(encoding="utf-8")
    start = text.index("static constexpr ECataclysmWarOrder Rotation[RotationLength] = {")
    body = text[start:text.index("};", start)]
    assert re.findall(r"ECataclysmWarOrder::(\w+)", body) == ["Volley", "Advance", "Hold", "Focus"]


def test_the_s4b_decisions_entry_states_each_figure_and_labels_its_judgements() -> None:
    text = DECISIONS.read_text(encoding="utf-8")
    start = text.index("## 2026-12-13 — War creature squads slice S4b")
    entry = text[start:text.index("\n## ", start + 1)]
    for figure in ("4 s", "100", "3 m", "1 m each side", "0.75 s", "1.0 s", "4 m", "1.0 of one Shieldbearer's hit",
                   "Volley, then Advance, then Hold the line", "2 m forward", "E_ability", "a judgement"):
        assert figure in entry, f"the S4b entry does not state {figure}"


def choose_target_body() -> str:
    text = CONTROLLER_CPP.read_text(encoding="utf-8")
    start = text.index("AActor* ACataclysmEnemyController::ChooseTarget() const")
    return text[start:text.index("\nAActor* ACataclysmEnemyController::ChooseByThreat", start)]


def test_focus_is_asked_directly_after_the_taunt_and_before_every_other_choice() -> None:
    # THE RULED PLACE (2026-12-13): after the taunt, before the arena boss's line, the Quarry order, the threat table
    # and the search. Each needle is a code line, not a comment.
    body = choose_target_body()
    taunt = body.index("if (AActor* Taunter = UCataclysmTaunt::TaunterOf(Driven); Taunter && ")
    focus = body.index("if (AActor* Focused = Obeying->FocusedTarget())")
    boss = body.index("ArenaBoss && ArenaBoss->bIsACataclysmArenaBoss)")
    quarry = body.index("if (AActor* Ordered = UCataclysmCommand::OrderedTargetFor(Driven))")
    threat = body.index("return ChooseByThreat(")
    assert taunt < focus < boss < quarry < threat


def test_only_archers_and_the_gunner_obey_a_focus() -> None:
    # G1: the squad's ranged kinds.
    text = RULES_H.read_text(encoding="utf-8")
    start = text.index("static bool ObeysFocus(ECataclysmDungeonCreature Kind)")
    body = text[start:text.index("}", start)]
    assert sorted(re.findall(r"ECataclysmDungeonCreature::(\w+)", body)) == ["Archer", "Gunner"]


def test_a_focus_ends_before_the_next_order() -> None:
    rules = order_rules()
    assert rules["FocusSeconds"] < rules["OrderIntervalSeconds"]


def test_the_s4c_decisions_entry_states_each_figure_and_labels_its_judgements() -> None:
    text = DECISIONS.read_text(encoding="utf-8")
    start = text.index("## 2026-12-13 — War creature squads slice S4c")
    entry = text[start:text.index("\n## ", start + 1)]
    for figure in ("Archers and the Gunner", "10 m", "6 s", "nearest the formation's centre point", "FF3020",
                   "directly after the taunt", "Volley, then Advance, then Hold the line, then Focus",
                   "CommanderOf", "a judgement"):
        assert figure in entry, f"the S4c entry does not state {figure}"


def formation_place_for_body() -> str:
    text = WAR_CREATURE_CPP.read_text(encoding="utf-8")
    start = text.index("bool ACataclysmWarCreatureCharacter::FormationPlaceFor(")
    return text[start:text.index("\n}\n", start)]


def test_every_member_steps_the_formation_on_its_leaders_target_while_it_is_still_a_target() -> None:
    # SLICE S4d, 2026-12-13: the formation's target is kept while the search would still accept it, by the search's own
    # test. Each needle is a code line, not a comment.
    body = formation_place_for_body()
    # THE WHOLE STATEMENT FROM `FormedOn =`, so a "!" put in front of the condition does not still match.
    assert re.search(
        r"const AActor\* FormedOn =\s+Leader->bFormationActive && UCataclysmTargeting::IsHostileTo\(Formed, Leader\) "
        r"\? Formed : Target;",
        body,
    )
    assert "Leader->StepFormation(FormedOn);" in body


def test_the_focus_clause_is_gone_from_formation_place_for() -> None:
    # A Focus is one case of the S4d rule; two rules for one thing would drift apart.
    assert "FocusedTarget()" not in formation_place_for_body()


def test_the_s4d_decisions_entry_states_the_measurement_and_labels_its_judgement() -> None:
    text = DECISIONS.read_text(encoding="utf-8")
    start = text.index("## 2026-12-13 — War creature squads slice S4d")
    entry = text[start:text.index("\n## ", start + 1)]
    for needed in ("76", "0 orders", "IsHostileTo", "IsUntargetable", "This is a judgement", "10 m",
                   "AMemberWhoseNearestEnemyIsNotTheLeadersLeavesTheSquadFormedAndItsOrdersOnTime"):
        assert needed in entry, f"the S4d entry does not state {needed}"
