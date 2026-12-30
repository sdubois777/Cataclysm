"""The shader words that move War's signs and give them their skin. Plain text, so that a test can compile them without the editor.

`tools/generate_war_signs.py` puts them into materials. The models are made by `tools/models/war_signs.py`; what each sign means stands in
`docs/Skill_Looks.md`, "Twelve signs, each with one meaning".

EVERY SIGN IS TOLD ONCE WHEN IT COMES, and once more when it goes (`ClosesAt`); its material works out the rest from the time. The seven
numbers each one is given are those of the Void's and Death's signs: late, seconds (0: until it is closed), its own number, three numbers of
shape, and see through. What the three say differs from sign to sign and stands above each.

THE MODELS CARRY where each piece hangs in three more pairs of picture places. Unreal turns every second number of a pair round on import
(v becomes 1 - v) and has the y axis the other way; `PIECES` undoes both.

NOTHING FADES AS A WHOLE: plates fall, clay crumbles, iron tilts out, cloth lets go of the arm. What falls has to stay where it fell, so THE GAME
LOOSENS THE MODEL FROM THE BODY at the moment it closes it.
"""

#: Seconds a sign still needs after it was told to go. As long as this the game keeps its model.
CLOSING = {"Plates": 1.5, "Earth": 0.7, "Iron": 0.9, "Leather": 0.6, "Cloth": 0.6, "Cut": 0.6, "RoundShield": 1.0, "Blade": 0.9, "Bolt": 1.2, "Ring": 1.1, "Heap": 1.9}

