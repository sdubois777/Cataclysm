"""`TREE_EXPLORER_AS_DESIGNED` is what the Explorer branch gives, at every tier.

WHY THIS FILE EXISTS. Issue #1386. The preset said the branch removes 70 flat
days and adds no floors. Read node by node out of
`docs/Empire_Development_Tree_Final.json`, the branch removes 60 unconditionally
and adds 40 at one active Cataclysm type, and the 70 was reached by counting a
node with a condition on it (`Opportunist`) and a node in a different part of the
tree (`The Delver`).

**AND THEN ISSUE #1397 MADE IT PER-TIER, WHICH IS WHY THIS CHECKS EIGHT NUMBERS
AND NOT TWO.** Three nodes in the graph pay per ACTIVE CATACLYSM TYPE, and a
preset holding one float has to choose a tier to be right at. The project owner
ruled on 2026-09-06, verbatim, "Make the presets hold per-tier values". So
`EmpireTree` now carries a tier-independent part and a per-type part for each
affected effect, and this compares the pair against the graph at every active
count a campaign can face.

**`Sovereign's Haste` IS COUNTED NOW AND WAS NOT BEFORE.** That is the whole
substance of #1397: it removes a day per point per active type, which is as
unconditional as the four flat nodes once the tier is known.

**AND SINCE 2026-09-07 IT IS THE ONLY FLAT-DAY NODE IN THE BRANCH.** The project
owner ruled the other four a percentage of the dungeon's run time -- verbatim
"Change to a percentage" -- and `sim/analyse_explorer_rate.py` chose -2.5% per
point and -12% for the keystone, x0.2186 combined. So this file checks a
multiplier as well as a day total, and the day total at tier 1 is 10 rather than
the 70 it was between issues #1397 and #1383. Issue #1383.

**THE NUMBERS HERE ARE COMPUTED FROM THE GRAPH, NOT TYPED.** A guard that
restated the same constants a second time would pass after the design document
changed, which is what issue #1288 found had happened to the Architect branch. So
this reads the maximum points off each node and multiplies by the per-point value
the node's own text states, and the per-point values are the only thing written
down here.

**AND IT CHECKS THE TEXT IT IS MULTIPLYING.** A point count read from the graph
and multiplied by a per-point value nobody checked is half a guard: the node
could be reworded from "-1 day per point" to "-1% per point" and every total here
would stay the same. Each node carries a phrase from its own description, and the
phrase is asserted before the arithmetic is believed.

**THE OWNER'S EDIT OF THE TREE, 2026-12-17.** Pacing became -1% a point,
Sovereign's Haste and Exclusionary Mapping became character experience nodes the
game refuses, and Tactical Entry became a floor rule. So the multiplier is
0.99^10 x 0.975^10 x 0.88, no day is removed flat at any tier, and the floor total
lost Exclusionary Mapping's -10.

`sim/tests/test_explorer_shape.py` checks the analysis script that found the
defect. This checks the constant that carried it. Neither can notice what the
other does.
"""

from __future__ import annotations

import json
import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
TREE_JSON = REPO_ROOT / "docs" / "Empire_Development_Tree_Final.json"

#: Every number of active Cataclysm types a campaign can face.
#: `TuningConfig.active_cataclysm_count` clamps the difficulty tier to this
#: range, so these are all eight tiers.
ACTIVE_COUNTS = (1, 2, 3, 4, 5, 6, 7, 8)

