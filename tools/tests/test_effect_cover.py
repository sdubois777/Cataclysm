"""The cover rule: scattered pictures of dust, smoke or a burst lie over each other as one body (`tools/effect_cover.py`).

The coordinating session, 2026-12-31, on the game's pictures of the first effects made of the simulated puff: "What is wrong is not only the size:
they stand apart." The arithmetic is held here against what they accepted and what they refused, with each emitter's settings AS IT WAS MADE for
those pictures, so that a later change to an effect does not move the measure.
"""
from __future__ import annotations

import pathlib
import sys

import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import effect_cover as COVER  # noqa: E402 -- it lies in tools/

ROUND = "(float)Particles.UniqueID * 2.39996"
OUT = f"float3(cos({ROUND}), sin({ROUND}), 0.0)"
FLOOR = "User.Floor / Engine.Owner.Scale.x"
EASE = "(1.0 - pow(1.0 - {age}, 3.0))"
FAN = "((0.5 - frac((float)Particles.UniqueID * 0.618034)) * 2.0944)"
#: ACCEPTED: "THIS is how dust must look: one soft body, half see-through, torn, stones in it" (the wall), and Haymaker as it is seen in the game.
ACCEPTED = {
    "the wall's Flat": {"material": "MI_FX_Dust", "burst": 5, "life": (0.4, 0.85), "wide": (144.0, 252.0), "tall": (115.2, 201.6), "at": "float3(-22.0, 0.0, 20.0) + float3(0.0, 0.0, 34.6)",
                        "speed": f"float3(20.0 + rand(50.0), cos({ROUND}) * (330.0 + rand(190.0)), sin({ROUND}) * (330.0 + rand(190.0)))", "drag": 4.4, "grow": f"0.45 + 0.7 * {EASE}",
                        "alpha": "0.76 * (0.72 * (1.0 - {age}))"},
    "Haymaker's Beaten": {"material": "MI_FX_Dust", "burst": 14, "life": (0.45, 0.8), "wide": (50, 95), "tall": (40.0, 76.0),
                          "at": "Engine.Owner.SystemXAxis * 18.0 + Engine.Owner.SystemYAxis * ((rand(2.0) - 1.0) * 20.0) + float3(0.0, 0.0, 10.0 + rand(46.0))",
                          "speed": "float3(480.0 + rand(420.0), (rand(2.0) - 1.0) * 150.0, (rand(2.0) - 0.7) * 90.0)", "drag": 3.6, "grow": f"0.45 + 0.7 * {EASE}", "alpha": "0.85 * (1.0 - {age})"},
}
#: REFUSED: "a ring of separate lumps round the blow", "the lumps round it stand alone", "ten lumps strewn about", and the Void's thud (as dark as the
#: floor, which is another fault, but its four pictures stand apart too).
REFUSED = {
    "the Demonic slam's Wall": {"material": "MI_FX_Dust", "burst": 30, "life": (0.55, 1.15), "wide": (150, 250), "tall": (110, 180), "at": f"{OUT} * (190.0 + rand(100.0)) + float3(0.0, 0.0, 40.0 - {FLOOR})",
                                "speed": f"{OUT} * (640.0 + rand(420.0)) + float3(0, 0, 20.0 + rand(60.0))", "drag": 2.7, "grow": f"0.35 + 0.9 * {EASE}", "alpha": "0.8 * (1.0 - {age}) * (1.0 - 0.4 * {age})"},
    "the Demonic slam's Cloud": {"material": "MI_FX_Dust", "burst": 15, "life": (2.0, 3.0), "wide": (230, 380), "tall": (190, 300), "at": f"{OUT} * (120.0 + rand(330.0)) + float3(0.0, 0.0, 60.0 - {FLOOR})",
                                 "speed": f"{OUT} * 60.0 + float3(46.0, 20.0, 50.0 + rand(50.0))", "drag": 0.35, "grow": f"0.55 + 0.75 * {EASE}", "alpha": "0.3 * min(1.0, {age} * 7.0) * (1.0 - {age})"},
    "Death's Reap's Mown": {"material": "MI_Death_Dust", "burst": 15, "life": (0.45, 0.85), "wide": (144.0, 249.6), "tall": (108.0, 187.2),
                            "at": f"float3(cos({FAN}), sin({FAN}), 0.0) * (170.0 + 520.0 * sqrt(frac((float)Particles.UniqueID * 0.754878))) + float3(0.0, 0.0, 14.0 - {FLOOR}) + float3(0.0, 0.0, 34.4)",
                            "speed": f"float3(sin({FAN}), -cos({FAN}), 0.0) * (150.0 + rand(120.0)) + float3(0.0, 0.0, 40.0 + rand(40.0))", "drag": 2.4, "falls": -120, "grow": f"0.4 + 0.7 * {EASE}",
                            "alpha": "0.81 * ((Particles.Age < frac((float)Particles.UniqueID * 0.618034) * 0.17 ? 0.0 : 1.0) * (0.6 * (1.0 - {age})))"},
    "Heave's Stands": {"material": "MI_FX_Dust", "burst": 9, "life": (0.6, 0.95), "wide": (190, 240), "tall": (152.0, 192.0), "at": f"{OUT} * (150.0 + rand(110.0)) + float3(0.0, 0.0, 60.0 - {FLOOR})",
                       "speed": f"{OUT} * (30.0 + rand(70.0)) + float3(0.0, 0.0, 190.0 + rand(200.0))", "drag": 1.5, "falls": -330, "grow": f"0.45 + 0.7 * {EASE}", "alpha": "0.6 * (1.0 - {age})"},
    "Heave's Runs": {"material": "MI_FX_Dust", "burst": 10, "life": (0.4, 0.65), "wide": (190, 250), "tall": (60, 90), "at": f"{OUT} * 110.0 + float3(0.0, 0.0, 30.0 - {FLOOR})",
                     "speed": f"{OUT} * (1050.0 + rand(260.0))", "drag": 3.6, "grow": f"0.45 + 0.7 * {EASE}", "alpha": "0.42 * (1.0 - {age})"},
    "the Void's Thud's Dust": {"material": "MI_FX_Dust", "burst": 4, "life": (0.35, 0.7), "wide": (110.4, 201.6), "tall": (62.4, 105.6),
                               "at": f"{OUT} * (12.0 + rand(18.0)) + float3(0.0, 0.0, 9.0 - {FLOOR}) + float3(0.0, 0.0, 27.3)",
                               "speed": f"{OUT} * (180.0 + rand(230.0)) + float3(0.0, 0.0, 6.0 + rand(18.0))", "drag": 4.2, "grow": f"0.5 + 0.7 * {EASE}", "alpha": "0.78 * (0.75 * (1.0 - {age}))"},
}
PUFF = {"material": "MI_FX_Dust", "burst": 8, "life": (0.6, 0.6), "wide": (100, 100), "tall": (100, 100), "at": "float3(0.0, 0.0, 0.0)", "alpha": "0.5 * (1.0 - {age})", "grow": "1.0"}


