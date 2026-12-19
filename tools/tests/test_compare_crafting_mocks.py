"""`tools/compare_crafting_mocks.py` measures what it says it measures.

Drawn images, not the mocks: the mocks live outside the repository. Each image is a dark screen with a panel frame
in the mocks' edge colour; moving the frame by a known number of pixels must read as exactly that difference, an
identical pair must read as no difference, and a missing capture must fail the run rather than pass it quietly.
"""
from __future__ import annotations

import pathlib
import sys

import pytest
from PIL import Image, ImageDraw

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "tools"))

import compare_crafting_mocks as compare  # noqa: E402
import crafting_screen_spec as spec  # noqa: E402


def screen(shift: int = 0, ground: tuple[int, int] | None = (114, 493)) -> Image.Image:
    """A 1920 by 1080 dark screen with the mocks' panel frame, moved right and down by `shift` pixels, and a chosen
    piece's lifted ground from `ground`'s left to its right edge, 22 pixels high, in the pieces column."""
    image = Image.new("RGB", (1920, 1080), compare.rgb(spec.COLOURS["backdrop"]))
    draw = ImageDraw.Draw(image)
    left, top = spec.PANEL_LEFT + shift, spec.PANEL_TOP + shift
    draw.rectangle((left, top, left + spec.PANEL_WIDTH - 1, top + spec.PANEL_HEIGHT - 1),
                   fill=compare.rgb(spec.COLOURS["panel"]), outline=compare.rgb(spec.COLOURS["edge"]), width=2)
    if ground is not None:
        draw.rectangle((ground[0], 260, ground[1], 281), fill=compare.rgb(spec.COLOURS["lift"]))
    return image


def card_frame_with_text_before_it(frame_x: int, text_x: int | None) -> Image.Image:
    """A dark screen with the item card's 1-pixel frame at `frame_x`, 300 pixels high round the card probe's row, and,
    at `text_x`, a mark of the edge colour 9 pixels high on that row: what a grey letter is to the probe."""
    image = screen()
    draw = ImageDraw.Draw(image)
    edge = compare.rgb(spec.COLOURS["edge"])
    draw.line((frame_x, 250, frame_x, 550), fill=edge)
    if text_x is not None:
        draw.rectangle((text_x, 396, text_x + 1, 404), fill=edge)
    return image


def card_frame_at(image: Image.Image):
    found = compare.measure(image)
    return found["card frame, left (x)"]


def test_a_grey_mark_before_the_frame_is_not_read_as_the_frame() -> None:
    """The slice 2a false reading: a letter of nearly the edge colour, before the frame on the probe's row, read as the
    frame. The frame at 522 with a mark at 450 must read 522."""
    assert card_frame_at(card_frame_with_text_before_it(522, None)) == 522
    assert card_frame_at(card_frame_with_text_before_it(522, 450)) == 522


def test_a_dotted_line_is_not_an_edge() -> None:
    """CONTROL: the run is what is checked. A frame drawn with every third pixel missing is not found."""
    image = screen()
    pixels = image.load()
    edge = compare.rgb(spec.COLOURS["edge"])
    for y in range(250, 551):
        if y % 3:
            pixels[522, y] = edge
    assert card_frame_at(image) is None


def write_set(folder: pathlib.Path, image: Image.Image, names) -> None:
    folder.mkdir(parents=True, exist_ok=True)
    for name in names:
        image.save(folder / name)


def table(out: pathlib.Path) -> str:
    return (out / "differences.md").read_text(encoding="utf-8")


def test_an_identical_pair_reads_as_no_difference(tmp_path) -> None:
    write_set(tmp_path / "mocks", screen(), compare.MOCKS)
    write_set(tmp_path / "caps", screen(), [compare.CAPTURE.format(n) for n in range(1, 6)])
    assert compare.main(["--captures", str(tmp_path / "caps"), "--mocks", str(tmp_path / "mocks"),
                         "--out", str(tmp_path / "out")]) == 0
    text = table(tmp_path / "out")
    assert "5 of 5 tabs compared" in text
    assert "| panel frame, left (x) | 80 | 80 | +0 px |" in text
    assert "| panel frame, top (y) | 60 | 60 | +0 px |" in text
    assert (tmp_path / "out" / "1_forge_side_by_side.png").is_file()
    assert (tmp_path / "out" / "5_learned_overlay.png").is_file()


