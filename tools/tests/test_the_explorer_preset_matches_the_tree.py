"""`TREE_EXPLORER_AS_DESIGNED` is what the Explorer branch gives.

WHY THIS FILE EXISTS. Issue #1386. The preset said the branch removes 70 flat
days and adds no floors, and the 70 was reached by counting a node with a
condition on it and a node in a different part of the tree (`The Delver`).

**SINCE 2027-01-01 THE BRANCH DOES ONE THING TO A DUNGEON'S WALK**, the owner's
order of that day: "We could also just keep the runtime ones up to however many
get you to the 50% cap". Three Explorer nodes each take a share of the run time,
the shares are ADDED UP, and The Delver, a Tier 1 capstone option in no branch,
is the rest of exactly half. Nothing adds or takes floors. Until then the shares
multiplied, five nodes moved floors and one of those paid per active Cataclysm
type, and this file compared days and floors at every tier.

**THE NUMBERS HERE ARE COMPUTED FROM THE GRAPH, NOT TYPED.** So this reads the
maximum points off each node and multiplies by the per-point value its own
description states, and every node is found by name: a renamed or deleted node
breaks this rather than leaving a stale total.
"""

from __future__ import annotations

import json
import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
TREE_JSON = REPO_ROOT / "docs" / "Empire_Development_Tree_Final.json"

#: The Explorer-branch nodes that take a share of every dungeon's run time.
#: `phrase` is checked against the node's own text before `per_point` is
#: believed. `Fleet Footed` is a single point.
RUN_TIME_NODES = (
    ("Pacing", 0.01, "-1% of dungeon run time per point"),
    ("Rapid Descent", 0.02, "-2% of dungeon run time per point"),
    ("Fleet Footed", 0.10, "-10% of dungeon run time"),
)

#: The Delver's share, and the words that state it.
THE_DELVER = (0.10, "-10% of dungeon run time")

#: Explorer nodes that grant CHARACTER EXPERIENCE since the owner's edit of
#: 2026-12-17, and so the preset carries nothing of: the simulation has no
#: character experience.
EXPERIENCE_NODES = (
    ("Sovereign's Haste", "additional experience"),
)

#: What the walk may lose at the most.
HALF = 0.5


@pytest.fixture(scope="module")
def nodes() -> list[dict]:
    assert TREE_JSON.is_file(), f"{TREE_JSON} is missing"
    with open(TREE_JSON, encoding="utf-8") as handle:
        return json.load(handle)["nodes"]


@pytest.fixture(scope="module")
def preset():
    from cataclysm_sim.config import TREE_EXPLORER_AS_DESIGNED
    return TREE_EXPLORER_AS_DESIGNED


def branch_of(node: dict) -> str:
    """Which branch a node sits in, from its position on the radial tree.

    `metadata.description` in the graph says "Branches: Architect (NE), Explorer
    (SE), Treasury (SW), Artisan (NW)". A capstone sits on the central axis and
    is in no branch, which is the distinction that threw `The Delver` out.
    """
    if node["data"].get("kind") == "capstone":
        return "CENTRAL"
    x, y = node["position"]["x"], node["position"]["y"]
    return {("S", "E"): "Explorer", ("N", "E"): "Architect",
            ("S", "W"): "Treasury", ("N", "W"): "Artisan"}[
                ("S" if y > 0 else "N", "E" if x > 0 else "W")]


def find(nodes: list[dict], name: str) -> dict:
    for node in nodes:
        if node["data"].get("name") == name:
            return node
    raise AssertionError(
        f"'{name}' is no longer a node in {TREE_JSON.name}. This guard reads "
        "the Explorer preset's totals off that file, so a renamed or deleted "
        "node has to break it rather than leave it quietly restating a total "
        "for something that no longer exists. Issues #1386 and #1288.")


def points(node: dict) -> int:
    value = node["data"].get("maxPoints")
    assert isinstance(value, int) and value > 0, (
        f"{node['data'].get('name')} has maxPoints {value!r}")
    return value


def check(nodes: list[dict], name: str, phrase: str) -> dict:
    """The node, with its branch and its wording confirmed."""
    node = find(nodes, name)
    assert branch_of(node) == "Explorer", (
        f"{name} is now in the {branch_of(node)} branch, not Explorer")
    text = node["data"].get("description") or ""
    assert phrase.lower() in text.lower(), (
        f"{name}'s description is now {text!r} and no longer contains "
        f"{phrase!r}. The totals below multiply this node's point count by a "
        "per-point value taken from that wording, so the wording changing "
        "means the value may have too. Check it by hand and follow it here.")
    return node