def test_the_threshold_separates_what_was_accepted_from_what_was_refused():
    """The wall must pass and the slam's ring must fail. The coordinating session's "at least 1.5" does that by this arithmetic, with room on both sides:
    the accepted come to about 1.7 and 1.8, the refused to 0.6 at most."""
    assert COVER.LEAST == 1.5
    accepted = {name: COVER.cover(spec) for name, spec in ACCEPTED.items()}
    refused = {name: COVER.cover(spec) for name, spec in REFUSED.items()}
    assert all(found >= COVER.LEAST + 0.1 for found in accepted.values()), accepted
    assert all(found <= 0.6 for found in refused.values()), refused
    assert accepted["the wall's Flat"] == pytest.approx(1.68, abs=0.06) and refused["the Demonic slam's Wall"] == pytest.approx(0.42, abs=0.05)
    # WHAT WAS ACCEPTED COMES BACK AS IT WAS MADE: the rule changes nothing of the wall.
    assert COVER.covered(ACCEPTED["the wall's Flat"]) == (ACCEPTED["the wall's Flat"], None)


def test_a_wall_is_a_row_and_is_not_measured_as_the_disc_it_would_sweep():
    """The first arithmetic knew only "the ring or disc they lie in" and gave the accepted wall 1.0: its five pictures stand in a row across the blow, and
    a row fills an ellipse. So where they lie is the smaller of the two."""
    row = PUFF | {"burst": 6, "at": "float3(0.0, ((float)Particles.UniqueID - 2.5) * 30.0, 0.0)"}
    assert COVER.cover(row) > COVER.LEAST, "six pictures of a metre, 30 cm from one to the next, are one body 2.5 m long"
    assert COVER.cover(PUFF | {"burst": 6, "at": "float3(0.0, ((float)Particles.UniqueID - 2.5) * 80.0, 0.0)"}) < 1.0, "and 80 cm apart what is seen of them only touches"
    ring = PUFF | {"burst": 6, "at": f"{OUT} * 300.0"}
    assert COVER.cover(ring) < 0.5, "six pictures of a metre on a ring of three metres stand apart"