def test_a_frame_moved_by_seven_pixels_reads_as_seven(tmp_path) -> None:
    write_set(tmp_path / "mocks", screen(), compare.MOCKS)
    write_set(tmp_path / "caps", screen(shift=7), [compare.CAPTURE.format(n) for n in range(1, 6)])
    compare.main(["--captures", str(tmp_path / "caps"), "--mocks", str(tmp_path / "mocks"),
                  "--out", str(tmp_path / "out")])
    text = table(tmp_path / "out")
    assert "| panel frame, left (x) | 80 | 87 | +7 px |" in text
    assert "| panel frame, top (y) | 60 | 67 | +7 px |" in text
    assert "| panel frame, right (x) | 1839 | 1846 | +7 px |" in text


def test_a_missing_capture_fails_the_run(tmp_path) -> None:
    write_set(tmp_path / "mocks", screen(), compare.MOCKS)
    write_set(tmp_path / "caps", screen(), [compare.CAPTURE.format(n) for n in range(1, 5)])
    assert compare.main(["--captures", str(tmp_path / "caps"), "--mocks", str(tmp_path / "mocks"),
                         "--out", str(tmp_path / "out")]) == 1
    assert "4 of 5 tabs compared" in table(tmp_path / "out")


def test_the_chosen_ground_is_measured_edge_to_edge(tmp_path) -> None:
    write_set(tmp_path / "mocks", screen(), compare.MOCKS)
    write_set(tmp_path / "caps", screen(ground=(119, 488)), [compare.CAPTURE.format(n) for n in range(1, 6)])
    assert compare.main(["--captures", str(tmp_path / "caps"), "--mocks", str(tmp_path / "mocks"),
                         "--out", str(tmp_path / "out")]) == 0
    text = table(tmp_path / "out")
    assert "| chosen piece ground, left (x) | 114 | 119 | +5 px |" in text
    assert "| chosen piece ground, right (x) | 493 | 488 | -5 px |" in text
    assert "| chosen piece ground, width | 380 | 370 | -10 px |" in text
    assert "narrower than the mock's on: no tab" in text


def test_a_chosen_ground_centred_and_narrow_fails_the_run(tmp_path) -> None:
    """The slice 2a window's bug, at its measured edges: every piece a short box in the middle of the column."""
    write_set(tmp_path / "mocks", screen(), compare.MOCKS)
    write_set(tmp_path / "caps", screen(ground=(211, 397)), [compare.CAPTURE.format(n) for n in range(1, 6)])
    assert compare.main(["--captures", str(tmp_path / "caps"), "--mocks", str(tmp_path / "mocks"),
                         "--out", str(tmp_path / "out")]) == 1
    text = table(tmp_path / "out")
    assert "| chosen piece ground, width | 380 | 187 | FAILS: narrower than 90% of the mock's |" in text
    assert "narrower than the mock's on: Forge, Enchanter, Jeweler, Dismantle, Learned" in text


def test_a_text_s_scattered_lifted_pixels_are_not_read_as_a_ground() -> None:
    """Run 4's merchant capture: no piece chosen, and the grey note's anti-aliased letters, 88 pixels near the lifted
    colour between x 128 and 431 on one row, were read as a chosen ground 304 pixels wide."""
    image = screen(ground=None)
    draw = ImageDraw.Draw(image)
    for x in range(128, 432, 3):
        draw.point((x, 254), fill=compare.rgb(spec.COLOURS["lift"]))
    draw.point((309, 210), fill=compare.rgb(spec.COLOURS["lift"]))  # and the lone pixel the same capture had
    assert compare.chosen_ground(image) is None