#: The Explorer-branch nodes that MULTIPLY every dungeon's walk at every tier
#: alike. `phrase` is checked against the node's own text before `per_point` is
#: believed.
#:
#: **THEY WERE FOUR FLAT-DAY NODES UNTIL 2026-09-07**, removing 25, 20, 10 and 5
#: days. The project owner ruled them a percentage on 2026-09-06, verbatim
#: "Change to a percentage", and `sim/analyse_explorer_rate.py` chose the
#: values. Issue #1383.
#:
#: `Fleet Footed` is a single point worth -12% rather than 5 points worth -2.5%,
#: which is why the value is per point and the points come from the graph.
#:
#: **RAPID DESCENT JOINED ON 2026-12-04.** It took 0.1 days a point off
#: the walk for each floor cleared, and this file excluded it as "not a flat
#: subtraction"; the owner ruled it "-2.5% per point", so it multiplies here.
#: **TEMPORAL MASTERY AND OVERCLOCK LEFT ON 2026-12-06**, when they became the
#: floor nodes Charted Shortcuts and Collapsed Passages, so three remain.
PERCENT_NODES = (
    # -2.5% a point until the owner's edit of 2026-12-17.
    ("Pacing", 0.01, "-1% of dungeon run time per point"),
    ("Rapid Descent", 0.025, "-2.5% of dungeon run time per point"),
    ("Fleet Footed", 0.12, "-12% of dungeon run time"),
)

#: There is no unconditional flat-day node left in the branch at all. The tuple
#: is kept, empty, so `days_removed` below stays the same shape as
#: `floors_added` and a node that goes back to fixed days has somewhere to land.
FLAT_DAY_NODES = ()

#: Days removed per point PER ACTIVE CATACLYSM TYPE, and the cap on the total.
#: EMPTY SINCE THE OWNER'S EDIT OF 2026-12-17: Sovereign's Haste, -1 day a point
#: per active type to 30, became a character experience node. Kept, empty, for
#: the same reason as `FLAT_DAY_NODES`.
PER_TYPE_DAY_NODES = ()

#: Explorer nodes that grant CHARACTER EXPERIENCE since the owner's edit of
#: 2026-12-17, and so the preset carries nothing of: the simulation has no
#: character experience. Refused by the game until slice 5 built them the same
#: day. `phrase` is checked in the node's own text.
EXPERIENCE_NODES = (
    ("Sovereign's Haste", "additional experience"),
    ("Exclusionary Mapping", "experience for every floor added"),
)

#: The Explorer-branch nodes that change how deep a dungeon is, at every tier
#: alike.
FLOOR_NODES = (
    ("Architect of Greed", 1.0, "+1 floors to dungeons per point"),
    ("Deep Boring", 1.0, "+1 floors to dungeons per point"),
    # Exclusionary Mapping's -1 a point until 2026-12-17; see EXPERIENCE_NODES.
    # Overclock and Temporal Mastery until 2026-12-06, run time nodes.
    # Charted Shortcuts' -1 a point until 2026-12-30, when it became Hunting
    # Grounds, which raises the rank of Common enemies and moves no floor.
    ("Collapsed Passages", -1.0, "-1 floors to dungeons per point"),
)

#: Floors per point PER ACTIVE CATACLYSM TYPE.
PER_TYPE_FLOOR_NODES = (
    ("Infinite Depths", 2.0, "+2 floors per active Cataclysm type per point"),
)

#: Nodes the preset deliberately counts as ZERO, and the reason. Asserting the
#: reason is still in the node's text is what stops the exclusion outliving it.
EXCLUDED = (
    ("Opportunist", "no other active dungeons",
     "conditional on the board, not on the tree"),
    ("Architectural Insight", "points invested in the Architect branch",
     "zero for a build that spends nothing in Architect"),
    ("Tactical Entry", "are halved",
     "since 2026-12-17 it halves some dungeons' floors, which a preset field cannot hold"),
)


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


def days_removed(nodes: list[dict], active_types: int) -> float:
    total = sum(points(check(nodes, name, phrase)) * per_point
                for name, per_point, phrase in FLAT_DAY_NODES)
    for name, per_point, cap, phrase in PER_TYPE_DAY_NODES:
        node = check(nodes, name, phrase)
        total += min(cap, points(node) * per_point * active_types)
    return total


def run_days_mult(nodes: list[dict]) -> float:
    """What the three percentage nodes multiply a walk by, at full investment.

    COMBINED MULTIPLICATIVELY, which is what the owner ruled: 20 points at -2.5%
    is `0.975 ** 20` and not `1 - 20 * 0.025`.
    """
    product = 1.0
    for name, per_point, phrase in PERCENT_NODES:
        product *= (1.0 - per_point) ** points(check(nodes, name, phrase))
    return product


