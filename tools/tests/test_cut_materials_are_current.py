"""Each cut material that is committed holds the words `tools/cut_fire.py` gives it today. The editor is not started.

WHY. On 2026-12-30 the words of the wide cut were written anew and the committed `M_FX_CutWide` still held the version before, which had been
refused: 41 of the 62 lines were not in it. Every other test reads the script, so all of them passed.

A material keeps the text of a `Custom` node as it was given, so each line of the words is in the file's bytes.
"""
import importlib.util
import pathlib

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("cut_fire", ROOT / "tools" / "cut_fire.py")
CUT_FIRE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CUT_FIRE)

#: LINES THE COMMITTED FILE HOLDS IN AN OLDER WORDING: today's line, and the one in the file. The thin cut was accepted from the third film, and
#: its material was not made anew when two parts it never used went out of its words (`docs/DECISIONS.md`, 2026-12-30, "after the third film").
#: With `LEAN` 0 and `STREAKS` 1, which the file states, each older line computes the same. WHEN THE MATERIAL IS MADE ANEW, take its entry out.
OLDER = {"M_FX_CutThin": {
    "// FINE STREAKS: the noise long along the sweep.":
        "// TONGUES: the noise long across the fire and leaning back against the swing, or long along it as fine streaks.",
    "float2 At = float2(Far * ALONG + Own * 7.31, Deep * ACROSS + Own * 3.17 - Now * SPEED);":
        "float2 At = float2(Far * ALONG + Deep * LEAN + Own * 7.31, Deep * ACROSS + Own * 3.17 - Now * SPEED);",
    "// EACH STREAK AS LONG AS THE COARSE NOISE SAYS, and torn by both where it is cooler: whole at the outer edge, gaps toward its inner end.":
        "// EACH TONGUE AS LONG AS THE COARSE NOISE SAYS, and torn by both where it is cooler: whole at the outer edge, gaps toward its inner end.",
    "    * smoothstep(GAP - 0.2, GAP + 0.2, Torn + Hottest);":
        "    * lerp(1.0, smoothstep(GAP - 0.2, GAP + 0.2, Torn + Hottest), STREAKS);",
}}
#: What makes those older lines compute the same.
UNUSED = {"M_FX_CutThin": ("const float LEAN = 0.0;", "const float STREAKS = 1.0;")}


@pytest.mark.parametrize("name", sorted(CUT_FIRE.CUTS))
def test_a_cut_material_holds_the_words_the_script_gives_it_today(name):
    path = ROOT / "game/Content/Effects/Materials" / f"{name}.uasset"
    held = path.read_bytes()
    if held.startswith(b"version https://git-lfs"):
        pytest.skip(f"{path.name} is a Git LFS pointer here: its words cannot be read")
    lines = [line for line in CUT_FIRE.words(name).splitlines() if line.strip()]
    older = OLDER.get(name, {})
    missing = [line for line in lines if line.encode("ascii") not in held]
    unexpected = [line for line in missing if line not in older]
    assert not unexpected, (f"{path.name} lacks {len(unexpected)} of the {len(lines)} lines `tools/cut_fire.py` gives it today: "
                            "run `tools/generate_body_materials.py` in the editor and commit the file")
    assert missing == list(older), f"{path.name} holds today's wording of a line listed in OLDER: take it out of the list"
    for line in (*older.values(), *UNUSED.get(name, ())):
        assert line.encode("ascii") in held, line
