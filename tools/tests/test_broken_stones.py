"""The stones that go with the broken ground (`tools/models/broken_stones.py`): their raw shapes, without Blender."""

import ast
import importlib
import pathlib
import sys
import types

import pytest

np = pytest.importorskip("numpy")

MODELS = pathlib.Path(__file__).resolve().parents[1] / "models"
#: What the broken ground and its stones are made with. They must not need a creature's scripts.
SHARED = {"blender_kit", "field", "pieces"}


@pytest.fixture(scope="module")
def stones():
    """The script, with an empty Blender: only `blender_kit.py` needs a real one."""
    before = {name: sys.modules.get(name) for name in ("blender_kit", "broken_stones")}
    sys.path.insert(0, str(MODELS))
    sys.modules["blender_kit"] = types.SimpleNamespace(bpy=None)
    sys.modules.pop("broken_stones", None)
    try:
        yield importlib.import_module("broken_stones")
    finally:
        sys.path.remove(str(MODELS))
        for name, module in before.items():
            sys.modules.pop(name, None)
            if module is not None:
                sys.modules[name] = module


@pytest.mark.parametrize("name", ["broken_ground", "broken_stones", *sorted(SHARED)])
def test_no_creature_is_needed_to_break_the_ground(name):
    own = {path.stem for path in MODELS.glob("*.py")}
    asked = set()
    for node in ast.walk(ast.parse((MODELS / f"{name}.py").read_text(encoding="utf-8"))):
        if isinstance(node, ast.Import):
            asked |= {part.name for part in node.names}
        elif isinstance(node, ast.ImportFrom):
            asked.add(node.module)
    assert asked & own <= SHARED


def test_there_are_seventeen(stones):
    assert len(stones.NAMES) == len(set(stones.NAMES)) == 17


@pytest.mark.parametrize("name", [f"{kind}_{k + 1}" for kind, count in (("flying", 6), ("slab", 6), ("tall", 5)) for k in range(count)])
def test_a_stone_has_the_size_it_says(stones, name):
    kind, hull, _ = stones.shape_of(name)
    low, high = hull.box()
    step = (high - low).max() / 60
    spots = np.stack(np.meshgrid(*(np.arange(a, b + step, step) for a, b in zip(low, high, strict=True)), indexing="ij"), -1)
    inside = hull(spots) < 0
    assert not any(inside.take(end, axis).any() for axis in range(3) for end in (0, -1)), "the stone is cut off by its box"
    filled = spots[inside]
    size = np.ptp(filled, axis=0)
    if kind == "flying":
        assert 8 < size.max() < 42
        assert np.abs(filled.mean(0)).max() < 0.2 * size.max()
    elif kind == "slab":
        assert 35 < size.max() < 165
        # THE OLD FLOOR IS ITS TOP, at nought, and it is flat.
        assert -1.5 * step < filled[:, 2].max() <= 0
        assert size[2] < 0.75 * size.max()
    else:
        assert 200 < filled[:, 2].max() < 430
        assert -40 <= filled[:, 2].min() < -40 + 1.5 * step
