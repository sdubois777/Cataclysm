"""The shader words of the stone War's boss turns to in Reforged: dark granite. Plain text, so that a test can compile them without the editor.

`tools/generate_warlord_granite.py` puts them into `/Game/Effects/M_WarlordGranite`, which `ACataclysmWarlordCharacter::WearTheStone` paints on every
material slot of his body, his helm and his stand-in for the stone's 4.4 s.

WHY IT IS NOT `M_WarlordStone` ANY MORE. The coordinating session, 2026-12-30, of the fourth film of the fight (`stone_two.jpg`): "HIS STONE LOOKS
LIKE UNPAINTED PLASTER ... one flat, nearly white grey without a grain, while the chips that fall off him are dark ... Make it dark granite: rough,
with a visible grain and uneven light and dark patches in world or local space (his own maps cannot be used), cracks that are fine at first; in the
last second before he breaks out the cracks widen and a dull ember glow shows in them, then the stone is thrown off as chips of the SAME stone. Darker
than the floor round him (the floor is about 72 of 255), the lit side at most 120." `M_WarlordStone` itself stays as it is: the Brute's rock, the
stone of the Void Nexus's room and three film scenes wear it too.

EVERYTHING IS WORKED OUT FROM WHERE A POINT LIES ON HIS BODY AS IT WAS MADE, in the body's own centimetres (`PreSkinnedPosition`), so the grain and
the cracks stay on his skin as he crouches and rises and need none of his own pictures. He is 201 cm tall as made and drawn 2.49 times that.

THE GAME TELLS IT ONE NUMBER, `Breaks`: 0 while he crouches, rising to 1 over the stone's last second (`ACataclysmWarlordCharacter::StoneBreaksShare`).

IT IS THE STONE OF THE CHIPS. The chips that fly off him wear `M_War_Rock` (`tools/war_heavy_moves.py`), whose broken sides and tops are two
colours. The granite's darkest and lightest are shares of those two, and a test holds them to it.
"""
import re

#: Where it is saved, and what the game calls its one number.
FOLDER, NAME, BREAKS = "/Game/Effects", "M_WarlordGranite", "Breaks"

#: The chips' two colours, linear, as `war_heavy_moves.STONE` writes them: a stone's broken side and its top.
ROCK_BROKEN, ROCK_TOP = (0.030, 0.025, 0.019), (0.108, 0.100, 0.087)
#: THE GRANITE'S DARKEST AND LIGHTEST are these shares of them. A chip's side is drawn at about 0.7 of `ROCK_BROKEN` and its top at about 0.76 of
#: `ROCK_TOP` once its picture has shaded them, so the granite runs from a little under a chip's side to a little under its top. JUDGED FROM ONE PICTURE: in `stone_two.jpg` the
#: old stone's 0.262 was drawn at 161 of 255 in the middle of its lit side, 201 at its brightest and 78 in its own shade. By the same shares the
#: lightest crystal here comes to about 104 at its brightest and the middle of the lit side to about 63, under the floor's 72.
DARK_SHARE, LIGHT_SHARE = 0.4, 0.62

#: Sizes in the body's own centimetres. In the fight's film of 2026-12-30 (2560 by 1080) a centimetre of his is one and a half to three pixels: the
#: player, 180 cm, is about 100 pixels tall there, and he is drawn 2.49 times his own size and stands nearer the camera.
SIZES = {
    "PLATE": 30.0,       # how wide a plate between two seams is
    "PATCH_FAR": 42.0,   # the wide light and dark patches
    "PATCH_NEAR": 16.0,  # and the smaller ones in them
    "MOTTLE": 7.0,       # clouding inside a patch
    "GRAIN": 2.2,        # the grain: three to six pixels
    "FINE": 0.4,         # half the width of a hair crack: under a centimetre in all, one or two pixels
    "WIDE": 1.2,         # half the width of a crack as he breaks out: 2.4 cm, four to seven pixels
}
#: How much of a point's shade each of the three says. They add up to one, so the shade runs from the darkest to the lightest and no further.
WEIGHTS = {"Wide": 0.40, "Mottle": 0.15, "Grain": 0.45}
#: How dark the inside of a crack is, how far a seam is bent out of its line (in plates), and how steeply a grain tilts the light.
DEEP, BEND, TILT = 0.92, 0.35, 0.7
#: THE EMBER IN THE CRACKS: the project's fire colour (`generate_ground_looks.FIRE`), DULL: under one, where the floor's glowing seams are 0.65 to 3.
#: Nothing glows in the first tenth of the breaking, so the cracks are seen to widen before they light.
EMBER, GLOW, GLOWS_FROM = (1.0, 0.194618, 0.027321), 0.5, 0.1
#: How rough the darkest and the lightest grain are: unpolished, the light crystals a little less.
ROUGH = (0.96, 0.82)

