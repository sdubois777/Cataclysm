"""The Imp's own body: its joints, its parts, how a pack is put together, how it stands, and where it glows."""

import inspect
import pathlib
import re
import sys

import numpy as np
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
import imp_pictures as pictures  # noqa: E402
import imp_rig  # noqa: E402
import imp_shapes as shapes  # noqa: E402
import imp_skin  # noqa: E402


def test_every_joint_hangs_on_one_named_before_it_and_the_sides_are_even():
    for k, bone in enumerate(shapes.BONES):
        above = shapes.parent(bone)
        assert (above is None) == (bone == "root")
        assert above is None or shapes.BONES.index(above) < k
        if bone.endswith("_l"):
            assert np.allclose(shapes.JOINTS[bone] * (-1, 1, 1), shapes.JOINTS[bone[:-2] + "_r"])


@pytest.mark.parametrize("seed", range(6))
def test_no_two_imps_of_a_pack_are_alike_and_every_kind_of_part_turns_up(seed):
    pack = shapes.pack(10, seed)
    assert len({one.parts() for one in pack}) == len({one.seed for one in pack}) == 10
    for kind, cards in shapes.PARTS.items():
        if len(cards) < 5:
            assert {getattr(one, kind) for one in pack} == set(cards), kind
    # The coordinator's word of 2026-12-23: small and broken horns more often than long ones, the long upright pair at most once in ten.
    horns = [one.horns for one in pack]
    assert horns.count("upright") <= 1 and sum(k in ("stumps", "one_broken") for k in horns) >= 5


@pytest.mark.parametrize("stand", [shapes.STAND, shapes.turned_over(shapes.STAND)])
def test_both_feet_stand_on_the_floor(stand):
    corners = np.array([shapes.JOINTS[b] for b in shapes.BONES])
    placed = shapes.posed(corners, np.eye(len(shapes.BONES)), stand)
    left, right = (placed[shapes.BONES.index(f"toes_{s}")] for s in "lr")
    assert abs(left[2] - right[2]) < 1.0 and abs(left[1] - right[1]) > 8  # one before the other, at one height
    for seed in range(5):
        other = shapes.posed(corners, np.eye(len(shapes.BONES)), shapes.varied(stand, seed))
        assert np.allclose(other[[shapes.BONES.index(f"toes_{s}") for s in "lr"]], [left, right])


def test_standing_as_it_was_made_changes_nothing():
    corners = np.array([shapes.JOINTS[b] for b in shapes.BONES]) + (0, 0, 5)
    moved = shapes.posed(corners, np.eye(len(shapes.BONES)), ())
    assert np.allclose(moved - moved[0], corners - corners[0])


@pytest.fixture(scope="module")
def three():
    return [(one, shapes.made(one)) for one in (shapes.Imp(seed=11), shapes.Imp("crushed", "swept", "crater", "boulder", "l", "hook", "none", "brown", 12), shapes.Imp("torn_jaw", "stumps", "ribs_out", "spur", "r", "none", "ribs", "grey", 13))]


def test_it_glows_only_in_the_burst_back_the_chest_and_the_mouth(three):
    """The coordinator's word of 2026-12-23: none on arms, legs and the outside of the head."""
    for one, m in three:
        rng = np.random.default_rng(1)
        for bone, side in ((b, s) for b in ("forearm", "hand", "claws", "calf", "foot", "toes") for s in "lr"):
            near = shapes.JOINTS[f"{bone}_{side}"] + rng.uniform(-3, 3, (60, 3))
            deep = np.tile((0.0, 0.0, -1.0), (60, 1))
            assert shapes.colours(m, near, deep, one.seed)[:, 1].max() < 0.02, (one, bone, side)
        # AROUND THE EYES the skin shows only the eyes' own light: strong at the socket's edge, gone a hand's width away.
        assert len(m.eyes) == 2
        for eye in m.eyes:
            out = np.array((0.0, -1.0, 0.0))
            lit = [shapes.colours(m, (eye + out * far)[None], -out[None], one.seed)[0, 1] for far in (2.0, 8.0)]
            assert lit[0] > 0.15 and lit[1] < 0.02
        assert max(most for _, _, most in m.hot) == 1