def test_the_arithmetic_is_what_it_says():
    assert COVER.cover(PUFF | {"burst": 4}) == pytest.approx(4.0), "four pictures in one place cover it four times"
    # ONLY MORE THAN THREE PICTURES OF DUST, SMOKE OR A BURST are under the rule; a stream counts what lives at once.
    assert not COVER.under_the_rule(PUFF | {"burst": 3}) and COVER.under_the_rule(PUFF | {"burst": 4})
    assert not COVER.under_the_rule(PUFF | {"material": "MI_FX_Chunk"}) and COVER.under_the_rule(PUFF | {"material": "MI_FX_Burst"})
    stream = {k: v for k, v in PUFF.items() if k != "burst"} | {"rate": 10.0}
    assert COVER.many_of(stream) == pytest.approx(6.0) and COVER.under_the_rule(stream) and not COVER.under_the_rule(stream | {"rate": 5.0})
    # IT MOVES APART AS IT FLIES, and what drags comes to rest.
    flies = PUFF | {"at": f"{OUT} * 10.0", "speed": f"{OUT} * 900.0"}
    assert COVER.cover_when(flies, 0.1) > COVER.cover_when(flies, 0.3) > COVER.cover_when(flies, 0.48)
    assert COVER.cover(flies | {"drag": 9.0}) > COVER.cover(flies)
    # THE SAME EVERY TIME: chance is thrown from one seed, or an effect's settings would change by themselves and it would count as older than them.
    assert COVER.cover(flies) == COVER.cover(dict(flies))
    # WHAT ONLY THE GAME KNOWS is not guessed.
    with pytest.raises(COVER.NotWorkedOut):
        COVER.cover(PUFF | {"at": "float3(User.Strength, 0.0, 0.0)"})
    assert COVER.covered(PUFF | {"speed": "Particles.Age < 0.1 ? float3(0, 0, 0) : float3(1, 0, 0)"})[1].startswith("not worked out")


def test_below_the_threshold_first_larger_then_narrower_then_more():
    """ "Below that: first size up to 2.2 m, then the place narrower (less speed), then more of them (24 at most). What still fails is printed by name
    and done by hand. Each picture at most 0.55 opaque." """
    assert (COVER.WIDEST, COVER.MOST, COVER.OPAQUE, COVER.SLOWEST) == (220.0, 24, 0.55, 0.5)
    apart = PUFF | {"at": f"{OUT} * (20.0 + rand(40.0))", "speed": f"{OUT} * (60.0 + rand(60.0))", "drag": 3.0}
    # LARGER IS ENOUGH: nothing else of it changes, and it is lifted as a mass is.
    made, said = COVER.covered(apart)
    assert said is None and COVER.cover(made) >= COVER.LEAST and COVER.cover(apart) < COVER.LEAST
    assert 100 < made["wide"][0] < 220 and made["wide"] == made["tall"] and made["speed"] == apart["speed"] and made["burst"] == apart["burst"] and made["at"].startswith(apart["at"] + " + float3(0.0, 0.0, ")
    # NOT ENOUGH: then slower, down to half.
    further = apart | {"speed": f"{OUT} * (300.0 + rand(200.0))"}
    made, said = COVER.covered(further)
    assert said is None and made["wide"] == (220.0, 220.0) and made["speed"] == f"({further['speed']}) * 0.5" and made["burst"] == 8
    # NOT ENOUGH: then more.
    made, said = COVER.covered(apart | {"speed": f"{OUT} * (500.0 + rand(200.0))"})
    assert said is None and made["wide"] == (220.0, 220.0) and made["speed"].endswith(") * 0.5") and 8 < made["burst"] <= 12
    # NEVER OVER 24. What still stands apart is said, with what was reached, and comes back as far as the rule got it.
    far = apart | {"speed": f"{OUT} * (2400.0 + rand(300.0))"}
    made, said = COVER.covered(far)
    assert made["burst"] == 24 and made["speed"].endswith("* 0.5") and said is not None and said.startswith("still ") and COVER.cover(made) > 2.0 * COVER.cover(far)
    # ONE THAT IS LARGE ALREADY is not made larger, and one of more than 24 not fewer.
    assert COVER.covered(far | {"wide": (300, 300), "tall": (300, 300), "burst": 40})[0]["wide"] == (300, 300)
    assert COVER.covered(far | {"burst": 40})[0]["burst"] == 40
    # AT MOST 0.55 OPAQUE, where it is more today, and where that cannot be told; one that says it keeps its own keeps it.
    dense = PUFF | {"alpha": "0.9 * (1.0 - {age})"}
    assert COVER.covered(dense)[0]["alpha"] == "min(0.55, 0.9 * (1.0 - {age}))" and COVER.covered(PUFF)[0]["alpha"] == PUFF["alpha"]
    assert COVER.covered(dense, opaque=False)[0]["alpha"] == dense["alpha"]
    assert COVER.covered(PUFF | {"alpha": "Particles.Age < 0.1 ? 0.0 : 0.4"})[0]["alpha"].startswith("min(0.55, ")
    # WHAT THE RULE MADE IS NOT MADE AGAIN: a script that takes another's emitter does not slow it twice.
    assert COVER.covered(made) == (made, said)
