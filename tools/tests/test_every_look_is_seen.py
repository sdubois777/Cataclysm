"""Every entry in the list of looks that `CataclysmEveryLookIsSeenTests.cpp` cannot reach has a test of its own.

That Unreal test uses every skill and reports a look that no use asked for. It leaves out what only an enchantment, a class tree or a wall
brings about. A look left out there and named by no other test would again be one that nobody has shown to be drawn.
"""

from __future__ import annotations

import re
from pathlib import Path

TESTS = Path(__file__).resolve().parents[2] / "game" / "Source" / "Cataclysm" / "Tests"
LIST = TESTS / "CataclysmEveryLookIsSeenTests.cpp"
ENTRY = re.compile(r'^\t\tCATACLYSM_NOT_REACHED\((?:AnyRow|TEXT\("\w+"\)), (\w+), (?:\w+|TEXT\("[^"]+"\))\),', re.MULTILINE)


def _left_out() -> list[str]:
    text = LIST.read_text(encoding="utf-8-sig")
    block = text[text.index("NotReachedHere[] = {") : text.index("/** The last moment there is.")]
    moments = ENTRY.findall(block)
    assert len(moments) == block.count("CATACLYSM_NOT_REACHED(") + block.count("{", block.index("{") + 1), "an entry of the list is written in a way this test does not read"
    return moments


def test_the_list_is_read():
    assert len(_left_out()) >= 10


def test_each_look_left_out_is_named_by_another_test():
    others = "\n".join(path.read_text(encoding="utf-8-sig") for path in sorted(TESTS.glob("*.cpp")) if path != LIST)
    unseen = [moment for moment in _left_out() if not re.search(rf"Moment::{moment}\b", others)]
    assert not unseen, f"no test names these moments, and the test of all looks leaves them out: {unseen}"
