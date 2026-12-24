"""The Corrupted Sentinel's two materials: their text is run here line by line in Python, and the import is held to the names it reads."""

import pathlib
import re
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
import imp_skin  # noqa: E402
import sentinel_skin as skin  # noqa: E402

MODELS = pathlib.Path(skin.__file__).parent


class Row(np.ndarray):
    """A row of numbers read as the material's language reads it."""

    r, g, b, a = (property(lambda self, k=k: float(self[k]), lambda self, v, k=k: self.__setitem__(k, v)) for k in range(4))
    x, y = r, g


def row(*v):
    return np.array(v, float).view(Row)


def run(text, cold, hot=0.0, when=0.0, warning=0.0, left=1.0, burn=1.0, normal=(0.6, 0, 0.8)):
    known = {"Cold": row(*cold), "Later": row(hot, 1 - when), "Warning": warning, "WarningLeft": left, "Burn": burn, "Served": 0.0, "GlowStrength": 1.0, "Tone": row(1, 1, 1),
             "CrustColour": row(0.05, 0.05, 0.05), "BareColour": row(0.2, 0.03, 0.02), "IronColour": row(0.1, 0.1, 0.1), "CrustRest": row(0.8, 0.9, 1.0), "BareRest": row(0.5, 0.9, 0),
             "IronRest": row(0.6, 0.9, 1.0), "CrustNormal": row(*normal), "BareNormal": row(*normal), "IronNormal": row(*normal),
             "float3": row, "lerp": lambda a, b, t: a + (b - a) * t, "saturate": lambda x: min(max(x, 0.0), 1.0), "pow": pow, "max": max, "step": lambda a, x: float(x >= a),
             "normalize": lambda v: v / np.linalg.norm(v)}
    code = re.sub(r"//.*", "", text)
    code = re.sub(r"^float[34]? (?=\w+ =)", "", code, flags=re.M).replace("float4 Corner = Cold", "Corner = Cold").replace("Corner = Cold;", "Corner = Cold.copy();").replace("return ", "Colour = ")
    exec(code.replace(";", ""), known)
    return known


CRUST = (0.6, 0.0, 0.3, 0.8)


def test_at_rest_the_warning_lights_nothing_and_at_its_end_everything_that_can_burn():
    for text in (skin.SKIN, skin.IRON):
        assert run(text, CRUST, hot=0.9, when=0.0)["Light"].max() == 0
        assert run(text, CRUST, hot=0.9, when=1.0, warning=1.0)["Light"][0] > 0.4
        assert run(text, CRUST, hot=0.0, when=0.0, warning=1.0)["Light"].max() == 0


def test_the_light_runs_from_the_belly_to_the_barrel():
    for text in (skin.SKIN, skin.IRON):
        lit = [run(text, CRUST, hot=0.9, when=when, warning=0.5)["Light"][0] for when in (0.0, 0.3, 0.7, 1.0)]
        assert min(lit[:2]) > 0.4 and max(lit[2:]) == 0


def test_after_the_shot_it_dies_down_and_a_dead_one_is_dark():
    for text in (skin.SKIN, skin.IRON):
        lit = [run(text, CRUST, hot=0.9, warning=1.0, left=left)["Light"][0] for left in (1.0, 0.6, 0.3, 0.0)]
        assert all(a >= b for a, b in zip(lit, lit[1:], strict=False)) and lit[0] > lit[2] and lit[3] == 0
        assert run(text, (0.6, 0.9, 0.0, 0.8), hot=0.9, warning=1.0, burn=0.0)["Light"].max() == 0


def test_an_eye_stays_an_eye_and_a_large_plane_loses_its_grain():
    assert run(skin.SKIN, (0.8, 0.43, 0, 0), hot=0.43, warning=1.0)["Corner"].a == 0
    assert run(skin.SKIN, (1.0, 0, 0, 1))["Normal"][0] < 0.3 < 0.55 < run(skin.SKIN, (0.6, 0, 0, 1))["Normal"][0]


def test_the_bone_of_the_skull_is_no_metal():
    assert run(skin.IRON, (0.6, 0, 1.0, 1))["Metal"] == 0 < run(skin.IRON, (0.6, 0, 0.0, 1))["Metal"]


def test_the_import_feeds_every_name_the_two_texts_read():
    text = (MODELS / "sentinel_import.py").read_text(encoding="utf-8") + (MODELS / "creature_import.py").read_text(encoding="utf-8")
    assert (skin.WARNING, skin.LEFT) == ("Warning", "WarningLeft")
    assert 'graph.corner("Cold")' in text and 'graph.inputs["Later"] = graph.places(which=1)' in text
    assert 'inputs[f"' not in text and all(f'picture(f"{one}{{what}}"' in text for one in ("Crust", "Bare", "Iron"))
    for code, answers in ((skin.SKIN, imp_skin.ANSWERS), (skin.IRON, skin.IRON_ANSWERS)):
        for name in answers:
            assert re.search(rf"^{name} = ", code, re.M) and f'"{name}": "MP_' in text