def test_a_ground_with_words_on_it_is_still_read_edge_to_edge() -> None:
    """The control for the check above: a solid ground whose middle rows carry words is found from its solid rows."""
    image = screen(ground=(114, 493))
    draw = ImageDraw.Draw(image)
    for y in range(266, 276):
        for x in range(130, 300, 4):
            draw.point((x, y), fill=compare.rgb(spec.COLOURS["ink"]))
    assert compare.chosen_ground(image) == (114, 493)


def test_a_capture_with_no_chosen_ground_is_said_and_not_failed(tmp_path) -> None:
    write_set(tmp_path / "mocks", screen(), compare.MOCKS)
    write_set(tmp_path / "caps", screen(ground=None), [compare.CAPTURE.format(n) for n in range(1, 6)])
    assert compare.main(["--captures", str(tmp_path / "caps"), "--mocks", str(tmp_path / "mocks"),
                         "--out", str(tmp_path / "out")]) == 0
    assert "| chosen piece ground, width | - | - | not found in the capture; not checked |" in table(tmp_path / "out")


def test_the_merchant_screen_compares_its_three_tabs_against_its_mocks(tmp_path) -> None:
    """Crafting slice 5: `--screen merchant` reads the three merchant mocks and `tab_1.png` to `tab_3.png`, names each
    tab's images after it, and passes with all three compared; a missing third capture fails it."""
    write_set(tmp_path / "mocks", screen(), compare.MERCHANT_MOCKS)
    write_set(tmp_path / "caps", screen(shift=2), [compare.CAPTURE.format(n) for n in range(1, 4)])
    assert compare.main(["--screen", "merchant", "--captures", str(tmp_path / "caps"), "--mocks",
                         str(tmp_path / "mocks"), "--out", str(tmp_path / "out")]) == 0
    text = table(tmp_path / "out")
    assert "# Merchant screen captures against the mocks: 3 of 3 tabs compared" in text
    assert "## 3. Buy back" in text and "| panel frame, left (x) | 80 | 82 | +2 px |" in text
    assert (tmp_path / "out" / "3_buy_back_side_by_side.png").is_file()
    (tmp_path / "caps" / compare.CAPTURE.format(3)).unlink()
    assert compare.main(["--screen", "merchant", "--captures", str(tmp_path / "caps"), "--mocks",
                         str(tmp_path / "mocks"), "--out", str(tmp_path / "out2")]) == 1


# THE PICKED CARD LINE'S HIGHLIGHT (forge PR 1b): mock 8's card frame's right edge is x 1081 and the picked line's
# outline's right side x 1061, an inset of 20.
MOCK_8 = pathlib.Path("C:/Projects/Cataclysm/.claude/windows/forge_progressive/8_forge_affix.png")


def picked(highlight_right: int | None, frame_right: int = 1081) -> Image.Image:
    """The drawn screen with the card frame's right side at `frame_right` and, inside it, a picked line's 1-pixel ink
    outline 36 pixels high from x 542 to `highlight_right`; none when that is None."""
    image = screen()
    draw = ImageDraw.Draw(image)
    draw.line((frame_right, 166, frame_right, 662), fill=compare.rgb(spec.COLOURS["edge"]))
    if highlight_right is not None:
        draw.rectangle((542, 407, highlight_right, 442), outline=compare.rgb(spec.COLOURS["ink"]))
    return image


def compare_progressive(tmp_path, capture: Image.Image) -> tuple[int, str]:
    """`--screen progressive` with mocks 8 and 9 picked at the mock's inset and mock 7 without a picked line, against
    `capture` as all three captures, `tab_7.png` to `tab_9.png`."""
    mocks, caps = tmp_path / "mocks", tmp_path / "caps"
    write_set(mocks, picked(None), compare.PROGRESSIVE_MOCKS[:1])
    write_set(mocks, picked(1061), compare.PROGRESSIVE_MOCKS[1:])
    write_set(caps, capture, [compare.CAPTURE.format(n) for n in range(7, 10)])
    result = compare.main(["--screen", "progressive", "--captures", str(caps), "--mocks", str(mocks),
                           "--out", str(tmp_path / "out")])
    return result, table(tmp_path / "out")


