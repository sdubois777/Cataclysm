"""The stats that change a skill's shape parameters are the stats the game exempts from needing an attribute. #3098.

`UCataclysmShapeParamRows::Stats()` is the list `ParamsFor` reads; `UCataclysmPlayerClassStats::StatsWithNoAttribute()`
is the list the stat line keeps inputs for and the generator accepts rows on. A name in the first and not the second
is read by the game and never recorded, so its rows do nothing; a name in the second and not the first is accepted and
read by nothing. `Cataclysm.StatExemption.EveryStatWithNoAttributeIsActuallyRead` probes every exempt name, the
shape stats included.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables  # noqa: E402


def test_every_shape_param_stat_is_exempt_and_every_exempt_shape_stat_is_read():
    read = set(generate_datatables.shape_param_stats())
    exempt = {name for name in generate_datatables.stats_with_no_attribute() if name.startswith("shape_")}
    assert len(read) >= 40, sorted(read)
    assert read == exempt, {"read and not exempt": sorted(read - exempt), "exempt and not read": sorted(exempt - read)}


def test_every_shape_param_stat_names_a_key_the_acting_table_knows():
    """A key with no entry in `ShapesThatActOn` is acted on by no shape, so its rows would change nothing."""
    keys = {key for key, _, _ in generate_datatables.shape_param_acting_shapes()}
    for stat, (key, _) in generate_datatables.shape_param_stats().items():
        assert key in keys, f"{stat} changes {key}, which ShapesThatActOn does not name"


def test_the_word_stats_follow_one_naming_rule():
    """`shape_<key in snake case>_<word in snake case>`, so a reader can find a word's stat from the key and word."""
    def snake(text: str) -> str:
        return re.sub(r"(?<!^)(?=[A-Z])", "_", text).lower()

    for stat, (key, word) in generate_datatables.shape_param_stats().items():
        expected = f"shape_{snake(key)}" + (f"_{snake(word)}" if word else "")
        assert stat == expected, (stat, expected)
