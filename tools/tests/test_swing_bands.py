"""The band of a weapon's swing: what is measured from the clip, what is drawn onto the strip, and what the game reads of both.

A swing is ONE band along the blade's path that is there at once and gone within a third of a second (`docs/Skill_Looks.md`). How it looks is
judged in pictures; HERE are the rules that can be counted: the written files agree with each other and with the clips' key poses, the front is
where the blade is, the band is gone when the game takes it away, its size is its weapon's, and the Sword's basic attack no longer plays the arc
it had before.
"""
from __future__ import annotations

import json
import math
import pathlib
import re
import sys

import ast
import importlib.util
from unittest import mock

import numpy as np
import pytest
from PIL import Image

REPO = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "tools"))

import swing_bands  # noqa: E402
import swing_sheet  # noqa: E402

SOURCE = REPO / "game" / "Source" / "Cataclysm"
WRITTEN = json.loads(swing_bands.WRITTEN.read_text(encoding="utf-8"))
#: BINDING BY WEAPON, the owner's sizes: how far out the band's outer edge runs, in cm.
OUT_CM = {"Sword": (140.0, 165.0)}


def band_source() -> str:
    return (SOURCE / "AbilitySystem" / "CataclysmSwingBand.cpp").read_text(encoding="utf-8")


def packed_sheet(name: str) -> Image.Image:
    """The strip as the game has it. GITHUB FETCHES NO PICTURES: there the file is three lines of text that name one."""
    file = swing_sheet.FOLDER / f"T_FX_Swing_{name}.png"
    if file.read_bytes().startswith(b"version https://git-lfs"):
        pytest.skip(f"{file.name} is a Git LFS pointer in this checkout, not the picture")
    return Image.open(file)


def test_the_games_numbers_are_the_written_ones():
    """`CataclysmSwingBandNumbers.inl` is written with the JSON by one command; a hand's edit of either is seen here."""
    assert swing_bands.NUMBERS.read_text(encoding="utf-8") == swing_bands.numbers_text(WRITTEN)
    assert set(WRITTEN) == set(swing_bands.BANDS)


def test_the_written_bands_are_what_the_key_poses_give():
    """The clips are made from key poses, and so are the bands: a clip that is changed changes its band, or this fails."""
    if not swing_bands.STANDING.is_file():
        pytest.skip(f"{swing_bands.STANDING} is not there: tools/generate_own_movements.py writes it in the editor, and git does not hold it")
    assert swing_bands.every() == WRITTEN


@pytest.mark.parametrize("name", sorted(WRITTEN))
def test_a_band_is_the_blades_fast_part_and_the_blow_lands_in_it(name):
    band = WRITTEN[name]
    assert 0.0 < band["begins"] < band["strike"] < band["ends"] < band["seconds"]
    # WITHIN THE TIME THE GAME SHOWS IT: the front runs for less than the band lasts, at the speed the clip was made at.
    assert 0.05 < band["ends"] - band["begins"] < swing_sheet.LASTS
    # THE FRONT NEVER GOES BACK, and it arrives.
    assert band["share"][0] == 0.0 and band["share"][-1] == 1.0
    assert all(later >= earlier for earlier, later in zip(band["share"], band["share"][1:], strict=False))


@pytest.mark.parametrize("name", sorted(WRITTEN))
def test_a_bands_size_is_its_weapons(name):
    band = WRITTEN[name]
    least, most = OUT_CM[name.split("_")[0]]
    assert least <= band["tip_cm"] <= most
    rows = np.asarray(band["rows"])
    edge = rows[:, band["across"].index(1.0)]
    assert np.allclose(np.hypot(edge[:, 0], edge[:, 1]), band["tip_cm"], atol=0.02)
    # NEARLY LEVEL, between the hip and the head: a band that stands steep is seen edge-on by the game's camera from one side.
    assert 90.0 <= rows[..., 2].min() and rows[..., 2].max() <= 150.0
    assert rows[..., 2].max() - rows[..., 2].min() < 0.5 * band["band_cm"]
    assert np.ptp(rows[..., 2], axis=1).max() == 0.0


@pytest.mark.parametrize("name", sorted(WRITTEN))
def test_the_strips_front_is_where_the_blade_points(name):
    """TURNED WITH THE BLOW. Seen from above, the strip's row at each share of the turn and the clip's blade at that moment point the same way."""
    band = WRITTEN[name]
    rows, blades = np.asarray(band["rows"]), np.asarray(band["blades"])
    edge = rows[:, band["across"].index(1.0)]
    for index, share in enumerate(band["along"]):
        if share > 1.0:
            break
        tip = blades[index, 1]
        apart = math.degrees(math.atan2(edge[index, 0], edge[index, 1]) - math.atan2(tip[0], tip[1]))
        assert abs((apart + 180.0) % 360.0 - 180.0) < 4.0, (name, share)
    # AND IT GOES THE WAY ITS CLIP'S ROW SAYS: from the right for the one, from the left for the other.
    movements = (SOURCE / "AbilitySystem" / "CataclysmSkillMovementsWar.cpp").read_text(encoding="utf-8")
    goes = re.search(rf'OURS\("{name}"\), EGoes::(\w+)', movements).group(1)
    assert goes == ("FromTheRight" if band["turns_deg"] > 0 else "FromTheLeft")


