"""Every mesh drawn with the telegraph markers' material is told how much of itself to show.

WHY THIS EXISTS. The owner, playing the packaged build on 2026-12-02: "Demonic guide - I thought we discussed it leaving
yellow footprints at one point?" The footprints were laid and drawn fully transparent. `/Game/Effects/M_TelegraphMarker`
(`tools/generate_telegraph_material.py`) multiplies its opacity by a sweep mask, and since issue #552 that mask carries a
band test, `Where >= Progress - SweepBand`. Left at its defaults -- no sweep, no band, a start time of nought -- the test
fails once the world clock passes a ten-thousandth of a second, so a mesh told only a colour and an opacity is drawn
with nothing showing. An automation test's world clock reads nought, which is why every test that counted the prints as
shown passed. The remains disc and the device wire were told the same two parameters and nothing else.

WHAT IS CHECKED:

  1. the generator's mask is the one written out here and in the Unreal test `TheGuidesFootprintsRingAndTether...`,
     term for term, with the defaults that hide an untold mesh;
  2. worked here from those terms: an untold mesh shows at nought and not once the clock runs, and the values
     `ACataclysmTelegraphMarker::DrawWhole` sets show it whatever the clock reads;
  3. every source file that draws with the material, other than the telegraph marker's own sweeping fill, calls
     `DrawWhole` or `DrawAsRing` on the instance it makes.
"""

from __future__ import annotations

import math
import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
GENERATOR = REPO_ROOT / "tools" / "generate_telegraph_material.py"
MARKER_CPP = SOURCE / "AbilitySystem" / "CataclysmTelegraphMarker.cpp"
MATERIAL_PATH = "/Game/Effects/M_TelegraphMarker"


def code(path: pathlib.Path) -> str:
    """A C++ source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"(?<!:)//[^\n]*", " ", text)


def body(text: str, signature: str) -> str:
    start = text.find(signature)
    assert start != -1, f"no {signature!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return re.sub(r"\s+", " ", text[opening:index + 1])
    raise AssertionError(f"{signature!r} is not closed")


def shows(time: float, start: float, duration: float, band: float, where: float) -> float:
    """The material's sweep mask, as test 1 holds the generator to it."""
    progress = min(max((time - start) / max(duration, 0.0001), 0.0), 1.0)
    inside = 1.0 - math.ceil(min(max(where - progress, 0.0), 1.0))
    after = 1.0 - math.ceil(min(max((progress - band) - where, 0.0), 1.0))
    return inside * after


def test_the_generators_mask_is_the_one_the_unreal_test_reads():
    text = GENERATOR.read_text(encoding="utf-8")
    # PROGRESS: (Time - SweepStartTime) / max(SweepDuration, SMALLEST_DURATION), saturated.
    for wiring in ('wire(now, elapsed, "A")', 'wire(started, elapsed, "B")',
                   'wire(stated, duration, "A")', 'wire(floor_value, duration, "B")',
                   'wire(elapsed, fraction, "A")', 'wire(duration, fraction, "B")', "wire(fraction, progress)",
                   # INSIDE: 1 - ceil(saturate(Where - Progress)).
                   'wire(distance, beyond, "A")', 'wire(progress, beyond, "B")', "wire(beyond, past_edge)",
                   "wire(past_edge, not_yet)", "wire(not_yet, inside)",
                   # AFTER: 1 - ceil(saturate((Progress - SweepBand) - Where)).
                   'wire(progress, trailing, "A")', 'wire(band, trailing, "B")',
                   'wire(trailing, behind, "A")', 'wire(distance, behind, "B")', "wire(behind, crossed)",
                   "wire(crossed, gone)", "wire(gone, after)",
                   'wire(inside, revealed, "A")', 'wire(after, revealed, "B")'):
        assert wiring in text, (f"generate_telegraph_material.py no longer wires {wiring}, so the mask written out "
                                "here and in the Unreal test is not the material's")
    for kind, name in (("Saturate", "progress"), ("Saturate", "past_edge"), ("Ceil", "not_yet"),
                       ("OneMinus", "inside"), ("Subtract", "trailing"), ("Subtract", "behind"),
                       ("Saturate", "crossed"), ("Ceil", "gone"), ("OneMinus", "after")):
        assert re.search(rf"\b{name} = add\(material, unreal\.MaterialExpression{kind},", text), (name, kind)
    # THE DEFAULTS AN UNTOLD MESH IS DRAWN WITH.
    assert re.search(r"started = scalar\(material, SWEEP_START_PARAMETER_NAME, 0\.0,", text)
    assert re.search(r"stated = scalar\(material, SWEEP_DURATION_PARAMETER_NAME, 0\.0,", text)
    assert re.search(r"band = scalar\(material, SWEEP_BAND_PARAMETER_NAME, 0\.0,", text)
    assert re.search(r"^SMALLEST_DURATION = 0\.0001$", text, re.M)