def floors_added(nodes: list[dict], active_types: int) -> float:
    total = sum(points(check(nodes, name, phrase)) * per_point
                for name, per_point, phrase in FLOOR_NODES)
    for name, per_point, phrase in PER_TYPE_FLOOR_NODES:
        total += points(check(nodes, name, phrase)) * per_point * active_types
    return total


# ---------------------------------------------------------------------------
# The two numbers, at every tier
# ---------------------------------------------------------------------------

class TestThePresetIsWhatTheGraphSays:
    @pytest.mark.parametrize("active", ACTIVE_COUNTS)
    def test_the_days_removed_match_at_every_active_count(
            self, nodes, preset, active):
        derived = days_removed(nodes, active)
        assert preset.days_removed(active) == derived, (
            f"at {active} active Cataclysm types TREE_EXPLORER_AS_DESIGNED "
            f"removes {preset.days_removed(active):g} flat days and the "
            f"Explorer branch's nodes remove {derived:g}. Read the preset "
            "through `days_removed` and not off `run_days_flat`, which is only "
            "the tier-independent half. Issues #1386 and #1397.")

    @pytest.mark.parametrize("active", ACTIVE_COUNTS)
    def test_the_floors_added_match_at_every_active_count(
            self, nodes, preset, active):
        derived = floors_added(nodes, active)
        assert preset.floors_added(active) == derived, (
            f"at {active} active Cataclysm types TREE_EXPLORER_AS_DESIGNED "
            f"adds {preset.floors_added(active):+g} floors and the Explorer "
            f"branch's depth nodes add {derived:+g}. Read the preset through "
            "`floors_added` and not off `floor_delta`.")

    def test_the_derived_totals_are_what_the_graph_gives(self, nodes):
        """The eight-tier answers, pinned as literals so that a change to them
        has to be deliberate. The typed comment is checked separately below."""
        # [10, 20, 30, 30] until 2026-12-17, when Sovereign's Haste became an
        # experience node.
        assert [days_removed(nodes, n) for n in (1, 2, 3, 8)] == [0, 0, 0, 0]
        # [40, 180] until 2026-12-06, when Charted Shortcuts and Collapsed
        # Passages took 45 floors off every tier; [-5, 135] until 2026-12-17,
        # when Exclusionary Mapping's -10 left; [5, 145] until 2026-12-30, when
        # Charted Shortcuts' -20 left.
        assert [floors_added(nodes, n) for n in (1, 8)] == [25, 165]

    def test_the_comment_above_the_constant_states_the_same_totals(self, nodes):
        """**THE TYPED COPY, WHICH IS NOT THE SAME THING AS THE COMPUTED ONE.**

        A reader checks the comment, not the arithmetic, and the comment is
        hand-typed while everything else here is derived from the graph. That
        asymmetry is exactly how four Siege figures sat stale under passing
        tests: the checks read what a script PRINTS, where the sentence is built
        from a function and cannot go stale, while the same worked example typed
        into a docstring went unread by anything.

        **AN EARLIER VERSION OF THIS TEST HAD THIS NAME AND DID NOT DO IT.** It
        asserted the derivation against literals and never opened `config.py`,
        while its own docstring said "the comment has to be the thing that is
        guarded". `CLAUDE.md` warns that a test whose name asserts something
        nobody verified is worse than a failure. That was one, and it was
        written in the same change that repaired two others of the same shape.

        THE COMMENT IS FLATTENED FIRST, because it is hard-wrapped: a phrase
        longer than one line is not present in the raw text, and a search for
        one would report a clean file that is not clean.
        """
        source = (REPO_ROOT / "sim" / "cataclysm_sim" / "config.py").read_text(
            encoding="utf-8")
        start = source.index("TREE_EXPLORER_AS_DESIGNED = EmpireTree(")
        block = source[:start].rsplit("\n\n", 1)[-1].replace("#", " ")
        comment = re.sub(r"\s+", " ", block)

        # THE POSITIVE CONTROL. A phrase known to be in that block has to be
        # found, or a clean result below would mean the extraction is broken
        # rather than that the comment is right.
        assert "Sovereign's Haste" in comment, (
            "the comment block above TREE_EXPLORER_AS_DESIGNED was not found, "
            "so every check below would be searching an empty string")

        days = [days_removed(nodes, n) for n in (1, 2, 3)]
        floors = [floors_added(nodes, n) for n in (1, 8)]

        # **EVERY OCCURRENCE, NOT THE FIRST, AND THAT DISTINCTION IS NOT
        # THEORETICAL.** The comment states the floor totals in two separate
        # paragraphs. A first version of this check asked whether the right
        # sentence appeared somewhere, and its own guard proof caught it: a
        # break that changed one of the two copies to +160 left the other
        # intact and the test passed. So each claim is found by pattern and
        # every match has to agree.
        CLAIMS = (
            (r"REMOVES (\d+) DAYS AT DIFFICULTY TIER 1",
             (f"{days[0]:g}",),
             "how many days the preset removes at difficulty tier 1"),
            (r"(\d+) at tier 1, (\d+) at tier 2 and (\d+) from tier 3 upwards",
             (f"{days[0]:g}", f"{days[1]:g}", f"{days[2]:g}"),
             "the days removed at tiers 1, 2 and 3"),
            # SIGNED SINCE 2026-12-06, when the tier 1 total became -5.
            (r"([+-]\d+) floors at tier 1 and ([+-]\d+) at tier 8",
             (f"{floors[0]:+g}", f"{floors[1]:+g}"),
             "the floors added at tiers 1 and 8"),
        )

        for pattern, expected, what in CLAIMS:
            found = re.findall(pattern, comment)
            found = [hit if isinstance(hit, tuple) else (hit,) for hit in found]

            assert found, (
                f"the comment above TREE_EXPLORER_AS_DESIGNED no longer states "
                f"{what}. It is the only copy of these numbers a reader sees, "
                "and it is hand-typed while everything else here is derived. If "
                "the sentence was reworded, follow it here rather than deleting "
                "the check. Issues #1386 and #1397.")

            wrong = [hit for hit in found if hit != expected]
            assert not wrong, (
                f"the comment states {what} as {wrong} in {len(wrong)} of "
                f"{len(found)} places, and the graph gives {expected}. A single "
                "stale copy is the whole failure this checks for.")

    def test_the_per_type_part_is_actually_per_type(self, nodes, preset):
        """**THE CONTROL FOR EVERYTHING ABOVE.**

        Eight equal numbers would satisfy every parametrised case while the
        preset was still a single figure standing for all eight tiers, which is
        the state issue #1397 exists to end. So both totals must actually move
        with the active count.
        """
        floors = {preset.floors_added(n) for n in ACTIVE_COUNTS}
        days = {preset.days_removed(n) for n in ACTIVE_COUNTS}

        assert len(floors) == len(ACTIVE_COUNTS), (
            f"the preset gives {sorted(floors)} floors across the eight active "
            "counts; it should give a different answer at each, because "
            "Infinite Depths pays per active Cataclysm type")
        # SOVEREIGN'S HASTE MOVED THE DAYS UNTIL 2026-12-17, when it became an
        # experience node; nothing removes a day flat at any tier since.
        assert days == {0.0}, (
            f"the preset removes {sorted(days)} days across the eight active "
            "counts; no Explorer node removes days flat since 2026-12-17")

    def test_no_day_cap_is_left_once_sovereigns_haste_is_refused(self, nodes, preset):
        """`Sovereign's Haste` stopped at -30 and was the only flat-day node
        left in the branch, so the day total stopped at 30. Since the owner's
        edit of 2026-12-17 it grants experience, and the preset holds no per-type
        days and no cap on them.
        """
        assert preset.run_days_flat_per_type == 0.0
        assert preset.run_days_flat_per_type_cap == 0.0
        assert preset.days_removed(3) == preset.days_removed(8) == 0.0

    def test_the_multiplier_matches_the_three_percentage_nodes(
            self, nodes, preset):
        """**THE OTHER HALF OF WHAT THE BRANCH DOES TO A WALK, and since
        2026-09-07 it is the larger half.**

        The four nodes that used to supply 60 flat days are a multiplier now, so
        a guard that only checked `days_removed` would pass while the preset
        made an invested player any speed at all. There were five such nodes
        from 2026-12-04 to 2026-12-06.
        """
        derived = run_days_mult(nodes)
        assert abs(preset.run_days_mult - derived) < 1e-12, (
            f"TREE_EXPLORER_AS_DESIGNED multiplies a walk by "
            f"{preset.run_days_mult:.6f} and the Explorer branch's three "
            f"percentage nodes multiply it by {derived:.6f}. Issue #1383.")
        assert 0.0 < derived < 1.0

    def test_no_unconditional_flat_days_are_left_in_the_branch(self, preset):
        """**THE CONTROL FOR THE TEST ABOVE.** A preset that kept the old flat
        60 as well as gaining the multiplier would satisfy every check here that
        looks at one term or the other."""
        assert preset.run_days_flat == 0.0, (
            f"the preset still removes {preset.run_days_flat:g} unconditional "
            "flat days. The four nodes that supplied them moved into "
            "`run_days_mult`; they were not added to a second term.")

    def test_no_flat_days_are_left_and_the_floors_are_the_five_depth_nodes(
            self, preset):
        """**THE NUMBER 70 IS IN THIS PROJECT'S HISTORY TWICE AND IS NOW
        NEITHER.**

        `run_days_flat` was 70 before issue #1386, reached by `Opportunist` --
        conditional on the board -- plus `The Delver`, a Tier 1 capstone option
        in no branch at all. Issue #1397 made it 70 again at one active type by
        a correct route, the four unconditional nodes plus `Sovereign's Haste`.
        Since 2026-09-07 those four are a multiplier and the flat total at one
        active type was 10, and since 2026-12-17, when Sovereign's Haste became
        an experience node, it is 0.

        Any campaign figure quoting 70 flat days is stale whichever 70 it came
        from, which is why this asserts the new totals rather than the absence
        of the old one.
        """
        assert preset.days_removed(1) == 0.0
        assert preset.days_removed(8) == 0.0, (
            "no Explorer node removes days flat since the owner's edit of "
            "2026-12-17 made Sovereign's Haste an experience node.")
        # 40 until 2026-12-06: Charted Shortcuts and Collapsed Passages remove 45.
        # -5 until 2026-12-17: Exclusionary Mapping's -10 left.
        # 5 until 2026-12-30: Charted Shortcuts' -20 left.
        assert preset.floors_added(1) == 25.0, (
            "the branch's five depth nodes. Issue #1386 added the first five; "
            "it was six until Charted Shortcuts became Hunting Grounds.")