@pytest.mark.parametrize("name", sorted(swing_sheet.SHEETS))
def test_a_sheet_is_packed_from_its_drawing_and_empty_at_its_end(name):
    packed = packed_sheet(name)
    assert packed.size == (swing_sheet.CELL[0] * swing_sheet.COLUMNS, swing_sheet.CELL[1] * swing_sheet.ROWS)
    cover, _, light = swing_sheet.read(packed, swing_sheet.MOMENTS - 1)
    # GONE when the game takes it away: nothing may pop out of sight.
    assert cover.max() < 0.02 and light.max() < 0.02
    # THERE AT ONCE: 0.05 s after the blade became fast the band covers, and its hard edge is lit (it counts `EDGE_WEIGHT` times a sliver).
    band = WRITTEN[swing_sheet.SHEETS[name][1]]
    cover, _, light = swing_sheet.read(packed, swing_sheet.cell_shown(band, 0.05))
    assert cover.max() > 0.5 and light.max() > 0.5 * swing_sheet.EDGE_WEIGHT
    # ITS SLIVERS ARE MATTER AND NO HAZE (the film of 2026-12-31: grey threads, not a pale veil), AND NEVER A CLOSED SHEET: of what is
    # covered at all, between a fifth and two thirds is covered more than half, at every moment the blade runs.
    for index in range(1, 7):
        cover = swing_sheet.read(packed, index)[0]
        assert cover.max() > 0.9
        assert 0.2 <= (cover > 0.5).sum() / (cover > 0.05).sum() <= 0.66, index


@pytest.mark.parametrize("name", sorted(swing_sheet.SHEETS))
def test_every_moment_is_drawn_round_its_front_and_the_front_is_no_edge(name):
    """THE BLADE'S LINE STANDS AT `FRONT_AT` IN EVERY MOMENT (the game lays the picture so that this place is where the weapon's tip is seen),
    and the slivers' heads end up to 20 degrees behind it, irregularly: no row of equal teeth."""
    packed = packed_sheet(name)
    _, band_name, which = swing_sheet.SHEETS[name]
    band = WRITTEN[band_name]
    turn = abs(band["turns_deg"])
    u = (np.arange(swing_sheet.CELL[0]) + 0.5) / swing_sheet.CELL[0] * swing_sheet.REACH
    edges, behind = swing_sheet.lanes(which)
    for index in range(1, 7):
        cover, _, light = swing_sheet.read(packed, index)
        there = (cover > 0.1) | (light > 0.5)

        def degrees_behind(v: float, there=there) -> float:
            line = there[int(v / swing_sheet.REACH * swing_sheet.CELL[1])]
            return float((swing_sheet.FRONT_AT - u[line].max()) * turn) if line.any() else 999.0

        # THE TIP IS ON THE BLADE'S LINE, to 2 degrees of this blade's turn, in whichever moment.
        assert abs(degrees_behind(0.985)) < 2.0, (index, degrees_behind(0.985))
        # NOTHING STANDS BEFORE THE BLADE: beyond the line the picture is empty but for the light's own spread.
        beyond = u > swing_sheet.FRONT_AT + 4.0 / turn
        assert cover[:, beyond].max() < 0.05, index
        # EACH LANE'S HEAD IS WHERE IT WAS DRAWN TO BE, most of them to 5 degrees (a sliver may end before its lane's head).
        off = [degrees_behind(float(edges[lane] + edges[lane + 1]) / 2.0) - behind[lane] for lane in range(1, len(behind))]
        assert sum(abs(one) <= 5.0 for one in off) >= len(off) - 3, (index, off)
    # THE HEADS: up to 20 degrees behind the line and at least 12 apart; the tip's own on it; and three or four lanes of the outer half
    # stand 5 degrees or more before both their neighbours.
    assert behind[-1] == 0.0 and 12.0 <= behind.max() - behind.min() <= swing_sheet.HEADS_APART_DEG
    middles = (edges[:-1] + edges[1:]) / 2.0
    leading = [lane for lane in range(1, len(behind) - 1)
               if middles[lane] > 0.5 and behind[lane] <= min(behind[lane - 1], behind[lane + 1]) - 5.0]
    assert 3 <= len(leading) <= 4, (leading, behind)
    assert all(later - earlier > 1 for earlier, later in zip(leading, leading[1:], strict=False))
    # AND NO TWO LANES ARE EQUALLY WIDE OR EQUALLY FAR BACK.
    assert len({round(float(one), 3) for one in np.diff(edges)}) >= len(behind) - 4 and len({round(float(one)) for one in behind}) >= 6
    # BEFORE THE FRONT HAS GONE 25 DEGREES ONLY THE OUTER LINE IS THERE.
    first = swing_sheet.read(packed, 0)
    assert swing_sheet.share_at(band, swing_sheet.STEP) * turn < swing_sheet.LINE_ONLY_DEG and first[0].max() < 0.02 and first[2].max() > 2.0
    # ONE HARD LIGHT AT THE OUTER EDGE while the blade runs and a tenth of a second on, no longer.
    last = band["ends"] - band["begins"]
    assert swing_sheet.read(packed, (last + 0.1) / swing_sheet.STEP - 1.0)[2].max() < 0.15


