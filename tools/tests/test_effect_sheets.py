"""The simulated effect pictures are what their script wrote, and have the properties a sprite and its light need.

The frames come out of Blender and cannot be made again here. So `tools/effect_sheets.py` writes a record beside the two
pictures of a sheet: its row of `tools/effect_sheet_table.py` as it was, and the mean of every channel in every cell. A
number changed in the table without making the sheet again, or a picture changed without the script, fails here.
"""
from __future__ import annotations

import importlib.util
import json
import math
import pathlib
import re
import sys
from unittest import mock

import numpy as np
import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import effect_sheet_table as table  # noqa: E402
import effect_sheets as sheets  # noqa: E402

NAMES = sorted(table.SHEETS)
#: By how many of 255 a point of a dust cloud may differ from the one beside it, in the middle of all pairs where the cloud covers more than 60%. Measured
#: 2026-12-30 with a coverage that the renderer had not denoised: the puff 2.17 and the burst, whose light is made steeper, 6.92, seen as grain. With a
#: denoised coverage: 1.11 and 2.89, which is the cloud's own folds.
GRAIN_BEFORE, GRAIN_AT_MOST = 6.92, 3.5


def editor_script(name: str):
    """A script of the editor, loaded with nothing behind `unreal`: only what it states is read."""
    spec = importlib.util.spec_from_file_location(name, ROOT / "tools" / f"{name}.py")
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    with mock.patch.dict(sys.modules, {"unreal": mock.MagicMock()}):
        spec.loader.exec_module(module)
    return module


LIT = editor_script("generate_lit_effect_materials")


@pytest.fixture(scope="module", params=NAMES)
def sheet(request):
    """(name, the first picture, the second, the record, its cells as cells x height x width x 7)."""
    name = request.param
    one, two, record = sheets.paths(name)
    if one.read_bytes().startswith(b"version https://git-lfs"):
        pytest.skip(f"{one.name} is a Git LFS pointer in this checkout, not the picture")
    first, second = sheets.read(name)
    across = table.SHEETS[name]["across"]
    cells = np.concatenate([sheets.cells_of(first, across), sheets.cells_of(second, across)], -1).astype(np.float64)
    return name, first, second, json.loads(record.read_text(encoding="utf-8")), cells


def test_the_sheet_is_what_the_script_made_from_its_row_of_the_table(sheet):
    name, first, second, record, _ = sheet
    row = table.SHEETS[name]
    assert record["table"] == json.loads(json.dumps(row)), "a number of the table was changed and the sheet was not made again"
    assert record["border"] == table.BORDER
    side = row["across"] * row["cell"]
    assert first.shape == (side, side, 4) and second.shape == (side, side, 3)
    # THE WAVE is three sequences of 21 pictures: its last cell is empty, and no instance can reach it (`First` and `Variants` stay inside the sheet).
    assert row["across"] ** 2 - row["variants"] * row["frames"] == (1 if name == "Wave" else 0), "every cell of the sheet is used"
    assert np.abs(np.array(sheets.means(first, second, row["across"])) - np.array(record["means"])).max() <= 0.011, "a picture is not the one the script wrote"


def test_every_cell_has_an_empty_border(sheet):
    """Or a smaller copy of the sheet shows the neighbouring cell at a sprite's edge."""
    name, _, _, _, cells = sheet
    edge = table.BORDER * table.SHEETS[name]["cell"] // 256
    rim = np.ones(cells.shape[1:3], bool)
    rim[edge:-edge, edge:-edge] = False
    # The fourth channel is a light whose nought is written as 1 (`tools/effect_sheets.py` says why).
    assert cells[:, rim][..., (0, 1, 2, 4, 5, 6)].max() == 0 and cells[:, rim][..., 3].max() <= 1
    assert cells[..., 3].min() >= 1, "an alpha of 0 would have the importer paint the neighbours' colour into the point"


def test_no_picture_is_empty(sheet):
    name, _, _, _, cells = sheet
    covered = (cells[:table.SHEETS[name]["variants"] * table.SHEETS[name]["frames"], ..., 5] > 12).sum((1, 2))
    assert covered.min() >= 30, f"{name}: cell {int(covered.argmin())} shows nothing"