def test_one_arm_is_much_heavier_and_every_claw_ends_above_the_floor(three):
    for one, m in three:
        light = "l" if one.heavy == "r" else "r"
        claws = [g for g in m.grown if g.kind == "claw"]
        assert len(claws) >= 13 and min(g.row[:, 2].min() for g in claws) > -0.5
        big, small = (max(g.thick.max() for g in claws if g.bone == f"claws_{s}") for s in (one.heavy, light))
        assert big > 1.4 * small


def test_the_pictures_strips_do_not_overlap_and_the_bare_flesh_lies_below_the_crust():
    x, y, wide, high = pictures.CRUST
    boxes = [pictures.CRUST, (x, y - pictures.BARE, wide, high), *pictures.STRIPS.values()]
    for k, (a, b, c, d) in enumerate(boxes):
        assert 0 <= a and a + c <= 1 + 1e-9 and 0 <= b and b + d <= 1 + 1e-9
        for e, f, g, h in boxes[:k]:
            assert a + c <= e + 1e-9 or e + g <= a + 1e-9 or b + d <= f + 1e-9 or f + h <= b + 1e-9


def test_the_burnt_skin_has_three_parts_a_calmer_head_of_the_bodys_colour_and_coals_that_burn_only_at_their_edges():
    """At most a third of the open back bright; and the owner's word of 2026-12-23: the heads "closer to the color of their bodies"."""
    parts = (pictures.CALM, pictures.BROKEN, pictures.COALS)
    assert parts[0][0] == 0 and parts[-1][0] + parts[-1][2] == pytest.approx(1)
    assert all(a[0] + a[2] == pytest.approx(b[0]) for a, b in zip(parts[:-1], parts[1:], strict=True))
    _, colour, _, shade, heat = pictures.crust()
    calm, broken, coals = ((slice(None), slice(round(x * pictures.SIZE), round((x + w) * pictures.SIZE))) for x, _, w, _ in parts)
    assert 0.05 < np.mean(heat[coals] > 0.35) < 0.33
    assert 0.75 < np.median(colour[calm]) / np.median(colour[broken]) < 1.33
    # Dark cracks: how much of the picture they take.
    assert np.mean(shade[calm] < 0.6) < 0.8 * np.mean(shade[broken] < 0.6)
    # BETWEEN THE COALS it is black, not bright.
    assert heat[coals][shade[coals] < 0.3].mean() < 0.2


class Numbers(np.ndarray):
    """A row of numbers read as the material's language reads it: `.r`, `.g`, `.b`, `.a`."""

    r, g, b, a = (property(lambda self, k=k: float(self[k])) for k in range(4))


def skin(corner, burn=1.0, served=0.0, rest=(0.8, 0.9, 1.0)):
    """The material's own text, run here line by line in Python."""
    def row(*v):
        return np.array(v, float).view(Numbers)

    known = {"Corner": row(*corner), "CrustColour": row(0.05, 0.05, 0.05), "BareColour": row(0.2, 0.03, 0.02), "CrustRest": row(*rest), "BareRest": row(0.5, 0.9, 0),
             "CrustNormal": row(0, 0, 1), "BareNormal": row(0, 0, 1), "Tone": row(1, 1, 1), "Burn": burn, "Served": served, "GlowStrength": 1.0,
             "float3": row, "lerp": lambda a, b, t: a + (b - a) * t, "saturate": lambda x: min(max(x, 0.0), 1.0), "pow": pow, "max": max,
             "normalize": lambda v: v / np.linalg.norm(v)}
    code = re.sub(r"//.*", "", imp_skin.CODE)
    code = re.sub(r"^float3? (?=\w+ =)", "", code, flags=re.M).replace("return ", "Colour = ")
    exec(code.replace(";", ""), known)
    return known


COAL, CRUST, EYE = (0.3, 0.9, 0.0, 1.0), (1.0, 0.0, 0.5, 1.0), (0.8, 1 / 2.3, 0.0, 0.0)