def white_share(name: str, packed, index: int) -> float:
    """How much of what is seen of the band in one moment is white, over the film's floor: above 220 of 255."""
    cover, value, light = swing_sheet.read(packed, index)
    floor = swing_sheet.lin(np.array([88.0, 80.0, 72.0], np.float32) / 255.0)
    seen_as = swing_sheet.srgb(np.clip(swing_sheet.colours(swing_sheet.SHEETS[name][0], cover, value, light, floor), 0, 1)).mean(axis=2) * 255.0
    return float((seen_as > 220.0).sum() / max((seen_as > 102.0).sum(), 1))


@pytest.mark.parametrize("name", sorted(swing_sheet.SHEETS))
def test_the_band_is_grey_matter_and_white_only_where_it_is_young(name):
    """WHITE AT THE OUTER EDGE AND THE FRONT, and for the first 0.05 s on the front half of three slivers of the outer third that do not lie
    beside each other; from a tenth of a second on, steel grey."""
    packed = packed_sheet(name)
    young = [white_share(name, packed, index) for index in (1, 2)]              # 0.0375 and 0.056 s
    old = [white_share(name, packed, index) for index in (5, 6, 7)]             # 0.11 to 0.15 s
    assert all(0.12 <= one <= 0.40 for one in young), young
    assert all(one <= 0.08 for one in old), old
    assert len(swing_sheet.BRIGHT) == 3 and swing_sheet.BRIGHT_UNTIL == 0.05 and swing_sheet.BRIGHT_GONE <= 0.10
    places = sorted(at for at, _, _ in swing_sheet.BRIGHT)
    assert places[0] >= 2.0 / 3.0 and all(later - earlier >= 0.09 for earlier, later in zip(places, places[1:], strict=False))
    # THEY ARE THERE, FULLY BRIGHT, in the moment at 0.056 s: 5 to 20 degrees behind the front, at each one's own place across.
    _, band_name, which = swing_sheet.SHEETS[name]
    turn = abs(WRITTEN[band_name]["turns_deg"])
    light = swing_sheet.read(packed, 2)[2]
    u = (np.arange(swing_sheet.CELL[0]) + 0.5) / swing_sheet.CELL[0] * swing_sheet.REACH
    for at, _, _ in swing_sheet.BRIGHT:
        row = int(at / swing_sheet.REACH * swing_sheet.CELL[1])
        head = float(swing_sheet.heads(which, np.array([at]))[0])
        part = (u <= swing_sheet.FRONT_AT - (head + 5.0) / turn) & (u >= swing_sheet.FRONT_AT - (head + 20.0) / turn)
        assert light[row - 1:row + 2, part].max() >= 2.5, (at, light[row - 1:row + 2, part].max())
    # WHAT COVERS IS GREY BETWEEN THE KIND'S TWO GREYS, lighter and darker along the path: threads, never one even tone.
    cover, value, _ = swing_sheet.read(packed, 4)
    tones = value[cover > 0.5]
    assert np.quantile(tones, 0.9) - np.quantile(tones, 0.1) >= 0.25