PIECES = """
float t = Now - BornAt - When.x;
float Gone = Closing - min(When.y > 0 ? When.y - t : 1e9, ClosesAt + Closing - Now);
float Seed = When.z, k = floor(Piece.x + 0.5), Far = 1 - Piece.y;
float3 Hang = float3(HangXY.x, HangXY.y - 1, HangZ.x) * 100;
float Turns = (HangZ.y - 1) * 6.2831853;
float3 Lot = frac(sin(float3(k * 12.9 + Seed * 78.2, k * 39.3 + Seed * 11.1, k * 73.1 + Seed * 45.7)) * 43758.5453) - 0.5;
float3 To = P, Way = float3(cos(Turns), sin(Turns), 0), Beside = float3(-Way.y, Way.x, 0), Down = normalize(Fall);
Bent = N;
float Shown = 1;
"""
END = """
if (t <= 0 || Gone >= Closing) Shown = 0;
// WHAT IS NOT THERE is drawn together into one point and costs no pixel.
To = lerp(Hang, To, Shown > 0 ? 1 : 0);
Told = float4(See, t, Far, max(Gone, 0));
return To - P;
"""
#: BROKEN PLATES. Shape: how many of the eight, how high the model's zero is above the floor in cm, and which is the first that is shown: when a sign grows
#: stronger, a second one shows only the plates that are new, and the first need not tear loose again.
#: Each tears loose in 0.1 s, one after another, hangs by its upper edge and swings, less and less; at the end it falls and lies for 1 s.
PLATES = PIECES + """
t -= 0.03 * (k - Shape.z);
if (k > Shape.x - 0.5 || k < Shape.z - 0.5) Shown = 0;
float Loose = saturate(t / 0.1), s = max(t, 0);
// SMALLER THAN 0 IS OUTWARD at its lower end. It lay flat against the body, flies out too far, and comes to hang.
float A = 0.5 * (1 - Loose) - Loose * (0.75 * exp(-4.5 * s) * cos(15 * s) + 0.09 * sin(Now * 3.6 + k * 2.1 + Seed * 6));
// IT FALLS after a short, uneven wait, turns over as it falls, and lies flat.
float g = max(Gone - 0.12 * (Lot.x + 0.5), 0), High = max(Shape.y - dot(Hang, Down) - 1, 1), Lands = sqrt(High / 490);
float Drop = min(490 * g * g, High), Turned = min(g / Lands, 1);
// THOSE OF THE SHOULDERS lie nearly flat already.
A -= Turned * ((Hang.z > 42 ? 0.25 : 1.15) + 0.3 * Lot.y);
float3 L = P - Hang;
float C = cos(A), S = sin(A);
To = Hang + L * C + cross(Beside, L) * S + Beside * dot(Beside, L) * (1 - C);
Bent = N * C + cross(Beside, N) * S + Beside * dot(Beside, N) * (1 - C);
To += Down * (Drop + 6 * smoothstep(Closing - 0.25, Closing, Gone)) + Way * Turned * (14 + 22 * Lot.z);
""" + END
#: EARTH ON THE LEGS. Shape: how many pieces, how high the model's zero is above the floor in cm, the first piece that is shown.
#: It packs on from below in 0.2 s, pressed flat a moment as it hits; at the end it crumbles down, the highest first.
EARTH = PIECES + """
if (k > Shape.x - 0.5 || k < Shape.z - 0.5) Shown = 0;
t -= 0.004 * max(Hang.z, 0);
float r = saturate(t / 0.09) - 1, Size = 1 + 2.6 * r * r * r + 1.6 * r * r;
float g = max(Gone - 0.10 * (Lot.x + 0.5) - 0.0025 * max(50 - Hang.z, 0), 0);
float High = max(Shape.y - dot(Hang, Down) - 2, 0), Drop = min(490 * g * g, High);
float Broken = High > 4 ? saturate(Drop / High) : saturate(g / 0.3);
float3 L = (P - Hang) * Size * (1 - 0.55 * Broken);
// ON THE FLOOR IT LIES FLAT and is trodden into the joints.
L -= Down * dot(L, Down) * 0.5 * Broken;
To = Hang + L + Down * (Drop + 7 * smoothstep(Closing - 0.25, Closing, Gone)) + Way * Broken * (5 + 9 * Lot.z);
""" + END
#: IRON INTO THE FLOOR. Shape: from how far away it comes in cm, how it leans to the side (0.1, 0 or -0.1), nothing.
#: It drives in within 0.06 s and quivers; the floor breaks up round it. At the end it tilts out, lies, and sinks between the stones.
IRON = PIECES + """
float3 Lean = normalize(float3(0.5, Shape.y, 1));
float In = saturate(t / 0.06), s = max(t - 0.06, 0);
if (k < 0.5)
{
    float A = 0.07 * exp(-11 * s) * sin(75 * s) * Far, Tilts = saturate(Gone / 0.38);
    A += 1.05 * Tilts * Tilts;
    float C = cos(A), S = sin(A);
    float3 Axis = float3(0, 1, 0), L = P + float3(0, 0, 12 * Tilts);
    To = L * C + cross(Axis, L) * S + Axis * L.y * (1 - C) + Lean * Shape.x * (1 - In);
    Bent = N * C + cross(Axis, N) * S + Axis * N.y * (1 - C);
    To.z -= 14 * smoothstep(Closing - 0.3, Closing, Gone);
}
else
{
    float r = saturate((t - 0.045) / 0.09) - 1, Size = 1 + 3.2 * r * r * r + 2.2 * r * r;
    To = P * float3(Size, Size, Size) * (t > 0.045 ? 1 : 0);
    To.z = To.z * (1 - 0.7 * saturate(Gone / 0.4)) - 5 * smoothstep(Closing - 0.4, Closing, Gone);
}
""" + END
#: WHAT HANGS from its upper edge: every piece but the first, for cloth and leather and for the strips on the round shield. It asks for `Wind` and `Off`.
HANGS = """else
{
    float3 Up = -Down, Level = normalize(East - Down * dot(East, Down)), Square = cross(Up, Level), L = P - Hang;
    float Open = saturate((t - 0.10 - 0.03 * k) / 0.22), s = max(t - 0.3, 0);
    Open = Open * Open * (3 - 2 * Open);
    float d = max(-L.z, 0) * Shape.x * lerp(0.08, 1, Open);
    // IT SNAPS TIGHT, then swings on less and less, each end to its own beat; wind makes it fly.
    float Swing = 0.7 * exp(-3.2 * s) * cos(9 * s) * Open + (0.10 + 0.30 * Shape.z) * sin(Now * (1.9 + 3 * Shape.z) + Seed * 6.28 + k * 2.1);
    float3 Here = 0, Step = float3(0, 0, -1);
    float Lean = 0;
    const int Steps = 6;
    [loop] for (int i = 0; i < Steps; ++i)
    {
        float u = (i + 0.5) / Steps * Far;
        Lean = Swing * (0.3 + 0.7 * u) + 0.28 * u * sin(Now * (3.4 + 4 * Shape.z) - 5.5 * u + Seed * 9 + k * 1.3) + 0.35 * Shape.z * u;
        float Side = 0.12 * sin(Now * 1.3 + k * 2.6 + Seed * 4 - 2 * u);
        Step = float3(sin(Side), sin(Lean) * cos(Side), -cos(Lean) * cos(Side));
        Here += Step * d / Steps;
    }
    // WHAT IS LONGER THAN THE ARM IS HIGH lies on the floor.
    float High = Shape.y - dot(Hang, Down), Drop = 490 * Gone * Gone * (Gone > 0 ? 1 : 0);
    float3 Q = Here + float3(L.x, L.y * 0.5, 0) - float3(0, 0, Drop);
    float Under = max(-(Q.z + High - 1), 0);
    Q.z += Under;
    Q.y += min(Under, 40) * 0.6;
    To = Hang + Level * Q.x + Square * Q.y + Up * Q.z;
    float3 Out = normalize(cross(float3(1, 0, 0), Step) + float3(0.0001, 0, 0));
    Bent = normalize(Level * Out.x + Square * Out.y + Up * Out.z);
    if (t < 0.1 || Gone > Closing - 0.05) Shown = 0;
}
"""
#: LEATHER ENDS AND THE BANNER'S CLOTH. Shape: how long, 1 as it was made; how high the arm is above the floor in cm; how much wind (0 to 1).
#: Wound on along the arm in 0.15 s; the ends run out, snap, and hang to the floor of the room whichever way the arm turns. At the end it slips off.
WOUND = PIECES + """
float Wind = saturate(t / 0.15), Off = saturate(Gone / 0.18);
if (k < 0.5)
{
    // ONE TURN AFTER ANOTHER: what has not come yet waits at the turn before it. It lets go the same way.
    float Until = 22 * min(Wind, 1 - Off);
    To.x = min(P.x, Until);
    if (Until < 0.2) Shown = 0;
}
""" + HANGS + END
#: LEATHER IS STIFF: it stands off from the arm as far as it was made to, or the arm's shadow hides it.
WOUND_LEATHER = WOUND.replace("L.y * 0.5", "L.y")
#: AN OPEN CUT. Shape: how long, 1 for 30 cm; nothing; nothing. It tears open from its upper end in 0.12 s and at the end draws shut.
CUT = PIECES + """
float Opens = smoothstep(0.0, 1.0, saturate(t / 0.12 * 2 - (15 - P.z) / 30)), Shuts = 1 - smoothstep(0.0, Closing, Gone);
To = float3(P.x * Opens * Shuts, P.y * Opens * Shuts, P.z * (0.5 + 0.5 * Shuts)) * Shape.x;
""" + END

