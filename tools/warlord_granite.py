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

ONE DARK GRAY STONE, and not patches. Its first look, seen in the finished build of 2026-12-30, read as camouflage cloth from the game's camera: its
light patches were five times as light as its dark ones, 20 to 40 cm wide, and the brown of the chips turned olive in the cool light of that floor.
Now what is wide differs by a few hundredths and is soft, and the strong grain is 3 to 10 mm, which the game's camera cannot tell apart: THERE IT FADES
TO ITS OWN MIDDLE by how much of the stone one pixel covers, so that it neither flickers nor makes new patches.

IT IS AS DARK AS THE CHIPS. The chips that fly off him wear `M_War_Rock` (`tools/war_heavy_moves.py`), whose broken sides and tops are two colours. The
granite lies between them, as dark as it was, but gray where they are brown.
"""
import re

#: Where it is saved, and what the game calls its one number.
FOLDER, NAME, BREAKS = "/Game/Effects", "M_WarlordGranite", "Breaks"

#: The chips' two colours, linear, as `war_heavy_moves.STONE` writes them: a stone's broken side and its top.
ROCK_BROKEN, ROCK_TOP = (0.030, 0.025, 0.019), (0.108, 0.100, 0.087)
#: THE GRANITE'S ONE COLOUR: as dark as its first look was in the middle (0.4 of `ROCK_BROKEN` and 0.62 of `ROCK_TOP`, half of each), which was accepted.
MIDDLE = 0.0365
#: GRAY, a hair to the red: in `stone1_near.jpg` the old stone, an even gray, was drawn at (45, 54, 53) in the floor's cool light.
HUE = (1.04, 0.985, 1.01)

#: Sizes in the body's own centimetres. In the fight's film of 2026-12-30 (2560 by 1080) a centimetre of his is one and a half to three pixels: the
#: player, 180 cm, is about 100 pixels tall there, and he is drawn 2.49 times his own size and stands nearer the camera.
SIZES = {
    "PLATE": 30.0,       # how wide a plate between two seams is
    "PATCH_FAR": 42.0,   # the wide soft differences: a metre as he is drawn
    "PATCH_NEAR": 16.0,  # and the smaller ones in them: 40 cm
    "GRAIN": 0.40,       # the larger crystals: 10 mm as he is drawn
    "FLECK": 0.14,       # the smaller ones: 3.5 mm
    "FINE": 0.4,         # half the width of a hair crack: under a centimetre in all, one or two pixels
    "WIDE": 1.2,         # half the width of a crack as he breaks out: 2.4 cm, four to seven pixels
}
#: HOW MUCH LIGHTER OR DARKER each makes a point at most, as a share of the one colour. The first two are what is seen from the game's camera and are
#: 0.12 together; the grain is stronger and is seen from near only.
DIFFERS = {"Far": 0.07, "Near": 0.05, "Grain": 0.34, "Fleck": 0.20}
#: A crystal is not seen while it is this many pixels wide or less, and wholly from the second figure on. The first is `GRAIN` from 8 metres.
PIXELS = (1.6, 4.0)
#: THE WORN EDGES are lighter by at most this share, where the body bends outward more sharply than these two figures (one over the bend's radius in
#: the body's cm): nothing on a limb of 4 cm and more, all of it on an edge of 1 cm.
WORN, BENDS = 0.12, (0.25, 1.0)
#: How dark the inside of a crack is, how far a seam is bent out of its line (in plates), and how steeply a grain tilts the light.
DEEP, BEND, TILT = 0.92, 0.35, 0.7
#: THE EMBER IN THE CRACKS: the project's fire colour (`generate_ground_looks.FIRE`), DULL: under one, where the floor's glowing seams are 0.65 to 3.
#: Nothing glows in the first tenth of the breaking, so the cracks are seen to widen before they light.
EMBER, GLOW, GLOWS_FROM = (1.0, 0.194618, 0.027321), 0.5, 0.1
#: How rough the darkest and the lightest grain are: unpolished, the light crystals a little less.
ROUGH = (0.94, 0.86)

ASKS = {"P": 3, "N": 3, "Now": 1, BREAKS: 1}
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
// HOW MANY OF THE BODY'S CENTIMETRES ONE PIXEL COVERS. A crystal too small for the pixels is not drawn but its middle.
float3 Aside = DDX(P), Upward = DDY(P);
float Pixel = sqrt(max(max(dot(Aside, Aside), dot(Upward, Upward)), 0.000001));
float SeenGrain = smoothstep(FEWEST, ENOUGH, GRAIN / Pixel), SeenFleck = smoothstep(FEWEST, ENOUGH, FLECK / Pixel);
// WHAT IS WIDE IS SOFT AND NEARLY ONE TONE; the grain is light and dark crystals side by side. Each runs from -1 to 1.
float Far = 2 * Its.Soft(Q / PATCH_FAR + 3) - 1, Near = 2 * Its.Soft(Q / PATCH_NEAR + 17) - 1;
float Grain = (2 * smoothstep(0.30, 0.70, Its.Soft(Q / GRAIN + 53)) - 1) * SeenGrain, Fleck = (2 * smoothstep(0.30, 0.70, Its.Soft(Q / FLECK + 29)) - 1) * SeenFleck;
// THE EDGES ARE LIGHTER, where the body bends outward sharply, and unevenly.
float Bends = (dot(DDX(N), Aside) + dot(DDY(N), Upward)) / max(dot(Aside, Aside) + dot(Upward, Upward), 0.000001);
float Edge = WORN * smoothstep(BENDS_FROM, BENDS_WHOLE, Bends) * (0.75 + 0.25 * Near);
float Tone = 1 + SHADE + Edge;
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
Rough = lerp(ROUGH_DARK, ROUGH_LIGHT, 0.5 + 0.5 * Grain);
Tilt = normalize(float3((Its.Soft(Q / GRAIN + 71) - 0.5) * TILT * SeenGrain, (Its.Soft(Q / GRAIN + 97) - 0.5) * TILT * SeenGrain, 1));
return float3(STONE) * Tone * (1 - DEEP * Crack);
"""