def test_the_game_shows_the_sheet_by_the_sheets_own_clock_and_its_front_at_the_seen_tip():
    header = (SOURCE / "AbilitySystem" / "CataclysmSwingBand.h").read_text(encoding="utf-8")
    assert f"LastsSeconds = {swing_sheet.LASTS:.2f}f" in header and f"Moments = {swing_sheet.MOMENTS};" in header
    # A BAND IS GONE WITHIN 0.35 S, at any speed of the attack: while the blade is fast its time is the clip's, never slower than the world's.
    assert swing_sheet.LASTS <= 0.35
    generator = (REPO / "tools" / "generate_swing_bands.py").read_text(encoding="utf-8")
    for index, name in ((0, "Moment"), (1, "Strength"), (2, "Front")):
        assert f"{name}Index = {index};" in header
        assert f"{name.upper()}_INDEX" in generator
    assert "MOMENT_INDEX, STRENGTH_INDEX, FRONT_INDEX = 0, 1, 2" in generator
    # THE GAME HAS EACH BAND'S SHARES at as many steps as the measure writes, to turn where the tip is seen into the sheet's moment.
    assert f"Steps = {swing_bands.STEPS};" in header and all(len(band["share"]) == swing_bands.STEPS + 1 for band in WRITTEN.values())
    # THE MATERIAL LAYS THE PICTURE ROUND THE FRONT IT IS TOLD, by the same sum as the drawing tool's preview.
    import swing_layout
    assert "float Along = (Way - Front + {swing_layout.FRONT_AT:.1f}) / {swing_layout.REACH:.1f};" in generator
    assert swing_sheet.on_strip({}, 0.4, 0.4) == swing_layout.FRONT_AT
    # AND THE FRONT IS READ FROM THE WEAPON THE STRIKING HAND HOLDS, each picture.
    player = (SOURCE / "Character" / "CataclysmPlayerCharacter.cpp").read_text(encoding="utf-8")
    assert re.search(r"Band->Begin\(SkillRow, Movement\.Path, GetMesh\(\), Its, bLeft, Model \? Holds : nullptr, Tip\)", player)
    assert "AdvanceSeeing(ClipSeconds, DeltaSeconds, bLiesInTheWorld ? -1.0f : SeenShare());" in band_source()
    # THE CLIP'S OWN INSTANCE IS ASKED for its position: the engine's `Montage_IsPlaying` says no from the clip's own blend-out on, a quarter
    # of a second of real time before its end, which at a raised attack speed is before the blade has passed (2026-12-31).
    assert "Moves->GetInstanceForMontage(Montage)" in band_source() and "Moves->Montage_IsPlaying(" not in band_source()
    assert "Moves->Montage_GetPosition(" not in band_source()
    # A SWING BROKEN OFF BEFORE ANYTHING OF ITS BAND WAS DRAWN ends at once, and throws nothing.
    assert re.search(r"if \(ClipSeconds < 0\.0f && Seconds <= 0\.0f\)\s*\{[^}]*End\(\);\s*return;", band_source())
    # A COPY OF THE PLAYER takes what is in the hands along, and not a swing's band, which is a static mesh on the body too.
    bodies = (SOURCE / "AbilitySystem" / "CataclysmSkillBodies.cpp").read_text(encoding="utf-8")
    assert bodies.count("&& !One->IsA<UCataclysmSwingBandComponent>())") == 2 == bodies.count("TInlineComponentArray<UStaticMeshComponent*> Held(&Of);")


LOOK = re.compile(r'\{TEXT\("(\w+)"\), TEXT\("(\w+)"\), TEXT\("/Game/Effects/Meshes/(\w+)\.\3"\),\s*TEXT\("/Game/Effects/Materials/(\w+)\.\4"\), (\w+), '
                  r'(\d+\.\d)f, (true|false)\}')


def looks() -> list[tuple]:
    found = LOOK.findall(band_source())
    assert found and len(found) == band_source().count('{TEXT("'), "a look in CataclysmSwingBand.cpp is written in a way this test does not read"
    return found


def test_every_look_names_a_band_a_strip_and_a_sheet_that_are_made():
    for skill, band, strip, material, _, _, _ in looks():
        assert band in WRITTEN and strip == f"SM_Swing_{band}"
        kind = skill.split("_")[0]
        assert material == f"MI_Swing_{kind}_{band}" and swing_sheet.SHEETS[f"{kind}_{band}"][:2] == (kind, band)
        # THE CLIP IS ONE THIS SKILL PLAYS.
        movements = (SOURCE / "AbilitySystem" / f"CataclysmSkillMovements{kind}.cpp").read_text(encoding="utf-8")
        assert re.search(rf'\{{TEXT\("{skill}"\), EPart::Start, OURS\("{band}"\)', movements)


def war_effects():
    """LOADED WITH NOTHING BEHIND `unreal`, as `test_skill_effect_generators.py` loads it: only what it states is read."""
    spec = importlib.util.spec_from_file_location("generate_war_effects", REPO / "tools" / "generate_war_effects.py")
    war = importlib.util.module_from_spec(spec)
    with mock.patch.dict(sys.modules, {"unreal": mock.MagicMock()}):
        spec.loader.exec_module(war)
    return war