def test_a_picked_line_at_the_mocks_inset_passes(tmp_path) -> None:
    result, text = compare_progressive(tmp_path, picked(1062, frame_right=1083))
    assert "3 of 3 tabs compared" in text
    assert "| picked card line highlight, inset from the card frame | 20 | 21 | +1 px |" in text
    assert "| picked card line highlight, inset from the card frame | - | - | no picked line in the mock; not checked |" in text
    assert "Picked card line highlight off the mock's inset on: no tab" in text
    assert result == 0


def test_a_picked_line_reaching_the_card_frame_fails_the_run(tmp_path) -> None:
    result, text = compare_progressive(tmp_path, picked(1080))
    assert "| picked card line highlight, inset from the card frame | 20 | 1 | FAILS: more than 2 px from the mock's |" in text
    assert "Picked card line highlight off the mock's inset on: Forge affix, Jeweler socket" in text
    assert result == 1


def test_a_capture_with_no_picked_line_fails_where_the_mock_has_one(tmp_path) -> None:
    result, text = compare_progressive(tmp_path, picked(None))
    assert "| picked card line highlight, inset from the card frame | 20 | - | FAILS: not found in the capture |" in text
    assert result == 1


def test_the_check_reads_mock_8_itself() -> None:
    """The control: the real mock, which lives outside the repository, so this is skipped where it is absent."""
    if not MOCK_8.is_file():
        pytest.skip(f"mock 8 not found at {MOCK_8}")
    found = compare.measure(Image.open(MOCK_8).convert("RGB"))
    assert (found[compare.HIGHLIGHT_RIGHT], found[compare.HIGHLIGHT_FRAME_RIGHT]) == (1061, 1081)


# THE CARD FRAME'S RIGHT EDGE (ruled 2026-12-18): every framed mock draws it at x 1081; run 2's captures had it at 1057,
# 24 px short, while the card's slot carried the scroll bar's inset.
MOCK_DIRS = (pathlib.Path("C:/Projects/Cataclysm/.claude/windows/crafting_plan/craft_mocks"),
             pathlib.Path("C:/Projects/Cataclysm/.claude/windows/forge_progressive"))
FRAME_ROW = "| card frame, right (x), against the mock's |"


def frame_rows(text: str) -> list[str]:
    return [line for line in text.splitlines() if line.startswith(FRAME_ROW)]


def compare_forge(tmp_path, mock: Image.Image, capture: Image.Image, learned_mock: Image.Image | None = None):
    """The forge's five tabs, `mock` as mocks 1 to 4 and `learned_mock` (or `mock`) as mock 5, against `capture`."""
    mocks, caps = tmp_path / "mocks", tmp_path / "caps"
    write_set(mocks, mock, compare.MOCKS[:4])
    write_set(mocks, mock if learned_mock is None else learned_mock, compare.MOCKS[4:])
    write_set(caps, capture, [compare.CAPTURE.format(n) for n in range(1, 6)])
    result = compare.main(["--captures", str(caps), "--mocks", str(mocks), "--out", str(tmp_path / "out")])
    return result, table(tmp_path / "out")


def test_a_card_frame_at_the_mocks_edge_passes(tmp_path) -> None:
    result, text = compare_forge(tmp_path, picked(None), picked(None, frame_right=1083), learned_mock=screen())
    assert frame_rows(text)[:4] == ["| card frame, right (x), against the mock's | 1081 | 1083 | +2 px |"] * 4
    assert "Card frame's right edge off the mock's on: no tab" in text
    assert result == 0


def test_a_card_frame_24_px_short_fails_the_run(tmp_path) -> None:
    """Run 2's fault, at its measured edges: the scroll bar's inset on the card's slot."""
    result, text = compare_forge(tmp_path, picked(None), picked(None, frame_right=1057), learned_mock=screen())
    assert frame_rows(text)[:4] == [
        "| card frame, right (x), against the mock's | 1081 | 1057 | FAILS: -24 px, more than 2 px from the mock's |"] * 4
    assert "Card frame's right edge off the mock's on: Forge, Enchanter, Jeweler, Dismantle" in text
    assert result == 1