# ---- WHAT THE PLAYER STRAPS ON, THROWS, STANDS BEHIND AND PUSHES (`tools/models/war_gear.py`). They are told the same seven numbers. ----
#: THE ROUND SHIELD. Shape as for the cloth: how long the strips are, how high the arm is above the floor in cm, how much wind.
#: It swings up from the belt onto the fist in 0.16 s and rings; at the end it slips off, falls and lies.
ROUND_SHIELD = PIECES + """
float Wind = 1, Off = 0;
if (k < 0.5)
{
    float On = saturate(t / 0.16), s = max(t - 0.16, 0), Up1 = 1 - (1 - On) * (1 - On);
    float High = max(Shape.y - dot(Hang, Down) - 4, 1), Lands = sqrt(High / 490), Falls = min(490 * Gone * Gone, High), Flat = min(Gone / Lands, 1);
    // TURNED ABOUT ITS OWN MIDDLE: up from the hip, a short ring as the fist closes, and over onto its back as it falls.
    float A = 1.7 * (1 - Up1) + 0.10 * exp(-14 * s) * sin(60 * s) - 1.5 * Flat, C = cos(A), S = sin(A);
    float3 L = P - Hang;
    To = Hang + float3(L.x * C + L.z * S, L.y, L.z * C - L.x * S);
    Bent = float3(N.x * C + N.z * S, N.y, N.z * C - N.x * S);
    To += float3(-26, 0, 0) * (1 - Up1) + Down * (34 * (1 - Up1) + Falls + 9 * smoothstep(Closing - 0.25, Closing, Gone));
}
""" + HANGS + END
#: A SWORD THAT IS THROWN. Shape: how many turns it makes in a second, 0 for one that sticks; how high it is above the floor in cm; nothing.
#: One that sticks quivers, and at the end slips out, falls flat and sinks between the stones. One in the air is simply gone when its flight is.
BLADE = PIECES + """
// IN THE AIR ITS POINT GOES OVER FORWARD AND DOWN, as one thrown over the shoulder does.
float A = Shape.x > 0 ? 6.2831853 * Shape.x * t : 0.10 * exp(-9 * t) * sin(70 * t);
float High = max(Shape.y - 2, 1), Lands = sqrt(High / 490), Falls = min(490 * Gone * Gone, High);
float C = cos(A), S = sin(A);
To = float3(P.x * C + P.z * S, P.y, P.z * C - P.x * S);
Bent = float3(N.x * C + N.z * S, N.y, N.z * C - N.x * S);
// ON THE FLOOR IT LIES FLAT, whichever way it leaned as it fell.
float Lies = smoothstep(0.7, 1, Gone / Lands);
To -= Down * dot(To, Down) * 0.92 * Lies;
To += Down * (Falls + 6 * smoothstep(Closing - 0.25, Closing, Gone));
if (Shape.x > 0 && Gone > 0) Shown = 0;
""" + END
#: A SHOT STUCK IN SHIELD WALL. Shape: how far it flies out at the end in cm, or 0 when it only drops; how high it sticks over the floor in cm; nothing.
#: The model's zero is where it goes into the wood, and it quivers about that. It lies on the floor at the end and sinks.
BOLT = PIECES + """
float Up = Shape.x > 0 ? 190 : 0, High = max(Shape.y - 1.5, 1), Lands = (Up + sqrt(Up * Up + 1960 * High)) / 980;
float g = min(Gone, Lands), Goes = g / Lands;
// A WHOLE NUMBER OF HALF TURNS, so that it comes down level.
float A = 0.14 * exp(-11 * t) * sin(95 * t) + (Shape.x > 0 ? 3.1415927 * floor(2 + 2.99 * frac(Seed * 7.3)) * Goes : 0.5 * sin(3.1415927 * Goes));
float C = cos(A), S = sin(A);
To = float3(P.x * C + P.z * S, P.y, P.z * C - P.x * S);
Bent = float3(N.x * C + N.z * S, N.y, N.z * C - N.x * S);
To -= Down * dot(To, Down) * 0.9 * smoothstep(0.8, 1, Goes);
// OUT THE WAY IT CAME, some far and some near, and to both sides.
To += float3(-1, 1.1 * Lot.y, 0) * max(Shape.x * (1 + 0.9 * Lot.x), 14) * Goes;
To += Down * (490 * g * g - Up * g + 5 * smoothstep(Closing - 0.25, Closing, Gone));
""" + END
#: EIGHT SHIELDS ROUND THE PLAYER. Shape: how far they are flung outward at the end in cm; nothing; the first piece that is shown.
#: One after another drops and rams into the floor within a quarter of a second. At the end each tips outward, lies on its face and sinks.
RING = PIECES + """
t -= 0.022 * frac(k * 0.375) * 8;
if (k < Shape.z - 0.5) Shown = 0;
float In = saturate(t / 0.08), s = max(t - 0.08, 0), Goes = saturate((Gone - 0.05 * (Lot.x + 0.5)) / 0.34);
// LARGER THAN 0 IS OUTWARD, because they stand on their feet. They lean out a little, shake as they strike, and fall over their own feet.
float A = 0.12 - 0.05 * Lot.y + 0.08 * exp(-10 * s) * sin(62 * s) + (1.42 + 0.1 * Lot.z) * Goes * Goes;
float3 L = P - Hang;
float C = cos(A), S = sin(A);
To = Hang + L * C + cross(Beside, L) * S + Beside * dot(Beside, L) * (1 - C);
Bent = N * C + cross(Beside, N) * S + Beside * dot(Beside, N) * (1 - C);
To += float3(0, 0, 110) * (1 - In * In) + Way * Shape.x * (1 - (1 - Goes) * (1 - Goes)) + float3(0, 0, 60 * Goes * (1 - Goes)) * step(1, Shape.x);
To.z += 4 * Goes - 14 * smoothstep(Closing - 0.3, Closing, Gone);
""" + END
#: THE HEAP BEFORE THE SHIELD. Shape: in how many seconds it reaches its full height; nothing; nothing.
#: A piece is scraped up at the foot, rolls into its place and is churned there for as long as the run lasts. At the end the heap slides apart, lies, and sinks.
HEAP = PIECES + """
t -= Shape.x * k / 44;
float Comes = saturate(t / 0.16), Slides = saturate((Gone - 0.10 * (Lot.x + 0.5)) / 0.42), Rolls = 1 - (1 - Slides) * (1 - Slides);
float A = (7.5 + 5 * Lot.y) * min(t, max(t - Gone, 0)) + 2.4 * Rolls, C = cos(A), S = sin(A), Size = 0.35 + 0.65 * Comes;
float3 L = (P - Hang) * Size;
// THEY TURN OVER FORWARD, as what is pushed along the floor does.
L = float3(L.x * C + L.z * S, L.y, L.z * C - L.x * S);
Bent = float3(N.x * C + N.z * S, N.y, N.z * C - N.x * S);
float3 At = Hang + float3(2.5 * sin(A + Seed * 6), 0, 3.0 * abs(sin(0.5 * A + k)));
At = lerp(float3(46, Hang.y, 2), At, Comes * (2 - Comes));
// ALL OF IT ENDS ON THE FLOOR, spread forward and to both sides, the highest farthest.
At = lerp(At, float3(Hang.x + 22 + 1.1 * Hang.z + 36 * Lot.y, Hang.y * 1.35 + 30 * Lot.z, 4), Rolls);
L.z *= 1 - 0.35 * Rolls;
To = At + L - float3(0, 0, 22 * smoothstep(Closing - 0.5, Closing, Gone));
""" + END