def turn_of(words: str) -> tuple[float, float]:
    """The degrees on from the turn's beginning that `radians(A + B * ...)` states: where it begins, and how far it reaches."""
    begins, reach = (float(n) for n in re.search(r"radians\((\d+\.\d) \+ (\d+\.\d) \* ", words).groups())
    return begins, reach


def test_the_flecks_and_the_dust_fly_off_the_band_where_the_band_is():
    """MADE IN THE BAND'S OWN TURN: +X where the tip is when the fast part begins, turning toward -Y. At the band's height for each of the two
    cuts, as far out as its edge whatever the skill's reach, the way the cut goes, and nothing before the blade has passed its place."""
    war = war_effects()
    effect = war.SYSTEMS["NS_War_Sword_Dust"]
    flecks, dust = effect["Flecks"], effect["Dust"]
    assert set(effect) == {"Flecks", "Dust"}
    header = (SOURCE / "AbilitySystem" / "CataclysmSwingBand.h").read_text(encoding="utf-8")
    after = float(re.search(r"FlecksAfterSeconds = (\d\.\d+)f;", header).group(1))
    # THE GAME TURNS THE EFFECT TO WHERE THIS BAND'S TURN BEGINS, and changes the sides for the cut whose blade turns the other way.
    assert "FlecksYaw = 90.0f - (Band ? Band->FromDeg : 0.0f);" in band_source()
    for emitter, turn in ((flecks, war.FLECK_TURN), (dust, war.DUST_TURN)):
        # OUT ALONG (cos, -sin) and on along (-sin, -cos): the place a tip has turned to, and the way it goes there.
        assert emitter["at"].startswith(f"float3(cos({turn}), -sin({turn}), 0.0) * (")
        assert emitter["speed"].startswith(f"float3(-sin({turn}), -cos({turn}), 0.0) * (")
        assert emitter["follows"] and not {"light", "falls", "floor"} & set(emitter)
    out = [float(n) for n in re.search(r"\* \((\d+\.\d) \+ rand\((\d+\.\d)\)\)", flecks["at"]).groups()]
    begins, reach = turn_of(war.FLECK_TURN)
    shows = [float(n) for n in re.search(r"Particles\.Age < (\d\.\d+) \+ .* \* (\d\.\d+) \? 0\.0 : 1\.0", flecks["alpha"]).groups()]
    for _, name, _, _, named, high, from_the_left in looks():
        band = WRITTEN[name]
        turns = abs(band["turns_deg"])
        assert named == "WarSwordDust" and "NS_War_Sword_Dust.NS_War_Sword_Dust" in band_source()
        # AS FAR OUT AS THE BAND'S OUTER EDGE, a hand inside it to a hand outside.
        assert band["tip_cm"] - 15.0 <= out[0] and out[0] + out[1] <= band["tip_cm"] + 10.0
        # FROM THE LEFT is the cut whose blade turns to the right.
        assert (from_the_left == "true") == (band["turns_deg"] < 0)
        # TORN OFF OVER THE LAST PART OF THE TURN, and within the turn this blade makes.
        assert begins >= 0.5 * turns and begins + reach <= turns
        # AT THE HEIGHT THE BAND HAS THERE: the strip's outer edge over that part.
        rows = np.asarray(band["rows"])
        edge = rows[:, band["across"].index(1.0)]
        shares = np.asarray(band["along"])
        part = (shares >= begins / turns) & (shares <= (begins + reach) / turns)
        assert edge[part, 2].min() - 6.0 <= float(high) <= edge[part, 2].max() + 6.0, (name, edge[part, 2].min(), edge[part, 2].max())
        # EACH IS SEEN ONLY WHEN THE BLADE HAS PASSED ITS PLACE, in the slower cut too.
        for share in (0.0, 0.5, 1.0):
            assert swing_sheet.share_at(band, after + shows[0] + shows[1] * share) * turns >= begins + reach * share - 3.0, (name, share)
    # 12 GREY FLECKS OF 4 TO 8 CM, unequal: no stroke, no light, no orange. They do not fall and are not turned over.
    assert flecks["burst"] == 12 and flecks["material"] == "MI_FX_Chunk" and flecks["colour"] == war.CHIP
    assert flecks["wide"][1] >= 2 * flecks["wide"][0] and 4.0 <= flecks["tall"][0] and flecks["tall"][1] <= 8.0
    assert flecks["life"][1] <= 0.36

    # THE DUST: ONE SOFT LAYER UNDER THE SLIVERS (the coordinating session, 2026-12-31). Four to six torn pictures of 0.4 to 0.6 m of the
    # dust that exists, over each other along the band's outer half, at most 0.25 opaque, gone 0.35 s after the blade became fast.
    assert dust["material"] == "MI_FX_Dust" and 4 <= dust["burst"] <= 6 and dust["behind"] and dust["colour"] == war.DUST
    assert 40.0 <= dust["wide"][0] <= dust["wide"][1] <= 60.0 and dust["wide"] == dust["tall"]
    assert dust["alpha"].startswith("0.25 * saturate(({age} * 0.32 - ") and after + dust["life"][1] <= 0.35 + 1e-9
    far = [float(n) for n in re.search(r"\* \((\d+\.\d) \+ rand\((\d+\.\d)\)\)", dust["at"]).groups()]
    begins, reach = turn_of(war.DUST_TURN)
    place = re.search(r"frac\(\(.* \+ 0\.5\) / (\d)\.0\) \+ \(frac\(.*\) \* (\d\.\d+) - (\d\.\d+)\)", war.DUST_PLACE).groups()
    assert int(place[0]) == dust["burst"] and float(place[1]) == 2.0 * float(place[2])
    # THE SAME AT EVERY READING: a `rand` in it would put its place, its way and its moment apart, and make what fades flicker.
    assert "rand" not in war.DUST_PLACE and "rand" not in dust["alpha"] and dust["life"][0] == dust["life"][1] == 0.32
    from_seconds = [float(n) for n in re.fullmatch(r"\((\d\.\d+) \+ (\d\.\d+) \* .*\)", war.DUST_FROM, re.S).groups()]
    # PLACED BY HAND, a row along an arc: the rule that leaves no small cloud does not make it one cloud.
    assert ("NS_War_Sword_Dust", "Dust") in war.effects.BY_HAND
    for _, name, *_ in looks():
        band = WRITTEN[name]
        turns = abs(band["turns_deg"])
        # ALONG THE OUTER HALF: the band is `band_cm` wide and ends at its tip.
        middle = far[0] + 0.5 * far[1]
        assert band["tip_cm"] - 0.5 * band["band_cm"] <= middle <= band["tip_cm"] and begins + reach <= turns
        # A THIRD TO A HALF OVER EACH OTHER: the step from one to the next against their size.
        step = math.radians(reach / dust["burst"]) * middle
        assert 0.45 * dust["wide"][1] <= step <= 0.7 * dust["wide"][0] + 12.0, step
        # 0.04 S BEHIND THE FRONT, OR LATER: when it shows, the blade passed its place at least that long before.
        for share in (0.5 / dust["burst"], 0.5, 1.0 - 0.5 / dust["burst"]):
            shown = after + from_seconds[0] + from_seconds[1] * share
            assert swing_sheet.share_at(band, shown - 0.04) * turns >= begins + reach * share - 3.0, (name, share)