def run_time_removed(nodes: list[dict]) -> float:
    """What the branch's run time nodes take off a walk at full investment."""
    return sum(points(check(nodes, name, phrase)) * share
               for name, share, phrase in RUN_TIME_NODES)


def the_delver(nodes: list[dict]) -> tuple[dict, dict]:
    """The node that holds The Delver, and the option itself."""
    for node in nodes:
        for option in node["data"].get("options") or []:
            if option["name"] == "The Delver":
                return node, option
    raise AssertionError(
        f"'The Delver' is no longer a capstone option in {TREE_JSON.name}. It "
        "is the last ten of the fifty percent, so the whole would be less than "
        "half without it.")


class TestThePresetIsWhatTheGraphSays:
    def test_the_share_of_run_time_is_the_nodes_added_up(self, nodes, preset):
        derived = run_time_removed(nodes)
        assert preset.run_time_removed == pytest.approx(derived), (
            f"TREE_EXPLORER_AS_DESIGNED takes {preset.run_time_removed:g} of a "
            f"walk and the Explorer branch's nodes take {derived:g}.")
        assert derived == pytest.approx(0.40)

    def test_with_the_delver_it_is_exactly_half(self, nodes):
        """**THE OWNER'S ORDER IN ONE SUM.** Every run time node together
        reaches the cap and no point of them is wasted."""
        share, phrase = THE_DELVER
        _node, option = the_delver(nodes)
        assert phrase in (option.get("description") or ""), option
        assert run_time_removed(nodes) + share == pytest.approx(HALF)

        from cataclysm_sim.config import TuningConfig
        assert TuningConfig().run_time_removed_most == HALF

    def test_no_other_node_of_the_whole_tree_states_run_time(self, nodes):
        """A fifth run time node would be worth nothing at full investment.
        Imperial Roads is the one other, for Fallen Cities alone and inside the
        same half."""
        texts = {}
        for node in nodes:
            data = node["data"]
            for entry in [data, *(data.get("options") or [])]:
                texts[entry.get("name")] = entry.get("description") or ""
        stating = {name for name, text in texts.items()
                   if re.search(r"-\d+(\.\d+)?% (of )?(the )?(dungeon )?run time", text)}
        assert stating == {"Pacing", "Rapid Descent", "Fleet Footed",
                           "The Delver", "Imperial Roads"}, sorted(stating)

    @pytest.mark.parametrize("name,phrase", EXPERIENCE_NODES)
    def test_the_experience_nodes_act_on_experience_and_are_not_carried(
            self, nodes, name, phrase):
        import sys
        sys.path.insert(0, str(REPO_ROOT / "tools"))
        import generate_datatables as gen

        check(nodes, name, phrase)
        kinds = [effect[0] for effect in gen.EMPIRE_TREE_EFFECTS[name]]
        assert kinds and all(kind.startswith("Experience") for kind in kinds), (
            f"{name} acts on {kinds}, not only on the character's experience")

    def test_the_delver_is_not_an_explorer_node(self, nodes):
        """Why the preset stops at 40%: The Delver is one of three exclusive
        Tier 1 capstone choices and sits in no branch."""
        holder, _option = the_delver(nodes)
        assert branch_of(holder) == "CENTRAL"
        assert holder["data"].get("isDecision") is True
        assert len(holder["data"]["options"]) == 3


class TestTheModelWalksByIt:
    def test_the_active_count_is_the_difficulty_tier(self):
        from dataclasses import replace

        from cataclysm_sim.config import TuningConfig

        for tier in range(1, 9):
            assert replace(TuningConfig(), tier=tier
                           ).active_cataclysm_count() == tier

    def test_a_walk_loses_the_share_and_never_more_than_half(self, preset):
        """Through the engine's own reader, at two tiers: the share is the same
        at every tier, and a tree of more than half walks as one of half, which
        is 7.5 days and is walked in 8: days are whole numbers."""
        from dataclasses import replace

        from cataclysm_sim.config import TREE_NONE, EmpireTree, TuningConfig
        from cataclysm_sim.engine import Simulation

        def days(tree, tier: int) -> int:
            cfg = replace(TuningConfig(), tier=tier).with_tree(tree)
            return Simulation(cfg, seed=0).run_days_for(15)

        for tier in (1, 8):
            assert days(TREE_NONE, tier) == 15
            assert days(preset, tier) == 9
            assert days(EmpireTree(name="half", run_time_removed=0.5), tier) == 8
            assert days(EmpireTree(name="more", run_time_removed=0.9), tier) == 8