#: ALL OF WAR'S SURFACES, as `surface()` in `tools/models/war_machines.py` has them. The bumps are turned into the world from the screen, because the corners
#: have moved and the model's own directions no longer fit. The third picture: how open, how rough, how much metal.
SKIN = """
float2 Ux = DDX(UV), Uy = DDY(UV);
float3 Of = Mask.SampleGrad(MaskSampler, UV, Ux, Uy).rgb;
float3 Skins = Colour.SampleGrad(ColourSampler, UV, Ux, Uy).rgb * lerp(float3(0.62, 0.62, 0.64), float3(1.22, 1.18, 1.12), Corner.b);
float2 Bump = Normals.SampleGrad(NormalsSampler, UV, Ux, Uy).rg * 2 - 1;
float3 Px = DDX(Where), Py = DDY(Where), Nn = normalize(N), A = cross(Py, Nn), B = cross(Nn, Px);
if (Back < 0) Nn = -Nn;
float3 T = A * Ux.x + B * Uy.x, S = A * Ux.y + B * Uy.y;
float Most = sign(dot(Px, A)) / sqrt(max(max(dot(T, T), dot(S, S)), 0.0000000001));
Skin = normalize((T * Bump.x + S * Bump.y) * Most + Nn * sqrt(saturate(1 - dot(Bump, Bump))) + Nn * 0.0001);
// WORN EDGES RUBBED BRIGHT, broken up by the picture's own roughness.
float Worn = Corner.g * smoothstep(0.35, 0.75, Of.g);
Skins = lerp(Skins, lerp(float3(0.165, 0.128, 0.092), float3(0.27, 0.265, 0.26), Of.b), 0.62 * Worn) * Of.r;
Rough = Of.g - 0.16 * Worn * Of.b;
Metal = Of.b;
float Dots = InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8);
Cover = Told.x > Dots ? 0 : 1;
Glow = Skins * Lift * (1 - 0.7 * Of.b);
return Skins;
"""
#: UNDYED HIDE is the inner side of leather, so that the loose ends are seen on a dark body.
PALE = (0.21, 0.165, 0.115)
LEATHER_SKIN = SKIN.replace("Metal = Of.b;", "if (Back < 0) Skins = float3(%s, %s, %s) * lerp(0.55, 1.1, saturate(Of.g * 2 - 0.9)) * Of.r;\nMetal = Of.b;" % PALE)
#: The cut is dark and wet, red only in its depth. Red of the corner's colour says how deep.
CUT_SKIN = """
Skin = normalize(N);
Rough = 0.24;
Metal = 0;
float Dots = InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8);
Cover = Told.x > Dots ? 0 : 1;
float3 Skins = lerp(float3(0.060, 0.018, 0.013), float3(0.034, 0.0022, 0.0016), Corner.r);
Glow = Skins * Lift;
return Skins;
"""
#: THE CHALK-WHITE STRIPE lies over a body's own material (`UCataclysmBodyLayers` puts it on). Everything is measured on the body AS ITS MODEL WAS MADE,
#: before its bones move it: x to its left, z up. It slants over chest and back, and stops before the arms. It is slapped on from one side in 0.05 s, with
#: the streaks of the fingers in it, and crumbles from its edges at the end.
STRIPE = """
float Lean = 0.62, C = cos(Lean), S = sin(Lean);
float Across = (P.z - Middle) * C + P.x * S, Along = P.x * C - (P.z - Middle) * S;
float A = Noise.Sample(NoiseSampler, float2(Along, P.y) / 31 + 0.2).r, B = Noise.Sample(NoiseSampler, float2(Along * 0.12, Across + P.y * 0.3) / 7).r;
float Crumbs = Noise.Sample(NoiseSampler, float2(Along + P.y, Across) / 5.5).r;
float Goes = saturate((Now - Ends) / 0.5), Comes = saturate((Now - From) / 0.05);
// ITS EDGE IS ROUGH, and at the end eats its way inward.
float In = WideCm * 0.5 * (1 - 1.15 * Goes) - abs(Across) + ((A - 0.5) * 0.36 + (Crumbs - 0.5) * 0.24 * (1 + 2 * Goes)) * WideCm;
float On = smoothstep(0.0, 0.1 * WideCm, In) * step((Along + Half) / max(2.4 * Half, 1), Comes * 1.05);
On *= smoothstep(Half, Half * 0.86, abs(P.x)) * (Now < From ? 0 : 1);
// THE FINGERS LEFT STREAKS, and where the body is worn it shows through.
Cover = On * lerp(0.35, 0.94, smoothstep(0.30, 0.55, B * 0.75 + Crumbs * 0.35)) * (Goes > 0 ? step(Goes, 0.2 + Crumbs * 1.1) : 1);
Skin = normalize(N);
Rough = 0.97;
Metal = 0;
float3 Skins = lerp(float3(0.215, 0.205, 0.185), float3(0.390, 0.378, 0.350), Crumbs);
Glow = Skins * Lift;
return Skins;
"""
STRIPE_NUMBERS = {"Middle": 128.0, "Half": 19.0, "WideCm": 7.0, "From": 0.0, "Ends": 1.0e9, "Lift": 0.02}
#: BRACED GUARD: a layer over the player's own shield. Its dents lie where these are, across and up as a share of the shield's half, with their size as a
#: share of its narrower half. Worked out in the shield's own measures, because that model belongs to a pack and nothing of it is made here.
DENTS = """
const float3 Where_[6] = {float3(-0.24, 0.30, 0.30), float3(0.33, 0.06, 0.25), float3(-0.10, -0.34, 0.28), float3(0.20, 0.46, 0.20),
                          float3(-0.46, -0.04, 0.21), float3(0.36, -0.36, 0.23)};
float2 Half_ = max(float2(Wide, High), 1.0);
float3 From_ = P - Middle;
float2 At = float2(dot(From_, Across), dot(From_, Up));
float A = Noise.Sample(NoiseSampler, At / 47 + 0.3).r, B = Noise.Sample(NoiseSampler, At / 9 + 0.7).r;
float Bowl = 0, Rim = 0;
float2 Leans = 0;
[loop] for (int i = 0; i < 6; ++i)
{
    if (i + 0.5 > Dents) break;
    float2 Off = (At - Where_[i].xy * Half_) / (min(Half_.x, Half_.y) * Where_[i].z) + (float2(A, B) - 0.5) * 0.35;
    float Far = length(Off), In = saturate(1 - Far * Far);
    Bowl = max(Bowl, In);
    Leans += Off * 4 * In;
    Rim = max(Rim, smoothstep(0.80, 0.97, Far) * smoothstep(1.16, 1.00, Far));
}
// THE METAL IS DRIVEN IN: it leans toward the middle of each dent, and its edge is scraped bare.
Skin = normalize(N - 0.55 * (AcrossW * Leans.x + UpW * Leans.y));
Cover = saturate(max(smoothstep(0.02, 0.30, Bowl) * 0.82, Rim * lerp(0.35, 0.9, B)));
Rough = lerp(0.52, 0.30, Rim);
Metal = 0.85;
float3 Skins = lerp(lerp(float3(0.16, 0.15, 0.14), float3(0.07, 0.065, 0.06), Bowl), float3(0.50, 0.48, 0.45), Rim) * lerp(0.75, 1.15, B);
Glow = Skins * Lift;
return Skins;
"""
DENTS_NUMBERS = {"Wide": 40.0, "High": 40.0, "Dents": 0.0, "Lift": 0.03}
DENTS_WAYS = {"Middle": (0.0, 0.0, 0.0), "Across": (1.0, 0.0, 0.0), "Up": (0.0, 0.0, 1.0)}
#: The sign: the models it is put on, what moves it, its skin, whether both sides are drawn.
SIGNS = {"Plates": (("PlatesIron", "PlatesHide", "PlatesShell"), PLATES, SKIN, False), "Earth": (("EarthShin", "EarthThigh"), EARTH, SKIN, False),
         "Iron": (("IronBolt", "IronStake", "IronSpike"), IRON, SKIN, False), "Leather": (("LeatherEnds",), WOUND_LEATHER, LEATHER_SKIN, True),
         "Cloth": (("BannerStrips",), WOUND, SKIN, True),
         "Cut": (("OpenCut",), CUT, CUT_SKIN, False)}