def test_the_blade_meets_the_body_as_a_bundle_of_slivers_along_its_way():
    """The hit of the Sword's basic attack (the drawing accepted on 2026-12-31): 6 to 9 thin slivers nearly parallel to the blade's way, 0.3 to
    1.5 m long, up to 12 cm beside each other, gone at 0.12 s; then sparks fly ON ALONG THE BLOW. No star, no ball, no round light."""
    war = war_effects()
    struck = war.SYSTEMS["NS_War_Sword_Struck"]
    slivers = [struck[name] for name in ("Long", "Short", "Fringe")]
    assert 6 <= struck["Long"]["burst"] + struck["Short"]["burst"] <= 9
    for one in slivers:
        assert one["material"] == war.STEEL and one["along"] and one["front"] and one["life"][1] <= 0.12 and one["wide"][1] <= 3.0
        # ALONG THE BLADE'S WAY, leaning by at most 8 degrees: 0.24 * 0.5 + 0.02 to the side of 1 along.
        assert one["speed"].startswith(f"normalize({war.WAY_OF_THE_CUT} + float3((rand(2.0) - 1.0) * 0.03, 0.0, {war.SLIVER_SIDE} * 0.24 + (rand(2.0) - 1.0) * 0.02))")
        assert math.degrees(math.atan(0.24 * 0.5 + 0.02)) <= 8.0
        beside = [float(n) for n in re.match(r"float3\(\(rand\(2\.0\) - 1\.0\) \* (\d+\.\d), 0\.0, .* \* (\d+\.\d)\) \+ ", one["at"]).groups()]
        assert beside[0] <= 12.0 and 0.5 * beside[1] <= 12.0
    lengths = [[float(n) for n in re.search(r"float2\(.*, .* \* \((\d\.\d+) \+ (\d\.\d+) \* ", one["size"]).groups()] for one in slivers]
    assert min(low for low, _ in lengths) == 0.3 and max(low + more for low, more in lengths) <= 1.5 and lengths[0][0] >= 1.0
    # NO ROUND LIGHT anywhere in the hit: neither here nor in what the blow tears out of the body.
    bites = war.SYSTEMS["NS_War_Sword_Bites"]
    assert not any(one["material"] == "MI_FX_Glow" or "light" in one for one in (*struck.values(), *bites.values()))
    assert "Glint" not in bites and "Sparks" not in bites and "Spray" in bites
    # WHAT FLIES ON goes the blade's way and falls, the last of it gone at 0.35 s.
    for name in ("Sparks", "Chips"):
        assert struck[name]["speed"].startswith(f"normalize({war.WAY_OF_THE_CUT} + float3(") and struck[name]["falls"] < 0
    assert struck["Sparks"]["life"][1] <= 0.35 and struck["Chips"]["life"][1] <= 0.35 and war.WAY_OF_THE_CUT == "float3(0.0, -1.0, 0.0)"
    # THE GAME PUTS IT BETWEEN THE BODY AND THE CAMERA, and changes its sides for a cut from the left.
    rows = (SOURCE / "AbilitySystem" / "CataclysmSkillVisualsWar.cpp").read_text(encoding="utf-8")
    assert re.search(r'\{TEXT\("War_Sword_Basic"\), EMoment::Hit, Struck, ESize::Body, BodyCm, StruckAtOnce, /\*KeptByTag=\*/nullptr, /\*bOnTheFloor=\*/false,\s*'
                     r'/\*bBeforeTheBody=\*/true\},', rows)
    assert 'Struck = TEXT("/Game/Effects/Systems/Skills/NS_War_Sword_Struck.NS_War_Sword_Struck")' in rows
    template = (SOURCE / "AbilitySystem" / "CataclysmSkillTemplate.cpp").read_text(encoding="utf-8")
    assert re.search(r"if \(Moment == ECataclysmVisualMoment::Hit && Player && FCataclysmSwingLook::HasFor\(LooksAs\(\)\)\)\s*\{\s*"
                     r"Place\.bMirrored = Player->BladeCameFromTheLeft\(LooksAs\(\)\) != Player->StruckWithTheLeft\(LooksAs\(\)\);", template)