def stone() -> tuple[float, float, float]:
    """The one colour, linear."""
    return tuple(MIDDLE * one for one in HUE)


def tone(far: float, near: float, grain: float = 0.0, fleck: float = 0.0, worn: float = 0.0) -> float:
    """How light a point is as a share of the one colour: the words' own line, as numbers. The first four run from -1 to 1, `worn` from 0 to 1."""
    said = {"Far": far, "Near": near, "Grain": grain, "Fleck": fleck}
    return 1.0 + sum(DIFFERS[name] * said[name] for name in DIFFERS) + WORN * worn * (0.75 + 0.25 * near)


def colour(far: float, near: float, grain: float = 0.0, fleck: float = 0.0, worn: float = 0.0, crack: float = 0.0) -> tuple[float, float, float]:
    """The base colour of a point, linear."""
    return tuple(one * tone(far, near, grain, fleck, worn) * (1.0 - DEEP * crack) for one in stone())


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
    numbers |= {"SHADE": " + ".join(f"{much:.2f} * {name}" for name, much in DIFFERS.items()), "STONE": ", ".join(f"{one:.5f}" for one in stone()),
                "FEWEST": f"{PIXELS[0]:.2f}", "ENOUGH": f"{PIXELS[1]:.2f}",
                "WORN": f"{WORN:.2f}", "BENDS_FROM": f"{BENDS[0]:.2f}", "BENDS_WHOLE": f"{BENDS[1]:.2f}",
                "EMBER": ", ".join(f"{one:.6f}" for one in EMBER), "GLOWS_FROM": f"{GLOWS_FROM:.2f}", "GLOW": f"{GLOW:.2f}",
                "DEEP": f"{DEEP:.2f}", "BEND": f"{BEND:.2f}", "TILT": f"{TILT:.2f}",
                "ROUGH_DARK": f"{ROUGH[0]:.2f}", "ROUGH_LIGHT": f"{ROUGH[1]:.2f}"}
    said = _WORDS
    # THE LONGEST NAME FIRST, so that `GLOW` does not eat the beginning of `GLOWS_FROM`, nor `PATCH_FAR` a part of another.
    for name in sorted(numbers, key=len, reverse=True):
        said = re.sub(rf"\b{name}\b", numbers[name], said)
    return said