def test_an_untold_mesh_shows_at_nought_and_not_once_the_clock_runs():
    # The defaults: no sweep, so Where is nought; a start, a duration and a band of nought.
    assert shows(time=0.0, start=0.0, duration=0.0, band=0.0, where=0.0) == 1.0
    assert shows(time=0.001, start=0.0, duration=0.0, band=0.0, where=0.0) == 0.0
    assert shows(time=100.0, start=0.0, duration=0.0, band=0.0, where=0.0) == 0.0


def test_what_draw_whole_sets_shows_the_mesh_whatever_the_clock_reads():
    whole = body(code(MARKER_CPP), "void ACataclysmTelegraphMarker::DrawWhole(UMaterialInstanceDynamic* Paint)")
    values = dict(re.findall(r"SetScalarParameterValue\(Telegraph(\w+)Parameter, (-?[0-9.]+)f\)", whole))
    assert set(values) == {"SweepStart", "SweepDuration", "SweepBand"}, values
    assert "SetVectorParameterValue(TelegraphSweepScaleParameter, FLinearColor(FVector::ZeroVector))" in whole, (
        "DrawWhole no longer switches the sweep off, so Where is no longer nought everywhere")
    start, duration, band = (float(values[k]) for k in ("SweepStart", "SweepDuration", "SweepBand"))
    for time in (0.0, 0.0001, 1.0, 100.0, 36_000.0):
        assert shows(time, start, duration, band, where=0.0) == 1.0, time


def test_every_mesh_drawn_with_the_marker_material_is_told_how_to_show():
    """The telegraph marker's own fill sets a sweep, and its rings `DrawAsRing`; every other user must call one."""
    users = sorted(path for path in SOURCE.rglob("*.cpp")
                   if "Tests" not in path.parts and MATERIAL_PATH in path.read_text(encoding="utf-8"))
    names = {path.name for path in users}
    # THE FOUR KNOWN ON 2026-12-02; a new one is checked like them, and this line says it was looked at.
    assert {"CataclysmTelegraphMarker.cpp", "CataclysmGuideFootprints.cpp", "CataclysmRemains.cpp",
            "CataclysmDeviceWire.cpp"} <= names, names
    untold = []
    for path in users:
        text = code(path)
        made = text.count("CreateDynamicMaterialInstance(")
        told = len(re.findall(r"\b(?:ACataclysmTelegraphMarker::)?Draw(?:Whole|AsRing)\(", text))
        if path.name == "CataclysmTelegraphMarker.cpp":
            told += text.count("SetScalarParameterValue(TelegraphSweepBandParameter")
        if made and told == 0:
            untold.append(path.name)
    assert not untold, (
        f"{untold} make an instance of {MATERIAL_PATH} and never call DrawWhole or DrawAsRing on it, so the material's "
        "band test draws the mesh fully transparent once the world clock runs")