def test_the_swords_basic_attack_plays_no_arc_of_separate_pieces():
    """Until 2026-12-31 its swing was `NS_War_Cut`, a `Way` row played when the blow landed. The band took its place, and no row plays an arc for it."""
    rows = (SOURCE / "AbilitySystem" / "CataclysmSkillVisualsWar.cpp").read_text(encoding="utf-8")
    assert not re.search(r'\{TEXT\("War_Sword_Basic"\), EMoment::Way,', rows) and "NS_War_Cut.NS_War_Cut" not in rows
    assert re.search(r'\{TEXT\("War_Sword_Basic"\), EMoment::Hit, Bites,', rows)
    assert any(skill == "War_Sword_Basic" for skill, *_ in looks())


# ---------------------------------------------------------------- the script that runs in the editor
# THE EDITOR'S OWN PYTHON HAS NEITHER numpy NOR Pillow. The first machine turn of the swing stopped there: `generate_swing_bands.py` took the
# sheet's layout from `swing_sheet.py`, which draws with both (2026-12-31).

def named_by(file: pathlib.Path, read: set) -> dict[str, str]:
    """Every module a script names, at any depth of it and of every script of `tools/` it names, each with the file that names it."""
    found = {}
    for node in ast.walk(ast.parse(file.read_text(encoding="utf-8"))):
        names = [one.name for one in node.names] if isinstance(node, ast.Import) else [node.module] if isinstance(node, ast.ImportFrom) and node.module else []
        for name in names:
            top = name.split(".")[0]
            found.setdefault(top, file.name)
            beside = REPO / "tools" / f"{top}.py"
            if beside.is_file() and beside not in read:
                read.add(beside)
                for other, where in named_by(beside, read).items():
                    found.setdefault(other, where)
    return found


def test_the_editors_script_names_only_what_the_editor_has():
    """Its own imports and those of every script it reads, down to the last: the standard library, `unreal`, and scripts beside it."""
    named = named_by(REPO / "tools" / "generate_swing_bands.py", set())
    foreign = {name: where for name, where in named.items()
               if name not in sys.stdlib_module_names and name != "unreal" and not (REPO / "tools" / f"{name}.py").is_file()}
    assert not foreign, f"the editor's Python does not have: {foreign}"
    assert "swing_layout" in named and "swing_sheet" not in named and "swing_bands" not in named


def test_the_drawing_tool_and_the_editors_script_read_one_layout():
    import swing_layout
    for name in ("CELL", "COLUMNS", "ROWS", "REACH", "MOMENTS", "LASTS", "STEP", "MOST_LIGHT", "EDGE_WEIGHT", "FRONT_AT", "COLOURS", "SHEETS", "FOLDER", "BANDS"):
        assert getattr(swing_sheet, name) is getattr(swing_layout, name), name