#: And what is no sign: the same four things for each.
GEAR = {"RoundShield": (("RoundShield",), ROUND_SHIELD, SKIN, True), "Blade": (("ThrownSword",), BLADE, SKIN, False), "Bolt": (("StuckBolt",), BOLT, SKIN, False), "Ring": (("RingOfShields",), RING, SKIN, False),
        "Heap": (("Heap",), HEAP, SKIN, False)}
ALL = SIGNS | GEAR
#: Room round each model, in cm, so that what its material moves is not left out at the screen's edge. The same for every look made of models.
REACH = 600
#: What the moving words and the skins are handed, and what they give besides what they return.
MOVE_ASKS = {"Piece": 2, "HangXY": 2, "HangZ": 2, "When": 3, "Shape": 3, "Now": 1, "BornAt": 1, "ClosesAt": 1, "Closing": 1, "See": 1, "P": 3, "Fall": 3,
             "East": 3, "N": 3}
MOVE_GIVES = {"Bent": 3, "Told": 4}
SKIN_ASKS = {"N": 3, "Told": 4, "UV": 2, "Lift": 1, "Corner": 3, "Where": 3, "Back": 1}
SKIN_PICTURES = ("Colour", "Normals", "Mask")
SKIN_GIVES = {"Glow": 3, "Skin": 3, "Rough": 1, "Metal": 1, "Cover": 1}