ASKS = {"P": 3, "Now": 1, BREAKS: 1}
GIVES = {"Glow": 3, "Rough": 1, "Tilt": 3}

_WORDS = """
struct Granite
{
    float One(float3 At) { return frac(sin(dot(At, float3(127.1, 311.7, 74.7))) * 43758.5453); }
    float3 Three(float3 At)
    {
        return frac(sin(float3(dot(At, float3(127.1, 311.7, 74.7)), dot(At, float3(269.5, 183.3, 246.1)), dot(At, float3(113.5, 271.9, 124.6)))) * 43758.5453);
    }
    float Soft(float3 At)
    {
        float3 i = floor(At), f = frac(At);
        f = f * f * (3 - 2 * f);
        return lerp(lerp(lerp(One(i), One(i + float3(1, 0, 0)), f.x), lerp(One(i + float3(0, 1, 0)), One(i + float3(1, 1, 0)), f.x), f.y),
                    lerp(lerp(One(i + float3(0, 0, 1)), One(i + float3(1, 0, 1)), f.x), lerp(One(i + float3(0, 1, 1)), One(i + float3(1, 1, 1)), f.x), f.y), f.z);
    }
    // HOW FAR FROM THE SEAM BETWEEN THE TWO NEAREST PLATES, in plates' widths: nought on the seam itself. THE TRUE DISTANCE to the plane half way
    // between the two plates' middles: the difference of the two distances alone is far too small off the line between them, and drew blots.
    float Seam(float3 At)
    {
        float3 i = floor(At), f = frac(At), a = 8, b = 8;
        float Near = 64, Next = 64;
        for (int x = -1; x <= 1; x++)
        for (int y = -1; y <= 1; y++)
        for (int z = -1; z <= 1; z++)
        {
            float3 c = float3(x, y, z);
            float3 d = c + Three(i + c) - f;
            float m = dot(d, d);
            if (m < Near) { Next = Near; b = a; Near = m; a = d; }
            else if (m < Next) { Next = m; b = d; }
        }
        return (Next - Near) / (2 * max(length(b - a), 0.001));
    }
} Its;
// TURNED OUT OF THE BODY'S OWN DIRECTIONS, so that no grain runs along a limb.
float3 Q = float3(dot(P, float3(0.36, 0.48, -0.80)), dot(P, float3(-0.80, 0.60, 0.0)), dot(P, float3(0.48, 0.64, 0.60)));
float Wide = smoothstep(0.30, 0.70, 0.6 * Its.Soft(Q / PATCH_FAR + 3) + 0.4 * Its.Soft(Q / PATCH_NEAR + 17));
// THE GRAIN IS SPECKS, light and dark crystals side by side, and not a haze.
float Mottle = Its.Soft(Q / MOTTLE + 29), Grain = smoothstep(0.36, 0.64, Its.Soft(Q / GRAIN + 53));
float Shade = saturate(SHADE);
// THE SEAMS BETWEEN ITS PLATES, bent so that none runs straight.
float3 At = Q / PLATE;
float3 Bent = At + BEND * (float3(Its.Soft(At * 2.3 + 11), Its.Soft(At * 2.3 + 37), Its.Soft(At * 2.3 + 71)) - 0.5);
float Gap = Its.Seam(Bent) * PLATE, Open = saturate(Breaks);
// AT FIRST ONLY SOME SEAMS SHOW, as hair cracks. AS HE BREAKS OUT every seam opens and widens.
float Shown = lerp(smoothstep(0.42, 0.58, Its.Soft(At * 0.8 + 5)), 1, Open), Half = lerp(FINE, WIDE, Open);
float Crack = Shown * (1 - smoothstep(Half * 0.55, Half, Gap));
// THEY SMOULDER, DULL, the most in a crack's middle, and do not flicker.
float Heat = smoothstep(GLOWS_FROM, 1.0, Open) * (0.7 + 0.3 * Its.Soft(Q / 9 + Now * 0.9));
Glow = float3(EMBER) * GLOW * Heat * Crack * Crack;
Rough = lerp(ROUGH_DARK, ROUGH_LIGHT, Shade);
Tilt = normalize(float3((Its.Soft(Q / GRAIN + 71) - 0.5) * TILT, (Its.Soft(Q / GRAIN + 97) - 0.5) * TILT, 1));
return lerp(float3(DARK), float3(LIGHT), Shade) * (1 - DEEP * Crack);
"""