class Stands:
    """Stands for anything of the editor's: it keeps what is set on it, and whatever else is asked of it is another one of these."""
    def __init__(self, *_, **properties):
        self.__dict__["props"] = dict(properties)

    def __getattr__(self, name):
        self.__dict__[name] = Stands()
        return self.__dict__[name]

    def __call__(self, *_, **properties):
        return Stands(**properties)

    def set_editor_property(self, name, value):
        self.props[name] = value

    def get_editor_property(self, name):
        return self.props.get(name)


class Corner:
    def __init__(self, x, y, z=0.0):
        self.x, self.y, self.z = x, y, z


class ToldMesh(Stands):
    def __init__(self):
        super().__init__()
        self.__dict__.update(places={}, faces=[])

    def create_vertex(self):
        return len(self.places)

    def set_vertex_position(self, point, place):
        self.places[point] = place

    def create_triangle(self, _, corners):
        self.faces.append(corners)


class BuiltMesh(Stands):
    def add_material(self, look):
        self.__dict__["static_materials"] = [Stands(material_interface=look)]
        return "slot"

    def build_from_static_mesh_descriptions(self, told, *_):
        self.__dict__["told"] = told[0]

    def get_num_triangles(self, _):
        return len(self.told.faces)

    def get_bounding_box(self):
        places, box = list(self.told.places.values()), Stands()
        box.__dict__.update(min=Corner(*(min(getattr(one, axis) for one in places) for axis in "xyz")),
                            max=Corner(*(max(getattr(one, axis) for one in places) for axis in "xyz")))
        return box


def test_the_editors_script_runs_to_its_end_against_a_stand_in_for_the_editor():
    """NOT THE ENGINE: it shows that the script's own Python holds (every name, every number it reads, the strips' faces and where they lie), so
    that a machine turn is not spent on a slip a plain run finds. Whether the engine has each call is `check_unreal_names.py`'s and the turn's."""
    unreal, kept, said = Stands(), {}, []

    def create_asset(name, folder, kind, _):
        kept[f"{folder}/{name}"] = BuiltMesh() if kind is unreal.StaticMesh else Stands()
        return kept[f"{folder}/{name}"]

    def import_asset_tasks(tasks):
        for task in tasks:
            assert pathlib.Path(task.props["filename"]).is_file(), task.props["filename"]
            kept[f"{task.props['destination_path']}/{task.props['destination_name']}"] = Stands()

    tools = Stands()
    tools.__dict__.update(create_asset=create_asset, import_asset_tasks=import_asset_tasks)
    unreal.__dict__.update(Vector=Corner, Vector2D=Corner, log=said.append, log_error=lambda why: said.append(f"ERROR {why}"))
    unreal.EditorAssetLibrary.__dict__.update(does_asset_exist=lambda path: path in kept, load_asset=kept.get, save_loaded_asset=lambda *_, **__: True)
    unreal.AssetToolsHelpers.__dict__["get_asset_tools"] = lambda: tools
    unreal.StaticMesh.__dict__["create_static_mesh_description"] = lambda _: ToldMesh()
    unreal.MaterialEditingLibrary.__dict__.update(
        set_material_instance_texture_parameter_value=lambda made, name, value: made.props.__setitem__(("picture", name), value),
        get_material_instance_texture_parameter_value=lambda made, name: made.props.get(("picture", name)))
    with mock.patch.dict(sys.modules, {"unreal": unreal}):
        for name in ("generate_effect_materials", "generate_ground_looks", "generate_swing_bands"):
            sys.modules.pop(name, None)
        spec = importlib.util.spec_from_file_location("generate_swing_bands", REPO / "tools" / "generate_swing_bands.py")
        script = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(script)
        script.build()
    assert said == [f"Built the swing bands: {len(WRITTEN)} strips, M_FX_Swing and {len(swing_sheet.SHEETS)} instances."], said
    assert sorted(kept) == sorted(
        ["/Game/Effects/Materials/M_FX_Swing"] + [f"/Game/Effects/Meshes/SM_Swing_{band}" for band in WRITTEN]
        + [f"/Game/Effects/{folder}_{name}" for name in swing_sheet.SHEETS for folder in ("Materials/MI_Swing", "Textures/T_FX_Swing")])
    for band, numbers in WRITTEN.items():
        strip = kept[f"/Game/Effects/Meshes/SM_Swing_{band}"]
        assert strip.get_num_triangles(0) == 2 * (len(numbers["along"]) - 1) * (len(numbers["across"]) - 1)