class TestTheExclusionsStillHaveTheirReasons:
    """Each node the preset counts as zero, and the words that justify it.

    Without this the exclusions are a list somebody wrote once. `Opportunist` is
    excluded because its text carries a condition; if that condition were
    removed from the design the exclusion would be wrong and nothing would say
    so.
    """

    @pytest.mark.parametrize("name,phrase,why", EXCLUDED)
    def test_the_reason_is_still_in_the_nodes_own_text(
            self, nodes, name, phrase, why):
        check(nodes, name, phrase)

    @pytest.mark.parametrize("name,phrase", EXPERIENCE_NODES)
    def test_the_experience_nodes_act_on_experience_and_are_not_carried(
            self, nodes, preset, name, phrase):
        """Sovereign's Haste was counted from issue #1397 and Exclusionary
        Mapping from #1386. The owner's edit of 2026-12-17 made both grant
        character experience; the game refused them until slice 5 built them the
        same day, and every effect each has is an experience one. The simulation
        has no character experience, so the preset carries neither. If either
        went back to a walk or a depth, its effects would change and the preset
        would have to follow.
        """
        import sys
        sys.path.insert(0, str(REPO_ROOT / "tools"))
        import generate_datatables as gen

        check(nodes, name, phrase)
        assert name not in gen.EMPIRE_TREE_REFUSED
        kinds = [effect[0] for effect in gen.EMPIRE_TREE_EFFECTS[name]]
        assert kinds and all(kind.startswith("Experience") for kind in kinds), (
            f"{name} acts on {kinds}, not only on the character's experience")
        assert preset.run_days_flat_per_type == 0.0
        assert name not in [node for node, _p, _w in FLOOR_NODES]

    def test_the_delver_is_not_an_explorer_node(self, nodes):
        """The other excluded term, and it is excluded for a different reason:
        not what it says but where it is."""
        holder = None
        for node in nodes:
            for option in node["data"].get("options") or []:
                if option["name"] == "The Delver":
                    holder = node
        assert holder is not None, (
            "'The Delver' is no longer a capstone option in "
            f"{TREE_JSON.name}. The preset excludes it because it is one of "
            "three exclusive Tier 1 capstone choices rather than an Explorer "
            "node, so if it became one the preset would need it.")
        assert branch_of(holder) == "CENTRAL"
        assert holder["data"].get("isDecision") is True
        assert len(holder["data"]["options"]) == 3