def test_a_card_frame_3_px_off_fails_the_run(tmp_path) -> None:
    """The tolerance's edge: 2 passes (above), 3 fails."""
    result, text = compare_forge(tmp_path, picked(None), picked(None, frame_right=1078), learned_mock=screen())
    assert "| 1081 | 1078 | FAILS: -3 px, more than 2 px from the mock's |" in text
    assert result == 1


def test_a_capture_with_no_card_frame_fails_where_the_mock_has_one(tmp_path) -> None:
    result, text = compare_forge(tmp_path, picked(None), screen(), learned_mock=screen())
    assert frame_rows(text)[0] == "| card frame, right (x), against the mock's | 1081 | - | FAILS: not found in the capture |"
    assert result == 1


def test_the_learned_mock_without_a_frame_is_said_and_not_failed(tmp_path) -> None:
    """Mock 5's card is a list with no frame: its row says why it is not checked, in words of its own."""
    result, text = compare_forge(tmp_path, picked(None), picked(None), learned_mock=screen())
    rows = frame_rows(text)
    assert rows[4] == ("| card frame, right (x), against the mock's | - | - | the mock draws no card frame here, as on the "
                       "Learned tab, where the card is a list; not checked |")
    assert all("no picked line in the mock" not in row for row in rows)
    assert all("not checked" not in row for row in rows[:4])
    assert result == 0


def test_the_progressive_views_gate_the_card_frame(tmp_path) -> None:
    result, text = compare_progressive(tmp_path, picked(1037, frame_right=1057))
    assert frame_rows(text) == [
        "| card frame, right (x), against the mock's | 1081 | 1057 | FAILS: -24 px, more than 2 px from the mock's |"] * 3
    assert "Card frame's right edge off the mock's on: Forge item, Forge affix, Jeweler socket" in text
    assert result == 1


def test_the_merchant_s_card_frame_is_printed_and_not_gated(tmp_path) -> None:
    """Its card keeps the inset on its slot, as ruled: measured, said, and not failed."""
    write_set(tmp_path / "mocks", picked(None), compare.MERCHANT_MOCKS)
    write_set(tmp_path / "caps", picked(None, frame_right=1057), [compare.CAPTURE.format(n) for n in range(1, 4)])
    assert compare.main(["--screen", "merchant", "--captures", str(tmp_path / "caps"), "--mocks",
                         str(tmp_path / "mocks"), "--out", str(tmp_path / "out")]) == 0
    text = table(tmp_path / "out")
    assert "| card frame, right (x) | 1081 | 1057 | -24 px |" in text
    assert all("not checked on the merchant's screen" in row for row in frame_rows(text))
    assert len(frame_rows(text)) == 3


def test_a_picked_line_s_outline_is_not_read_as_the_frame() -> None:
    """CONTROL: the highlight's 36 px outline is shorter than CARD_FRAME_RUN, and ink, so the frame beyond it is read."""
    assert compare.card_frame_right(picked(1061)) == 1081
    assert compare.card_frame_right(picked(1061, frame_right=1057)) == 1057


def test_the_check_reads_the_real_mocks_frames() -> None:
    """The control on the real mocks, which live outside the repository: every forge and progressive mock with a card
    draws its frame at 1081, and the Learned mock, whose card is a list, draws none."""
    paths = [MOCK_DIRS[0] / name for name in compare.MOCKS] + [MOCK_DIRS[1] / name for name in compare.PROGRESSIVE_MOCKS]
    if not all(path.is_file() for path in paths):
        pytest.skip(f"the mocks were not all found under {MOCK_DIRS[0]} and {MOCK_DIRS[1]}")
    found = {path.name: compare.card_frame_right(Image.open(path).convert("RGB")) for path in paths}
    assert found == {name: (None if name == "5_learned.png" else 1081) for name in found}