def darkest() -> tuple[float, float, float]:
    return tuple(DARK_SHARE * one for one in ROCK_BROKEN)


def lightest() -> tuple[float, float, float]:
    return tuple(LIGHT_SHARE * one for one in ROCK_TOP)


def shade(wide: float, mottle: float, grain: float) -> float:
    """How light a point is, from 0 the darkest to 1 the lightest: the words' own line, as numbers."""
    return min(max(WEIGHTS["Wide"] * wide + WEIGHTS["Mottle"] * mottle + WEIGHTS["Grain"] * grain, 0.0), 1.0)


def colour(wide: float, mottle: float, grain: float, crack: float = 0.0) -> tuple[float, float, float]:
    """The base colour of a point, linear."""
    at = shade(wide, mottle, grain)
    return tuple((dark + (light - dark) * at) * (1.0 - DEEP * crack) for dark, light in zip(darkest(), lightest(), strict=True))


def half_crack_cm(breaks: float) -> float:
    """Half the width of a crack, in the body's centimetres, when the stone is `breaks` of the way broken."""
    return SIZES["FINE"] + (SIZES["WIDE"] - SIZES["FINE"]) * min(max(breaks, 0.0), 1.0)


def ember(breaks: float, smoulders: float = 1.0) -> tuple[float, float, float]:
    """What the middle of a crack sends out, linear, at the height of its smouldering."""
    share = min(max((min(max(breaks, 0.0), 1.0) - GLOWS_FROM) / (1.0 - GLOWS_FROM), 0.0), 1.0)
    heat = share * share * (3 - 2 * share) * (0.7 + 0.3 * smoulders)
    return tuple(one * GLOW * heat for one in EMBER)


def words() -> str:
    """The words with their numbers written in."""
    numbers = {name: f"{value:.3f}" for name, value in SIZES.items()}
    numbers |= {"SHADE": " + ".join(f"{weight:.2f} * {name}" for name, weight in WEIGHTS.items()),
                "DARK": ", ".join(f"{one:.5f}" for one in darkest()), "LIGHT": ", ".join(f"{one:.5f}" for one in lightest()),
                "EMBER": ", ".join(f"{one:.6f}" for one in EMBER), "GLOWS_FROM": f"{GLOWS_FROM:.2f}", "GLOW": f"{GLOW:.2f}",
                "DEEP": f"{DEEP:.2f}", "BEND": f"{BEND:.2f}", "TILT": f"{TILT:.2f}",
                "ROUGH_DARK": f"{ROUGH[0]:.2f}", "ROUGH_LIGHT": f"{ROUGH[1]:.2f}"}
    said = _WORDS
    # THE LONGEST NAME FIRST, so that `GLOW` does not eat the beginning of `GLOWS_FROM`, nor `PATCH_FAR` a part of another.
    for name in sorted(numbers, key=len, reverse=True):
        said = re.sub(rf"\b{name}\b", numbers[name], said)
    return said
