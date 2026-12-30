"""The stone War's boss turns to in Reforged is one dark gray granite that cracks and smoulders as he breaks out.

The coordinating session, 2026-12-30, of the fourth film of the fight: "HIS STONE LOOKS LIKE UNPAINTED PLASTER ... Make it dark granite: rough,
with a visible grain and uneven light and dark patches ... cracks that are fine at first; in the last second before he breaks out the cracks widen
and a dull ember glow shows in them, then the stone is thrown off as chips of the SAME stone. Darker than the floor round him (the floor is about
72 of 255), the lit side at most 120."

`tools/warlord_granite.py` holds the shader words and their numbers, `tools/generate_warlord_granite.py` builds the material from them inside the
editor, and `ACataclysmWarlordCharacter` wears it and tells it how far it is broken. Three languages name one asset and one number; these checks
hold them together. What a picture should show is worked out here from one picture of the old stone, and says so.

ITS FIRST LOOK read as camouflage cloth in the finished build of 2026-12-30: dark green and brown blotches of 20 to 40 cm.
"""
from __future__ import annotations

import pathlib
import re
import subprocess
import sys

import numpy as np
import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import shader_words  # noqa: E402
import war_heavy_moves  # noqa: E402
import warlord_granite as granite  # noqa: E402
from test_war_sign_moves import BEGIN, KITS, function, kind  # noqa: E402

GENERATOR = ROOT / "tools" / "generate_warlord_granite.py"
BOSS_H = ROOT / "game" / "Source" / "Cataclysm" / "Character" / "CataclysmWarlordCharacter.h"
BOSS_CPP = ROOT / "game" / "Source" / "Cataclysm" / "Character" / "CataclysmWarlordCharacter.cpp"
DEFAULT_GAME_INI = ROOT / "game" / "Config" / "DefaultGame.ini"

#: WHAT ONE PICTURE OF THE OLD STONE SAYS OF THE LIGHT HE STANDS IN (`stone_two.jpg`, 2026-12-30): its colour, 8C8C8C, is 0.262 linear, and it was
#: drawn at 161 of 255 in the middle of its lit side, 201 at its brightest and 78 in its own shade.
OLD_STONE, SEEN_MIDDLE, SEEN_BRIGHTEST, SEEN_SHADE = 0.262, 161, 201, 78
#: And the floor round him, and the most his lit side may be.
FLOOR, LIT_AT_MOST = 72, 120


def text(path: pathlib.Path) -> str:
    return path.read_bytes().decode("utf-8").replace("\r\n", "\n")


def grey(colour) -> float:
    return 0.299 * colour[0] + 0.587 * colour[1] + 0.114 * colour[2]


def seen(colour, as_the_old_stone_at: int) -> float:
    """What a colour is drawn at, of 255, in the light that drew the old stone at `as_the_old_stone_at`."""
    light = (as_the_old_stone_at / 255.0) ** 2.2 / OLD_STONE
    return 255.0 * min(grey(colour) * light, 1.0) ** (1 / 2.2)


def shader() -> str:
    asks = granite.ASKS
    gives = ", ".join(granite.GIVES)
    return BEGIN + f"""
cbuffer All {{ {' '.join(f'{kind(many)} In{what};' for what, many in asks.items())} }};
{function('Granite_', granite.words(), asks, granite.GIVES)}
float4 main(float4 At : SV_Position) : SV_Target
{{
    Told_ Parameters = {{ At }};
    {' '.join(f'{kind(many)} {what};' for what, many in granite.GIVES.items())}
    float3 a = Granite_(Parameters, {', '.join('In' + what for what in asks)}, {gives});
    return float4(a + Glow + Tilt * Rough, 1);
}}
"""