class TestTheModelAgreesWithTheTier:
    def test_the_active_count_is_the_difficulty_tier(self):
        """Where the number handed to the accessors comes from, checked rather
        than assumed."""
        from dataclasses import replace

        from cataclysm_sim.config import TuningConfig

        for tier in ACTIVE_COUNTS:
            assert replace(TuningConfig(), tier=tier
                           ).active_cataclysm_count() == tier

    def test_a_campaign_walks_a_dungeon_differently_at_a_different_tier(self):
        """**THE END-TO-END CHECK, and the one that would catch a call site the
        source guard misses.**

        Everything above tests the preset. This runs the engine's own two
        readers with the same tree at two tiers, so a `run_days_for` or a
        `_make_dungeon` that read the raw fields would fail here even if every
        arithmetic test above passed. SINCE 2026-12-17 THE WALK IS THE SAME AT
        BOTH TIERS: Sovereign's Haste, the node that made it differ, became an
        experience node, so the walk is required to agree and the depth to
        differ.

        **THE DEPTH IS 400 FLOORS AND THAT IS NOT ARBITRARY.** The preset
        removes 70 days at tier 1 and 90 at tier 8, and `run_days_min` is 1, so
        anything shallower than about 90 floors clamps to one day at BOTH tiers
        and the comparison passes on a broken reader by measuring the clamp. A
        first draft of this test used 60 floors and did exactly that.
        """
        from dataclasses import replace

        from cataclysm_sim.config import (
            TREE_EXPLORER_AS_DESIGNED, CityTier, DungeonType, TuningConfig,
        )
        from cataclysm_sim.engine import Simulation

        def sim_at(tier: int) -> Simulation:
            cfg = replace(TuningConfig(), tier=tier).with_tree(
                TREE_EXPLORER_AS_DESIGNED)
            return Simulation(cfg, seed=0)

        shallow, deep = sim_at(1), sim_at(8)

        # THE CONTROL FOR THE DEPTH. Both walks must be off the one-day floor,
        # or the assertion below would be comparing two clamps.
        assert shallow.run_days_for(400) > shallow.cfg.run_days_min
        assert deep.run_days_for(400) > deep.cfg.run_days_min

        assert shallow.run_days_for(400) == deep.run_days_for(400), (
            "a 400-floor dungeon walks in a different number of days at tier 1 "
            "and tier 8 under the maxed Explorer preset, which removes no days "
            "per active type since 2026-12-17. Issue #1397.")

        # AND THE DEPTH THE DUNGEON IS BUILT WITH, which is the other reader.
        # `_make_dungeon` adds the tree's floors; `run_days_for` does not, so
        # neither check covers the other.
        def floors_of(sim: Simulation) -> int:
            city = next(c for c in sim.empire.cities.values()
                        if c.tier is CityTier.OUTPOST)
            return sim._make_dungeon(DungeonType.BASIC, city).floors

        assert floors_of(shallow) < floors_of(deep), (
            "a dungeon is built the same depth at tier 1 and tier 8 under the "
            "maxed Explorer preset. `_make_dungeon` is reading the "
            "tier-independent half; see `EmpireTree.floors_added`. The branch "
            "adds +5 floors at tier 1 and +145 at tier 8.")