def test_one_number_puts_out_every_coal_and_the_weakest_go_first():
    assert skin(COAL)["Light"][0] > 0.9 and skin(CRUST)["Light"].max() == 0
    weak = (0.3, 0.2, 0.0, 1.0)
    assert skin(weak)["Light"][0] > 0
    assert skin(weak, burn=0.5)["Light"].max() == 0 < skin(COAL, burn=0.5)["Light"][0]
    for corner in (COAL, weak, EYE):
        for served in (0.0, 1.0):
            assert skin(corner, burn=0.0, served=served)["Light"].max() == 0


def test_every_imp_has_coals_for_eyes_bright_in_the_middle_and_the_players_own_glow_only_there():
    assert skin(COAL, served=1.0)["Light"].max() == 0
    for served in (0.0, 1.0):
        assert skin(EYE, served=served)["Light"][0] > 0.9
        assert skin(EYE, served=served, rest=(0.8, 0.9, 0.2))["Light"][0] < 0.2
    # The picture along the eye: from its back, 0, to where it looks out, 1. It is not one flat bright place.
    _, _, _, _, heat = pictures.strip("eye")  # noqa: B005
    heat = heat.mean(0)
    back, rim, middle = (heat[round(t * (len(heat) - 1))] for t in (0.1, 0.65, 0.97))
    assert back < 0.05 and middle > 0.8 and 0.15 < rim < 0.6 * middle


def test_the_players_own_are_white():
    assert skin(CRUST, served=1.0)["Colour"].min() > 1.8 * skin(CRUST)["Colour"].max()


def test_the_import_feeds_every_name_the_skin_reads():
    text = "".join((pathlib.Path(imp_skin.__file__).parent / name).read_text(encoding="utf-8") for name in ("imp_import.py", "creature_import.py"))
    assert imp_skin.BARE == pictures.BARE
    assert (imp_skin.BURN, imp_skin.SERVED, imp_skin.STRENGTH, imp_skin.TONE) == ("Burn", "Served", "GlowStrength", "Tone")
    assert {one.tone for one in shapes.pack(10, 5)} <= set(imp_skin.TONES)
    assert 'graph.corner("Corner")' in text and 'graph.inputs["Tone"]' in text
    assert all(f"(imp_skin.{name}, " in text for name in ("BURN", "SERVED", "STRENGTH"))
    for name in ("Corner", "Tone", "Burn", "Served", "GlowStrength"):
        assert re.search(rf"\b{name}\b", imp_skin.CODE)
    assert 'picture(f"Crust{what}"' in text and 'picture(f"Bare{what}"' in text
    for name in imp_skin.ANSWERS:
        assert re.search(rf"^{name} = ", imp_skin.CODE, re.M) and f'"{name}": "MP_' in text


@pytest.mark.parametrize(("now", "left"), [(99.0, 1.0), (100.0, 1.0), (100.5, 0.5), (101.0, 0.0), (500.0, 0.0)])
def test_the_glow_goes_out_by_the_clock(now, left):
    text = imp_skin.CLOCK.removeprefix("return ").rstrip(";")
    known = {"saturate": lambda x: min(max(x, 0.0), 1.0), "max": max, "Now": now, "FallsAt": 100.0, "BurnsOutIn": 1.0}
    assert eval(text, known | {"Burn": 1.0}) == pytest.approx(left)
    assert eval(text, known | {"Burn": 0.0}) == 0  # and still by hand
    assert eval(text, known | {"Burn": 1.0, "FallsAt": imp_skin.NEVER}) == 1


def test_the_swipes_are_marked_when_they_strike():
    text = (pathlib.Path(imp_skin.__file__).parent / "imp_import.py").read_text(encoding="utf-8")
    marked = {int(k): float(when) for k, when in re.findall(r"\((\d), (0\.\d+)\)", text)}
    drawn = {k: inspect.signature(make).parameters["blow"].default for k, make in enumerate((imp_rig.swipe_light, imp_rig.swipe_heavy, imp_rig.swipe_both), 1)}
    assert marked == drawn
    assert '"imp_clips.json", skeleton, physics, STRIKES)' in text