def test_the_words_compile(tmp_path):
    compilers = sorted(KITS.glob("*/x64/dxc.exe"))
    if not compilers:
        pytest.skip(f"no dxc.exe under {KITS}")
    file = tmp_path / "granite.hlsl"
    file.write_text(shader(), encoding="utf-8")
    ran = subprocess.run([str(compilers[-1]), "-T", "ps_6_0", "-E", "main", "-WX", "-Fo", str(tmp_path / "out"), str(file)], capture_output=True, text=True, check=False)
    assert ran.returncode == 0, ran.stderr[:3000]
    assert not re.search(r"[^\x00-\x7f]", granite.words()), "the shader compiler takes plain letters only"


def test_every_number_is_written_into_the_words():
    words = re.sub(r"//.*", "", granite.words())
    assert not re.findall(r"\b(?!DD[XY]\b)[A-Z][A-Z_]{2,}\b", words), "a name of a number is left in the words, which the shader compiler does not know"
    for name in granite.ASKS:
        assert re.search(rf"\b{name}\b", words), f"the words never read {name}"
    for name in granite.GIVES:
        assert re.search(rf"^{name} = ", words, re.M), f"the words never say {name}"
    assert f"lerp({granite.SIZES['FINE']:.3f}, {granite.SIZES['WIDE']:.3f}, Open)" in words
    assert "float Tone = 1 + " + " + ".join(f"{much:.2f} * {name}" for name, much in granite.DIFFERS.items()) + " + Edge;" in words


def test_it_is_as_dark_as_the_chips_that_fly_off_him():
    """ "Chips of the SAME stone": the chips wear `M_War_Rock`, and the granite lies between its two colours. It is gray where they are brown."""
    rock = war_heavy_moves.STONE
    for name, colour in (("Broken", granite.ROCK_BROKEN), ("Top", granite.ROCK_TOP)):
        written = f"{name} = float3({', '.join(f'{one:.3f}' for one in colour)})"
        assert written in rock, f"the chips' {name} is not {colour} any more: the granite would be another stone than its chips"
    assert grey(granite.ROCK_BROKEN) < grey(granite.stone()) < grey(granite.ROCK_TOP)
    # AS DARK AS ITS FIRST LOOK WAS IN THE MIDDLE, which was accepted: 0.4 of the one and 0.62 of the other, half of each.
    assert grey(granite.stone()) == pytest.approx(0.5 * (0.4 * grey(granite.ROCK_BROKEN) + 0.62 * grey(granite.ROCK_TOP)), rel=0.03)
    assert f"float3({', '.join(f'{one:.5f}' for one in granite.stone())})" in granite.words()
    # THE CHIPS ARE THROWN AS THE WARHAMMER'S, which wear that rock.
    cpp = text(BOSS_CPP)
    shed = cpp[cpp.index("void ACataclysmWarlordCharacter::ShedStone()"):]
    assert "ACataclysmGroundLook::ThrowUpChips(*this, StruckGroundSkillRow," in shed[:shed.index("\n}\n")]


def seen_at(pixel_cm: float, across: int = 180) -> dict:
    """The words worked out on an even piece of him, one pixel covering so many of his body's centimetres."""
    x, y = np.meshgrid(np.arange(across) * pixel_cm, np.arange(across) * pixel_cm)
    words = granite.words()
    return shader_words.work_out(words[words.index("} Its;") + len("} Its;"):], P=shader_words.V(x, 0.6 * y + 40.0, 0.8 * y + 60.0), N=shader_words.V(0.0 * x, 0.0 * x - 0.8, 0.0 * x + 0.6),
                                 Now=0.0, Breaks=0.0, Its=shader_words.Granite(), DDX=lambda of: shader_words.V(*(np.gradient(one, axis=1) for one in of.parts)),
                                 DDY=lambda of: shader_words.V(*(np.gradient(one, axis=0) for one in of.parts)))


