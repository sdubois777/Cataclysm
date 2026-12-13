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


def test_the_rotation_is_volley_then_advance_then_hold() -> None:
    # F8: A FIXED ROTATION, in this order.
    text = RULES_H.read_text(encoding="utf-8")
    start = text.index("static constexpr ECataclysmWarOrder Rotation[RotationLength] = {")
    body = text[start:text.index("};", start)]
    assert re.findall(r"ECataclysmWarOrder::(\w+)", body) == ["Volley", "Advance", "Hold"]


def test_the_s4b_decisions_entry_states_each_figure_and_labels_its_judgements() -> None:
    text = DECISIONS.read_text(encoding="utf-8")
    start = text.index("## 2026-12-13 — War creature squads slice S4b")
    entry = text[start:text.index("\n## ", start + 1)]
    for figure in ("4 s", "100", "3 m", "1 m each side", "0.75 s", "1.0 s", "4 m", "1.0 of one Shieldbearer's hit",
                   "Volley, then Advance, then Hold the line", "2 m forward", "E_ability", "a judgement"):
        assert figure in entry, f"the S4b entry does not state {figure}"