def test_the_four_sides_differ(sheet):
    """Where a picture covers, its left is not lit like its right nor its top like its bottom: or turning the sun does nothing."""
    name, _, _, _, cells = sheet
    for number, cell in enumerate(cells):
        there = cell[..., 5] > 128
        if there.sum() < 300:
            continue
        across, upright = np.abs(cell[..., 0] - cell[..., 2])[there].mean(), np.abs(cell[..., 1] - cell[..., 3])[there].mean()
        assert across >= 3 and upright >= 3, f"{name}: cell {number} is lit alike from two opposite sides"
    assert (cells[..., 5] > 128).sum((1, 2)).max() >= 300


def test_no_two_variants_are_alike(sheet):
    name, _, _, _, cells = sheet
    row = table.SHEETS[name]
    # The middle picture of each sequence; a stone is its own sequence.
    middles = [cells[variant * row["frames"] + row["frames"] // 2][..., 5] for variant in range(row["variants"])]
    for a in range(len(middles)):
        for b in range(a + 1, len(middles)):
            assert np.abs(middles[a] - middles[b]).mean() >= 2.0, f"{name}: variants {a} and {b} are alike"


def test_a_sequence_is_there_at_once_and_thins_to_its_end(sheet):
    name, _, _, _, cells = sheet
    row = table.SHEETS[name]
    if row["frames"] == 1:
        pytest.skip("stones do not move")
    for variant in range(row["variants"]):
        cover = cells[variant * row["frames"]:(variant + 1) * row["frames"], ..., 5].mean((1, 2))
        assert cover[-1] < 0.5 * cover.max(), f"{name} {variant}: it has not thinned at its end"
        assert cover[-1] <= cover[-3], f"{name} {variant}: it still grows at its end"
        if name == "Puff":
            wide = [(one > 60).any(0).sum() for one in cells[variant * row["frames"]:(variant + 1) * row["frames"], ..., 5]]
            assert wide[0] >= 0.6 * max(wide), "a puff is there in its first picture at most of its size: many lie over each other"


def reach_round(cover: np.ndarray, width_m: float, sectors: int = 24) -> list[float]:
    """How far from the middle of a picture seen from above something is still seen, in metres, for each of `sectors` ways round it, counted
    clockwise from the picture's top."""
    half = cover.shape[0] / 2
    down, along = np.mgrid[0:cover.shape[0], 0:cover.shape[1]]
    far = np.hypot(along + 0.5 - half, down + 0.5 - half) * width_m / cover.shape[0]
    way = (np.degrees(np.arctan2(along + 0.5 - half, half - down - 0.5)) % 360 // (360 / sectors)).astype(int)
    there = cover > 40
    return [float(far[there & (way == one)].max()) if (there & (way == one)).any() else 0.0 for one in range(sectors)]


def test_the_wave_runs_three_metres_in_six_tenths_of_a_second_and_is_never_an_even_ring():
    """PART 1b of the effects' brief, 2026-12-31: dust that runs outward along the floor from a blow, 0.5 m to 3 m in about 0.6 s; its front very
    uneven, a third of the way round almost open and elsewhere two or three thick tongues; never an even ring. Two full ones and one of 120 degrees,
    which points up its picture. `wave` in `tools/generate_skill_effects.py` sizes an effect's wave by where these tongues come."""
    if sheets.paths("Wave")[0].read_bytes().startswith(b"version https://git-lfs"):
        pytest.skip("the sheet is a Git LFS pointer in this checkout, not the picture")
    row = table.SHEETS["Wave"]
    first, second = sheets.read("Wave")
    cells = sheets.cells_of(second, row["across"]).astype(np.float64)[..., 1]
    assert row["variants"] == 3 and tuple(row["arc"]) == (2,)
    # 48 PICTURES A SECOND are simulated (`OWN["Wave"]` in `tools/models/effect_sequences.py`), of which the sheet keeps every second one.
    simulated = re.search(r'"Wave": \{"fps": (\d+),', (ROOT / "tools/models/effect_sequences.py").read_text(encoding="utf-8"))
    seconds = [(row["first"] + row["step"] * frame) / int(simulated[1]) for frame in range(row["frames"])]
    assert seconds[0] <= 0.05 and 0.8 <= seconds[-1] <= 0.9, "a life of 0.85 s shows it as it was simulated (`wave` in generate_skill_effects.py)"
    at_once, arrived = 0, min(range(row["frames"]), key=lambda frame: abs(seconds[frame] - 0.6))
    for variant in range(row["variants"]):
        early = reach_round(cells[variant * row["frames"] + at_once], row["width_m"])
        late = reach_round(cells[variant * row["frames"] + arrived], row["width_m"])
        assert 0.5 <= max(early) <= 1.5, f"wave {variant} begins {max(early):.2f} m out"
        assert 2.6 <= max(late) <= row["width_m"] / 2, f"wave {variant}: its tongues have come {max(late):.2f} m after 0.6 s"
        if variant in row["arc"]:
            # ONLY UP ITS PICTURE: nothing further than 75 degrees to either side of the top, and what is there is no even fan.
            aside = [far for one, far in enumerate(late) if 75 < (one + 0.5) * 15 < 285]
            assert max(aside) <= 0.6 and min(late[one] for one in (22, 23, 0, 1)) >= 2.0, f"the arc: {late}"
        else:
            # A THIRD OF THE WAY ROUND IS ALMOST OPEN: there the dust has come less than half as far as its furthest tongue.
            behind = sum(far < 0.5 * max(late) for far in late)
            assert 4 <= behind <= 12, f"wave {variant}: {behind} of 24 ways are open: {late}"
            assert np.std(late) / np.mean(late) >= 0.25, f"wave {variant} is an even ring: {late}"


def test_what_a_blade_drags_lies_along_its_sweep_thin_where_it_began_and_thicker_where_it_ends():
    """The coordinating session, 2026-12-31, on `NS_Death_Reap`: "its matter lies along the scythe's path in front of the player, 150 degrees ...
    thin at its beginning, thicker at its end; ash that the blade drags". The sheet is two runs of the simulated swing laid one after the other
    (`DRAGGED` in `tools/effect_sheets.py`). THE BLADE COMES FROM THE PICTURE'S RIGHT, as the Reap's own edge does in its effect's space."""
    if sheets.paths("Drag")[0].read_bytes().startswith(b"version https://git-lfs"):
        pytest.skip("the sheet is a Git LFS pointer in this checkout, not the picture")
    row = table.SHEETS["Drag"]
    first, second = sheets.read("Drag")
    cells = sheets.cells_of(second, row["across"]).astype(np.float64)[..., 1]
    x, y, tip = sheets.DRAGGED["to"]
    down, along = np.mgrid[0:row["cell"], 0:row["cell"]]
    away, up = along + 0.5 - x * row["cell"], y * row["cell"] - down - 0.5
    far, way = np.hypot(away, up) / row["cell"], np.degrees(np.arctan2(away, up))
    for variant in range(row["variants"]):
        whole = cells[variant * row["frames"]:(variant + 1) * row["frames"]].max(0)
        there = whole > 40
        assert way[there].max() - way[there].min() >= 130 and np.abs(way[there]).max() <= 95, "a sweep of 150 degrees before the one who swings"
        assert 0.9 * tip <= far[there].max() <= 1.2 * tip and far[there].min() >= 0.45 * tip, "the outer part of the blade and nothing at the hand"
        strongest = cells[variant * row["frames"] + int(np.argmax(cells[variant * row["frames"]:(variant + 1) * row["frames"]].sum((1, 2))))]
        began, ended = strongest[way > 15].sum(), strongest[way < -15].sum()
        assert ended >= 1.3 * began > 0, f"variant {variant}: {began:.0f} where the sweep began, {ended:.0f} where it ends"
    assert LIT.INSTANCES["MI_Death_Drag"] == ("Drag", LIT.INSTANCES["MI_Death_Drag"][1]) and LIT.INSTANCES["MI_Death_Drag"][1]["Mirrors"] == 0.0


@pytest.mark.parametrize("clockwise", [0, 45, 90, 135, 180, 270])
def test_the_light_stays_where_the_dungeons_sun_stands_however_a_sprite_is_turned(clockwise):
    right, up, toward = table.sun_in_the_picture()
    assert right < 0 < up and toward > 0, "the dungeon's sun stands upper left of the picture, a little toward the eye"
    assert math.isclose(right * right + up * up + toward * toward, 1.0)
    weights = table.side_weights(*table.turned(right, up, clockwise))
    assert math.isclose(sum(weights), 1.0) and min(weights) >= 0
    # From the picture's own sides back to the screen: its right points to (cos, -sin) of the turn, its top to (sin, cos).
    a = math.radians(clockwise)
    along, upward = weights[0] - weights[2], weights[1] - weights[3]
    on_screen = (along * math.cos(a) + upward * math.sin(a), -along * math.sin(a) + upward * math.cos(a))
    assert on_screen[0] <= 0.05 and on_screen[1] > 0.3, f"turned by {clockwise}, the lit side is not up and to the left"


def test_the_material_is_told_the_same_sun_and_only_sheets_that_exist():
    right, up, toward = table.sun_in_the_picture()
    assert LIT.VECTORS["SunFrom"] == pytest.approx((right, up, -toward), abs=0.0001), "the engine counts INTO the picture"
    for name, (sheet_name, numbers) in LIT.INSTANCES.items():
        # ONLY OF SINGLE PICTURES may an instance take fewer than the sheet holds: a splinter that is made anew many times a second must stay one stone.
        # AND OF THE WAVE, whose third sequence is another thing than its first two: an arc of 120 degrees and no full wave.
        fixed = {"Across", "Frames"} | (set() if table.SHEETS[sheet_name]["frames"] == 1 or sheet_name == "Wave" else {"Variants", "First"})
        assert sheet_name in table.SHEETS and set(numbers) <= set(LIT.SCALARS) - fixed, name
        assert numbers.get("First", 0.0) + numbers.get("Variants", table.SHEETS[sheet_name]["variants"]) <= table.SHEETS[sheet_name]["variants"], f"{name} takes a cell the sheet lacks"
    assert max(max(LIT.VECTORS[name]) for name in ("SunColour", "SkyColour")) == 1.0
    assert LIT.VECTORS["SkyColour"][2] <= LIT.VECTORS["SkyColour"][0], "dust is never blue"


def test_no_material_is_built_by_two_scripts():
    """Dust, smoke and the chips left `M_FX_Sprite`; were they still in its scripts, a fresh build would give them the old parent again."""
    old = {**editor_script("generate_effect_materials").INSTANCES, **editor_script("generate_death_effects").INSTANCES}
    assert not set(LIT.INSTANCES) & set(old)
    assert {"MI_FX_Dust", "MI_FX_Smoke", "MI_Death_Dust", "MI_FX_Chunk", "MI_Death_Chip"} <= set(LIT.INSTANCES), "they keep their paths"


def test_dust_has_a_lit_and_a_shaded_side_and_smoke_stays_dark():
    dust, smoke = (LIT.SCALARS | LIT.INSTANCES[name][1] for name in ("MI_FX_Dust", "MI_FX_Smoke"))
    assert dust["Sun"] + dust["Sky"] >= 2.0 * dust["Sky"], "the lit side is clearly lighter than the shaded one"
    assert smoke["Sun"] < dust["Sun"] and smoke["Sky"] < dust["Sky"]
    assert LIT.INSTANCES["MI_FX_Chunk"][1]["Opens"] == 0.0 and LIT.INSTANCES["MI_FX_Chunk"][1]["Holds"] > 1.0, "a stone gets no holes"


@pytest.mark.parametrize("clockwise", [0, 90, 180, 270])
def test_a_drawn_sprite_is_lighter_on_its_upper_left_however_it_is_turned(sheet, clockwise):
    """The sheet and the weighing together, as `M_FX_Lit` does it: where it covers well, the half toward the sun is the lighter one."""
    name, first, second, _, _ = sheet
    if name == "Blood":
        pytest.skip("a wedge of liquid is no cloud with two halves; `test_blood_is_a_sheet_of_dark_red_liquid_that_stands_at_once` reads its colours")
    row = table.SHEETS[name]
    toward, away = [], []
    for variant in range(row["variants"]):
        light, cover = sheets.drawn(name, *sheets.moment(name, first, second, variant, 0.35), clockwise, 128)
        there = cover > 0.5
        each = light.mean(-1) / np.maximum(cover, 0.01)
        down, along = np.mgrid[0:128, 0:128]
        # THE SUN STANDS UP AND A LITTLE LEFT: nearer to it is smaller in both counts, the upright one weighing more.
        near = (along - along[there].mean()) * 0.37 + (down - down[there].mean()) * 0.93 < 0
        toward.append(each[there & near].mean())
        away.append(each[there & ~near].mean())
    # A LOW CLOUD THAT LIES ON THE FLOOR shows the camera its top everywhere: its two halves differ by little, and its light is seen in its folds.
    more = 0.99 if row.get("lies") else 1.04
    assert np.mean(toward) > more * np.mean(away), f"{name} turned by {clockwise}: {np.mean(toward):.3f} toward the sun, {np.mean(away):.3f} away from it"


@pytest.mark.parametrize("material", ["MI_FX_Dust", "MI_FX_Burst"])
def test_dust_is_seen_with_a_lit_side_at_150_and_a_shaded_one_at_90(material):
    """The rule of 2026-12-30, with the numbers the material is built with and dust in the middle of its colours: where a cloud covers more than 60% at its
    strongest moment, its lightest twentieth is at 145 to 155 of 255 and its darkest at 85 to 95. NOT A PICTURE OF THE GAME: `table.SEEN` stands for it."""
    name, numbers = LIT.INSTANCES[material]
    if sheets.paths(name)[0].read_bytes().startswith(b"version https://git-lfs"):
        pytest.skip("the sheet is a Git LFS pointer in this checkout, not the picture")
    numbers = LIT.SCALARS | numbers
    dark, light, grain = sheets.seen(name, numbers["Sun"], numbers["Sky"], numbers["Steep"])
    assert 85 <= dark <= 95 and 145 <= light <= 155, f"{material}: {dark:.0f} and {light:.0f}"
    # NO GRAIN THAT CRAWLS: with a coverage that was not denoised a point of the burst differed from the one beside it by `GRAIN_BEFORE` of 255.
    assert grain <= GRAIN_AT_MOST, f"{material}: a point differs from the one beside it by {grain:.2f} of 255"
    look = sheets.LOOKS[name]
    assert (look["sun"], look["sky"], look["steep"]) == (numbers["Sun"], numbers["Sky"], numbers["Steep"]), "the picture for the eye is drawn with other numbers than the material"


def test_blood_is_a_sheet_of_dark_red_liquid_that_stands_at_once():
    """The coordinator's numbers of 2026-12-30 and 2026-12-31, read off the simulated sheet as `MI_War_Spray` draws it in the colour its emitters give it:
    about 1 m long 0.03 s after the blow, 1.8 to 2.1 m long and under 1.1 m wide after a quarter of a second, its body opaque; dark red and never black,
    the brightest place at most about (115, 14, 10) of 255, with a wet light on it that is lighter than its lit side. NOT A PICTURE OF THE GAME:
    `table.SEEN` stands for it."""
    if sheets.paths("Blood")[0].read_bytes().startswith(b"version https://git-lfs"):
        pytest.skip("the sheet is a Git LFS pointer in this checkout, not the picture")
    name, numbers = LIT.INSTANCES["MI_War_Spray"]
    numbers, look = LIT.SCALARS | numbers, sheets.LOOKS[name]
    assert name == "Blood" and (look["sun"], look["sky"], look["steep"]) == (numbers["Sun"], numbers["Sky"], numbers["Steep"])
    assert (look["thin_bright"], look["opaque_at"], look["thin_clear"]) == (numbers["ThinBright"], numbers["OpaqueAt"], numbers["ThinClear"])
    assert (numbers["Sun"], numbers["Sky"]) == (1.1, 0.85) and numbers["ThinBright"] == 0.9 and numbers["ThinClear"] == 0.35, "the coordinating session's numbers of 2026-12-31"
    told = [float(v) for v in re.findall(r"\d+\.\d+", editor_script("generate_war_effects").OLD_BLOOD)[:6]]
    assert look["colour"] == pytest.approx([(told[k] + told[k + 3]) / 2 for k in range(3)]), "the picture for the eye is drawn in another colour than the emitters give"
    row = table.SHEETS[name]
    assert numbers["Played"] * (row["frames"] - 1) / row["fps"] == pytest.approx(0.55, abs=0.005), "it lives 0.53 to 0.59 s, so it plays at its own speed"
    for variant in range(row["variants"]):
        early, full = sheets.thrown(name, variant, 0.03), sheets.thrown(name, variant, 0.25)
        assert 0.9 <= early["long"] <= 1.1, f"variant {variant}: {early['long']:.2f} m long at 0.03 s: the blow is over before it is there"
        assert 1.8 <= full["long"] <= 2.1 and 0.8 <= full["wide"] <= 1.1, f"variant {variant}: {full['long']:.2f} m long and {full['wide']:.2f} m wide"
        assert full["opaque"] >= 0.7, "a bundle of threads and no sheet"
        assert sheets.thrown(name, variant, 0.55)["opaque"] <= 0.6, "it has not torn into strings and drops at its end"
        for seconds in (0.03, 0.08, 0.15, 0.25, 0.4, 0.55):
            now = sheets.thrown(name, variant, seconds)
            assert 60 <= now["dark"][0] <= 85 and 94 <= now["light"][0] <= 112, f"variant {variant} at {seconds}: red from {now['dark'][0]:.0f} to {now['light'][0]:.0f}"
            assert now["light"][1] <= 16 and now["light"][2] <= 12, "brown or orange"
            assert now["light"][0] + 4 <= now["wet"][0] <= 117, f"variant {variant} at {seconds}: the wet light is at {now['wet'][0]:.0f}, its lit side at {now['light'][0]:.0f}"


def test_the_blood_is_thrown_from_the_wound_at_the_lengths_its_two_blows_were_given():
    """Haymaker's blood is 1.6 to 2.0 m long (its effect is played at 1.4) and the sword's 0.9 to 1.2 m; the sheet's hind edge with the wound lies at
    the wound; and neither goes along with the body, because the blood has left it within a twentieth of a second."""
    if sheets.paths("Blood")[0].read_bytes().startswith(b"version https://git-lfs"):
        pytest.skip("the sheet is a Git LFS pointer in this checkout, not the picture")
    row = table.SHEETS["Blood"]
    long = [row["width_m"] and sheets.thrown("Blood", variant, seconds)["long"] / row["width_m"] for variant in range(row["variants"]) for seconds in (0.25, 0.55)]
    for script, effect, scale, wound, least, most in (("generate_war_close", "NS_War_Haymaker", 1.4, 8.0, 1.6, 2.0), ("generate_war_effects", "NS_War_Sword_Bites", 1.0, 22.0, 0.9, 1.2)):
        spray = editor_script(script).SYSTEMS[effect]["Spray"]
        assert spray["material"] == "MI_War_Spray" and spray["burst"] == 1 and spray.get("along") and not spray.get("follows"), effect
        assert spray["wide"] == spray["tall"], "the sheet is square"
        for size in spray["wide"]:
            for share in long:
                assert least - 0.03 <= share * size * scale / 100 <= most + 0.03, f"{effect}: {share * size * scale / 100:.2f} m long at a size of {size}"
        ahead = float(re.search(r"SystemXAxis \* (\d+\.\d+)", spray["at"]).group(1))
        middle = sum(spray["wide"]) / 2
        assert ahead == pytest.approx(wound + (0.5 - row["mouth_m"] / row["width_m"]) * middle, abs=0.1), f"{effect}: the wound in the picture is not at the wound"
        assert sum(spray["life"]) / 2 == pytest.approx(0.95 * (row["frames"] - 1) / row["fps"], abs=0.015), "it is not played at the speed it was simulated at"


def test_a_thin_skin_of_blood_is_brighter_and_lets_the_floor_through():
    """What `Thick` does in `M_FX_Lit`, as `thin_as_the_material_does` reckons it: a thick place is as it was, a place of no thickness 1.9 times as bright
    and 35% of it seen; and the sheet's third number is a thickness that the sheet really has (its body thick, its rim thin)."""
    brighter, kept = sheets.thin_as_the_material_does(np.array([0.0, 0.15, 0.3, 0.9]), np.ones(4), 0.9, 0.3, 0.35)
    assert brighter == pytest.approx([1.9, 1.45, 1.0, 1.0]) and kept == pytest.approx([0.35, 0.675, 1.0, 1.0])
    assert table.SHEETS["Blood"]["thick"] and not any(row.get("thick") for name, row in table.SHEETS.items() if name != "Blood")
    if sheets.paths("Blood")[0].read_bytes().startswith(b"version https://git-lfs"):
        pytest.skip("the sheet is a Git LFS pointer in this checkout, not the picture")
    _, second = sheets.read("Blood")
    cells = sheets.cells_of(second, 8).astype(np.float64) / 255
    cover, thick = cells[16, ..., 1], cells[16, ..., 2]
    there = cover > 0.5
    share = thick[there] / cover[there]
    assert np.percentile(share, 90) > 0.5 and np.percentile(share, 5) < 0.3, "the third number is no thickness: the body is not thick or the rim not thin"


def test_a_stone_of_the_floor_is_no_lighter_than_the_floor_it_came_out_of():
    """The game's first pictures of the chips (2026-12-30): pale blue-grey at about 150 of 255 over a brown floor of 70. The coordinating session: "A stone
    of this floor is brown-grey, lit side at most about 105, shaded side 40 to 50." The chip's material gives a lit side 0.8 of the told colour and a
    shaded side 0.15 of it, and War's stone is told the floor's brown-grey. NOT A PICTURE OF THE GAME: `table.SEEN` stands for it, which the dust in
    those pictures bore out (170 and 105 seen where 172 and 103 were reckoned)."""
    if sheets.paths("Stones")[0].read_bytes().startswith(b"version https://git-lfs"):
        pytest.skip("the sheet is a Git LFS pointer in this checkout, not the picture")
    war = editor_script("generate_war_effects")
    told = [float(v) for v in re.findall(r"\d+\.\d+", war.STONE)[:6]]
    middle = tuple((told[k] + told[k + 3]) / 2 for k in range(3))
    assert told[3] > told[4] > told[5] and told[0] > told[1] > told[2], "a stone of this floor is brown-grey: more red than green, more green than blue"
    # THE COORDINATING SESSION, later that day: "A stone of this floor is told at most about 0.13 linear". The lightest one's lit side is then seen at about
    # 122 and the middle one's at 100; "at most about 105" is held by the middle stone and not by the lightest.
    assert max(told) <= 0.135
    for material in ("MI_FX_Chunk", "MI_FX_Lump"):
        name, numbers = LIT.INSTANCES[material]
        numbers = LIT.SCALARS | numbers
        assert name == "Stones" and numbers["Steep"] == 1.0
        shaded, _, lit = sheets.stones_seen(middle, numbers["Sun"], numbers["Sky"])
        assert 92 <= lit[0] <= 105 and 38 <= shaded[0] <= 50, f"{material}: lit side {lit[0]:.0f}, shaded side {shaded[0]:.0f}"
        # THE LIGHTEST STONE THERE IS, on its lit side: still no paler than the dust that flies with it (about 150).
        assert sheets.stones_seen(tuple(told[3:]), numbers["Sun"], numbers["Sky"])[2][0] <= 125
        # AND WHAT WAS SEEN: the old numbers with iron's colour, which the game showed at about 150.
        old = sheets.stones_seen((0.12, 0.1295, 0.1425), 1.3, 0.7)
        assert old[2][2] >= 150 and old[2][2] > old[2][0], "the model no longer shows what the game showed"
    look = sheets.LOOKS["Stones"]
    assert (look["sun"], look["sky"]) == (LIT.INSTANCES["MI_FX_Chunk"][1]["Sun"], LIT.INSTANCES["MI_FX_Chunk"][1]["Sky"])
    assert look["colour"] == pytest.approx(middle), "the picture for the eye is drawn in another colour than the emitters give"
    # HAYMAKER'S STONES AND THE WALL'S are stones of the floor and not chips of iron.
    with mock.patch.dict(sys.modules):
        close = editor_script("generate_war_close")
    stones = [close.SYSTEMS[system][emitter]["colour"] for system, emitter in (("NS_War_Haymaker", "Grit"), ("NS_War_Haymaker", "Stones"), ("NS_War_Haymaker", "Rocks"),
                                                                              ("NS_War_Crash", "Stones"), ("NS_War_Crash", "Later"))]
    assert stones == [war.STONE] * 5


def test_a_stone_that_is_made_anew_many_times_a_second_is_always_the_same_stone():
    """A chip takes one of sixteen stones at its birth. The Wand's splinter and the Skeletal Mage's are born 40 times a second and the Mortar's lump of
    pitch 48 times: with a chip's material they would flicker. Each wears an instance that holds one stone and is never mirrored."""
    death = editor_script("generate_death_effects")
    with mock.patch.dict(sys.modules, {"generate_skill_effects": editor_script("generate_skill_effects")}):
        enemies = editor_script("generate_enemy_effects")
    reborn = {f"{system} {name}": spec["material"] for system, emitters in {**death.SYSTEMS, **enemies.SYSTEMS}.items() for name, spec in emitters.items()
              if spec.get("material") in LIT.INSTANCES and LIT.INSTANCES[spec["material"]][0] == "Stones" and spec.get("rate", 0) >= 30 and spec["life"][1] <= 0.2}
    assert reborn == {"NS_Death_Splinter Bone": death.FLYING_BONE, "NS_Death_Sung_Bone Bone": death.FLYING_BONE, "NS_Mortar_Flight Pitch": "MI_FX_Lump",
                      "NS_Commander_Signal_Flight Ball": "MI_FX_Lump", "NS_Commander_Shell_Falls Ball": "MI_FX_Lump", "NS_Commander_Pistol_Flight Ball": "MI_FX_Lump"}, reborn
    for material in set(reborn.values()):
        assert (LIT.INSTANCES[material][1]["Variants"], LIT.INSTANCES[material][1]["Mirrors"]) == (1.0, 0.0), material
    # THE STONES THE LUMP BREAKS INTO are two emitters' pictures of the same stones: the second takes the first one's place when it lands.
    strike = enemies.SYSTEMS["NS_Mortar_Strike"]
    assert strike["Lumps"]["material"] == strike["Hops"]["material"] == "MI_FX_Lump"


def test_every_sheet_is_brought_in_whole_and_never_streamed():
    """A streamed picture begins as 64 x 64 points: a sheet of 64 cells would be mush on the first blow (a reader, 2026-12-30)."""
    asked = []
    with mock.patch.object(LIT.fx, "set_and_check", lambda thing, name, value: asked.append((name, value))), mock.patch.object(LIT.fx, "save"):
        found = LIT.import_sheets()
    assert set(found) == {f"T_FX_Seq_{name}_{which}" for name in table.SHEETS for which in ("Sides", "Body")}
    assert asked.count(("never_stream", True)) == len(found) and asked.count(("srgb", False)) >= len(found)


@pytest.mark.parametrize("complaints", [[], ["(Node Power) Coercion failed: float3 -> float"]])
def test_a_material_that_does_not_compile_stops_the_script_and_is_not_saved(complaints):
    """`recompile_material` answers with what the compiler complained of. Until 2026-12-30 nobody read it: a graph that does not compile was saved, and every
    dust cloud of the game would have been drawn in the grey default material."""
    saved = []
    with mock.patch.object(LIT.fx, "set_and_check"), mock.patch.object(LIT.fx, "save", saved.append), \
            mock.patch.object(LIT.LIBRARY, "recompile_material", return_value=complaints):
        if complaints:
            with pytest.raises(SystemExit):
                LIT.lit_material(mock.MagicMock())
            assert not saved
        else:
            LIT.lit_material(mock.MagicMock())
            assert len(saved) == 1