def test_from_the_games_camera_it_is_one_dark_gray_stone_and_not_blotches():
    """From 8 metres a pixel of the owner's screen (2560 wide) covers 0.62 cm of him as he is drawn, which is a quarter of a centimetre of his body."""
    far = seen_at(0.25, 400)["Tone"]
    assert np.abs(far - 1.0).max() <= 0.12, "lighter or darker than an eighth"
    assert far.std() > 0.01, "CONTROL: it is not one flat colour either"
    # SOFT: over 10 cm as he is drawn, 16 pixels, it changes by a few hundredths.
    assert max(np.abs(far[16:] - far[:-16]).max(), np.abs(far[:, 16:] - far[:, :-16]).max()) < 0.07
    # GRAY: no green and no brown.
    red, green, blue = granite.stone()
    assert max(red, green, blue) / min(red, green, blue) < 1.08
    # FROM NEAR THE GRAIN IS SEEN, light and dark crystals of 3 to 10 mm.
    near = seen_at(0.03)["Tone"]
    assert near.max() - near.min() > 0.6
    assert 2.0 <= 10 * 2.49 * granite.SIZES["FLECK"] <= 10 * 2.49 * granite.SIZES["GRAIN"] <= 10.0


def test_only_a_sharp_edge_is_worn_lighter():
    assert granite.tone(0, 0) == 1.0 and granite.tone(0, 0, worn=1.0) == pytest.approx(1.0 + 0.75 * granite.WORN) and 0.0 < granite.WORN <= 0.12
    assert 1.0 / granite.BENDS[0] <= 4.0 and 1.0 / granite.BENDS[1] <= 1.0, "a limb would be lighter all round"
    # A CRACK IS NEARLY BLACK.
    assert grey(granite.colour(1, 1, 1, 1, crack=1.0)) < 0.01


def test_it_is_darker_than_the_floor_and_its_lit_side_stays_under_120():
    """WORKED OUT, NOT SEEN: from the one picture of the old stone in that light."""
    assert seen((OLD_STONE,) * 3, SEEN_MIDDLE) == pytest.approx(SEEN_MIDDLE), "CONTROL: the old stone comes out as it was drawn"
    assert seen(granite.stone(), SEEN_MIDDLE) < FLOOR - 5, "the middle of his lit side is not darker than the floor round him"
    assert seen(granite.colour(1, 1, 1, 1, worn=1.0), SEEN_BRIGHTEST) <= LIT_AT_MOST - 10, "his lightest crystal in the brightest light is too near 120"
    assert seen(granite.stone(), SEEN_SHADE) >= 20, "his side in the shade is lost in black"


def test_the_cracks_are_hair_fine_at_first_and_open_and_smoulder_as_he_breaks_out():
    assert granite.half_crack_cm(0.0) == granite.SIZES["FINE"] <= 0.5, "a hair crack is under a centimetre wide"
    assert granite.half_crack_cm(1.0) == pytest.approx(granite.SIZES["WIDE"]) and granite.SIZES["WIDE"] >= 2.5 * granite.SIZES["FINE"]
    assert [granite.half_crack_cm(at / 10) for at in range(11)] == sorted(granite.half_crack_cm(at / 10) for at in range(11))
    # NOTHING GLOWS WHILE HE CROUCHES, nor in the first tenth of the breaking.
    assert granite.ember(0.0) == (0.0, 0.0, 0.0) and granite.ember(granite.GLOWS_FROM) == (0.0, 0.0, 0.0)
    glows = [granite.ember(at / 10)[0] for at in range(11)]
    assert glows == sorted(glows) and glows[-1] > glows[5] > 0.0
    # A DULL EMBER: red, never near white, and under the floor's own glowing seams (0.65 and more of the same colour).
    red, green, blue = granite.ember(1.0)
    assert 0.3 <= red <= 0.6 and red >= 4 * green and green > blue
    assert granite.EMBER == pytest.approx((1.0, 0.194618, 0.027321)), "the ember is not the project's fire colour"


def test_the_generator_builds_it_lit_opaque_and_marked_for_skeletal_meshes():
    generator = text(GENERATOR)
    assert "python tools/run_editor_python.py --allow-rendering tools/generate_warlord_granite.py" in generator
    assert 'fx.set_and_check(made, "shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)' in generator
    assert 'fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_OPAQUE)' in generator
    # WITHOUT IT A PACKAGED GAME DRAWS HIS BODY WITH THE ENGINE'S DEFAULT MATERIAL (the owner's play of 2026-12-12).
    assert re.search(r'^\s*fx\.set_and_check\(made, "used_with_skeletal_mesh", True\)', generator, re.M)
    assert "fx.create(granite.NAME, granite.FOLDER, unreal.Material" in generator
    assert "code(g, granite.words()," in generator, "the material is not built from the words that are tested here"
    assert "parameter_name=granite.BREAKS" in generator
    # WHERE A POINT LIES ON THE BODY AS IT WAS MADE: his own pictures cannot be used, and the grain must stay on his skin as he moves.
    assert "unreal.MaterialExpressionPreSkinnedPosition" in generator and "unreal.MaterialExpressionPreSkinnedNormal" in generator
    for out in ("MP_BASE_COLOR", "MP_EMISSIVE_COLOR", "MP_ROUGHNESS", "MP_NORMAL"):
        assert f"unreal.MaterialProperty.{out}" in generator


def test_the_game_wears_the_asset_the_generator_builds():
    cpp, header = text(BOSS_CPP), text(BOSS_H)
    assert f'StoneMaterialPath = TEXT("{granite.FOLDER}/{granite.NAME}.{granite.NAME}");' in cpp
    assert "static const TCHAR* StoneMaterialPath;" in header
    constructor = cpp[cpp.index("ACataclysmWarlordCharacter::ACataclysmWarlordCharacter("):]
    constructor = constructor[:constructor.index("\n}\n")]
    # AT THE START OF A LINE, so a comment naming it does not count.
    assert not re.search(r"^\s*TEXT\(\"/Engine/BasicShapes/BasicShapeMaterial", constructor, re.M), (
        "the stone is the engine's BasicShapeMaterial again, which a packaged game draws as its default material")
    assert re.search(r"^\s*static ConstructorHelpers::FObjectFinder<UMaterialInterface> Stone\(StoneMaterialPath\);",
                     constructor, re.M), "the constructor no longer loads the stone from StoneMaterialPath"
    # THE FLAT GREY IS GONE WITH ITS COLOUR: the granite has no colour to be told.
    assert "StoneColourHex" not in cpp + header
    cooked = re.findall(r'^\+DirectoriesToAlwaysCook=\(Path="([^"]+)"\)', text(DEFAULT_GAME_INI), flags=re.M)
    assert any(granite.FOLDER == each or granite.FOLDER.startswith(each + "/") for each in cooked), f"{granite.FOLDER} is not cooked"


def test_the_game_tells_the_stone_how_far_it_is_broken_over_its_last_second():
    cpp, header = text(BOSS_CPP), text(BOSS_H)
    assert f'StoneBreaksParameter = TEXT("{granite.BREAKS}");' in cpp, "the number the game tells is not the one the material has"
    assert ("return FMath::Clamp((SecondsOfStone - (ReforgeStoneSeconds - StoneRiseSeconds)) / StoneRiseSeconds, 0.0f, 1.0f);"
            in header), "the stone does not break evenly over its last second any more"
    step = cpp[cpp.index("void ACataclysmWarlordCharacter::StepTheReforging("):]
    step = step[:step.index("\n}\n")]
    told = step.index("WornStone->SetScalarParameterValue(StoneBreaksParameter, StoneBreaksShare(NowSeconds - StoneBeganAt));")
    # TOLD BEFORE HE BREAKS OUT in the same step, and only while he rises.
    assert step.index("if (bStoneRises && WornStone)") < told < step.index("BreakOut();")
    wears = cpp[cpp.index("void ACataclysmWarlordCharacter::WearTheStone("):]
    wears = wears[:wears.index("\n}\n")]
    assert "WornStone = UMaterialInstanceDynamic::Create(StoneBase, this);" in wears
    assert "Part->SetMaterial(Slot, WornStone);" in wears
    assert re.search(r"^\tWornStone = nullptr;$", wears, re.M), "the stone he wore is kept after he is flesh again"
