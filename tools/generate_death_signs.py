"""Build the dry materials of Death's signs and put them on their models. Runs inside the editor, from Unreal 5.9 on:

    python tools/run_editor_python.py --allow-rendering tools/generate_death_signs.py

NOT RUN YET (2026-12-23). `--allow-rendering` is required from 5.9: without a renderer it refuses to compile a material. THE MODELS COME FIRST:
`tools/models/skill_import.py` brought the first ones and their one set of pictures into `MODELS`, `tools/import_death_models.py` the twelve after them with two sets
more; without them this stops and says which is missing. It
puts its materials on copies of them in `/Game/Effects/Meshes`, so run this again after every such import.

It makes `M_Death_Body`, the rime and the grey rot laid over an enemy, `M_Death_Soul`, the same model once more, pale and pulled half out of its body,
`M_Death_Edge`, laid over the weapon in the hand, `M_Death_Copy`, a rusted copy of that weapon, and for every sign in `SIGNS` its material `M_Death_*`, and replaces
what it built before. The game is to place the signs as it places the Void's forms: each is told once when it comes, how long it lasts and how
large it is, and its material works out the rest from the time. The seven numbers are the same: late, seconds, its own number, length, size,
bend, see through.

WHAT THE MODELS SAY (`tools/models/death_shapes.py`): the second picture place holds how far a corner is from the fixed end, and the number of
its piece plus a random share. All pieces of one model lie at the same place, and the material moves them apart. The third picture is
roughness, shade and COVER, where there is cloth at all.

DRY AND DULL, the opposite of the Void's wet black: rough, no highlight, no light of its own. A little of its own colour is added (`Lift`), so
that bone and linen are still seen on a dark floor. There is no blue in them: the cold light belongs to eyes, edges and souls.

NOTHING FADES AS A WHOLE. A bone sinks back, joint after joint; linen lets go of the arm, falls and goes to threads.
"""
from __future__ import annotations

import json
import os
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
from generate_ground_looks import MESHES, NEVER, ONE, THREE, code, replace  # noqa: E402

FOUR, TWO = unreal.CustomMaterialOutputType.CMOT_FLOAT4, unreal.CustomMaterialOutputType.CMOT_FLOAT2
SCALARS = {"BornAt": 0.0, "ClosesAt": NEVER, "Lift": 0.10}
MODELS, PICTURES = "/Game/Models/DeathThings", "T_Death_Things_"
#: THE TWELVE MODELS OF 2026-12-24 wear two sets of pictures of their own. Their third picture says it in another order: red is shade, green is roughness, blue is
#: cover in the second set and metal, which is not read, in the first. AND THEIR SECOND ROW STANDS UPRIGHT IN THE FILE: the importer turns every row over, which the
#: older models were written for and these were not.
ARMS, REACHES, GRASPS, FARS = "T_Death_Arms_", "T_Death_Reach_", "T_Death_Grips_", "T_Death_Far_"
THIRD = {PICTURES: "rough_shade_cover", ARMS: "shade_rough_metal", REACHES: "shade_rough_cover", GRASPS: "shade_rough_cover", FARS: "shade_rough_cover"}
WEARS = {"Toll": ARMS, "Stone": ARMS, "Slab": ARMS, "Slab_Broken": ARMS, "Ridge": ARMS,
         "Dead_Arm": REACHES, "Dead_Hand": REACHES, "Wraith": REACHES, "Icicles": REACHES,
         "Stalks": GRASPS, "Print": GRASPS, "Vial": GRASPS, "Lash": GRASPS, "Grasp": GRASPS, "Collar": GRASPS,
         "Reach": FARS, "Reaper": FARS, "Nail": FARS, "Candle": FARS, "Crow": REACHES}
UPRIGHT = """
Piece.y = 1 - Piece.y;
"""

#: HOW FAR THROUGH ITS LIFE IT IS. `When` is how late it comes, how long it lasts and its own number; 0 lasts until it is closed.
AGE = """
const float ClosingSeconds = 0.45;
float t = Now - BornAt - When.x;
float Left = min(When.y > 0 ? When.y - t : 1e9, ClosesAt + ClosingSeconds - Now);
float Seed = When.z;
"""
#: BONES BREAK OUT OF THE FLOOR JOINT AFTER JOINT along X. Each joint has a place of its own and is pushed up a little too far and back; each bone lies
#: straight between two joints. The first joint stays under the floor, the last is the point. `Shape` is the way's length, a bone's
#: thickness, and how high the point stands, in cm.
RISE = AGE + """
float k = min(floor(Piece.y), 2);
const float Heights[4] = {-0.22, 0.62, 0.30, 1.0};
float3 Joint[2];
[loop] for (int i = 0; i < 2; ++i)
{
    int j = (int)k + i;
    float3 Lot = frac(sin(float3(j * 12.9 + Seed * 78.2, j * 39.3 + Seed * 11.1, j * 73.1 + Seed * 45.7)) * 43758.5453) - 0.5;
    float r = saturate((t - 0.045 * j) / 0.08) - 1;
    float Up = (1 + 2.4 * r * r * r + 1.4 * r * r);
    float High = Heights[j] * Shape.z * (1 + 0.3 * Lot.x);
    Joint[i] = float3((j + (j == 3 ? 0.0 : 0.35 * Lot.y)) * Shape.x / 3, Lot.z * 0.16 * Shape.x * (j == 3 ? 0.0 : 1.0), lerp(-1.6 * Shape.y, High, Up));
}
float3 Way = Joint[1] - Joint[0];
float Long = max(length(Way), 1);
float3 D = Way / Long, Beside = normalize(cross(float3(0, 0, 1), D)), Above = cross(D, Beside);
// THE LAST ONE IS BROKEN OFF and runs out into a point with splinters.
float Point = k > 1.5 ? saturate((P.x - 45) / 55) : 0, Fat = Shape.y / 6.5 * (1 - 0.12 * k), Splits = sin(atan2(P.y, P.z) * 3 + Seed * 40);
// THE HEADS KEEP THEIR LENGTH when the shaft is drawn long, so that they stay round.
float Shaft = saturate((P.x - 12) / 76);
float At = P.x < 12 ? P.x * Fat : P.x > 88 ? Long - (100 - P.x) * Fat : lerp(12 * Fat, Long - 12 * Fat, Shaft);
At += Point * Point * (4 + 9 * Splits) * Fat;
// IT TREMBLES as it breaks through and then stands quite still.
float Shake = 1.6 * exp(-14 * max(t - 0.045 * k, 0)) * sin(Now * 90 + k * 2);
float3 To = Joint[0] + D * At + (Beside * (P.y * (1 - 0.82 * Point) + Shake) + Above * P.z * (1 - 0.82 * Point)) * Fat;
// IT CRUMBLES FROM THE POINT BACK, and what crumbles falls.
float Gone = saturate((0.42 - 0.10 * (2 - k) - Left) / 0.22);
To.z -= 490 * pow(Gone * 0.22, 2);
Bent = D * N.x + Beside * N.y + Above * N.z;
Told = float4(See, t, Gone, To.z);
return To - P;
"""
#: STRIPS OF LINEN HANG FROM AN ARM that lies along X. They fall open from above, swing slowly, each to its own beat, and lag behind the
#: arm the more the further down they are. THE ARM TURNS WITH ITS BONE AND THE LINEN STILL HANGS TO THE FLOOR: `Fall` and `East` are the world's down and
#: its X, seen from the model. `Shape` is their length, their width, and how far they lean toward the world's Y, in radians.
HANG = AGE + """
float k = min(floor(Piece.y), 2), Across = P.x / 10, Down = Piece.x;
float3 Lot = frac(sin(float3(k * 12.9 + Seed * 78.2, k * 39.3 + Seed * 11.1, k * 73.1 + Seed * 45.7)) * 43758.5453) - 0.5;
float Open = saturate((t - 0.05 * k) / 0.3);
Open = Open * Open * (3 - 2 * Open);
float Long = Shape.x * (0.85 + 0.7 * Lot.x) * lerp(0.12, 1, Open), Wide = Shape.y * (0.85 + 0.5 * Lot.y);
// IT FALLS OPEN AND SWINGS ON, less and less; after that only the air moves it.
float Swing = 0.55 * exp(-2.6 * max(t, 0)) * sin(7.5 * t + k) + 0.13 * sin(Now * 1.7 + Seed * 6.28 + k * 2.1) + Shape.z;
float3 Here = 0, Step = 0;
// WHICH WAY A STRIP FACES IS FIXED IN THE ROOM and not taken from the arm: of an arm that hangs nearly straight down, as at rest, no level
// direction could be taken that does not jump as it swings.
float3 Up = -normalize(Fall), Level = normalize(East), Square = cross(Up, Level);
float Lean = 0, Side = 0;
// THE GAME'S CAMERA LOOKS STEEPLY DOWN FROM -X, so strips that hang straight down lie behind the arm that carries them. A draught holds them toward
// the camera, each in another direction, and they turn their width to it.
const float Fans = 1;
const int Steps = 8;
[loop] for (int i = 0; i < Steps; ++i)
{
    float u = (i + 0.5) / Steps * Down;
    Lean = Swing * (0.35 + 0.65 * u) + 0.30 * u * sin(Now * 3.1 - 5 * u + Seed * 9 + k * 1.3) + Fans * 0.5 * (k - 1) * Open;
    Side = 0.10 * sin(Now * 1.3 + k * 2.6 + Seed * 4 - 2 * u) - Fans * 0.6 * Open;
    Step = float3(sin(Side), sin(Lean) * cos(Side), -cos(Lean) * cos(Side));
    Here += Step * Long * Down / Steps;
}
// IT TWISTS toward its lower end and is bent across like a gutter.
float Twist = Fans * 1.3 + (0.5 + Lot.x) * 1.1 * Down + 0.25 * sin(Now * 1.1 + k * 3) * Down;
float3 Flat = normalize(float3(cos(Twist), sin(Twist), 0)), Out = normalize(cross(Flat, Step));
// AT ITS END it lets go of the arm and falls.
float Gone = saturate((ClosingSeconds - Left) / ClosingSeconds);
float3 To = Here + Flat * Across * Wide + Out * (0.06 * Wide * (1 - 4 * Across * Across)) - float3(0, 0, 1) * 490 * pow(Gone * ClosingSeconds, 2);
To = float3((k - 1) * Shape.y * 1.25 + Lot.z * 6, 0, 0) + Level * To.x + Square * To.y + Up * To.z;
Bent = normalize(Out + Flat * 0.45 * Across);
Bent = Level * Bent.x + Square * Bent.y + Up * Bent.z;
Told = float4(See, t, Down, Gone);
return To - P;
"""
#: A BURIAL CLOTH LIES OVER A BODY or over nobody: over the head, down from the shoulders in folds, and what is longer than the body is tall lies
#: round its feet. `Shape` is how far the hem reaches when it lies flat, how tall the body is, and what it does: 0 drops empty, 1 rises over
#: the user and is thrown off to the user's left. THE HEM REACHES AS FAR AS IT CUTS, for any area.
DRAPE = AGE + """
bool Rises = Shape.z > 0.5;
float Reach = Shape.x, Off = 0, Top = 0;
if (Rises)
    Top = Shape.y * lerp(0.55, 1.03, smoothstep(0.0, 0.16, t));
else
    Top = Shape.y * (1 - pow(saturate(t / 0.26), 2));
float2 Flat = P.xy / 100;
float3 Spot[3];
[loop] for (int i = 0; i < 3; ++i)
{
    float2 q = Flat + (i == 1 ? float2(0.03, 0) : i == 2 ? float2(0, 0.03) : float2(0, 0));
    float Far = max(length(q), 0.0001), Turn = atan2(q.y, q.x);
    // THE HEM LIES IN A CIRCLE, though the cloth is square: it is to show how far the blow goes.
    float Along = Reach * lerp(max(abs(q.x), abs(q.y)), Far * 0.83, 0.25);
    float Crumples = 0.5 + 0.5 * sin(q.x * 9 + 2.2 * sin(q.y * 5 + Seed * 7)) * sin(q.y * 8 + 2.5 * sin(q.x * 4.3 + Seed * 11));
    float2 Way = q / Far;
    // OVER THE HEAD, over the shoulders, then nearly straight down.
    float Head = min(Along, 12), Neck = clamp(Along - 12, 0, 30), Hangs = max(Along - 42, 0);
    float Out = Head + Neck * 0.52 + Hangs * 0.13, Down = Head * 0.25 + Neck * 0.85 + Hangs * 0.99;
    float Folds = smoothstep(16, 80, Down);
    Out += Folds * (5.5 * sin(Turn * 6 + Seed * 6.3) + 2.5 * sin(Turn * 13 + Seed * 21) + 2.0 * sin(Now * 5 + Turn * 3));
    // WHAT IS LONGER THAN THE BODY lies on the floor, crumpled.
    float Lies = max(Down - max(Top - 1.5, 0), 0);
    Out += Lies * 0.84;
    float Heap = min(Lies, 20) * 0.55 * Crumples * lerp(1, 0.7, saturate(t * 2));
    Out += min(Lies, 20) * 0.5 * (Crumples - 0.5);
    float High = max(Top - Down, 1.5) + Heap;
    if (Rises)
    {
        // THE HAND TAKES THE TOP FIRST and the hem follows. It opens over the floor beside the user.
        float g = saturate((t - 0.2 - 0.10 * Far) / 0.34), e = g * g * (3 - 2 * g);
        High = lerp(High, 1.5 + 20 * Crumples * (1 - 0.6 * Far), e * e) + 34 * sin(3.14159 * g) * (1 - 0.4 * Far);
        Out = lerp(Out, Along * (0.36 + 0.08 * Crumples), e);
        Spot[i] = float3(Way * Out, High) - float3(0, 1, 0) * e * (70 + 0.35 * Reach);
        Off = max(Off, e);
    }
    else
        Spot[i] = float3(Way * Out, High);
}
Bent = normalize(cross(Spot[1] - Spot[0], Spot[2] - Spot[0]) + float3(0, 0, 0.0001)) * (N.z < 0 ? -1 : 1);
Told = float4(See, t, max(abs(Flat.x), abs(Flat.y)), saturate((ClosingSeconds - Left) / ClosingSeconds));
return Spot[0] - P;
"""
#: THE WRAITH KNIFE points along X. Its blade is drawn as it is and trembles a little. `Shape` is its length.
FLY = AGE + """
float Large = Shape.x / 70, Roll = 0.22 * sin(Now * 23 + Seed * 6.3), c = cos(Roll), s = sin(Roll);
float3 To = float3(P.x, P.y * c - P.z * s, P.y * s + P.z * c) * Large;
Bent = float3(N.x, N.y * c - N.z * s, N.y * s + N.z * c);
// HOW NEAR THE EDGE: the back of the blade is never farther from its middle than 2 cm, the edge up to 5.7.
Told = float4(See, t, P.x > -7 ? saturate((abs(P.y) - 2.3) / 2.6) : 0, saturate((ClosingSeconds - Left) / ClosingSeconds));
return To - P;
"""
#: A SOUL FLIES along X, face first, with torn linen streaming behind it. Its strips are pieces 1 and more, fixed at the edge of the face. `Shape.x` is how
#: long it is with its linen. IT IS THE ONE SIGN THAT HOVERS: it rises and sinks as it goes, so that it is not read as something thrown.
SOUL_FLIES = AGE + """
float k = floor(Piece.y), Down = k > 0.5 ? Piece.x : 0, Large = Shape.x / 100, Gone = saturate((ClosingSeconds - Left) / ClosingSeconds);
float Out = saturate(t / 0.22);
Out = Out * Out * (3 - 2 * Out);
float A = Now * 7.5 - Down * 5.5 + k * 1.7 + Seed * 6.3;
float3 To = P;
// THE LINEN BEATS in the wind of its flight, the more the nearer its loose end, and is drawn out as it sets off.
To += float3(-22 * Down * Out, 9 * sin(A), 7 * cos(A * 0.83 + k)) * Down * (0.5 + 0.8 * Down);
To = To * Large * lerp(0.35, 1, Out);
// THE HEAD TURNS a little to either side, as one that seeks.
float Turns = 0.20 * sin(Now * 2.6 + Seed * 9), c = cos(Turns), s = sin(Turns);
To = float3(To.x * c - To.y * s, To.x * s + To.y * c, To.z + 5 * sin(Now * 3.3 + Seed * 5));
Bent = float3(N.x * c - N.y * s, N.x * s + N.y * c, N.z);
Told = float4(See, t, k > 0.5 ? 1 + Down : 0, Gone);
return To - P;
"""
#: AN ENEMY'S SHADOW TURNS ON THE FLOOR LIKE THE HAND OF A CLOCK, in beats, comes to a stop along X and cuts. Its middle is under the enemy. `Shape`
#: is its length, its width, and when it stops; 0 stands there at once and only cuts. IT IS THE SHADOW OF A BODY: feet, shoulders, head, and beyond
#: them a point.
HOUR = AGE + """
float u = saturate((P.x + 100) / 200), v = P.y / 100;
float Turns = Shape.z > 0 ? saturate(t / Shape.z) : 1, Beat = Turns * 10;
// EACH BEAT WAITS AND THEN JUMPS, and the last ones come faster, so that it is seen to stop.
float Went = min((floor(Beat) + smoothstep(0.45, 0.9, frac(Beat))) / 10, 1);
float Angle = -5.4 * (1 - Went) * (Seed > 0.5 ? 1 : -1), c = cos(Angle), s = sin(Angle);
float Broad = lerp(0.45, 1, smoothstep(0.02, 0.22, u)) * lerp(1, 0.34, smoothstep(0.36, 0.44, u));
Broad = u > 0.44 ? lerp(0.34, 0.62, sin(3.14159 * saturate((u - 0.44) / 0.18))) * (1 - smoothstep(0.60, 1.0, u)) + 0.02 : Broad;
float Long = Shape.x * lerp(0.45, 1, smoothstep(0, 0.5, Turns));
float2 Lies = float2(u * Long, v * Broad * Shape.y * 0.5);
Bent = float3(0, 0, N.z < 0 ? -1 : 1);
// SINCE IT STOPPED, and how far out.
Told = float4(See, t, u, t - Shape.z);
return float3(Lies.x * c - Lies.y * s, Lies.x * s + Lies.y * c, 1.4) - P;
"""
#: A BONY ARM BREAKS OUT of a trap or a gadget, strikes once along X with what it holds, and falls apart. `HEWS` is its turn, which the weapon in its
#: fist has too: `A` runs up the arm, `B` along the weapon. It is up 0.10 seconds after it began and has struck at 0.21. `Shape.x` is its length.
#: `Kind` 1 IS A PALE HAND BESIDE THE USER'S: it stabs along X, the blade along the arm, and is gone at once. `Kind` 2 comes up through the floor and holds
#: what stands at its place until it is closed, then goes down again.
HEWS = """
float Large = Shape.x / 116, Hew = pow(saturate((t - 0.10) / 0.11), 2), After = max(t - 0.21, 0);
bool Stabs = Kind > 0.5 && Kind < 1.5, Holds = Kind > 1.5;
float Angle = Stabs ? lerp(-0.35, 0.28, Hew) : Holds ? 0.62 + 0.05 * sin(t * 31 + Seed * 9) : lerp(1.95, 0.30, Hew) + 0.16 * sin(After * 46) * exp(-After * 16);
float c = cos(Angle), s = sin(Angle);
float3 A = float3(c, 0, s), B = float3(s, 0, -c), Grip = A * 111 * Large - float3(0, 0, (1 - smoothstep(0.0, 0.10, t)) * Shape.x);
Grip = Stabs ? A * (111 * Large - 62 * (1 - Hew) - 40 * smoothstep(0.30, 0.42, t)) : Grip;
Grip = Holds ? -A * Shape.x * (1 - smoothstep(0.0, 0.16, t) * smoothstep(0.05, 0.40, Left)) : Grip;
float Since = Holds ? 0 : max(t - (Stabs ? 0.30 : 0.42), 0), Drops = Stabs ? 0 : Since, Gone = saturate(Since / (Stabs ? 0.12 : 0.45));
"""
#: `Shape.y` is how high over the floor it comes out, `Shape.z` its kind.
ARM = AGE + "float Kind = Shape.z;" + HEWS + """
// ITS BONES LET GO OF EACH OTHER, the fingers first, and lie where they fall.
float k = floor(Piece.y);
float3 Lot = frac(sin(float3(k * 12.9 + Seed * 78.2, k * 39.3 + Seed * 11.1, k * 73.1 + Seed * 45.7)) * 43758.5453);
float Falls = max(Drops - (k < 3 ? 0.06 : 0) - 0.05 * Lot.x, 0);
float3 To = A * (P.x - 111) * Large + float3(0, 1, 0) * P.y * Large + B * P.z * Large + Grip;
To += float3((Lot.x - 0.5) * 90, (Lot.y - 0.5) * 120, 0) * Falls;
To.z = max(To.z - 490 * Falls * Falls, min(To.z, 2 + 3 * Lot.z - Shape.y));
Bent = A * N.x + float3(0, 1, 0) * N.y + B * N.z;
// A PALE ONE HAS NO SHOULDER: it is eaten away toward the elbow.
Told = float4(See, t, Stabs ? 1 : 0, Stabs ? max(Gone, 0.8 * saturate(1 - P.x / 55)) : saturate((Since - 0.15) / 0.35));
return To - P;
"""
#: THE COPY OF THE WEAPON IN ITS FIST, on the weapon's own model. `Shape.y` is where the hand holds that, `Shape.z` how many times as large it is drawn,
#: below nought when its striking end is the lower one. Its own number says which of its two sides is the wide one, and from 1 on that the hand stabs.
COPY = AGE + "float Kind = Seed >= 1 ? 1 : 0;" + HEWS + """
float Up = (P.z - Shape.y) * Shape.z, Size = abs(Shape.z);
bool Across = frac(Seed) < 0.5;
float2 Sides = Across ? P.xy : P.yx, Way = Across ? N.xy : N.yx;
float3 Along = Stabs ? A : B, Flat = Stabs ? -B : A;
float3 To = Grip + Along * Up + Flat * Sides.x * Size + float3(0, 1, 0) * Sides.y * Size - float3(0, 0, 490 * Drops * Drops);
Bent = Along * N.z * sign(Shape.z) + Flat * Way.x + float3(0, 1, 0) * Way.y;
Told = float4(See, t, Stabs ? 1 : 0, Gone);
return To - P;
"""
#: A STRING OF LARGE OLD BONES drops over a head and rattles round the neck. `Shape` is how wide its ring is, how many hundredths of their size its bones
#: have, and 1 for one that is pulled tight and drags its wearer along X. `Piece.x` says where on the ring a corner hangs.
STRING = AGE + """
float Turn = 6.28318 * Piece.x, k = floor(Piece.y), Pulls = Shape.z > 0.5 ? smoothstep(0.0, 0.12, t) : 0;
// THE MODEL'S OWN RING runs the other way round here than it was made, because the engine turns Y over.
float3 Dir = float3(cos(Turn), -sin(Turn), 0), Own = (P - Dir * 22.5) * Shape.y / 100;
// IT DROPS OVER THE HEAD, wide, and closes round the neck.
float Falls = 1 - saturate(t / 0.24);
Falls *= Falls;
// IT RATTLES IN FITS: hard, then less, then still until the next.
float Fit = exp(-5.5 * frac(t / 0.85)), Jumps = Fit * abs(sin(Now * 36 + k * 2.4 + Seed * 6.3));
// EACH BONE SWINGS OUTWARD on the string by as much as it hangs down. Pulled tight, all of them fly forward.
float Hangs = max(-Own.z, 0);
Own += Dir * Hangs * 0.55 * Jumps + float3(1, 0, 0) * Hangs * 0.9 * Pulls + float3(0, 0, 1) * (Hangs * (0.12 * Jumps + 0.55 * Pulls) + 1.5 * Jumps);
float Gone = saturate((ClosingSeconds - Left) / ClosingSeconds);
float3 To = Dir * Shape.x * 0.5 * (1 + 0.7 * Falls) * (1 - 0.14 * Pulls) + Own + float3(0, 0, 38) * Falls;
// THE STRING TEARS and the bones fall, each a little outward.
To += Dir * 34 * Gone * frac(k * 0.37 + 0.4) - float3(0, 0, 490) * pow(Gone * ClosingSeconds, 2);
Bent = N;
Told = float4(See, t, 0, Gone);
return To - P;
"""
#: DEAD GRASS shoots up out of the floor. `Shape` is how tall it gets, in cm, how many hundredths of its width it has, and how much later than
#: the first tuft the axe reaches this one. `Mown.x` is the time at which the axe begins, `Mown.y` how high the stubble stands.
GRASS = AGE + """
float Up = saturate(t / 0.22);
Up = 1 + 1.9 * pow(Up - 1, 3) + 0.9 * pow(Up - 1, 2);
float Tall = Shape.x * (0.82 + 0.36 * Seed) * Up, Gone = saturate((ClosingSeconds - Left) / ClosingSeconds), Since = Now - Mown.x - Shape.z;
// THE AIR MOVES IT, the more the higher; and the axe's own wind bends what it has not reached yet.
float Wind = 1.6 * sin(Now * 1.9 + Seed * 21) + 0.8 * sin(Now * 4.7 + Seed * 40) + (Since < 0 && Since > -0.12 ? 9 * (1 + Since / 0.12) : 0);
float3 To = float3(P.xy * Shape.y / 100, P.z / 42 * Tall) + float3(Wind * Piece.x * Piece.x, 0.6 * Wind * Piece.x * Piece.x, 0);
Bent = N;
// WHAT STANDS OVER THE CUT is gone; the falling stalks are an effect.
Told = float4(See, t, Since > 0 ? P.z / 42 * Tall - Mown.y : -1, Gone);
return To - P;
"""
#: A RUSTED CHAIN out of a grave to a hand, along X. Every metre is a piece. `Shape` is how long this piece is, how long the whole chain, and
#: where on it this piece begins: it stands there. It flies out slack, snaps tight, and is hauled in, link after link.
CHAIN = AGE + """
float Long = max(Shape.y, 1), Hauled = 46 * smoothstep(0.26, 0.8, t);
// A HOOK POINTS AWAY FROM THE HAND, so its length is given below nought and it is hauled backward.
float Way = Shape.x < 0 ? -1 : 1, At = Shape.z + P.x / 100 * Shape.x + Hauled, u = saturate(At / Long);
float Taut = smoothstep(0.08, 0.26, t), Trembles = 3.2 * exp(-9 * max(t - 0.26, 0)) * sin(Now * 70) * smoothstep(0.24, 0.28, t);
float Sags = Long * 0.16 * (1 - Taut) + 1.5, Gone = saturate((ClosingSeconds - Left) / ClosingSeconds);
float3 To = float3((At - Shape.z) * Way, P.y, P.z) + float3(0, 0, 4 * u * (1 - u)) * (Trembles - Sags) - float3(0, 0, 490) * pow(Gone * ClosingSeconds, 2);
Bent = N;
// SEEN ONLY BETWEEN THE GRAVE AND THE HAND, and it comes out of the grave.
Told = float4(See, t, At < 0 || At > Long || At > Long * saturate(t / 0.14) ? 1 : 0, Gone);
return To - P;
"""
#: A COFFIN THAT STICKS OUT OF BROKEN EARTH, or its lid. It is pushed out along its own height, stops with a jolt, and sinks back. `Shape.x` is from how
#: deep it comes, `Shape.y` how many hundredths of its size it has.
COFFIN = AGE + """
float r = saturate(t / 0.24) - 1, Up = 1 + 2.2 * r * r * r + 1.2 * r * r;
float Sinks = saturate((ClosingSeconds - Left) / ClosingSeconds);
float3 To = P * Shape.y / 100;
// IT SHAKES as the earth lets go of it, and again as it takes it back.
To.xy += 1.4 * sin(Now * float2(83, 97) + Seed * 9) * (exp(-11 * t) + 0.8 * Sinks);
To.z -= Shape.x * (1 - Up + Sinks * Sinks);
Bent = N;
Told = float4(See, t, 0, To.z);
return To - P;
"""
#: A RUSTED BELL HANGS FROM A NECK and swings, less by itself and more as its wearer moves. `Shape.y` is how many hundredths of its size it has.
BELL = AGE + """
float A = 0.34 * sin(Now * 5.1 + Seed * 6.3) + 0.12 * sin(Now * 11.3), B = 0.22 * sin(Now * 4.3 + Seed * 11), Gone = saturate((ClosingSeconds - Left) / ClosingSeconds);
float ca = cos(A), sa = sin(A), cb = cos(B), sb = sin(B);
float3 To = P * Shape.y / 100, Its = N;
To = float3(To.x * ca - To.z * sa, To.y, To.x * sa + To.z * ca);
Its = float3(Its.x * ca - Its.z * sa, Its.y, Its.x * sa + Its.z * ca);
To = float3(To.x, To.y * cb - To.z * sb, To.y * sb + To.z * cb) - float3(0, 0, 490) * pow(Gone * ClosingSeconds, 2);
Bent = float3(Its.x, Its.y * cb - Its.z * sb, Its.y * sb + Its.z * cb);
Told = float4(See, t, 0, Gone);
return To - P;
"""
#: TORN EARTH ON THE FLOOR, without depth: the burial cloth laid flat. `Shape` is its length and width in cm and what it is: 0 a grave, black in its
#: middle with a rim of broken earth, 1 ground frozen black, 2 a heap, 4 dead ground (Gravebell's),
#: 5 the broken earth alone, round a pit that has depth. WHAT IT COVERS is as long and as wide as it is asked for; the cloth is a quarter larger.
EARTH = AGE + """
float2 q = P.xy / 100;
Bent = float3(0, 0, N.z < 0 ? -1 : 1);
float High = 1.2;
if (Shape.z > 1.5 && Shape.z < 2.5)
{
    // A HEAP is the same sheet raised in the middle, a sixth as high as it is wide. It rises as it comes and falls flat as it ends.
    float2 v = q * 1.25;
    float In = saturate(1 - dot(v, v)), Tall = Shape.y / 6 * saturate(t / 0.18) * (1 - saturate((ClosingSeconds - Left) / ClosingSeconds * 1.6));
    High += Tall * In * In;
    Bent = Bent.z * normalize(float3(4 * Tall * In * v / (0.5 * Shape.xy), 1));
}
// WHAT THE PIXELS NEED: which kind and how narrow in one number, how far it has closed and its own number in another.
Told = float4(See, t, floor(Shape.z + 0.5) + 0.98 * saturate(Shape.y / max(Shape.x, 1)), floor(Seed * 15) + 0.98 * saturate((ClosingSeconds - Left) / ClosingSeconds));
return float3(q * Shape.xy * 0.5 * 1.25, High) - P;
"""
#: GRAVEBELL: a cracked iron bell, tall as a man, that hangs from its ring. `Shape` is how far the blow reaches and how many hundredths of its size the
#: bell has. `Tolls.x` is the moment of the blow: until then it hangs at the user's right and sways back once, and then it goes through the arc from the
#: right to the left, its mouth outward and a little behind its ring. `RUNS` is `FCataclysmDeathStones::TollsInSeconds`, as in `NS_Death_Rust`.
TOLL = AGE + """
const float Half = 1.2217, Runs = 0.2;
float Since = Now - Tolls.x, u = saturate(Since / Runs), After = max(Since - Runs, 0), Large = Shape.y / 100, Waits = 1 - smoothstep(0.0, 0.3, u);
float Turn = Half * (1 - 2 * u) + 0.32 * Waits * sin(saturate(t / 0.5) * 1.5708) - 0.34 * (1 - exp(-7 * After));
float Lifted = lerp(1.08, 0.14, Waits), Lags = (1 - Waits) * (After > 0 ? 0.55 * cos(After * 9) * exp(-3 * After) : 0.55) - 0.30 * Waits * sin(t * 3.1);
float3 Dir = float3(cos(Turn), sin(Turn), 0), Side = float3(-Dir.y, Dir.x, 0);
float2x2 Tips = float2x2(cos(Lifted), -sin(Lifted), sin(Lifted), cos(Lifted)), Leans = float2x2(cos(Lags), -sin(Lags), sin(Lags), cos(Lags));
float3 Own = P * Large, Its = N;
Own.xz = mul(Tips, Own.xz);
Its.xz = mul(Tips, Its.xz);
Own.yz = mul(Leans, Own.yz);
Its.yz = mul(Leans, Its.yz);
// ITS MOUTH REACHES AS FAR AS THE BLOW DOES, whichever size that has.
float Ring = max(Shape.x - 160 * Large, 20) * lerp(1, 0.62, Waits);
float3 To = Dir * (Ring + Own.x) + Side * Own.y + float3(0, 0, Own.z + lerp(150, 208, Waits) * Large);
Bent = Dir * Its.x + Side * Its.y + float3(0, 0, Its.z);
// OUT OF DUST AND BACK INTO IT. One that nobody saw hanging there is there with the blow.
float Comes = 1 - saturate(t / (Tolls.x - BornAt < 0.06 ? 0.04 : 0.24));
Told = float4(See, t, 0, max(Comes, saturate((ClosingSeconds - Left) / ClosingSeconds)));
return To - P;
"""
#: A GRAVE SLAB CLOSES OVER THE USER and trembles, the more the nearer it is to breaking. `Shape` is how long that is, in seconds, and how many hundredths of
#: its size it has. IT IS GONE AT ONCE: its broken pieces take its place in the same moment.
LID = AGE + """
float r = 1 - saturate(t / 0.26), Large = Shape.y / 100, Shakes = 0.4 + 2.6 * pow(saturate(t / max(Shape.x, 0.1)), 2);
float3 To = P * Large;
To.x -= 170 * Large * r * r;
To.z += 20 * Large * r;
To += Shakes * float3(sin(Now * 91), sin(Now * 107 + 1), 0.8 * abs(sin(Now * 63)));
Bent = N;
Told = float4(See, t, 0, Left < ClosingSeconds ? -1 : To.z);
return To - P;
"""
#: THE SAME SLAB IN TEN PIECES, each thrown outward from the slab's middle. `Shape` is how fast outward, in cm a second, how many hundredths of its size it has, and
#: how fast upward: slowly it only cracks under a weight, fast it bursts open from below. Each piece says where its own middle is: `Piece.x` along the
#: slab, the rest of `Piece.y` across it, from the side that was at -Y in Blender and is at +Y here.
CRACKS = AGE + """
float k = floor(Piece.y), Large = Shape.y / 100, Lot = frac(sin(k * 12.9 + Seed * 78.2) * 43758.5453);
float3 Middle = float3((Piece.x - 0.5) * 85.5, (0.5 - frac(Piece.y) / 0.95) * 65.6, 4) * Large;
float3 Out = normalize(float3(Middle.xy + 0.01, 0)), About = float3(-Out.y, Out.x, 0);
float Up = Shape.z * (0.75 + 0.5 * Lot), Air = 2 * Up / 980, At = clamp(t - 0.05, 0, Air), Share = At / max(Air, 0.01);
// IT COMES TO REST A LITTLE ASLANT, and one that was thrown high has gone round once before.
float Angle = Share * (0.10 + 0.30 * frac(Lot * 7.3) + (Shape.z > 240 ? 6.28318 : 0));
float3 Own = P * Large - Middle, Its = N;
Own = Own * cos(Angle) + cross(About, Own) * sin(Angle) + About * dot(About, Own) * (1 - cos(Angle));
Its = Its * cos(Angle) + cross(About, Its) * sin(Angle) + About * dot(About, Its) * (1 - cos(Angle));
float Sinks = saturate((ClosingSeconds - Left) / ClosingSeconds), Comes = 1 - saturate(t / 0.05);
float3 To = Middle + Own + Out * Shape.x * (0.6 + 0.8 * frac(Lot * 3.7)) * At;
To.z += Up * At - 490 * At * At - Large * (24 * Sinks * Sinks + 14 * Comes);
Bent = Its;
Told = float4(See, t, 0, To.z);
return To - P;
"""
#: REQUIEM: one ridge of black earth full of old bones rolls out from the user's feet. Twenty-four pieces of one model lie in a ring, and each is moved outward along X
#: and widened, so that the ring stays shut. `Shape` is how far it goes, how high it is, and in how many seconds it is there. Then the floor closes over it.
#: THE JOINTS ARE 240 CM APART in the model, where all four ends have one shape; it reaches 9 cm past each, and that closes the ring's outer side.
#: BELOW NOUGHT its height says that this piece lies the other way round in the ring, front to back and side to side.
RIDGE = AGE + """
float Lies = Shape.y < 0 ? -1 : 1;
float3 Is = float3(P.xy * Lies, P.z);
float u = saturate(t / max(Shape.z, 0.05)), Deep = (Shape.z > 0.6 ? 0.6 : 1) * lerp(0.4, 1, u), At = lerp(50, Shape.x - 45 * Deep, u);
float Wide = 6.28318 * At / 24 / 240, Ends = saturate((t - Shape.z) / 0.32), Around = (Seed + Is.y / 240 / 24) * 6.28318;
// NOT EQUALLY HIGH ALL ROUND, and the same on both sides of every joint.
float High = abs(Shape.y) / 60 * (0.90 + 0.10 * sin(Around * 7 + 1) + 0.08 * sin(Around * 17)) * smoothstep(0.0, 0.18, u) * (1 - Ends * Ends);
float3 To = Is * float3(Deep, Wide, High);
To.x += At;
To.z += 1.5 * sin(Now * 57 + Around * 40) * (1 - Ends);
Bent = normalize(float3(N.xy * Lies, N.z) / max(float3(Deep, Wide, High), 0.05));
Told = float4(See, t, Ends, To.z);
return To - P;
"""
#: A STARVED FACE THAT SCREAMS. Its lower jaw hangs open and trembles; the corner's green says how far it goes with the jaw, blue how deep it lies in an eye. `Shape` is
#: its length, which half of it is torn away (0 none, 1 or 2; it grows whole again), and what it does: 0 floats, its linen hanging down, 1 flies, its linen behind it,
#: 2 bites, over and over. A minion's body tells it nothing, and it then is one and a half times the model.
SHADE = AGE + """
float k = floor(Piece.y), Down = k > 0.5 ? Piece.x : 0, Large = Shape.x > 0 ? Shape.x / 100 : 1.5, Gone = saturate((ClosingSeconds - Left) / ClosingSeconds);
float Flies = Shape.z > 0.5 && Shape.z < 1.5 ? 1 : 0, Bites = Shape.z > 1.5 ? 1 : 0, Spirit = Shape.y < -0.5 ? 1 : 0;
float Beat = frac(Now * 1.7 + Seed), Jaw = radians(lerp(31 + 5 * sin(Now * 23 + Seed * 9) * (0.5 + 0.5 * sin(Now * 2.3)), 36 * (1 - smoothstep(0.55, 0.68, Beat)) * smoothstep(0.0, 0.35, Beat), Bites));
Jaw *= k < 0.5 ? Paint.g : 0;
float3 To = P, Its = N;
// THE JAW TURNS about the line from ear to ear.
To.xz = float2((P.x + 3) * cos(Jaw) + (P.z + 3) * sin(Jaw), (P.z + 3) * cos(Jaw) - (P.x + 3) * sin(Jaw)) - 3;
Its.xz = float2(N.x * cos(Jaw) + N.z * sin(Jaw), N.z * cos(Jaw) - N.x * sin(Jaw));
// A RESTLESS SPIRIT'S LINEN is short, about one face long, and dark: the pale face is what is seen.
To.x = Spirit > 0.5 && k > 0.5 ? lerp(2.5, To.x, 0.62) : To.x;
float A = Now * lerp(3.4, 8.0, Flies) - Down * 5.0 + k * 1.7 + Seed * 6.3;
To += float3(lerp(16, -26, Flies) * Down, (5 + 4 * Flies) * sin(A), (4 + 3 * Flies) * cos(A * 0.83 + k) - 34 * (1 - Flies) * Down) * Down;
float Turns = 0.13 * sin(Now * 2.1 + Seed * 9) * (1 - Bites), c = cos(Turns), s = sin(Turns);
To = float3(To.x * c - To.y * s, To.x * s + To.y * c, To.z) * Large;
To.z += 4 * sin(Now * 2.7 + Seed * 5) * (1 - Bites);
Bent = float3(Its.x * c - Its.y * s, Its.x * s + Its.y * c, Its.z);
// HOW DEEP IN THE DARK: the sockets, and what lies behind the lips.
float Inside = abs(P.y) < 7.4 && abs(P.z + 12) < 3.6 ? smoothstep(10.6, 7.0, P.x) : 0;
float Torn = Shape.y > 0.5 && (Shape.y > 1.5 ? P.y : -P.y) > 17 * saturate((t - 0.08) / 0.5) ? 1 : 0;
Told = float4(See, t, k > 0.5 ? (Spirit > 0.5 ? 3 : 1 + Down) : -max(Paint.b, Inside), Gone);
Told.x = max(See, Torn);
return To - P;
"""
#: A DRY ARM OF THE DEAD shoots up out of the floor and gropes. `Shape` is how high it reaches, in cm, how far it leans toward X, in degrees, and 1 for one that
#: passes what it holds on: it swings over from behind to before it, once.
GROPES = AGE + """
float r = saturate(t / 0.20) - 1, Up = 1 + 2.2 * r * r * r + 1.2 * r * r, Sinks = saturate((ClosingSeconds - Left) / ClosingSeconds);
float Large = Shape.x / 75, h = saturate(Piece.x);
// IT BENDS AS A WHOLE, the more the higher, and its fingers close and open.
float A = h * (radians(Shape.y) + 0.20 * sin(Now * 2.7 + Seed * 6.3) + 0.11 * sin(Now * 6.1 + Seed * 17)), B = 0.18 * h * sin(Now * 2.1 + Seed * 11);
A += Shape.z > 0.5 ? h * lerp(-0.55, 0.95, smoothstep(0.10, 0.30, t)) : 0;
A += 0.55 * smoothstep(0.72, 1.0, h) * (0.5 + 0.5 * sin(Now * 3.3 + Seed * 9));
float ca = cos(A), sa = sin(A), cb = cos(B), sb = sin(B);
float3 To = P * Large, Its = N;
To = float3(To.x * ca + To.z * sa, To.y, To.z * ca - To.x * sa);
Its = float3(Its.x * ca + Its.z * sa, Its.y, Its.z * ca - Its.x * sa);
To = float3(To.x, To.y * cb + To.z * sb, To.z * cb - To.y * sb);
Bent = float3(Its.x, Its.y * cb + Its.z * sb, Its.z * cb - Its.y * sb);
To.z -= 100 * Large * (1 - Up + Sinks * Sinks);
Told = float4(See, t, 0, To.z);
return To - P;
"""
#: THE SAME ARM WITH ITS HAND CLOSED round a leg, which stands where the model has its nought. It comes from its own elbow's side, out of the floor, pulls at
#: the leg, and slips back down. `Shape.x` is how many hundredths of its size it has.
GRIPS = AGE + """
float Large = Shape.x / 100, r = 1 - saturate(t / 0.18), Sinks = saturate((ClosingSeconds - Left) / ClosingSeconds);
float Pulls = 2.2 * sin(Now * 7.3 + Seed * 6.3) * sin(Now * 1.9 + Seed * 11);
float3 To = P * Large + float3(-0.62, 0, -0.79) * (110 * Large * (r * r + Sinks * Sinks) + Pulls);
Bent = N;
Told = float4(See, t, 0, 30);
return To - P;
"""
#: THE WRAITH: black burial cloth in the shape of a wearer, and nobody in it. It hangs in the air, blows back from the way it goes (X), and falls empty as it is
#: closed. `Shape.x` is how high it is, `Shape.y` how fast it goes, from 0 to 1.
WRAITH = AGE + """
float h = saturate(Piece.x), k = floor(Piece.y), Large = Shape.x / 170, Gone = saturate((ClosingSeconds - Left) / ClosingSeconds);
float A = Now * 6.4 - h * 4.6 + k * 1.7 + Seed * 6.3, Comes = smoothstep(0.0, 0.16, t);
float3 To = P;
// ITS HEM STREAMS BEHIND IT, its strips the farthest; its shoulders lean forward.
To.x += Shape.y * (18 * (1 - h) - (k > 0.5 ? 74 : 46) * h * h);
To += float3(5 * cos(A * 0.7 + k), 8 * sin(A), 5 * cos(A)) * h;
To.z += 7 + 5 * sin(Now * 3.1 + Seed * 5);
To = float3(To.xy * lerp(0.55, 1, Comes), To.z) * Large;
// IT DROPS LIKE A COAT that nobody wears: down, a little wider, and it lies.
To.xy *= 1 + 0.30 * Gone;
To.z = lerp(To.z, 3 + 5 * frac(sin(P.x * 3.7 + P.y * 5.1) * 43.7), Gone * Gone);
Bent = normalize(N + float3(0.25 * Shape.y * h, 0.22 * cos(A) * h, 0));
Told = float4(See, t, h, smoothstep(0.72, 1.0, Gone));
return To - P;
"""
#: BLOOD FROZEN IN BLACK ICICLES hangs along a blade. `Shape.x` is how long the row is. `More` says how many have been added to the first six, when the last of
#: them came, and how many hundredths of their length they all have. They grow one after another from the hand to the point, and fall together.
#: Where each of the model's twelve hangs along the row, and how long it is there: `HANG` in `tools/models/death_reach_shapes.py`.
ICE_AT = ((9.5, 12.4), (26.5, 7.2), (43.0, 14.0), (61.0, 8.6), (78.0, 11.2), (95.5, 6.0), (2.0, 5.2), (18.5, 9.6), (35.5, 5.6), (52.0, 10.4), (70.5, 6.6), (87.0, 8.0))
#: So long are the shortest and the longest with all the Fervour, below a blade whose middle line is so far from its edge, in centimetres. And half as thick as the root is.
ICE_LONG, IN_THE_STEEL, ICE_HALF = (12.0, 25.0), 3.0, 1.75
ICICLES = AGE + f"""
const float2 Hang[12] = {{ {", ".join(f"float2({at}, {long})" for at, long in ICE_AT)} }};
""" + """
float k = floor(Piece.y), Came = k < 5.5 ? t - 0.30 - 0.09 * k : k - 5 < More.x - 0.5 ? 9 : k - 5 < More.x + 0.5 ? Now - More.y : -1;
float Grows = saturate(Came / 0.35), Gone = saturate((ClosingSeconds - Left) / ClosingSeconds) * ClosingSeconds;
Grows = Grows * (2 - Grows);
float2 Mine = Hang[clamp((int)k, 0, 11)];
// TOWARD THE FLOOR, however the blade is held: `Fall` is the world's down in the row's own axes. On an upright blade they stand off it a little.
float3 Way = normalize(Fall), Down = normalize(float3(0.35 * Way.x, Way.y, Way.z - 0.25)), Aside = normalize(cross(Down, float3(1, 0, 0)) + float3(0, 0.0001, 0)), Along = cross(Aside, Down);
""" + f"""
float Long = {IN_THE_STEEL} + lerp({ICE_LONG[0]}, {ICE_LONG[1]}, saturate((Mine.y - 5.2) / 8.8)) * More.z / 100, Thick = {ICE_HALF} / (1.35 * (0.34 + 0.042 * Mine.y)) * lerp(0.65, 1, More.z / 100) * (0.4 + 0.6 * Grows);
""" + """
// THE ROOT IS ON THE BLADE'S MIDDLE LINE, in the steel, so that no pose shows a gap.
float3 To = float3(Mine.x * Shape.x / 100, 0, 0) + (Along * (P.x - Mine.x) - Aside * P.y) * Thick - Down * P.z / Mine.y * Long * Grows;
// EACH LETS GO A LITTLE LATER than the one before.
To += Fall * 490 * pow(max(Gone - 0.012 * k, 0), 2);
Bent = Along * N.x - Aside * N.y - Down * N.z;
Told = float4(See, Came, Piece.x, Gone > 0.4 ? 1 : 0);
return To - P;
"""
#: DEAD STALKS grow out of a root, one after another, and wither as they are closed. `Shape` is how many hundredths of their size they have and how long one grows.
STALKS = AGE + """
float h = saturate(Piece.x), k = floor(Piece.y), Large = Shape.x / 100, Gone = saturate((ClosingSeconds - Left) / ClosingSeconds);
float Comes = saturate((t - 0.03 * k) / max(Shape.y, 0.05)), A = Now * 1.9 + k * 2.1 + Seed * 6.3;
// THE TIPS STIR, and they jerk once as they stand.
float3 To = (P + float3(1.1 * cos(A), 1.5 * sin(A * 0.8), 1.1 * sin(A * 1.1)) * h * h) * Large * (1 + 0.16 * sin(Comes * 3.14159));
// THE BROKEN ENDS STAND OUT: the model leaves only a centimetre round a fist.
To += normalize(P + 0.001) * 6 * Large * smoothstep(0.55, 1.0, h) * Comes;
To += Fall * 22 * h * h * Gone * Gone;
Bent = N;
Told = float4(See, t, h - Comes * (2 - Comes) * 1.03, Gone);
return To - P;
"""
#: A HAND'S PRINT sinks into a chest, at once and deep. `Shape.x` is how many hundredths of its size it has.
SUNKEN = AGE + """
float In = smoothstep(0.0, 0.09, t), Large = Shape.x / 100, Gone = saturate((ClosingSeconds - Left) / ClosingSeconds);
float3 To = float3(P.x * In, P.yz) * Large * (1 + 0.03 * sin(Now * 2.2 + Seed * 6.3) * In);
Bent = normalize(float3(N.x, N.yz * max(In, 0.1)));
Told = float4(See, t, saturate(Piece.x), Gone);
return To - P;
"""
#: A SMALL VIAL turns over and over about its own middle. `Shape` is how many hundredths of its size it has, how far it turns in a second,
#: and 1 for one that is broken: only its neck, piece 1, is left.
TUMBLES = AGE + """
float A = (t + Seed) * Shape.y, Large = Shape.x / 100, Gone = saturate((ClosingSeconds - Left) / ClosingSeconds);
float2x2 Over = float2x2(cos(A), sin(A), -sin(A), cos(A));
float3 To = P * Large, Its = N;
To.xz = mul(Over, To.xz);
Its.xz = mul(Over, Its.xz);
Bent = Its;
Told = float4(See, t, 0, Gone);
Told.y = Shape.z > 0.5 && Piece.y < 1 ? -1 : t;
return To - P;
"""
#: A LASH THAT IS A DRY SPINE, from the hand along X. `Shape` is how far it reaches, how many hundredths of its thickness it has, and half the angle it sweeps, from
#: +Y to -Y; nought is a blow straight down. IT IS OUT ALREADY IN ITS FIRST MOMENT, because it is asked for as the blow lands. Then it is hauled back. Every
#: vertebra stays stiff: its corners all have the same place along the lash.
LASHES = AGE + """
float u = saturate(Piece.x), Long = max(Shape.x, 1), Large = Shape.y / 100, Gone = saturate((ClosingSeconds - Left) / ClosingSeconds);
float Hauls = smoothstep(0.16, 0.42, t), Out = Long * (1 - 0.55 * Hauls), Straight = Shape.z == 0 ? 1 : 0;
float3 Line[2];
for (int i = 0; i < 2; ++i)
{
    float v = i ? u + 0.02 : u;
    // THE TIP COMES LAST, and has passed as far as the hand 0.05 seconds after it.
    float Swept = saturate((t + 0.02 - 0.05 * v) / 0.10), Turn = Shape.z * (1 - 2 * Swept) * (1 - 0.6 * Hauls), Arch = 4 * v * (1 - v);
    float Runs = exp(-7 * t) * sin(v * 9 - t * 46), Snaps = 34 * pow(v, 4) * exp(-11 * t);
    Line[i] = float3(cos(Turn), sin(Turn), 0) * v * Out;
    Line[i].y += 16 * Runs * Arch * (1 - Straight) + 20 * Hauls * sin(v * 11) * v;
    Line[i].z += (Straight ? 30 : 9) * Runs * Arch + Snaps - (0.05 * Long + 40 * Hauls) * Arch - 34 * Hauls * v * v;
}
float3 X = normalize(Line[1] - Line[0] + float3(0.001, 0, 0)), Y = normalize(cross(float3(0, 0, 1), X)), Z = cross(X, Y);
float3 To = Line[0] + (X * (P.x - 400 * u) + Y * P.y + Z * P.z) * Large;
To += normalize(Fall) * 490 * pow(Gone * ClosingSeconds, 2) * 0.35;
Bent = X * N.x + Y * N.y + Z * N.z;
Told = float4(See, t, 0, Gone);
return To - P;
"""
#: A LARGE BONE HAND ON A ROPE shoots at a body from X's own beginning, open, and shuts round it; it opens as it is closed. `Shape.x` is how many hundredths of its
#: size it has. Fingers are the pieces 0 to 3 and shut from the one side, 4 is the thumb and shuts from the other.
GRASPS_AT = AGE + """
float h = saturate(Piece.x), k = floor(Piece.y), Large = Shape.x / 100, Gone = saturate((ClosingSeconds - Left) / ClosingSeconds);
float Comes = 1 - saturate(t / 0.09), Shut = smoothstep(0.05, 0.14, t) * (1 - 0.8 * smoothstep(0.0, 0.4, Gone));
float Side = k > 4.5 ? 0 : P.y < 0 ? -1 : 1, A = Side * 0.9 * (1 - Shut) * smoothstep(0.3, 0.75, h), Pulls = 2.4 * sin(Now * 47) * exp(-6 * max(t - 0.14, 0)) * Shut;
float2x2 Opens = float2x2(cos(A), -sin(A), sin(A), cos(A));
float3 To = P, Its = N;
To.xy = mul(Opens, To.xy - float2(16, 0)) + float2(16, 0);
Its.xy = mul(Opens, Its.xy);
To = To * Large - float3(85 * Large * Comes * Comes + Pulls, 0, 0);
Bent = Its;
Told = float4(See, t, 0, smoothstep(0.3, 1.0, Gone));
return To - P;
"""
#: AN IRON COLLAR in two halves whose hinge is at -X. `Shape` is how many hundredths of its size it has, 1 for one that flies open, and for one on a chain
#: that swings round: that share of the chain's length along X, which `Tow` says, is where it hangs.
SHUTS = AGE + """
float k = floor(Piece.y), Large = Shape.x / 100, After = max(t - 0.06, 0), Gone = saturate((ClosingSeconds - Left) / ClosingSeconds);
float Open = Shape.y > 0.5 ? 0.85 + 0.12 * sin(Now * 31) : 1 - saturate(t / 0.06) + 0.13 * abs(sin(After * 62)) * exp(-15 * After);
// THE FIRST HALF is the one at -Y here. The model's hinge is at nought and its inside is 24 cm wide; the game counts on 40, and on a middle 24 cm before the hinge.
float A = (k < 0.5 ? -1 : 1) * Open;
float2x2 Turns = float2x2(cos(A), -sin(A), sin(A), cos(A));
float3 To = P, Its = N;
To.xy = mul(Turns, To.xy);
Its.xy = mul(Turns, Its.xy);
To = (To * 5 / 3 - float3(24, 0, 0)) * Large;
To.x += Tow.x * Shape.z;
To += Fall * 490 * pow(Gone * ClosingSeconds, 2) * (Shape.z > 0.01 ? 0 : 1);
Bent = Its;
Told = float4(See, t, 0, Gone);
return To - P;
"""
#: A CHAIN OR A ROPE THAT IS AS LONG AS THE GAME SAYS, from one end along X. `Tow` is how long, how high its middle stands over the line between its ends (below nought it
#: sags), and how much it trembles. `Shape` is a piece's length, 1 for a rope, and where it begins. One that is told nothing hangs 300 cm out.
TOWED = AGE + """
float Long = max(Tow.x, 1), At = Shape.z + P.x / 100 * Shape.x, u = saturate(At / Long), Arch = 4 * u * (1 - u), Gone = saturate((ClosingSeconds - Left) / ClosingSeconds);
float3 To = float3(At - Shape.z, P.yz * 1.6) + float3(0, sin(At * 0.031 - Now * 34), cos(At * 0.027 - Now * 41)) * Tow.z * Arch + float3(0, 0, Tow.y * Arch);
To += Fall * 490 * pow(Gone * ClosingSeconds, 2);
Bent = N;
Told = float4(See, t, At < 0 || At > Long ? 1 : Shape.y > 0.5 ? -0.5 : 0, Gone);
return To - P;
"""
#: A NOOSE LIES ON THE FLOOR, a ring of so many pieces of rope, each of which is told its own share of the way round, and draws shut. `Shape` is how wide it is at first,
#: how wide when it is shut, and how long that takes; it lies there wide for a tenth of that time first, and jerks as it is tight.
NOOSE_PIECES = 24
NOOSE = AGE + f"const float Pieces = {NOOSE_PIECES};" + """
float u = saturate(t / max(Shape.z, 0.05)), Draws = smoothstep(0.1, 1.0, u), Tight = max(t - Shape.z, 0), Gone = saturate((ClosingSeconds - Left) / ClosingSeconds);
float A = (Seed + P.x / 100 / Pieces) * 6.28318, Ring = lerp(Shape.x, Shape.y, Draws * Draws);
// NO CIRCLE FROM A PAIR OF COMPASSES: it bulges and is dragged unevenly, less and less.
Ring *= 1 + (0.035 * sin(A * 3 + 1) + 0.02 * sin(A * 7)) * (1 - 0.8 * Draws);
Ring += 5 * exp(-13 * Tight) * sin(Tight * 60) * (u >= 1 ? 1 : 0);
// AS THICK AS AN ARM: the rope is about 3 cm through.
float Thick = lerp(clamp(Shape.x / 230, 1.8, 5.2), clamp(Shape.y / 50, 1.8, 3.4), Draws);
float3 Away = float3(cos(A), sin(A), 0), Along = float3(-Away.y, Away.x, 0);
float3 To = Away * (Ring - P.y * Thick) + float3(0, 0, P.z * Thick + 3 * Thick + 4 * sin(A * 11 - Now * 23) * Draws * (1 - Draws));
Bent = Along * N.x - Away * N.y + float3(0, 0, N.z);
Told = float4(See, t, 0, Gone);
return To - P;
"""
#: A BONE HOOK AS TALL AS A MAN falls over a body's far side and bites. Its ring is at nought, its bend at +X. `Shape` is how many hundredths of its size it has.
BITES = AGE + """
float u = saturate(t / 0.10), Large = Shape.x / 100, A = 1.25 * (1 - u * u), Gone = saturate((ClosingSeconds - Left) / ClosingSeconds);
float2x2 Falls = float2x2(cos(A), -sin(A), sin(A), cos(A));
float3 To = P * Large, Its = N;
To.xz = mul(Falls, To.xz);
Its.xz = mul(Falls, Its.xz);
To.x -= 14 * smoothstep(0.10, 0.2, t) + 2.5 * sin(Now * 51) * exp(-7 * max(t - 0.1, 0));
Bent = Its;
Told = float4(See, t, 0, Gone);
return To - P;
"""
#: BONE SPLINTERS THROWN from the middle of a burst along X: they tumble, come down and lie there. `Shape` is how far, how many hundredths of its size one has, and how
#: high it goes on the way.
THROWN = AGE + """
float Large = Shape.y / 100, u = saturate(t / (0.30 + 0.14 * frac(Seed * 7.3))), Gone = saturate((ClosingSeconds - Left) / ClosingSeconds);
float Over = (1 - u) * (1 - u) * (8 + 9 * frac(Seed * 13.7)), Yaw = (frac(Seed * 5.1) - 0.5) * 3 + (1 - u) * (1 - u) * 5;
float2x2 Tumbles = float2x2(cos(Over), -sin(Over), sin(Over), cos(Over)), Turns = float2x2(cos(Yaw), -sin(Yaw), sin(Yaw), cos(Yaw));
float3 To = P * Large, Its = N;
To.xz = mul(Tumbles, To.xz);
Its.xz = mul(Tumbles, Its.xz);
To.xy = mul(Turns, To.xy);
Its.xy = mul(Turns, Its.xy);
To += float3(Shape.x * (1 - (1 - u) * (1 - u)), 0, lerp(80, 1.2 * Large, u * u) + Shape.z * 4 * u * (1 - u));
Bent = Its;
Told = float4(See, t, 0, Gone);
return To - P;
"""
#: A BLADE OF DUST that stands off a runner's hip to one side, swept back like a wing, on the flat sheet of the cloth. `Shape` is how far it reaches, how far back its tip
#: lies, and 1 or -1 for the side.
WING = AGE + """
float a = saturate((P.x + 100) / 200), b = P.y / 100, Gone = saturate((ClosingSeconds - Left) / ClosingSeconds), Out = 1 - pow(1 - saturate(t / 0.08), 2);
float Chord = lerp(52, 15, a * a) * (0.5 + 0.5 * Out);
float3 To = float3(20 - Shape.y * Out * pow(a, 1.7) + b * Chord, Shape.z * lerp(14, Shape.x, a * Out), 5 * b - 10 * a);
// UP ON BOTH SIDES: it is seen from above alone.
Bent = float3(0, 0, 1);
Told = float4(See, t, a, Gone);
return To - P;
"""
#: A RAG that flies along X, turning over, and slaps round what stands there. `Shape` is how far, half how large it is, and how long it flies.
RAG = AGE + """
float2 q = P.xy / 100;
float s = saturate(t / max(Shape.z, 0.05)), Lies = smoothstep(0.0, 0.07, t - Shape.z), Gone = saturate((ClosingSeconds - Left) / ClosingSeconds), A = t * 15, c = cos(A), k = sin(A);
float Wave = 0.34 * sin(q.x * 3.6 + t * 31) + 0.26 * sin(q.y * 4.4 - t * 27);
float3 Flies = float3(q.x * (1 - 0.3 * abs(q.y)), q.y * 0.8, Wave), Its = normalize(float3(-0.5 * cos(q.x * 3.6 + t * 31), -0.5 * cos(q.y * 4.4 - t * 27), 1));
Flies.xz = float2(Flies.x * c - Flies.z * k, Flies.x * k + Flies.z * c);
Its.xz = float2(Its.x * c - Its.z * k, Its.x * k + Its.z * c);
// ROUND THE BODY it strikes, and then it slips down.
float3 Hangs = float3(0.55 * q.y * q.y + 0.10 * Wave - 0.5, q.y * 0.85, q.x * 0.9 - 0.7 * Gone);
float3 To = lerp(Flies, Hangs, Lies) * Shape.y + float3(Shape.x * s, 0, 34 * 4 * s * (1 - s));
Bent = normalize(lerp(Its, normalize(float3(-1, 0.6 * q.y, 0.25)), Lies));
Told = float4(See, t, Lies, Gone);
return To - P;
"""
#: THE SPEAR'S AND THE CROSSBOW'S (2026-12-25). A SPEARHEAD ON OLD VERTEBRAE, along X from the end of the shaft it comes out of. `Shape` is how far it reaches and how many
#: hundredths of its thickness it has. One vertebra after another pushes it forward, and they slide back the same way as it is closed: what is not out yet is not drawn.
PUSHES = AGE + """
float u = saturate(Piece.x), Long = max(Shape.x, 1), Large = Shape.y / 100, Goes = saturate((ClosingSeconds - Left) / ClosingSeconds);
float s = saturate(t / 0.42), Out = s < 1 ? 1 - pow(1 - s, 2) + 0.05 * sin(s * 3.14159) : 1;
Out *= 1 - smoothstep(0.0, 0.75, Goes);
float Lies = Long * (u - 1 + Out), Fresh = exp(-9 * max(t - 0.42 * u, 0)) + 0.7 * smoothstep(0.0, 0.2, Goes);
float3 To = float3(Lies + (P.x - 300 * u) * Large, P.yz * Large);
// THEY RATTLE as they slot into each other, and lie still after that; a spine this long sags a little.
To.yz += Fresh * 2.2 * sin(Now * float2(71, 89) + u * 40);
To += normalize(Fall) * 9 * pow(saturate(Lies / Long), 2);
Bent = N;
Told = float4(See, t, Lies < 0 ? 1 : 0, 0);
return To - P;
"""
#: A CURVED BLADE OF BONE at the end of a dry spine, that mows once from +Y to -Y. `Shape` is how far its point reaches, how many hundredths of its thickness it has, and half the
#: angle it goes through, below nought from -Y to +Y. The spine is the piece 0 and as long as the reach needs, the blade is the piece 1 and folds out about the spine's end.
SCYTHES = AGE + """
const float Spine = 480, Whole = 700;
float u = saturate(Piece.x), Blade = Piece.y >= 1 ? 1 : 0, Large = Shape.y / 100, Gone = saturate((ClosingSeconds - Left) / ClosingSeconds), Runs = abs(Shape.z) > 2 ? 0.30 : 0.17;
float Swept = saturate((t + 0.03) / Runs), Hauls = smoothstep(Runs + 0.08, Runs + 0.36, t), Way = Shape.z < 0 ? -1 : 1;
float Ends = max(Shape.x - (Whole - Spine) * Large, 60) * (1 - 0.72 * Hauls);
float Turn = Shape.z * (1 - 2 * Swept) - Way * 0.10 * sin(saturate((t - Runs) / 0.3) * 3.14159);
// FOLDED BACK along the spine at its first moment, and again as it is drawn in.
float Folds = Way * (2.7 * pow(1 - saturate((t + 0.02) / 0.08), 2) + 2.7 * Hauls);
float3 Own = Blade ? float3(P.x - Spine, P.y * Way, P.z) * Large : float3((P.x - Spine * u) * Large, P.yz * Large), Its = Blade ? float3(N.x, N.y * Way, N.z) : N;
if (Blade)
{
    float2x2 Opens = float2x2(cos(Folds), -sin(Folds), sin(Folds), cos(Folds));
    Own.xy = mul(Opens, Own.xy);
    Its.xy = mul(Opens, Its.xy);
}
float Lies = Blade ? Ends : Ends * u, v = Lies / max(Shape.x, 1), Lags = Way * 0.10 * v * sin(Swept * 3.14159);
Turn += Lags;
float2x2 Turns = float2x2(cos(Turn), -sin(Turn), sin(Turn), cos(Turn));
float3 To = Own + float3(Lies, 0, 0);
To.xy = mul(Turns, To.xy);
Its.xy = mul(Turns, Its.xy);
// IT MOWS: its far end goes at the height of the knees.
To.z -= 52 * saturate((Lies + (Blade ? Own.x : 0)) / max(Shape.x, 1)) * (1 - Hauls);
To += normalize(Fall) * 490 * pow(Gone * ClosingSeconds, 2) * 0.35;
Bent = Its;
Told = float4(See, t, 0, Gone);
return To - P;
"""
#: OLD BONE SNAPS UP OUT OF THE FLOOR, too far and back, whichever way the model is tipped; and sinks into it again. `Shape` is how far under the floor it begins and how
#: many hundredths of its size it has.
SNAPS = AGE + """
float r = saturate(t / 0.11) - 1, Up = 1 + 2.4 * r * r * r + 1.4 * r * r, Sinks = saturate((ClosingSeconds - Left) / ClosingSeconds);
float3 To = P * Shape.y / 100, Down = normalize(Fall);
To.y += 1.6 * exp(-13 * max(t - 0.08, 0)) * sin(Now * 88 + Seed * 9);
float High = -dot(To, Down);
To += Down * Shape.x * (1 - Up + Sinks * Sinks);
Bent = N;
Told = float4(See, t, High, 0);
return To - P;
"""
#: DRIVEN IN ALONG X, its point ahead: it comes from `Shape.x` away in three pictures, shudders, and stays. `Shape.y` is how many hundredths of its size it has. AS IT IS CLOSED it
#: tips over and falls down; `Shape.z` says how far it may fall. A bolt that flies is the same with nothing to come from.
DRIVEN = AGE + """
float Large = Shape.y / 100, Gone = saturate((ClosingSeconds - Left) / ClosingSeconds), Comes = 1 - saturate(t / 0.05), In = max(t - 0.05, 0);
float Shakes = Shape.x > 0 ? 0.10 * exp(-9 * In) * sin(In * 95) : 0, Over = Gone * Gone * (1.3 + frac(Seed * 0.37)), A = Shakes + Over;
float2x2 Tips = float2x2(cos(A), -sin(A), sin(A), cos(A));
// A BOLT THAT FLIES (`Shape.z` below zero) is twice as thick as it is made, or nobody sees it.
float Flies = Shape.z < -0.5 ? 1 : 0;
float3 To = P * Large * float3(1, 1 + Flies, 1 + Flies), Its = N;
To.xz = mul(Tips, To.xz);
Its.xz = mul(Tips, Its.xz);
To.x -= Shape.x * Comes * Comes + 22 * Gone;
To += normalize(Fall) * min(980 * pow(Gone * ClosingSeconds, 2), max(Shape.z, 0));
Bent = Its;
Told = float4(See, t, Flies, smoothstep(0.80, 1.0, Gone));
return To - P;
"""
#: A PALE GRAVE CANDLE. Its flame is the piece 1. THE GAME SAYS HOW MANY ARE OUT in `Out.x`, counted by the candles' own numbers, and when the last went in `Out.y`: that flame ducks
#: and is gone at once. One that burns leans and flickers for itself. `Shape.y` is how many hundredths of its size it has.
CANDLES = AGE + """
float Large = Shape.y / 100, Flame = Piece.y >= 1 ? 1 : 0, Gone = saturate((ClosingSeconds - Left) / ClosingSeconds), Up = 1 - pow(1 - saturate(t / 0.16), 3);
float Dark = Seed < Out.x - 1.5 ? 1 : Seed < Out.x - 0.5 ? saturate((Now - Out.y) / 0.07) : 0;
// 25 TO 36 cm TALL, 7 cm THICK AND UPRIGHT: short, bent ones looked like small brass bells (2026-12-26). No two have the same height or have run down alike.
float h = Flame ? saturate(Piece.x) : 0, High = P.z - 8.5 * h, Up30 = saturate(High / 30), Short = 0.80 + 0.26 * frac(Seed * 0.618034), Ang = atan2(P.y, P.x);
float3 Own = float3(P.xy * (Flame ? 1.15 : 1 + 0.07 * sin(Ang * 2 + Seed * 1.9 + High * 0.16) + 0.05 * sin(Ang * 3 - Seed * 4.1 - High * 0.31)), High * Short + 8.5 * h);
Own.xy += Up30 * Up30 * 0.6 * float2(sin(Seed * 5.3), cos(Seed * 3.7));
float3 To = Own * Large;
if (Flame)
{
    float Burns = Up * (1 - Dark) * (1 - Gone);
    float Licks = 0.92 + 0.08 * sin(Now * 17 + Seed * 4.7) + 0.05 * sin(Now * 41 + Seed * 9.1);
    float3 Wick = float3(Up30 * Up30 * 0.6 * float2(sin(Seed * 5.3), cos(Seed * 3.7)), High * Short) * Large;
    To = lerp(Wick, To, float3(Burns, Burns, Burns * Licks));
    To.xy += h * h * 1.2 * Large * (float2(sin(Now * 7 + Seed * 3.1), cos(Now * 5 + Seed * 5.3)) + 2.5 * Dark);
}
To.z -= Shape.x * (1 - Up + Gone * Gone);
Bent = N;
Told = float4(See, t, Flame ? 1 - Dark : -1, Gone);
return To - P;
"""
#: WHAT BOTH SKINS BEGIN WITH: the pictures, and their bumps turned into the world from the screen, because the corners have moved and the
#: model's own directions no longer fit. As in the Void's `FLESH_SKIN`, without its shine.


def table(name: str, rows) -> str:
    """Numbers of a model maker's for the shader, in one row."""
    flat = [number for row in rows for number in row]
    return f"static const float {name}[{len(flat)}] = {{{', '.join(format(float(number), 'g') for number in flat)}}};\n"


def turns_of(thing: str) -> dict:
    return json.loads((pathlib.Path(__file__).resolve().parent / "models" / f"death_{thing}_turns.json").read_text(encoding="utf-8"))


STEED, CROW = turns_of("horse"), turns_of("crow")
STEED_GROUPS = sorted(STEED["groups"].values(), key=lambda one: one["group"])
#: A HORSE OF BONES WITHOUT A SKELETON: every bone knows the up to three points it turns about (`Piece`, `Second` and `Third`, x and z in cm), its group (green) and how many of the
#: three it turns about (red); the angles at 16 moments of one stride are the maker's (`tools/models/death_horse_turns.json`). THE STRIDE GOES BY THE WAY and not by the time, so no hoof
#: glides: `Shape.z` is how fast it goes, in cm a second, and `Shape.y` how many hundredths of its size it has. `Shape.x` is 0 for one that somebody rides; else it runs so far by itself, with
#: its place in the middle of that way. It climbs out of the floor, and falls apart into its bones as it ends.
STEEDS = UPRIGHT + AGE.replace("0.45", "0.70") + table("Turns", [one[joint] for one in STEED_GROUPS for joint in "ABC"]) + table("Highs", [STEED["trunk"]["height"]]) + table(
    "Pitches", [STEED["trunk"]["pitch"]]) + f"const float Stride = {STEED['stride_length_cm']};\nconst float2 Pivot = float2({STEED['trunk']['pivot'][0]}, {STEED['trunk']['pivot'][1]});" + """
float Large = Shape.y / 100, Ends = saturate((ClosingSeconds - Left) / ClosingSeconds) * ClosingSeconds, Way = Shape.z * (t - Ends);
float Phase = frac(Way / (Stride * Large)) * 16, f = frac(Phase);
int i = (int)floor(Phase) % 16, k = (i + 1) % 16, Group = (int)round(Paint.g * 255 / 36);
float2 Points[3] = {Piece, float2(Second.x, 1 - Second.y), float2(Third.x, 1 - Third.y)};
float3 To = P, Its = N;
[loop] for (int j = 2; j >= 0; --j)
{
    if (Group > 0 && Paint.r * 3 > j + 0.5)
    {
        int At = (Group - 1) * 48 + j * 16;
        float a = radians(lerp(Turns[At + i], Turns[At + k], f));
        float2x2 By = float2x2(cos(a), -sin(a), sin(a), cos(a));
        To.xz = mul(By, To.xz - Points[j]) + Points[j];
        Its.xz = mul(By, Its.xz);
    }
}
float Nods = radians(lerp(Pitches[i], Pitches[k], f));
float2x2 All = float2x2(cos(Nods), -sin(Nods), sin(Nods), cos(Nods));
To.xz = mul(All, To.xz - Pivot) + Pivot;
Its.xz = mul(All, Its.xz);
To.z += lerp(Highs[i], Highs[k], f);
To *= Large;
To.x += Shape.x > 0 ? Way - Shape.x * 0.5 : 0;
// OUT OF THE FLOOR, head and all, before the rider is in the saddle.
To.z -= 180 * Large * pow(1 - saturate(t / 0.15), 2);
// EACH BONE LETS GO AT ITS OWN MOMENT and lies where it fell, to one side or the other.
float Own = Paint.b, Falls = max(Ends - 0.16 * Own, 0), Aside = frac(Own * 7.3) - 0.5;
To += float3(Shape.z * 0.35 * (1 - exp(-3 * Falls)) / 3, Aside * 190 * Falls, 0);
To.z = Falls > 0 ? max(To.z - 560 * Falls * Falls, min(To.z, 2 + 5 * frac(Own * 3.1) + 0.12 * max(P.z - Points[0].y, 0))) : To.z;
Bent = Its;
Told = float4(See, t, 0, smoothstep(0.75, 1.0, Ends / ClosingSeconds));
return To - P;
"""
#: A CARRION CROW. THE GAME CARRIES IT and says in `Flies` how far its beat is, from 0 to 1, how much of it is gliding, and how far its wings are folded. Red is the half of the wing nearer
#: to the body and the farther one; `Piece` is the shoulder's y and z, `Second` the wrist's, and `Third` the x of both. Measured in the file's axes, where y is to the left.
CROWS = AGE + table("Beats", [[CROW["beat"][key][phase] for key in ("shoulder_up", "wrist_up", "shoulder_back", "wrist_back")] for phase in range(CROW["phases"])]) + "".join(
    f"const float4 {name} = float4({', '.join(str(CROW[of][key]) for key in ('shoulder_up', 'wrist_up', 'shoulder_back', 'wrist_back'))});\n" for name, of in (("Glides", "gliding"), ("Folds", "folded"))) + """
float Phase = frac(Flies.x) * 12, f = frac(Phase), Side = Piece.x < 0 ? -1 : 1;
int i = (int)floor(Phase) % 12 * 4, k = (int)(floor(Phase) + 1) % 12 * 4;
float4 A = lerp(float4(Beats[i], Beats[i + 1], Beats[i + 2], Beats[i + 3]), float4(Beats[k], Beats[k + 1], Beats[k + 2], Beats[k + 3]), f);
A = radians(lerp(lerp(A, Glides, saturate(Flies.y)), Folds, saturate(Flies.z)));
float3 To = P * float3(1, -1, 1), Its = N * float3(1, -1, 1), Joints[2] = {float3(Third.x, Piece.x, Piece.y), float3(1 - Third.y, Second.x, 1 - Second.y)};
float2 Up = A.xy, Back = A.zw;
[loop] for (int j = 1; j >= 0; --j)
{
    if (Paint.r > 0.25 + 0.5 * j)
    {
        float b = Back[j], u = Up[j];
        float3 q = (To - Joints[j]) * float3(1, Side, 1), n = Its * float3(1, Side, 1);
        q.xy = float2(q.x * cos(b) - q.y * sin(b), q.y * cos(b) + q.x * sin(b));
        n.xy = float2(n.x * cos(b) - n.y * sin(b), n.y * cos(b) + n.x * sin(b));
        q.yz = float2(q.y * cos(u) - q.z * sin(u), q.z * cos(u) + q.y * sin(u));
        n.yz = float2(n.y * cos(u) - n.z * sin(u), n.z * cos(u) + n.y * sin(u));
        To = Joints[j] + q * float3(1, Side, 1);
        Its = n * float3(1, Side, 1);
    }
}
To.y = -To.y;
Bent = Its * float3(1, -1, 1);
// WHERE ON THE HEAD a point is: the skin draws the beak and the eyes by it.
Told = float4(See, t, Paint.r > 0.25 ? -100 : P.x, P.z);
return To - P;
"""

DRY = """
float2 Ux = DDX(UV), Uy = DDY(UV);
float3 Of = Mask.SampleGrad(MaskSampler, UV, Ux, Uy).rgb, Skins = Colour.SampleGrad(ColourSampler, UV, Ux, Uy).rgb * Of.g;
float2 Bump = Normals.SampleGrad(NormalsSampler, UV, Ux, Uy).rg * 2 - 1;
float3 Px = DDX(Where), Py = DDY(Where), Nn = normalize(N), A = cross(Py, Nn), B = cross(Nn, Px);
float3 T = A * Ux.x + B * Uy.x, S = A * Ux.y + B * Uy.y;
float Most = sign(dot(Px, A)) / sqrt(max(max(dot(T, T), dot(S, S)), 0.0000000001));
Skin = normalize((T * Bump.x + S * Bump.y) * Most + Nn * sqrt(saturate(1 - dot(Bump, Bump))) + Nn * 0.0001);
Rough = max(Of.r, 0.7);
// THE FINEST PATTERN THERE IS, four by four and one step on each frame: at one half every second point is left out.
uint2 Dot = uint2(Parameters.SvPosition.xy) + uint2(View.StateFrameIndexMod8 & 1, 0), Coarse = Dot >> 1;
float Dots = ((2 * ((Dot.x ^ Dot.y) & 1) + (Dot.y & 1)) * 4 + 2 * ((Coarse.x ^ Coarse.y) & 1) + (Coarse.y & 1) + 0.5) / 16.0;
Cover = Told.x > Dots || Told.y <= 0 ? 0 : 1;
float Grain = Noise.SampleGrad(NoiseSampler, UV * 7, Ux * 7, Uy * 7).r;
"""
SPINE_SKIN = DRY + """
Skins = lerp(Skins, float3(0.018, 0.014, 0.011), saturate(1.1 - Told.w / 22) * smoothstep(0.35, 0.6, Grain + 0.1));
Cover *= Grain > Told.z * 1.05 ? 1 : 0;
Glow = Skins * Lift;
return Skins;
"""
BONE_SKIN = DRY + """
// BLACK EARTH STICKS TO IT, the more the nearer the floor.
Skins = lerp(Skins, float3(0.018, 0.014, 0.011), saturate(1.1 - Told.w / 22) * smoothstep(0.35, 0.6, Grain + 0.1));
Glow = Skins * Lift;
return Skins;
"""
#: STONE AND IRON THAT ARE DIRTY ENOUGH in their own picture. A slab and its ten pieces look the same, or it would change colour as it breaks.
PLAIN_SKIN = DRY + """
Glow = Skins * Lift;
return Skins;
"""
#: A whole slab, which is gone at once when it is told so.
LID_SKIN = DRY + """
Cover *= Told.w < 0 ? 0 : 1;
Glow = Skins * Lift;
return Skins;
"""
#: BLACK-BROWN IRON that comes out of dust and goes back into it.
IRON_SKIN = DRY + """
Cover *= Grain > Told.w * 1.05 ? 1 : 0;
Glow = Skins * Lift;
return Skins;
"""
#: OLD BONE, yellow-grey and dirty in its pores: a hook as long as an arm in the pale colour of a small one looked like a tusk of ivory.
OLD_BONE_SKIN = DRY + """
Skins *= lerp(float3(0.26, 0.21, 0.14), float3(0.62, 0.53, 0.37), smoothstep(0.25, 0.75, Grain));
// YELLOW-GREY AND NOT GOLD: a third of the colour is taken out, at the same brightness (the coordinating session, 2026-12-25).
Skins = lerp(Skins, dot(Skins, float3(0.21, 0.72, 0.07)), 0.35);
Cover *= Grain > Told.w * 1.05 ? 1 : 0;
Glow = Skins * Lift;
return Skins;
"""
LINEN_SKIN = DRY + """
// THE PICTURE TEARS IT. As it falls it goes to threads: the gaps between them widen until nothing is left.
float Threads = 0.5 + 0.5 * sin(UV.x * 520);
Cover *= Of.b > 0.5 && Grain * 0.6 + 0.4 * Threads > Told.w * 1.05 ? 1 : 0;
// OLD AND DIRTY: NEUTRAL GREY, darker toward its lower end. Until 2027-01-01 it was yellow-grey, and olive in the dungeons' light.
Skins = dot(Skins, float3(0.34, 0.40, 0.26)) * lerp(float3(0.98, 0.97, 0.95), float3(0.48, 0.47, 0.45), saturate(Told.z * 0.9 + (Grain - 0.5) * 0.9));
Glow = Skins * Lift;
return Skins;
"""
CLOTH_SKIN = DRY + """
// NEARLY BLACK, with old grave dust in its folds and along its hem, or it would be a hole in a dark floor. It goes to threads.
float Hem = smoothstep(0.80, 0.98, Told.z + (Grain - 0.5) * 0.2);
Skins = lerp(Skins * 0.30, Skins * 0.95, saturate(0.75 * Hem + 0.25 * smoothstep(0.55, 0.8, Grain)));
float Threads = 0.5 + 0.5 * sin(UV.x * 900);
Cover *= Of.b > 0.5 && Grain * 0.6 + 0.4 * Threads > Told.w * 1.05 ? 1 : 0;
Glow = Skins * Lift;
return Skins;
"""
#: THE WEARER NOBODY IS IN. Its picture is black cloth already; only the dust along its hem is lighter.
SHROUD_SKIN = DRY + """
Skins *= lerp(0.9, 1.9, smoothstep(0.78, 0.98, Told.z + (Grain - 0.5) * 0.2));
float Threads = 0.5 + 0.5 * sin(UV.x * 900);
Cover *= Of.b > 0.5 && Grain * 0.6 + 0.4 * Threads > Told.w * 1.05 ? 1 : 0;
Glow = Skins * Lift;
return Skins;
"""
#: BLACK, as the owner approved it (`docs/Skill_Looks.md`); the model's own picture is of pale ice. Its picture's cover says how much is seen through toward the
#: points.
ICE_SKIN = DRY + """
Cover *= Told.w > 0.5 || Of.b < Dots ? 0 : 1;
// FROZEN BLOOD IS NEARLY BLACK, about 10 of 100 bright: the model's picture is pale ice and lies at 50. ITS WET EDGE catches the light, or nobody sees it on a dark blade.
Skins *= 0.047;
float Wet = pow(1 - saturate(dot(Skin, normalize(-Where))), 3);
// FROST LIES ON THE SIDE THAT LOOKS UP, broken in places: from above a pale spine between two black edges, which shows on the dark blade and on the dark stone.
float Rime = smoothstep(0.60, 0.84, dot(Nn, normalize(-Where))) * smoothstep(0.14, 0.34, Grain);
Skins = lerp(Skins, float3(0.33, 0.37, 0.39), 0.9 * Rime);
Rough = lerp(0.22, 0.85, Rime);
Glow = Skins * Lift + float3(0.30, 0.36, 0.40) * 0.05 * Wet;
return Skins;
"""
KNIFE_SKIN = DRY + """
// PALE, and only its edge is cold. It is eaten away from its worn places.
Cover *= Grain > Told.w * 1.05 ? 1 : 0;
Skins *= 1.25;
Glow = Skins * (Lift + 0.10) + float3(0.42, 0.62, 0.72) * Told.z * 0.9;
return Skins;
"""
ARM_SKIN = DRY + """
Skins = lerp(Skins, float3(0.018, 0.014, 0.011), 0.7 * smoothstep(0.42, 0.62, Grain));
Cover *= Grain > Told.w * 1.05 ? 1 : 0;
Skins = lerp(Skins, float3(0.34, 0.42, 0.47) * lerp(0.6, 1.2, Grain), 0.85 * saturate(Told.z));
Glow = Skins * Lift + float3(0.42, 0.62, 0.72) * 0.10 * saturate(Told.z);
return Skins;
"""
#: RUSTED THROUGH: pits and scales of old iron. IT HAS NO PICTURE OF ITS OWN, because the model is any weapon's.
COPY_SKIN = """
float Dots = InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8);
float Grain = Noise.Sample(NoiseSampler, UV * 3).r, Fine = Noise.Sample(NoiseSampler, UV * 11 + 0.3).r;
Cover = Told.x > Dots || Told.y <= 0 || Grain < Told.w * 1.05 || Grain * 0.7 + Fine * 0.3 < 0.24 ? 0 : 1;
Skin = normalize(N + 0.0001);
Rough = 0.9;
float3 Skins = lerp(float3(0.040, 0.026, 0.016), float3(0.105, 0.100, 0.090), smoothstep(0.45, 0.75, Grain * 0.6 + Fine * 0.4));
Skins = lerp(Skins, float3(0.34, 0.42, 0.47) * lerp(0.7, 1.2, Fine), 0.85 * saturate(Told.z));
Glow = Skins * Lift + float3(0.42, 0.62, 0.72) * 0.10 * saturate(Told.z);
return Skins;
"""
#: ITS PICTURE CUTS OUT THE STALKS. Pale grey straw, darker at the root; what the axe has passed over is gone above the cut.
GRASS_SKIN = DRY + """
Skins = lerp(Skins * 0.35, Skins, saturate(UV.y * 0.4 + 0.6));
Cover *= Of.b > 0.5 && Told.z <= 0 && Grain > Told.w * 1.05 ? 1 : 0;
Glow = Skins * Lift;
return Skins;
"""
#: PALE AND STARVED, a small cold light deep in each eye and nowhere else. The two places are the middles of the sockets in the shared picture.
FACE_SKIN = DRY + """
float Strip = saturate(Told.z * 20), Down = saturate(Told.z - 1);
float Threads = 0.5 + 0.5 * sin(UV.x * 520);
Cover *= (Strip < 0.5 || Of.b > 0.5) && Grain * 0.6 + 0.4 * Threads > Told.w * 1.05 ? 1 : 0;
float Deep = (1 - Strip) * smoothstep(0.015, 0.004, min(length(UV - float2(0.589, 0.212)), length(UV - float2(0.657, 0.212))));
Skins = Strip > 0.5 ? Skins * lerp(float3(0.95, 0.93, 0.86), float3(0.38, 0.36, 0.32), saturate(Down + (Grain - 0.5) * 0.7)) : Skins * float3(1.10, 1.12, 1.10);
Glow = Skins * lerp(Lift + 0.16, Lift, Strip) + float3(0.42, 0.68, 0.80) * Deep * 1.6;
return Skins;
"""
#: THE SAME FACE WHERE IT SCREAMS: two holes and an open mouth, black, so that it reads as a face from eight metres. No light in it.
SHADE_SKIN = DRY + """
float Strip = saturate(Told.z * 20), Down = saturate(Told.z - 1), Hole = smoothstep(0.22, 0.7, saturate(-Told.z)), Threads = 0.5 + 0.5 * sin(UV.x * 520);
Cover *= (Strip < 0.5 || Of.b > 0.5) && Grain * 0.6 + 0.4 * Threads > Told.w * 1.05 ? 1 : 0;
Skins = Strip > 0.5 ? Skins * lerp(float3(0.95, 0.93, 0.86), float3(0.38, 0.36, 0.32), saturate(Down + (Grain - 0.5) * 0.7)) : Skins * float3(1.18, 1.19, 1.15) * (1 - 0.97 * Hole);
// THE ENGINE TURNS NO NORMAL ROUND that is given in the world's axes: seen from its back, a strip was lit as if it faced the floor, and was black.
Skin *= Told.z > 2.5 ? Parameters.TwoSidedSign : 1;
// A RESTLESS SPIRIT'S LINEN IS GREY, darker than its face; nearly black it looked like a hole in the dark stone.
Skins = Told.z > 2.5 ? lerp(Skins, dot(Skins, float3(0.3, 0.6, 0.1)), 0.6) * 0.067 : Skins;
// PALER THAN ANY BODY, or it is a dark patch from above.
Glow = Skins * (Told.z > 2.5 ? Lift * 26 : lerp(Lift + 0.24, Lift, Strip));
return Skins;
"""
CHAIN_SKIN = DRY + """
Cover *= Told.z > 0.001 || Grain <= Told.w * 1.05 ? 0 : 1;
Glow = Skins * Lift;
return Skins;
"""
#: WHAT IS THROWN AND HAULED: the same, but rubbed bright on its edges, which the picture's shade tells. A dark line on a dark floor is not seen.
TOWED_SKIN = DRY + """
float Edges = smoothstep(0.72, 0.97, Of.g) * smoothstep(0.30, 0.65, Grain);
float Plain = dot(Skins, float3(0.33, 0.34, 0.33));
// A ROPE IS PALE AND WITHOUT COLOUR. A chain is rusted: brown where it is rubbed too, and never white.
float3 Hemp = lerp(Skins * 1.5, lerp(Skins, Plain, 0.5) * 4.0 + 0.05, Edges), Iron = lerp(Skins * float3(1.7, 1.2, 0.85), (lerp(Skins, Plain, 0.3) * 4.6 + 0.055) * float3(1.0, 0.70, 0.48), Edges);
Skins = saturate(Told.z < -0.25 ? Hemp : Iron);
Cover *= Told.z > 0.001 || Grain <= Told.w * 1.05 ? 0 : 1;
Glow = Skins * Lift;
return Skins;
"""
#: The collar at its end is worn as bright.
WORN_IRON_SKIN = DRY + TOWED_SKIN[len(DRY):].replace("Told.z > 0.001 || ", "")
#: DRY BONE THAT IS SEEN AGAINST THE FLOOR: at least 30 of 255 lighter than the stone beside it, at the game's camera (measured 2026-12-25: the picture alone gave 12).
PALE_BONE_SKIN = DRY + """
Skins = saturate(Skins * lerp(float3(2.0, 1.9, 1.7), float3(3.4, 3.2, 2.7), Grain));
// YELLOW-GREY AND NOT GOLD, as `OLD_BONE_SKIN`.
Skins = lerp(Skins, dot(Skins, float3(0.21, 0.72, 0.07)), 0.35);
Cover *= Grain > Told.w * 1.05 ? 1 : 0;
Glow = Skins * Lift;
return Skins;
"""
#: DEAD STALKS, pale GREY-GREEN straw, so that nobody takes them for bone or for a yellow rope, and wet with their own dark juice in places. They are cut off as far as they have grown.
STALK_SKIN = DRY + """
Skins = lerp(saturate(lerp(dot(Skins, float3(0.21, 0.72, 0.07)), Skins, 0.35) * float3(2.35, 2.65, 1.95)), float3(0.014, 0.026, 0.006), 0.6 * smoothstep(0.55, 0.72, Grain));
Rough = lerp(Rough, 0.42, smoothstep(0.45, 0.62, Grain));
Cover *= Told.z > 0 || Grain <= Told.w * 1.05 ? 0 : 1;
Glow = Skins * Lift;
return Skins;
"""
#: A ROPE THAT LIES ON THE FLOOR as wide as an arena, and is seen from its first moment: bleached hemp, at least 30 of 255 lighter than the stone.
ROPE_SKIN = DRY + """
Skins = saturate(lerp(Skins, dot(Skins, float3(0.33, 0.34, 0.33)), 0.45) * lerp(3.2, 5.6, Grain) + 0.035);
Cover *= Grain > Told.w * 1.05 ? 1 : 0;
Glow = Skins * Lift;
return Skins;
"""
#: A SPLINTER OF BONE: solid, dirty and yellow-grey, dark where it was wet.
SPLINTER_SKIN = DRY + """
Skins = lerp(Skins, dot(Skins, float3(0.21, 0.72, 0.07)), 0.35) * lerp(0.45, 1.0, smoothstep(0.25, 0.6, Grain));
Cover *= Grain > Told.w * 1.05 ? 1 : 0;
Glow = Skins * Lift;
return Skins;
"""
#: THE HORSE: its picture is one even colour, so its hollows are darkened twice, or ribs and skull are flat from the game's camera.
STEED_SKIN = DRY + "Skins *= Of.g;" + SPLINTER_SKIN.removeprefix(DRY)
#: DUST THAT IS A BLADE: brightest and closed along its front, torn behind, and the floor half seen through it towards the body.
WING_SKIN = """
float Dots = InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8);
float a = Told.z, b = UV.y * 4 - 1;
float Streaks = Noise.Sample(NoiseSampler, float2(a * 0.9 - Told.y * 1.1, b * 0.45 + a * 0.5)).r, Fine = Noise.Sample(NoiseSampler, float2(a * 2.7 - Told.y * 2.3, b * 1.3 + a)).r;
float Front = smoothstep(0.10, 0.80, b), Whole = lerp(0.25, 0.80, a) * smoothstep(-1.05, 0.35, b + (Streaks - 0.5) * 1.5) + 0.40 * Front * lerp(0.35, 1, a);
// THINNER TOWARD THE OUTSIDE, and torn there: it is dust and no feather.
Whole *= lerp(1.0, 0.30, a * a) * lerp(1.0, smoothstep(0.42, 0.72, 0.5 * Streaks + 0.5 * Fine), 0.8 * a);
Whole *= smoothstep(1.0, 0.90, b + (Fine - 0.5) * 0.16) * smoothstep(0.0, 0.14, a) * smoothstep(1.0, 0.93, a) * (0.65 + 0.7 * Fine);
Cover = Told.y > 0 && Whole * (1 - Told.w) * (1 - Told.x) > Dots ? 1 : 0;
Skin = normalize(N + 0.0001);
Rough = 1;
float3 Skins = float3(1.0, 0.975, 0.93) * lerp(0.075, 0.19, Front) * (0.65 + 0.7 * Streaks);
// DUST IN THE AIR IS LIT FROM ALL SIDES.
Glow = Skins * max(Lift, 0.22);
return Skins;
"""
#: GREY ROT TORN OFF A BODY, wet and dark in its folds, its edge in shreds. Lighter than the floor, or nobody sees it fly.
RAG_SKIN = """
float2 q = UV * 4 - 1;
float A = Noise.Sample(NoiseSampler, q * 0.42 + Told.w * 0.01).r, B = Noise.Sample(NoiseSampler, q * 1.3 + 0.3).r;
float In = 1 - max(abs(q.x), abs(q.y)) + (A - 0.5) * 0.9 + (B - 0.5) * 0.45, Dots = InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8);
Cover = Told.y > 0 && Told.x < Dots && In > 0.20 && B > 0.27 + 0.8 * Told.w ? 1 : 0;
Skin = normalize(N * Parameters.TwoSidedSign + 0.0001);
Rough = 0.62;
float3 Skins = lerp(float3(0.055, 0.056, 0.044), float3(0.300, 0.305, 0.255), smoothstep(0.32, 0.68, 0.6 * A + 0.4 * B)) * lerp(0.35, 1, smoothstep(0.20, 0.42, In));
Glow = Skins * max(Lift, 0.12);
return Skins;
"""
#: JUICE OF NIGHTSHADE on the floor: ragged tongues from the middle outward, bottle green and nearly black, wet; dried black from its edge inward half a second later.
SPILL_SKIN = """
float Dots = InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8);
float Own = floor(Told.w + 0.005), Gone = frac(Told.w + 0.005) / 0.98, Opens = 1 - pow(1 - saturate(Told.y / 0.20), 3);
float2 Middle = (UV * 4 - 1) * 1.25, Right = DDX(Middle), Below = DDY(Middle);
float Soft = 1.5 * max(length(Right), length(Below));
float3 Skins = 0, Highs = 0;
Cover = 0;
Rough = 1;
[unroll] for (int Step = 2; Step >= 0; --Step)
{
    float2 w = Middle + (Step == 1 ? Right : Step == 2 ? Below : float2(0, 0)), At = w * 0.7 + Own * float2(0.37, 0.61);
    float A = Noise.Sample(NoiseSampler, At).r, B = Noise.Sample(NoiseSampler, At * 3.3 + 0.4).r, Far = length(w), Turn = atan2(w.y, w.x);
    // THREE AND FIFTEEN TIMES ROUND, so that no seam is seen where the circle closes: the fine one counts most, or the edge has broad lobes like leaves. Each tongue bends a little on its way.
    float Bent = Turn + (A - 0.5) * 0.7 * Far;
    float Broad = Noise.SampleLevel(NoiseSampler, float2(Bent * 0.4775, Own * 0.137 + 0.11), 1).r, Narrow = Noise.SampleLevel(NoiseSampler, float2(Bent * 2.3873, Own * 0.237 + 0.57), 1).r;
    float Reaches = lerp(0.46, 1.04, smoothstep(0.44, 0.66, 0.34 * Broad + 0.66 * Narrow)) * Opens * (1 - 0.5 * Gone);
    float In = Reaches - Far + (B - 0.5) * 0.16;
    // SINGLE DROPS beyond the tongues.
    float Drop = Far < 1.02 * Opens ? smoothstep(0.66, 0.74, B) * smoothstep(-0.42, -0.10, In) - 0.5 : -1;
    // THICK AT ITS EDGE, as what is wet draws itself together.
    Highs[Step] = 2.6 * smoothstep(0.0, 0.10, max(In, Drop * 0.2)) + 1.1 * A;
    // BLACK AFTER A QUARTER OF A SECOND, its edge first.
    float Dries = saturate((Told.y - 0.08) * 5.9 + (0.30 - In) * 0.7 * saturate((Told.y - 0.05) * 8));
    Skins = lerp(float3(0.0035, 0.0120, 0.0062) * (0.55 + 0.9 * A), float3(0.0050, 0.0056, 0.0050), Dries);
    Rough = lerp(0.18, 0.78, Dries);
    Cover = max(saturate(In / Soft + 0.5), saturate(Drop / 0.1 + 0.5)) * (B > 1.15 * Gone - 0.15 ? 1 : 0);
}
Cover = Told.y > 0 && Cover * (1 - Told.x) > Dots ? 1 : 0;
float3 Px = DDX(Where), Py = DDY(Where), Nn = normalize(N), Ax = cross(Py, Nn), Bx = cross(Nn, Px);
float Area = dot(Px, Ax);
Skin = normalize(abs(Area) * Nn - sign(Area) * ((Highs.y - Highs.x) * Ax + (Highs.z - Highs.x) * Bx) + Nn * 0.0000001);
Glow = Skins * Lift;
return Skins;
"""
#: THE SPEAR'S OLD VERTEBRAE AND BLADE: dry bone that is seen against the floor, and of a spine that slides out only what is out.
PUSHED_SKIN = PALE_BONE_SKIN.replace("Cover *= Grain", "Cover *= Told.z > 0.001 ? 0 : 1;\nCover *= Grain")
#: BONE THAT BROKE THROUGH THE FLOOR: pale above, with black earth on its foot. `Told.z` is how high a place is over that.
SHARD_SKIN = PALE_BONE_SKIN.replace("Cover *= Grain", "Skins = lerp(Skins, float3(0.018, 0.014, 0.011), saturate(1.15 - Told.z / 16) * smoothstep(0.30, 0.55, Grain + 0.1));\nCover *= Grain")
#: A CROW IS BLACK and clearly darker than any floor. Only its beak (`beak` in `tools/models/death_crow.py`) and its small eyes are pale.
CROW_SKIN = DRY + """
float Beak = smoothstep(23.6, 24.6, Told.z), Eye = 1 - smoothstep(0.9, 1.3, length(Told.zw - float2(20.3, 3.4)));
Skins = dot(Skins, float3(0.21, 0.72, 0.07)) * lerp(0.10, 0.32, smoothstep(0.45, 0.75, Grain)) + 0.0015;
Skins = lerp(lerp(Skins, float3(0.200, 0.188, 0.155), Beak), float3(0.40, 0.44, 0.45), Eye);
Glow = Skins * Lift;
return Skins;
"""
#: BLACK IRON rubbed grey on its edges, and grey old wood: a nail, a bolt and two coffin boards.
NAIL_SKIN = DRY + """
float Edges = smoothstep(0.70, 0.97, Of.g) * smoothstep(0.25, 0.60, Grain);
Skins = lerp(Skins * 1.25, lerp(Skins, dot(Skins, float3(0.33, 0.34, 0.33)), 0.5) * 3.2 + 0.045, Edges);
// A BOLT IN FLIGHT IS BLACK, its edges hardly lighter: with the worn edges of a nail it was grey in the sun (2026-12-26).
if (Told.z > 0.5) Skins = lerp(float3(0.012, 0.012, 0.014), float3(0.050, 0.050, 0.053), 0.6 * Edges);
Cover *= Grain > Told.w * 1.05 ? 1 : 0;
Glow = Skins * Lift;
return Skins;
"""
#: DIRTY YELLOW-GREY WAX, and a small flame of pale ice blue, its foot nearly dark.
CANDLE_SKIN = DRY + """
float Own = Told.z > -0.5 ? 1 : 0;
// OLD WAX, pale yellow-grey and NOT GOLD: only its brightness is the picture's. A little dirt in its runs.
Skins = Own ? float3(0.02, 0.025, 0.03) : dot(Skins, float3(0.21, 0.72, 0.07)) * float3(1.02, 0.95, 0.76) * lerp(0.62, 1.05, smoothstep(0.35, 0.62, Grain));
Cover *= Own && Told.z < 0.02 ? 0 : Grain > Told.w * 1.05 ? 1 : 0;
Glow = Own ? float3(0.62, 0.86, 1.00) * lerp(1.4, 4.5, Of.g) * Told.z : Skins * Lift;
return Skins;
"""
#: DIRTY FROST: stems of hoarfrost from the middle outward (0), or one jagged seam along X (1); and a straight furrow without any (3). THE FLOOR'S STONES STAY VISIBLE between them and
#: through them. It shoots out at once and crumbles as it is closed. `Told` is as `EARTH` tells it.
FROST_SKIN = """
float Dots = InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8);
float Kind = floor(Told.z + 0.005), Narrow = max(frac(Told.z + 0.005) / 0.98, 0.02), Own = floor(Told.w + 0.005), Gone = frac(Told.w + 0.005) / 0.98;
float2 Middle = (UV * 4 - 1) * 1.25, Right = DDX(Middle), Below = DDY(Middle);
float Opens = 1 - pow(1 - saturate(Told.y / 0.16), 2), Soft = 1.5 * max(length(Right), length(Below));
if (Kind < 0.5 && Dots > 0.62)
{
    // NEVER THICKER THAN THIS, so that the stones and their joints are seen through it everywhere; and what is cut out costs nothing.
    Cover = 0;
    Rough = 1;
    Glow = 0;
    Skin = N;
    return float3(0, 0, 0);
}
// HOARFROST AS IT GROWS ON A TWIG (Pale Vault): seven to eleven crooked stems from 40 cm beside the point outward, no two alike, each thinning out to a point, with
// two side stems at every bend, and fine needles along both sides of all of them. No place is closed for more than 25 cm. Three metres are 1.
float Grows = 0;
if (Kind < 0.5)
{
    const float Gap = 0.0155;
    float Many = 7 + floor(4.99 * frac(Own * 0.618 + 0.3)), Runs = Opens * 1.1, Fuzz = 0.67 * Soft;
    float2 Crooked = Middle + 0.13 * float2(Noise.Sample(NoiseSampler, Middle * 0.9 + float2(Own * 0.37, 0.2)).r - 0.63, Noise.Sample(NoiseSampler, Middle * 0.9 + float2(0.6, Own * 0.61)).r - 0.63);
    [loop] for (int Arm = 0; Arm < (int)Many; ++Arm)
    {
        float4 L = frac(sin(float4(Arm * 12.9 + Own * 7.1, Arm * 39.3 + Own * 3.7, Arm * 73.1 + Own * 5.3, Arm * 21.7 + Own * 9.1) + 1.7) * 43758.5453);
        float Turn = 6.2832 * (Arm + 0.8 * (L.x - 0.5)) / Many + Own, First = 0.14 + 0.09 * L.z, Third = (lerp(0.48, 0.97, Arm == 0 ? 1 : L.y * L.y * (3 - 2 * L.y)) - First) / 3, Bends = L.w > 0.5 ? 1 : -1;
        float2 From = First * float2(cos(Turn), sin(Turn));
        [loop] for (int Knee = 0; Knee < 3; ++Knee)
        {
            float2 Lot = frac(sin(float2(Arm * 17.3 + Knee * 41.9 + Own * 2.3, Arm * 57.1 + Knee * 23.7 + Own * 6.1)) * 43758.5453);
            Bends = -Bends;
            float Goes = Turn + Bends * (0.16 + 0.36 * Lot.x) * (Knee == 0 ? 0.5 : 1);
            float2 Way = float2(cos(Goes), sin(Goes));
            [loop] for (int Part = 0; Part < 3; ++Part)
            {
                // THE STEM ITSELF (0) and its two side stems, one to each side.
                float To = Part == 0 ? Goes : Goes + (Part == 1 ? Bends : -Bends) * (0.62 + 0.4 * frac(Lot.y * 7 + Part * 0.37)), Along = Part == 0 ? 0 : Third * (0.35 + 0.45 * (Part - 1) * Lot.y);
                float Long = Part == 0 ? Third : Third * (0.45 + 0.6 * frac(Lot.x * 5 + Part * 0.61)) * (1 - 0.18 * Knee), Half = (0.010 + 0.009 * L.z) * (Part == 0 ? 1 : 0.6 * (1 - 0.25 * Knee));
                float2 Dir = float2(cos(To), sin(To)), Off = Crooked - From - Way * Along;
                float h = dot(Off, Dir), d = Off.y * Dir.x - Off.x * Dir.y, a = abs(d);
                [branch] if (a < 0.05 && h > 0 && h < Long + 0.04 && First + Knee * Third + Along + h < Runs)
                {
                    float Thins = 1 - (Part == 0 ? (Knee + saturate(h / Long)) / 3 : saturate(h / Long)), Begins = Part == 0 && Knee == 0 ? smoothstep(-0.1, 0.45, h / Long) : 1;
                    float Stem = h < Long ? smoothstep(-Fuzz, Fuzz, Half * Thins * Begins + 0.0015 - a) : 0;
                    float s = (h - a * 0.75) / Gap + (d > 0 ? 0.5 : 0), Lucky = frac(sin(floor(s) * 12.9898 + (d > 0 ? 78.0 : 0) + (Arm * 31 + Knee * 3 + Part) * 7.77) * 43758.5453);
                    float Needle = (0.030 + 0.011 * L.z) * (Part == 0 ? 1 : 0.75) * pow(max(Thins, 0.0001), 0.55) * Begins * (0.25 + 0.75 * Lucky);
                    float Beside = h - a * 0.75 > 0 && h - a * 0.75 < Long && a < Needle ? smoothstep(-Fuzz, Fuzz, 0.0050 * (1 - a / Needle) - abs(frac(s) - 0.5) * Gap * 0.8) : 0;
                    Grows = max(Grows, max(Stem, 0.95 * Beside));
                }
            }
            From += Way * Third;
        }
    }
}
float3 Skins = 0, Highs = 0;
Cover = 0;
[unroll] for (int Step = 2; Step >= 0; --Step)
{
    float2 q = Middle + (Step == 1 ? Right : Step == 2 ? Below : float2(0, 0));
    // IN METRES, or a long seam's frost would be coarser than a short one's.
    float2 At = (Kind > 0.5 ? float2(q.x / Narrow, q.y) * 0.6 : q * 3.6) + Own * float2(3.7, 6.1);
    float A = (0.62 + 0.71 * (Noise.Sample(NoiseSampler, mul(float2x2(0.8, 0.6, -0.6, 0.8), At / 2.6)).r + Noise.Sample(NoiseSampler, mul(float2x2(0.28, 0.96, -0.96, 0.28), ((At / 2.6) * 1.31 + 0.37))).r - 1.24)), B = (0.62 + 0.71 * (Noise.Sample(NoiseSampler, mul(float2x2(0.8, 0.6, -0.6, 0.8), At / 0.74 + 0.3)).r + Noise.Sample(NoiseSampler, mul(float2x2(0.28, 0.96, -0.96, 0.28), ((At / 0.74 + 0.3) * 1.31 + 0.37))).r - 1.24));
    float Fine = Noise.Sample(NoiseSampler, At / 0.31).r, Grain = Noise.Sample(NoiseSampler, At / 0.12 + 0.17).r;
    float Feathers = 0.5 * Fine + 0.35 * Grain + 0.3 * (1 - abs(2 * B - 1.2)), Rime, Crack, Earth = 0, Clods = 0;
    if (Kind > 2.5)
    {
        // A STRAIGHT FURROW, black torn earth, with broken pieces of the floor thrown up along both sides. No frost.
        float Off = abs(q.y) * 0.75, Half = (0.27 + (A - 0.62) * 0.34 + (B - 0.62) * 0.20) * smoothstep(1.0, 0.86, q.x), There = (q.x * 0.5 + 0.5 < saturate(Told.y / 0.33) * 1.02 ? 1 : 0) * (abs(q.x) < 1 ? 1 : 0);
        Rime = 0;
        Crack = 0;
        Earth = smoothstep(Half + 0.01, Half - 0.04, Off) * There;
        Clods = smoothstep(0.60, 0.68, Fine + 0.10 * (Grain - 0.62)) * smoothstep(Half + 0.26, Half + 0.10, Off) * smoothstep(Half - 0.06, Half, Off) * There;
    }
    else if (Kind > 0.5)
    {
        // THE STONE CRACKS FIRST, thin and jagged, a hair of a branch at some corners; along both its sides frost, 10 to 15 cm wide (a sixth to a quarter of half the width) and broken up.
        float x = q.x / Narrow, Saw = abs(frac(x * 0.31 + Own * 0.23) * 2 - 1) - 0.5, Small = abs(frac(x * 0.83 + Own * 0.41) * 2 - 1) - 0.5;
        float Line = 0.62 * Saw + 0.26 * Small + (B - 0.62) * 0.35 + (Grain - 0.62) * 0.05, Off = abs(q.y - Line), From = frac(x * 0.62 + Own * 0.17);
        float There = (q.x * 0.5 + 0.5 < Opens * 1.02 ? 1 : 0) * smoothstep(1.0, 0.93, abs(q.x)), Half = 0.045 * (0.45 + 0.9 * A);
        float Branch = From > 0.62 ? 1 : abs(Off - 0.55 * From);
        Crack = max(1 - smoothstep(0.6 * Half, Half, Off), 0.8 * (1 - smoothstep(0.012, 0.024, Branch))) * There;
        float Wide = 0.17 + 0.09 * saturate((A - 0.45) * 3), Beside = saturate((Off - Half) / Wide);
        Rime = smoothstep(0.50, 0.70, Feathers - 0.20 * Beside) * smoothstep(1.0, 0.80, Beside + (Grain - 0.62) * 0.5) * smoothstep(0.47, 0.56, 0.5 * A + 0.5 * B) * There;
    }
    else
    {
        Rime = min(0.68 * Grows * (0.72 + 0.45 * Fine), 0.70);
        Crack = 0;
    }
    float Stays = B * 1.0 > 1.25 * Gone - 0.10 ? 1 : 0;
    Rime *= Stays;
    Crack *= Stays;
    Earth *= Stays;
    Clods *= Stays;
    Highs[Step] = 2.2 * saturate(Rime) * (0.4 + Fine) - 2.5 * Crack - (Kind > 2.5 ? 7 : 1.5) * Earth + Earth * 3 * Fine + 5 * Clods * Fine;
    // DIRTY: of one colour with Death's ground that hurts, a third darker than it was (the coordinating session, 2026-12-26).
    Skins = Kind < 0.5 ? float3(0.150, 0.158, 0.152) * (0.55 + 0.7 * Grain) * (0.6 + 0.45 * smoothstep(0.45, 0.72, B)) : float3(0.30, 0.32, 0.31) * (0.6 + 0.5 * Grain);
    // THE BROKEN PIECES ARE OF THE FLOOR, and as dark as it is.
    Skins = lerp(Skins, float3(0.045, 0.041, 0.036) * (0.5 + 0.8 * Grain), Clods);
    Skins = lerp(lerp(Skins, float3(0.013, 0.0115, 0.010) * (0.5 + Fine), saturate(Earth * 1.2)), float3(0.006, 0.006, 0.006), saturate(Crack * 1.3));
    Rough = lerp(0.93, 0.6, saturate(Rime) * (1 - Earth));
    Cover = saturate(max(max(0.88 * Rime, Crack), max(0.95 * Earth, Clods)));
}
Cover = Told.y > 0 && Cover * (1 - Told.x) > Dots ? 1 : 0;
float3 Px = DDX(Where), Py = DDY(Where), Nn = normalize(N), Ax = cross(Py, Nn), Bx = cross(Nn, Px);
float Area = dot(Px, Ax);
Skin = normalize(abs(Area) * Nn - sign(Area) * ((Highs.y - Highs.x) * Ax + (Highs.z - Highs.x) * Bx) + Nn * 0.0000001);
Glow = Skins * Lift;
return Skins;
"""
#: A SUNKEN WOUND: black in its depth. Its own picture cuts its edge.
PRINT_SKIN = DRY + """
Skins *= lerp(0.25, 1, saturate(Of.g * 1.2)) * lerp(0.5, 1, Told.z);
Cover *= Of.b > 0.33 && Grain > Told.w * 1.05 ? 1 : 0;
Glow = Skins * Lift;
return Skins;
"""
#: BLACK EARTH, and frozen earth with cracks and a thin grey rime along them. It has no picture of its own: the cloth's place in the shared one says only
#: where on the sheet a point is.
EARTH_SKIN = """
float Dots = InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8);
float Kind = floor(Told.z + 0.005), Narrow = max(frac(Told.z + 0.005) / 0.98, 0.05), Own = floor(Told.w + 0.005), Gone = frac(Told.w + 0.005) / 0.98;
// FROM -1 TO 1 where it is as long and as wide as it was asked for; `w` in the same measure both ways.
float2 Middle = (UV * 4 - 1) * 1.25, Right = DDX(Middle), Below = DDY(Middle);
float Opens = 1 - pow(1 - saturate(Told.y / 0.24), 2);
// THE BROKEN EARTH ROUND A REAL PIT: long as a grave or round as Open Grave's, and nothing in its middle, which is most of it.
bool Alone = Kind > 4.5 && Kind < 5.5, Torn = Kind > 6.5, Long = Kind < 0.5 || Torn || (Alone && Narrow < 0.9);
// AN EDGE IS AS SOFT AS ONE DOT IS WIDE, which `Dots` spreads over eight pictures.
float Soft = 1.5 * max(length(Right * float2(1, Narrow)), length(Below * float2(1, Narrow)));
float3 Skins = 0, Lit = 0, Highs = 0;
Cover = 0;
if (Alone && !Long && abs(length(Middle) - 0.91) > 0.28)
{
    Skin = N;
    Rough = 1;
    Glow = 0;
    return Skins;
}
// THE SLOPE IS MEASURED ANEW FOR EVERY DOT: how high it is one dot to the right and one dot below is worked out as well. The graphics card's own way
// (DDX of the height) measures once for two by two dots, and the edge of a grave had steps as wide as that.
[unroll] for (int Step = 2; Step >= 0; --Step)
{
    float2 q = Middle + (Step == 1 ? Right : Step == 2 ? Below : float2(0, 0)), w = q * float2(1, Narrow);
    // CLODS AS LARGE AS THOSE OF A SMALL GRAVE round one of ten metres.
    float2 At = w * (Alone && !Long ? 1.25 : 0.55) + Own * float2(0.37, 0.61);
    float A = Noise.Sample(NoiseSampler, At).r, B = Noise.Sample(NoiseSampler, At * 3.1 + 0.4).r, C = Noise.Sample(NoiseSampler, At * 8.3 + 0.7).r;
    // HOW FAR INSIDE ITS EDGE: a grave has long straight sides, torn corners and a rim as wide at its ends as at its sides; frozen ground is round.
    float2 s = max(float2(1 - (1 - abs(q.x)) / Narrow, abs(q.y)), 0);
    s *= s;
    // THE SEVENTH IS A HOLE THAT BROKE OPEN: no side of it is straight and its rim has crumbled in.
    float In = Torn ? 1 - sqrt(s.x + s.y) + (A - 0.62) * 0.70 + (B - 0.62) * 0.50 + (C - 0.62) * 0.24 : Long ? 1 - pow(dot(s, s), 0.25) : 1 - length(q), Bends = (A - 0.5) * 0.34 + (B - 0.5) * 0.16;
    In += Torn ? -(1 - Opens) * 1.1 - Gone * 1.25 : Alone ? Bends * (Long ? 0.5 : 0.22) : Bends - (1 - Opens) * 1.1 - Gone * 1.25;
    float High = 0;
    if (Alone)
    {
        // OVER THE RIM of the pictures in `tools/death_ground_pictures.py`: closed along it, single clods farther out and out over the pit.
        float D = Noise.Sample(NoiseSampler, At * 5.3 + 0.2).r;
        float Near = saturate(1 - abs(In - 0.09) / ((Long ? 0.34 : 0.15) * (0.45 + 0.9 * A))) * Opens * (1 - Gone), Over = 0.9 * Near + 0.7 * D + 0.3 * C - 1.02;
        High = 7 * smoothstep(0, 0.35, Over) + 3 * C;
        Skins = lerp(float3(0.012, 0.009, 0.007), float3(0.050, 0.040, 0.031), saturate(0.7 * C + 0.5 * B)) * lerp(0.6, 1.1, smoothstep(0, 0.3, Over));
        Cover = Near > 0 ? saturate(Over / (Soft * (Long ? 1 / Narrow : 3)) + 0.5) : 0;
    }
    else if (Kind < 0.5 || Torn)
    {
        // THE HOLE IS BLACK. Broken earth lies heaped round it: clods, some of them out over the hole, and crumbs on the floor.
        float D = Noise.Sample(NoiseSampler, At * 5.3 + 0.2).r, Clod = smoothstep(0.50, 0.68, D) * smoothstep(-0.26, -0.02, In);
        float Hole = smoothstep(0.15, 0.31, In - 0.13 * Clod + (C - 0.5) * 0.10), Rim = smoothstep(-0.10, 0.12, In) * (1 - Hole), Dot = Soft / Narrow;
        High = Rim * (4 + 3 * C) + 4.5 * Clod * (1 - 0.6 * Hole) - 9 * Hole;
        Skins = lerp(float3(0.012, 0.009, 0.007), float3(0.050, 0.040, 0.031), saturate(0.7 * C + 0.5 * B)) * lerp(1, 0.05, Hole) * lerp(0.72, 1.12, max(Clod, 0.5 * Rim));
        Cover = max(saturate((In + (C - 0.5) * 0.16) / Dot + 0.5), In > -0.24 ? saturate((0.7 * D + 0.3 * C - 0.57 + 0.9 * In) / (0.6 * Dot) + 0.5) : 0);
    }
    else if (Kind > 1.5 && Kind < 2.5)
    {
        // A HEAP: crumbs all over it, its foot torn. It falls flat first and is gone after that.
        In += Gone * 1.25 - 2.5 * saturate(Gone - 0.55);
        High = 9 * C + 5 * B;
        Skins = lerp(float3(0.012, 0.009, 0.007), float3(0.062, 0.049, 0.037), saturate(0.7 * C + 0.5 * B));
        Cover = max(saturate((In - 0.06) / Soft + 0.5), In > -0.16 && C > 0.58 ? 1 : 0);
    }
    else
    {
        float Vein = 1 - abs(2 * Noise.Sample(NoiseSampler, At * 1.7 + (B - 0.5) * 0.16).r - 1), Crack = smoothstep(0.93, 0.985, Vein), Frost = smoothstep(0.80, 0.95, Vein) * (1 - Crack);
        Frost = saturate(Frost * 0.8 + 0.7 * smoothstep(0.16, 0.0, In) * smoothstep(0.35, 0.6, C));
        // THE SIXTH IS THE GRAVE COLD THAT LAST TOLL LEAVES, twice as large: two sets of long cracks that no piece of the ground repeats, and light only deep in them.
        bool Wide = Kind > 5.5;
        float First = 1 - abs(2 * Noise.Sample(NoiseSampler, At * 0.61 + (B - 0.5) * 0.05).r - 1), Second = 1 - abs(2 * Noise.Sample(NoiseSampler, float2(At.x * 0.81 - At.y * 0.59, At.x * 0.59 + At.y * 0.81) * 0.83 + 0.37 + (B - 0.5) * 0.05).r - 1);
        float Both = max(First, Second - 0.01), Deep = smoothstep(0.978, 0.996, Both) * smoothstep(0.34, 0.60, C * 0.5 + A * 0.5);
        Crack = Wide ? smoothstep(0.940, 0.982, Both) : Crack;
        // THE FOURTH KIND IS GRAVEBELL'S: no rime on it, because it slows nobody, and a cold light deep in its cracks.
        Frost *= Kind > 3.5 ? 0 : 1;
        Lit = Kind > 3.5 ? float3(0.42, 0.60, 0.70) * (Wide ? 0.5 * Deep : Crack) * (0.50 + 0.16 * sin(Told.y * 1.7 + At.x * 5 + At.y * 3)) : 0;
        High = 2.5 * C + 1.5 * Frost - 5 * Crack;
        Skins = lerp(float3(0.014, 0.013, 0.013), float3(0.046, 0.044, 0.042), C) * (1 - 0.9 * Crack);
        Skins = lerp(Skins, float3(0.21, 0.215, 0.21), 0.55 * Frost);
        Cover = max(saturate(In / Soft + 0.5), In > -0.10 && C > 0.62 ? 1 : 0);
    }
    Highs[Step] = High;
}
Cover = Told.y > 0 && Cover * (1 - Told.x) > Dots ? 1 : 0;
float3 Px = DDX(Where), Py = DDY(Where), Nn = normalize(N);
float3 Ax = cross(Py, Nn), Bx = cross(Nn, Px);
float Area = dot(Px, Ax);
Skin = normalize(abs(Area) * Nn - sign(Area) * ((Highs.y - Highs.x) * Ax + (Highs.z - Highs.x) * Bx) + Nn * 0.0000001);
Rough = Kind < 0.5 || Kind > 1.5 ? 0.97 : 0.75;
Glow = Skins * Lift + Lit;
return Skins;
"""
#: A SHADOW, so nothing is lit: black, the floor seen through a third of it, and a thin pale rim, without which it is not seen on a black floor.
HOUR_SKIN = """
float Dots = InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8);
// HOW FAR TO THE SIDE, from -1 to 1: the cloth's picture lies in the first half of the shared one, both ways.
float Since = Told.w, u = Told.z, Across = UV.y * 4 - 1;
float Grain = Noise.Sample(NoiseSampler, float2(u * 1.4, Across * 0.35)).r;
// THE RIM lies along its outer edge.
float Edge = smoothstep(0.80, 0.97, abs(Across) + (Grain - 0.5) * 0.12);
// THE CUT runs back along it from the point to the enemy in a tenth of a second.
float Runs = Since > 0 ? 1 - saturate(Since / 0.10) : 2, Cut = Since > 0 && Since < 0.22 ? smoothstep(0.24, 0.0, abs(u - Runs)) * smoothstep(0.75, 0.1, abs(Across)) : 0;
// THEN IT BREAKS UP from its point inward.
float Goes = saturate((Since - 0.14) / 0.42);
Cover = Told.y > 0 && Dots > Told.x && Dots < 0.72 + 0.28 * max(Edge, Cut) && Grain > Goes * (0.55 + 0.75 * u) ? 1 : 0;
Skin = normalize(N + 0.0001);
Rough = 1;
Glow = float3(0.42, 0.60, 0.70) * (0.10 * Edge * (Since > 0 ? 1 - Goes : 1) + 2.2 * Cut);
return float3(0.001, 0.001, 0.0012);
"""
#: RIME, GREY ROT AND DRY ASH, laid over an enemy's own material: one material for all three, because a body has one place for such a layer. Everything is measured
#: on the body AS ITS MODEL WAS MADE, before its bones move it, so that the rime stays on the shin that is lifted and the rot stays at its wound.
#: `Bottom` and `Tall` are where the model's feet are and how tall it is, `Wound` and `RotCm` the wound's middle and how far the rot reaches.
#: RIME climbs from `RimeWas` to `RimeTo` (a share of the height; 0 is none) and at its end melts in patches. ROT creeps out from its
#: wound, and at its end falls to dust. ASH lies over the whole body of an enemy that deals less damage: it climbs from `AshWas` (a share of the height) to the head
#: when `AshTo` is 1, and at its end goes the same way back, the head first. `Behind` is what the body itself looks like there, and `Expose` how bright the picture is made.
REACH = """
float Up = (P.z - Bottom) / max(Tall, 1), Climbs = saturate((Now - RimeFrom) / 0.35), Goes = saturate((Now - RimeEnds) / 0.45);
float Reach = lerp(RimeWas, RimeTo, 1 - (1 - Climbs) * (1 - Climbs));
"""
#: NO CORNER OF A MODEL IS MOVED, so nothing of these three can stick out of a body. FROM PLAY, 2027-01-01: the rime used to be a crust of white and nearly black pieces, every
#: fifth corner of it pushed out 4 to 11 cm, and the owner saw "stone spurs ... sticking out of them".
BODY = REACH + """
float2 Flat = P.xz / 34 + P.y * float2(0.011, 0.007), Other = P.yz / 21 + P.x * float2(0.009, 0.013);
float A = Noise.Sample(NoiseSampler, Flat).r, B = Noise.Sample(NoiseSampler, Other).r, C = Noise.Sample(NoiseSampler, Flat * 3.7 + 0.4).r;
// WHAT THE BODY ITSELF LOOKS LIKE HERE: its light and shade stay readable through rime and ash, and what shines on a body shines on.
float Grit = Noise.Sample(NoiseSampler, Other * 6.1 + 0.2).r;
float3 Seen = Behind * max(Expose, 0);
float Bright = max(Seen.r, max(Seen.g, Seen.b)), Chroma = Bright - min(Seen.r, min(Seen.g, Seen.b)), Shade = lerp(0.62, 1.18, Bright / (Bright + 0.07));
float Shines = saturate(smoothstep(0.45, 1.1, Chroma) + smoothstep(1.6, 3.0, Bright));
// RIME IS A THIN COOL FILM OF FINE GRAIN, and the body is seen through it: its cover counts for more than its colour on a thin leg. Its upper border is ragged and thins out over a hand's breadth, so that ankle, knee and hip are told apart; at its end it melts in patches.
float In = (Reach - Up) * Tall + (A - 0.5) * 16 + (Noise.Sample(NoiseSampler, float2(P.x + P.y, P.z * 0.16) / 9).r - 0.5) * 8;
float Rime = Reach > 0.001 ? smoothstep(-2, 12, In) * (Goes > 0 ? smoothstep(0.0, 0.12, C * 0.6 + B * 0.4 - Goes * 1.1) : 1) : 0;
float RimeCover = saturate(Rime * (0.30 + 1.1 * C) * (0.55 + 0.9 * Grit)) * 0.42 * (1 - 0.6 * Shines);
float3 RimeColour = float3(0.150, 0.185, 0.225) * (0.75 + 0.3 * C + 0.3 * Grit) * Shade;
// THE ROT: nearly black where the wound is, grey round it, and at its edge a border of ash that shows it on a dark body.
float3 Off = P - Wound;
float Far = length(Off), Creeps = saturate((Now - RotFrom) / 0.7), Most = max(RotCm, 1);
float Wide = 1.3 * RotCm * (1 - (1 - Creeps) * (1 - Creeps));
float Inside = RotCm > 0.1 ? (Wide - Far) / Most + (A - 0.5) * 0.75 : -1;
float Rot = smoothstep(0.0, 0.10, Inside), Black = smoothstep(0.12, 0.52, Inside), Ash = Rot * smoothstep(0.20, 0.06, Inside);
// LONG BLACK VEINS over the whole trunk and into the arms, thinner the further out they are.
float3 Way = Off / max(Far, 0.1);
float Bends = (A - 0.5) * 0.13 + (B - 0.5) * 0.05, Out = Far / (3.4 * Most);
float Vein = 1 - abs(2 * Noise.Sample(NoiseSampler, float2(Way.x * 0.45 + Way.y * 0.55 + Bends, Way.z * 0.75 - Way.y * 0.30 - Bends)).r - 1);
Vein = RotCm > 0.1 ? smoothstep(lerp(0.80, 0.90, Out), lerp(0.88, 0.96, Out), Vein) * smoothstep(1.0, 0.8, Out / max(saturate((Now - RotFrom) / 1.1), 0.01)) : 0;
float Dust = saturate((Now - RotEnds) / 0.5);
float Left = Dust > 0 ? smoothstep(0.0, 0.08, C * 0.6 + B * 0.4 - Dust * 1.1) : 1;
float RotCover = max(Rot * 0.86, Vein * 0.55) * Left;
float3 RotColour = lerp(lerp(float3(0.040, 0.038, 0.034), float3(0.095, 0.091, 0.082), A), float3(0.014, 0.013, 0.012), Black);
RotColour = lerp(RotColour, float3(0.150, 0.145, 0.133), Ash * smoothstep(0.35, 0.55, C + 0.15));
RotColour = lerp(RotColour, float3(0.018, 0.017, 0.017), Vein);
// DRY ASH.
float AshReach = saturate(AshWas + (min(Now, AshEnds) - AshFrom) / 0.4) - saturate((Now - AshEnds) / 0.4);
float AshOn = AshTo > 0.001 ? smoothstep(-0.03, 0.05, AshReach * 1.22 - 0.10 - Up + (A - 0.5) * 0.10) : 0;
// IT SETTLES ON WHAT FACES UP and leaves the hollows dark.
float Faces = normalize(N).z, Settles = (Faces > 0 ? 0.62 + 0.22 * Faces : 0.62 + 0.14 * Faces) * lerp(0.74, 1, smoothstep(0.004, 0.05, Bright));
float Veined = Noise.Sample(NoiseSampler, Other * 0.45 + 0.23).r;
// FAINT: dark cracks over light ash were a pattern of white and black pieces at the game's distance, which the owner disliked in the rime (2027-01-01).
float Crack = smoothstep(0.80, 0.93, 1 - abs(2 * Veined - 1));
float AshCover = AshOn * Settles * (1 - 0.94 * Shines);
float3 AshColour = float3(0.140, 0.134, 0.122) * (0.66 + 0.38 * C + 0.30 * Grit) * Shade * (1 - 0.28 * Crack);
// RIME LIES ON TOP; the rot is sunk in; the ash is under both.
Cover = max(RimeCover, RotCover);
float On = saturate(RimeCover / max(Cover, 0.001));
float High = 0.25 * Grit * Rime - 2.2 * Rot * Left * smoothstep(0.0, 0.7, Inside) - 0.6 * Vein + AshOn * (1 - Cover) * (0.35 * Grit - 0.15 * Crack);
float3 Px = DDX(Where), Py = DDY(Where), Nn = normalize(N);
float3 Ax = cross(Py, Nn), Bx = cross(Nn, Px);
float Area = dot(Px, Ax);
Skin = normalize(abs(Area) * Nn - sign(Area) * (DDX(High) * Ax + DDY(High) * Bx) + Nn * 0.0000001);
float Over = Cover;
Cover = Over + AshCover * (1 - Over);
float Ashen = AshCover * (1 - Over) / max(Cover, 0.001);
Rough = lerp(lerp(0.95, 0.55, On), 1, Ashen);
float3 Skins = lerp(lerp(RotColour, RimeColour, On), AshColour, Ashen);
Glow = Skins * Lift;
return Skins;
"""
#: GRAVE SHROUD: LINEN WOUND ROUND A BODY AND DRAWN ON IT, so that it stands off nowhere. It is worked out in the body's own space as it was modelled, and so moves
#: with the skin, lies on what is worn as on what is bare, and follows every slider. THE GAME TELLS IT FIVE LINES of the wearer's bones, from and to: the trunk, both
#: upper arms and both thighs; a line of no length is left out. Round each line go two layers of bands 6 to 9 cm wide, one slanting against the other. Each band is a slice
#: of the body between two slanting planes, so it closes behind the back and may have its own width, tone and tears; some are missing, and there clothes or armour show.
#: NEUTRAL GREY: olive strips that stood off the body were what the owner disliked (2027-01-01).
SHROUD_LOOK = """
float3 From_[5] = {Hips, LeftShoulder, RightShoulder, LeftHip, RightHip}, To_[5] = {Neck, LeftElbow, RightElbow, LeftKnee, RightKnee};
float Nearest = 1000, Next = 1000, T = 0, Long = 1, Part = -1;
float3 Along = float3(0, 0, 1), Q = 0;
[unroll] for (int Line = 0; Line < 5; ++Line)
{
    float3 Way = To_[Line] - From_[Line];
    float Is = length(Way);
    Way /= max(Is, 1);
    float S = dot(P - From_[Line], Way) / max(Is, 1);
    // THE FOREARM IS THE ARM'S TOO, so that nothing is wound round it and no other line takes it.
    float Far = Is < 1 ? 1000 : length(P - From_[Line] - Way * clamp(S, 0, Line == 1 || Line == 2 ? 2.3 : 1) * Is) / (Is * (Line == 0 ? 0.38 : Line < 3 ? 0.22 : 0.26));
    if (Far < Nearest)
    {
        Next = Nearest;
        Nearest = Far;
        T = S;
        Long = Is;
        Part = Line;
        Along = Way;
        Q = P - From_[Line];
    }
    else
    {
        Next = min(Next, Far);
    }
}
bool Trunk = Part < 0.5, Arm = Part > 0.5 && Part < 2.5;
float3 Side = Arm ? float3(0, 1, 0) : float3(1, 0, 0);
Side = normalize(Side - Along * dot(Side, Along) + float3(0.00001, 0, 0));
float Round = atan2(dot(Q, cross(Along, Side)), dot(Q, Side) + 0.00001), U = Round * Long * (Trunk ? 0.30 : Arm ? 0.20 : 0.22);
float A = Noise.Sample(NoiseSampler, P.xz / 31 + P.y * float2(0.013, 0.017)).r, B = Noise.Sample(NoiseSampler, P.xz / 9 + P.y * float2(0.05, -0.04) + float2(0.3, 0)).r;
// WHERE IT ENDS: under the neck, over the elbows and over the knees, along a slanting band and torn.
float Slant = dot(Q, Side) * 0.3;
float Room = min((T - (Trunk ? -0.45 : Arm ? -0.50 : -0.35)) * Long + Slant, ((Trunk ? 0.97 : Arm ? 0.88 : 0.84) - T) * Long - Slant) + (A - 0.6) * 5;
Room = Nearest > 3 ? -100 : Room;
// IT WINDS UP from the hips to the shoulders, each turn a little behind the one before, and falls away from the shoulders down.
float Share = max(Trunk ? T : Arm ? 1 - 0.4 * T : 0.45 * T, 0), Winds = saturate((Now - From) / 0.5), Falls = saturate((Now - Ends) / 0.4);
Room = min(Room, 50 * (Winds * 1.3 - Share - 0.14 * (Round / 6.2832 + 0.5)));
Room = min(Room, 50 * (1.15 * (1 - Falls) - Share - 0.12 * A));
float3 Dx = DDX(P), Dy = DDY(P);
float Foot = max(max(length(Dx), length(Dy)), 0.01);
float2 Inside = 0, Tone = 0, Thick = 0;
[unroll] for (int Layer = 0; Layer < 2; ++Layer)
{
    float H = dot(Q, normalize(Along + Side * (Layer == 0 ? 0.26 : -0.36) * (Trunk ? 1 : 1.25))) + 3.3 * Layer + (A - 0.6) * 1.1 + (Trunk ? 16 : -16) * Falls * Falls + 60;
    float Own = Part * 37.1 + Layer * 71.7, Row = floor(H / 7.5);
    // EACH BORDER BETWEEN TWO BANDS LIES UP TO 0.75 CM from its place, so a band is 6 to 9 cm wide.
#define BORDER(n) ((n) * 7.5 + (frac(sin((n) * 12.9898 + Own) * 43758.5453) - 0.5) * 1.5)
#define THERE(n) (frac(sin((n) * 12.9898 + Own + 19.3) * 43758.5453) > (Layer == 0 ? 0.24 : 0.46))
    Row += H < BORDER(Row) ? -1 : H > BORDER(Row + 1) ? 1 : 0;
    float Down = H - BORDER(Row), Up = BORDER(Row + 1) - H, Near = min(Down, Up), Luck = frac(sin(Row * 12.9898 + Own + 38.6) * 43758.5453);
    // TORN IN PLACES, and frayed.
    float Holes = smoothstep(0.72, 0.90, Noise.Sample(NoiseSampler, float2(U / 34 + Row * 0.37, H / 13 + Layer * 0.5)).r);
    float In = THERE(Row) ? Near - 0.15 - 2.8 * Holes - 0.28 * (B - 0.5) : THERE(Down < Up ? Row - 1 : Row + 1) ? -Near : -9;
#undef BORDER
#undef THERE
    In = min(In, Room);
    // THE WEAVE IS SEEN FROM NEAR and fades before its threads are finer than the picture's dots.
    float Weave = (0.5 + 0.5 * sin(U * 17)) * (0.5 + 0.5 * sin(H * 17)), Seen = saturate(1.5 - Foot * 9);
    float Crease = Noise.Sample(NoiseSampler, float2(U / 30 + Luck, H / 6.5)).r;
    Inside[Layer] = In;
    // A THIN SHADOW LINE ALONG EACH EDGE, never thinner than a dot of the picture.
    Tone[Layer] = (0.78 + 0.36 * Luck) * (0.88 + 0.24 * B) * lerp(1, 0.62 + 0.75 * Weave, Seen) * (0.82 + 0.30 * Crease) * lerp(0.30, 1, smoothstep(0, max(0.6, Foot * 1.3), In));
    Thick[Layer] = 0.32 * Crease + 0.05 * Weave * Seen + 0.28 * smoothstep(0, 1, In);
}
// THE UPPER LAYER THROWS ITS SHADOW on the lower, and both on the body.
Tone.x *= lerp(0.42, 1, smoothstep(0, 1.7 + Foot, -Inside.y));
float2 On = saturate(Inside / Foot + 0.5);
float Cloth = max(On.x, On.y), Under = 0.6 * smoothstep(1.1 + Foot, 0, -max(Inside.x, Inside.y));
float High = lerp(Thick.x, Thick.y + 0.3, On.y) * Cloth;
Cover = Cloth + Under * (1 - Cloth);
float3 Skins = float3(0.170, 0.169, 0.167) * lerp(Tone.x, Tone.y, On.y) * lerp(0.5, 1, smoothstep(0, 0.12, Next - Nearest)) * Cloth / max(Cover, 0.001);
float3 Px = DDX(Where), Py = DDY(Where), Nn = normalize(N), Ax = cross(Py, Nn), Bx = cross(Nn, Px);
float Area = dot(Px, Ax);
Skin = normalize(abs(Area) * Nn - sign(Area) * (DDX(High) * Ax + DDY(High) * Bx) + Nn * 0.0000001);
Rough = 0.95;
Glow = Skins * Lift;
return Skins;
"""
SHROUD_SCALARS = {"From": 0.0, "Ends": NEVER, "Lift": 0.06}
#: The five lines, as the game names them. Of no length until it does.
SHROUD_LINES = ("Hips", "Neck", "LeftShoulder", "LeftElbow", "RightShoulder", "RightElbow", "LeftHip", "LeftKnee", "RightHip", "RightKnee")
#: A SOUL HANGS HALF OUT OF ITS BODY: the same model on the same bones, drawn once more and pulled out from the hips up, toward `Away`, swaying. It is
#: seen most where it is seen from the side. When it is let go it snaps back in.
SOUL_MOVES = """
float Up = saturate((P.z - Bottom) / max(Tall, 1)), t = max(Now - BornAt, 0);
float Pull = 1 - pow(1 - saturate(t / 0.32), 3), Back = saturate((Now - ClosesAt) / 0.16);
Pull = Pull * (1 + 0.10 * sin(Now * 1.9) * saturate(t)) * (1 - Back * Back);
float Part = smoothstep(0.42, 1.0, Up);
float3 Side = float3(-Away.y, Away.x, 0) * 0.16 * sin(Now * 2.3 - Up * 4);
Told = float2(smoothstep(0.40, 0.62, Up), Pull);
return ((Away + Side) * 0.36 + float3(0, 0, 0.14)) * World * Part * Pull;
"""
SOUL_LOOK = """
float2 At = float2(P.x + P.y * 0.6, P.z * 0.45) / 60;
float Strings = Noise.Sample(NoiseSampler, At + float2(0, -Now * 0.16)).r, Wisps = Noise.Sample(NoiseSampler, At * 2.7 + float2(0.3, -Now * 0.31)).r;
float Rim = pow(1 - saturate(abs(dot(normalize(N), normalize(Camera)))), 1.6);
Cover = saturate(Told.x * saturate(Told.y * 1.5) * (0.10 + 0.80 * Rim) * (0.35 + 0.95 * Strings * (0.5 + Wisps)));
return Ice * (0.16 + 0.42 * Rim) + 0.05;
"""
#: A BLADE'S EDGE IS PALE: laid over the weapon in the hand. `Middle` and `Across` are measured on its own model, `Half` is half its width.
EDGE_LOOK = """
float Off = abs(dot(P - Middle, Across)) / max(Half, 0.1), Far = (P.z - Hand) / (Ends - Hand);
float Grain = Noise.Sample(NoiseSampler, float2(P.x + P.y, P.z) / 24 + float2(0, Now * 0.05)).r;
float On = 1 - pow(1 - saturate((Now - BornAt) / 0.25), 2);
float Goes = saturate((Now - ClosesAt) / 0.3);
// FROM THE HAND TO THE POINT it runs along the edge, and it goes the same way.
float Edge = smoothstep(0.50, 0.85, Off + (Grain - 0.5) * 0.18) * smoothstep(0.16, 0.30, Far) * step(Far, On * 1.05) * step(Goes * 1.05, Far);
Cover = Edge * 0.85;
return Ice * 0.75 + 0.18;
"""
BODY_SCALARS = {"Bottom": 0.0, "Tall": 180.0, "RimeWas": 0.0, "RimeTo": 0.0, "RimeFrom": 0.0, "RimeEnds": NEVER, "RotCm": 0.0, "RotFrom": 0.0,
                "RotEnds": NEVER, "AshWas": 0.0, "AshTo": 0.0, "AshFrom": 0.0, "AshEnds": NEVER, "Lift": 0.06}
#: The model it is put on, what moves it, its skin, and whether both sides are drawn.
#: THE BANNER that the minion carries round which Pall of Ending stands: three torn strips of linen close beside each other. Its bar turns with
#: whoever carries it, so these hang along the bar and not along a direction of the room.
BANNER = HANG.replace("Level = normalize(East)", "Level = normalize(float3(1, 0, 0) - Up * Up.x)").replace("Shape.y * 1.25", "Shape.y * 0.92").replace("Fans = 1", "Fans = 0")
#: ITS POLE AND BAR: the game's own spear, old and rusted, upright and stiff. Shape = (0, how high the middle of the model lies over its own nought, its size).
POLE = AGE + """
float Up = 1 - pow(1 - saturate(t / 0.45), 3), Gone = saturate((ClosingSeconds - Left) / ClosingSeconds);
float3 To = float3(P.xy, P.z - Shape.y) * Shape.z * Up + normalize(Fall) * 490 * pow(Gone * ClosingSeconds, 2);
Bent = N;
Told = float4(See, t, 0, Gone);
return To - P;
"""
#: PALL OF ENDING'S FLOOR, a decal that goes along with whoever carries it. ITS GRAIN STAYS WHERE IT IS on the floor (`World`), so the grey moves over
#: the stones and is not dragged across them. It begins slowly and ends at once. `Reach` is half the decal's width for a radius of 1.
PALL = """
float r = length((UV - 0.5) * 2 * Reach), t = max(Now - BornAt, 0);
float Broad = Noise.SampleLevel(NoiseSampler, World.xy, 2).r, Fine = Noise.SampleLevel(NoiseSampler, World.xy * 5, 1).r;
float Creeps = Noise.SampleLevel(NoiseSampler, World.xy * 3 + Now * float2(0.011, -0.007), 1).r;
float s = saturate(t / 1.2), Front = s * s * (3 - 2 * s), Edge = Front * (0.99 - 0.05 * Broad), In = smoothstep(0, 0.025, Edge - r);
float Goes = saturate((Now - ClosesAt) / 0.4), Stays = smoothstep(Goes * 1.15 - 0.15, Goes * 1.15 + 0.001, Broad * 0.5 + Fine * 0.5);
// RIME WHERE IT ENDS, broken, and thin veins of it further in that come and go.
float Rim = smoothstep(0.055, 0.0, Edge - r) * smoothstep(0.42, 0.6, Fine) + 0.35 * smoothstep(0.035, 0.0, abs(Creeps - 0.5)) * smoothstep(0.35, 0.6, Broad);
Cover = In * Stays * saturate(0.60 + 0.12 * Fine + 0.25 * Rim);
return lerp(float3(0.082, 0.081, 0.078) * (0.55 + 0.9 * Fine), float3(0.33, 0.345, 0.35), saturate(Rim));
"""
PALL_SCALARS = {"BornAt": 0.0, "ClosesAt": NEVER, "Reach": 1.05}
#: A WEAPON IN THAT PALL turns dull black, in spots that grow together.
DULL = """
float Grain = Noise.Sample(NoiseSampler, float2(P.x + P.y, P.z) / 31).r;
float On = saturate((Now - BornAt) / 0.8) * (1 - saturate((Now - ClosesAt) / 0.4));
Cover = 0.88 * smoothstep(1 - On * 1.25, 1.2 - On * 1.25, Grain);
return float3(0.0045, 0.0045, 0.005) * (0.6 + 0.8 * Grain);
"""
DULL_SCALARS = {"BornAt": 0.0, "ClosesAt": NEVER}
#: A THROWN SPEAR IS PALE BONE while it flies, whatever it is made of in the hand. It lies on the weapon's own model, so it reads no picture of ours by that model's places.
FLOWN = """
float Grain = Noise.Sample(NoiseSampler, float2(P.x + P.y, P.z * 0.35) / 19).r, Broad = Noise.Sample(NoiseSampler, float2(P.x - P.y, P.z * 0.8) / 63 + 0.4).r;
return lerp(float3(0.200, 0.180, 0.130), float3(0.520, 0.485, 0.395), smoothstep(0.42, 0.75, 0.6 * Grain + 0.4 * Broad));
"""

SIGNS = {"Bones": ("SM_Death_bones", RISE, SPINE_SKIN, False),
         "Cloth": ("SM_Death_burial_cloth", DRAPE, CLOTH_SKIN, True), "Knife": ("SM_Death_wraith_knife", FLY, KNIFE_SKIN, False),
         "Hour": ("SM_Death_burial_cloth", HOUR, HOUR_SKIN, True), "Arm": ("SM_Death_bony_arm", ARM, ARM_SKIN, False),
         "String": ("SM_Death_bone_necklace", STRING, ARM_SKIN, False), "Grass": ("SM_Death_grass_1", GRASS, GRASS_SKIN, True),
         "Chain": ("SM_Death_chain", CHAIN, CHAIN_SKIN, False), "Coffin": ("SM_Death_coffin_whole", COFFIN, BONE_SKIN, False),
         "Bell": ("SM_Death_husk_bell", BELL, ARM_SKIN, False), "Earth": ("SM_Death_burial_cloth", EARTH, EARTH_SKIN, True),
         "Banner": ("SM_Death_linen", BANNER, LINEN_SKIN, True), "Soul_Flies": ("SM_Death_face", SOUL_FLIES, FACE_SKIN, True),
         # THE GREATSWORD'S AND THE WAND'S.
         "Toll": ("SM_Death_bell", TOLL, IRON_SKIN, False), "Stone": ("SM_Death_gravestone_1", COFFIN, BONE_SKIN, False),
         "Slab": ("SM_Death_slab", LID, LID_SKIN, False), "Slab_Broken": ("SM_Death_slab_broken", CRACKS, PLAIN_SKIN, False),
         "Ridge": ("SM_Death_ridge", RIDGE, SPINE_SKIN, False), "Shade": ("SM_Death_face", SHADE, SHADE_SKIN, True),
         # THE STAFF'S AND THE SWORD'S.
         "Dead_Arm": ("SM_Death_dead_arm", GROPES, BONE_SKIN, False), "Dead_Hand": ("SM_Death_dead_arm_shut", GRIPS, BONE_SKIN, False),
         "Wraith": ("SM_Death_wraith", WRAITH, SHROUD_SKIN, True), "Icicles": ("SM_Death_icicles", ICICLES, ICE_SKIN, False),
         # IT COMES UP AS A GRAVESTONE DOES, in the older pictures.
         "Skull": ("SM_Death_skull_half", COFFIN, BONE_SKIN, False),
         # THE FIST'S AND THE WHIP'S.
         "Stalks": ("SM_Death_hemlock_fist", STALKS, STALK_SKIN, False), "Print": ("SM_Death_handprint", SUNKEN, PRINT_SKIN, False),
         "Vial": ("SM_Death_vial", TUMBLES, IRON_SKIN, False), "Lash": ("SM_Death_lash", LASHES, PALE_BONE_SKIN, False),
         "Grasp": ("SM_Death_grip_hand", GRASPS_AT, PALE_BONE_SKIN, False), "Collar": ("SM_Death_collar", SHUTS, WORN_IRON_SKIN, False),
         "Tow": ("SM_Death_chain", TOWED, TOWED_SKIN, False), "Noose": ("SM_Death_rope", NOOSE, ROPE_SKIN, False),
         "Great_Hook": ("SM_Death_hook", BITES, OLD_BONE_SKIN, False), "Splinter": ("SM_Death_splinter_3", THROWN, SPLINTER_SKIN, False),
         "Wing": ("SM_Death_burial_cloth", WING, WING_SKIN, True), "Rag": ("SM_Death_burial_cloth", RAG, RAG_SKIN, True),
         "Spill": ("SM_Death_burial_cloth", EARTH, SPILL_SKIN, True),
         # THE SPEAR'S AND THE CROSSBOW'S.
         "Reach": ("SM_Death_reach", PUSHES, PUSHED_SKIN, False), "Reaper": ("SM_Death_reaper", SCYTHES, PUSHED_SKIN, False),
         "Nail": ("SM_Death_nail", DRIVEN, NAIL_SKIN, False), "Candle": ("SM_Death_candle_1", CANDLES, CANDLE_SKIN, False),
         "Frost": ("SM_Death_burial_cloth", EARTH, FROST_SKIN, True),
         "Steed": ("SM_Death_horse", STEEDS, STEED_SKIN, False), "Crow": ("SM_Death_crow", CROWS, CROW_SKIN, False),
         "Shard": ("SM_Death_splinter_6", SNAPS, SHARD_SKIN, False)}
#: OTHER MODELS OF THE SAME SIGN, each with that sign's material: a field of one tuft and a row of one coffin would be seen to repeat.
OTHERS = {"Grass_2": ("SM_Death_grass_2", "Grass"), "Grass_3": ("SM_Death_grass_3", "Grass"), "Coffin_Open": ("SM_Death_coffin_open", "Coffin"),
          "Coffin_End": ("SM_Death_coffin_end", "Coffin"), "Coffin_Lid": ("SM_Death_coffin_lid_1", "Coffin"),
          "Coffin_Lid_2": ("SM_Death_coffin_lid_2", "Coffin"),
          # A ROPE AND A BONE HOOK hang and are hauled as the chain is: each runs along X from its fixed end.
          "Rope": ("SM_Death_rope", "Chain"), "Hook": ("SM_Death_hook", "Chain"),
          "Stone_2": ("SM_Death_gravestone_2", "Stone"), "Stone_3": ("SM_Death_gravestone_3", "Stone"),
          # ONE PIECE OF SIX has the skull in it.
          "Ridge_Skull": ("SM_Death_ridge_skull", "Ridge"),
          "Stalks_Body": ("SM_Death_hemlock_out", "Stalks"), "Lash_Hooks": ("SM_Death_lash_hooks", "Lash"),
          "Tow_Rope": ("SM_Death_rope", "Tow"),
          "Splinter_2": ("SM_Death_splinter_4", "Splinter"), "Splinter_3": ("SM_Death_splinter_5", "Splinter"), "Splinter_4": ("SM_Death_splinter_6", "Splinter"),
          "Rib": ("SM_Death_rib", "Coffin"), "Nail_Board": ("SM_Death_nail_board", "Nail"), "Nail_Board_2": ("SM_Death_nail_board_2", "Nail"),
          "Nail_Bolt": ("SM_Death_nail_bolt", "Nail"), "Candle_2": ("SM_Death_candle_2", "Candle"), "Candle_3": ("SM_Death_candle_3", "Candle"),
          "Shard_2": ("SM_Death_splinter_5", "Shard"), "Shard_3": ("SM_Death_splinter_4", "Shard"), "Shard_4": ("SM_Death_rib", "Shard")}
#: What a sign is told beside what all are: a colour parameter, because that is what the game can set on a look that is already there.
TOLD = {"Grass": {"Mown": (NEVER, 9.0, 0.0)}, "Toll": {"Tolls": (NEVER, 0.0, 0.0)}, "Icicles": {"More": (0.0, 0.0, 60.0)},
        "Collar": {"Tow": (0.0, 0.0, 0.0)}, "Tow": {"Tow": (300.0, 0.0, 0.0)},
        "Candle": {"Out": (0.0, NEVER, 0.0)}, "Crow": {"Flies": (0.0, 0.0, 0.0)}}
#: Those whose moves read the corners' own colours.
PAINTED = ("Shade", "Steed", "Crow")
#: AND THOSE WITH TURNING POINTS, which have four rows of picture places.
TURNED = ("Steed", "Crow")
#: What a soul and a pale edge are told, and what they are when nobody tells them.
SOUL_SCALARS = {"BornAt": 0.0, "ClosesAt": NEVER, "Bottom": 0.0, "Tall": 180.0, "World": 180.0}
EDGE_SCALARS = {"BornAt": 0.0, "ClosesAt": NEVER, "Hand": 0.0, "Ends": 60.0, "Half": 3.0}
#: As far as a cloth's hem and a bone's point go from the model's middle.
ROOM_CM = 600.0
LOOKS = (("Glow", THREE), ("Skin", THREE), ("Rough", ONE), ("Cover", ONE))


def turned(g, source, to_the_world: bool):
    """A direction from the model's own axes to the world's, or back."""
    world, own = (unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD, unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_INSTANCE)
    to_world, to_own = unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD, unreal.MaterialVectorCoordTransform.TRANSFORM_INSTANCE
    made = g.node(unreal.MaterialExpressionTransform, transform_source_type=own if to_the_world else world,
                  transform_type=to_world if to_the_world else to_own)
    g.wire(source, made, "")
    return made


def carried(g, source):
    """Worked out at the corners and carried to the pixels."""
    made = g.node(unreal.MaterialExpressionVertexInterpolator)
    g.wire(source, made, "")
    return made


def found(path: str):
    return unreal.EditorAssetLibrary.load_asset(path) or fx.stop(f"{path} is not there")


def picture(g, texture, kind: str):
    return g.node(unreal.MaterialExpressionTextureObject, texture=texture, sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{kind}"))


def material(name: str, moves: str, skin: str, both_sides: bool, noise):
    replace(f"{fx.MATERIALS}/M_Death_{name}")
    wears = WEARS.get(name, PICTURES)
    if wears != PICTURES:
        moves, skin = UPRIGHT + moves, skin.replace("float3 Of = Mask.SampleGrad(MaskSampler, UV, Ux, Uy).rgb", "float3 Of = Mask.SampleGrad(MaskSampler, UV, Ux, Uy).grb")
    made = fx.create(f"M_Death_{name}", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "used_with_instanced_static_meshes", True)
    fx.set_and_check(made, "tangent_space_normal", False)
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_MASKED)
    fx.set_and_check(made, "two_sided", both_sides)
    g = fx.Graph(made)
    when, shape = (g.node(unreal.MaterialExpressionPerInstanceCustomData3Vector, data_index=at,
                          const_default_value=unreal.LinearColor(0.0, 0.0, 0.0, 0.0)) for at in (0, 3))
    now = g.node(unreal.MaterialExpressionTime)
    numbers = {key: g.node(unreal.MaterialExpressionScalarParameter, parameter_name=key, default_value=value) for key, value in SCALARS.items()}
    its = code(g, moves, {
        "Piece": g.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=1), "When": when, "Shape": shape,
        "Now": now, "BornAt": numbers["BornAt"], "ClosesAt": numbers["ClosesAt"],
        "See": g.node(unreal.MaterialExpressionPerInstanceCustomData, data_index=6, const_default_value=0.0),
        "P": g.node(unreal.MaterialExpressionLocalPosition, included_offsets=unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS,
                    local_origin=unreal.LocalPositionOrigin.INSTANCE),
        "Fall": turned(g, g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0.0, 0.0, -1.0, 0.0)), False),
        "East": turned(g, g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(1.0, 0.0, 0.0, 0.0)), False),
        "N": turned(g, g.node(unreal.MaterialExpressionVertexNormalWS), False)} | {key: direction(g, key, value) for key, value in TOLD.get(name, {}).items()}
        | ({"Paint": g.node(unreal.MaterialExpressionVertexColor)} if name in PAINTED else {})
        | ({key: g.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=row) for key, row in (("Second", 2), ("Third", 3))} if name in TURNED else {}),
        THREE, (("Bent", THREE), ("Told", FOUR)))
    look = code(g, skin, {
        "N": carried(g, turned(g, (its, "Bent"), True)), "Told": carried(g, (its, "Told")), "UV": g.node(unreal.MaterialExpressionTextureCoordinate),
        "Lift": numbers["Lift"], "Colour": picture(g, found(f"{MODELS}/{wears}colour"), "COLOR"),
        "Normals": picture(g, found(f"{MODELS}/{wears}normal"), "NORMAL"),
        "Mask": picture(g, found(f"{MODELS}/{wears}{THIRD[wears]}"), "MASKS"),
        "Where": g.node(unreal.MaterialExpressionWorldPosition,
                        world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE),
        "Noise": picture(g, noise, "MASKS")}, THREE, LOOKS)
    g.out(turned(g, (its, "return"), True), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    for out, where in (("return", unreal.MaterialProperty.MP_BASE_COLOR), ("Glow", unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                       ("Skin", unreal.MaterialProperty.MP_NORMAL), ("Rough", unreal.MaterialProperty.MP_ROUGHNESS),
                       ("Cover", unreal.MaterialProperty.MP_OPACITY_MASK)):
        g.out((look, out), where)
    # DRY THINGS HARDLY SHINE, and what is wet does.
    g.out(g.number(0.5 if name == "Spill" else 0.15), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    return made


def on_a_body(name: str):
    """A lit material that is laid over a whole body and what it wears."""
    replace(f"{fx.MATERIALS}/M_Death_{name}")
    made = fx.create(f"M_Death_{name}", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "used_with_skeletal_mesh", True)
    # OUR OWN BODIES ARE MOVED BY MORPH TARGETS: without this the engine draws its grey material on them in a packaged game.
    fx.set_and_check(made, "used_with_morph_targets", True)
    # AN ENEMY WHOSE COAT IS SIMULATED CLOTH shows the engine's own grey without this.
    fx.set_and_check(made, "used_with_clothing", True)
    fx.set_and_check(made, "tangent_space_normal", False)
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    # LIT BY THE ROOM, or white frost would shine in the dark. The cheaper of the two ways to light it; what it costs has to be measured.
    fx.set_and_check(made, "translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
    return made


def lit(made, g, look) -> None:
    """Wires what such a material's shader answers, and keeps the material."""
    for out, where in (("return", unreal.MaterialProperty.MP_BASE_COLOR), ("Glow", unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                       ("Skin", unreal.MaterialProperty.MP_NORMAL), ("Rough", unreal.MaterialProperty.MP_ROUGHNESS),
                       ("Cover", unreal.MaterialProperty.MP_OPACITY)):
        g.out((look, out), where)
    g.out(g.number(0.15), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def place_on_the_body(g):
    """Where a point lies on its body as that was made, in centimetres.

    WHAT THE PLAYER WEARS IS STORED A HUNDRED TIMES AS LARGE as the body it follows (Blender writes it so, and its own root takes the hundred away again). Seen on 2027-01-01:
    Grave Shroud lay on bare skin alone. A model whose box is longer than 15 metres is such a piece; none of our bodies is as long.
    """
    return code(g, "return P * (max(Box.x, max(Box.y, Box.z)) > 1500 ? 0.01 : 1);", {
        "P": g.node(unreal.MaterialExpressionPreSkinnedPosition), "Box": (g.node(unreal.MaterialExpressionPreSkinnedLocalBounds), "Extents")}, THREE)


def shroud(noise) -> None:
    made = on_a_body("Shroud")
    g = fx.Graph(made)
    lit(made, g, code(g, SHROUD_LOOK, scalars(g, SHROUD_SCALARS) | {name: direction(g, name, (0.0, 0.0, 0.0)) for name in SHROUD_LINES} | {
        "Now": g.node(unreal.MaterialExpressionTime), "P": carried(g, place_on_the_body(g)),
        "N": g.node(unreal.MaterialExpressionVertexNormalWS),
        "Where": g.node(unreal.MaterialExpressionWorldPosition,
                        world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE),
        "Noise": picture(g, noise, "MASKS")}, THREE, LOOKS))


def body(noise) -> None:
    made = on_a_body("Body")
    g = fx.Graph(made)
    wound = g.node(unreal.MaterialExpressionVectorParameter, parameter_name="Wound", default_value=unreal.LinearColor(0.0, 0.0, 120.0, 0.0))
    only = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False)
    g.wire(wound, only, "")
    asked = {name: g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value) for name, value in BODY_SCALARS.items()}
    look = code(g, BODY, asked | {
        "Now": g.node(unreal.MaterialExpressionTime), "Wound": only,
        "P": carried(g, place_on_the_body(g)), "N": g.node(unreal.MaterialExpressionVertexNormalWS),
        "Where": g.node(unreal.MaterialExpressionWorldPosition,
                        world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE),
        # THE BODY ITSELF, as it is drawn under this layer, at this very place of the picture: nothing else tells the ash where a body's eyes and cracks shine.
        "Behind": g.node(unreal.MaterialExpressionSceneColor, input_mode=unreal.MaterialSceneAttributeInputMode.COORDINATES),
        "Expose": g.node(unreal.MaterialExpressionEyeAdaptation),
        "Noise": picture(g, noise, "MASKS")}, THREE, LOOKS)
    lit(made, g, look)


def unlit(name: str, usage: str = ""):
    """A material that gives its own light and is laid over another, and its graph."""
    replace(f"{fx.MATERIALS}/M_Death_{name}")
    made = fx.create(f"M_Death_{name}", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    if usage:
        fx.set_and_check(made, usage, True)
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    fx.set_and_check(made, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    return made, fx.Graph(made)


def direction(g, name: str, value):
    """Three of a colour parameter's four numbers."""
    told = g.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*value, 0.0))
    only = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False)
    g.wire(told, only, "")
    return only


def scalars(g, asked: dict) -> dict:
    return {name: g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value) for name, value in asked.items()}


def soul(noise) -> None:
    made, g = unlit("Soul", "used_with_skeletal_mesh")
    # OUR OWN BODIES ARE MOVED BY MORPH TARGETS: without this the engine draws its grey material on them in a packaged game.
    fx.set_and_check(made, "used_with_morph_targets", True)
    fx.set_and_check(made, "used_with_clothing", True)
    told, now = scalars(g, SOUL_SCALARS), g.node(unreal.MaterialExpressionTime)
    place = g.node(unreal.MaterialExpressionPreSkinnedPosition)
    moved = code(g, SOUL_MOVES, told | {"P": place, "Now": now, "Away": direction(g, "Away", (1.0, 0.0, 0.0))}, THREE, (("Told", TWO),))
    look = code(g, SOUL_LOOK, {
        "P": carried(g, place), "Told": carried(g, (moved, "Told")), "Now": now, "N": g.node(unreal.MaterialExpressionPixelNormalWS),
        "Camera": g.node(unreal.MaterialExpressionCameraVectorWS), "Ice": direction(g, "ElementColour", (0.55, 0.80, 0.95)),
        "Noise": picture(g, noise, "MASKS")}, THREE, (("Cover", ONE),))
    g.out((moved, "return"), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    g.out((look, "return"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out((look, "Cover"), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def edge(noise) -> None:
    made, g = unlit("Edge")
    look = code(g, EDGE_LOOK, scalars(g, EDGE_SCALARS) | {
        "P": carried(g, g.node(unreal.MaterialExpressionLocalPosition, included_offsets=unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS,
                               local_origin=unreal.LocalPositionOrigin.INSTANCE)),
        "Now": g.node(unreal.MaterialExpressionTime), "Middle": direction(g, "Middle", (0.0, 0.0, 0.0)), "Across": direction(g, "Across", (1.0, 0.0, 0.0)),
        "Ice": direction(g, "ElementColour", (0.55, 0.80, 0.95)), "Noise": picture(g, noise, "MASKS")}, THREE, (("Cover", ONE),))
    g.out((look, "return"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out((look, "Cover"), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def dull(noise) -> None:
    made, g = unlit("Dull")
    look = code(g, DULL, scalars(g, DULL_SCALARS) | {
        "P": carried(g, g.node(unreal.MaterialExpressionLocalPosition, included_offsets=unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS,
                               local_origin=unreal.LocalPositionOrigin.INSTANCE)),
        "Now": g.node(unreal.MaterialExpressionTime), "Noise": picture(g, noise, "MASKS")}, THREE, (("Cover", ONE),))
    g.out((look, "return"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out((look, "Cover"), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def flown(noise) -> None:
    replace(f"{fx.MATERIALS}/M_Death_Flown")
    made = fx.create("M_Death_Flown", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    g = fx.Graph(made)
    look = code(g, FLOWN, {
        "P": carried(g, g.node(unreal.MaterialExpressionLocalPosition, included_offsets=unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS,
                               local_origin=unreal.LocalPositionOrigin.INSTANCE)), "Noise": picture(g, noise, "MASKS")}, THREE, ())
    # WITH ONE OUTPUT ONLY it has no name: "return" is there only beside others.
    g.out(look, unreal.MaterialProperty.MP_BASE_COLOR)
    g.out(g.number(0.85), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.number(0.15), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def pall(noise) -> None:
    replace(f"{fx.MATERIALS}/M_Death_Pall")
    made = fx.create("M_Death_Pall", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    # SEE-THROUGH FIRST: each setting compiles it at once, and an opaque decal is refused with an error in the log.
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    fx.set_and_check(made, "material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    g = fx.Graph(made)
    # THE PLACE IN THE WORLD IS CUT TO ONE TILE HERE: far from nought it is too large a number for the shader's own arithmetic.
    place = g.node(unreal.MaterialExpressionMultiply, const_b=1.0 / 700.0)
    g.wire(g.node(unreal.MaterialExpressionWorldPosition), place, "A")
    tile = g.node(unreal.MaterialExpressionFrac)
    g.wire(place, tile, "")
    look = code(g, PALL, scalars(g, PALL_SCALARS) | {
        "UV": g.node(unreal.MaterialExpressionTextureCoordinate), "World": tile, "Now": g.node(unreal.MaterialExpressionTime),
        "Noise": picture(g, noise, "MASKS")}, THREE, (("Cover", ONE),))
    g.out((look, "return"), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out((look, "Cover"), unreal.MaterialProperty.MP_OPACITY)
    g.out(g.number(0.95), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.number(0.1), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def dress(name: str, model: str, look) -> None:
    """A copy of the model beside the other effects' models, which is where the game looks and what the packaged game takes with it."""
    found(f"{MODELS}/{model}")
    replace(f"{MESHES}/SM_Death_{name}")
    shape = unreal.EditorAssetLibrary.duplicate_asset(f"{MODELS}/{model}", f"{MESHES}/SM_Death_{name}") or fx.stop(f"{model} was not copied")
    # A SCRIPT RUN HAS NO INSTANCE of this subsystem (Unreal 5.9); the class's own object answers as well.
    meshes = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.get_default_object(unreal.StaticMeshEditorSubsystem)
    rows = meshes.get_num_uv_channels(shape, 0)
    # THOSE THAT ARE TURNED IN THEIR MATERIALS hold two rows more: where each corner turns, and with what.
    wanted = 4 if name in TURNED else 2
    if rows != wanted:
        fx.stop(f"{model} has {rows} rows of picture places and not {wanted}, so its pieces would not come apart")
    for part in range(len(shape.static_materials)):
        shape.set_material(part, look)
    # THE MATERIAL MOVES ITS CORNERS FAR OUT of the model's own box, and what is outside of that is not drawn at the edge of the screen.
    for side in ("positive_bounds_extension", "negative_bounds_extension"):
        shape.set_editor_property(side, unreal.Vector(ROOM_CM, ROOM_CM, ROOM_CM))
    fx.save(shape)


def build() -> None:
    noise = found(f"{fx.TEXTURES}/T_FX_Noise")
    # `CATACLYSM_DEATH_SIGNS_ONLY=Body,Shroud,Earth` makes those alone.
    only = [name for name in os.environ.get("CATACLYSM_DEATH_SIGNS_ONLY", "").split(",") if name]
    lie_on_a_body = {"Body": body, "Shroud": shroud}
    if unknown := [name for name in only if name not in SIGNS and name not in lie_on_a_body]:
        fx.stop(f"there is no sign called {', '.join(unknown)}")
    for name, make in lie_on_a_body.items():
        if not only or name in only:
            make(noise)
    for name, (shape, moves, skin, both_sides) in SIGNS.items():
        if only and name not in only:
            continue
        look = material(name, moves, skin, both_sides, noise)
        dress(name, shape, look)
        for other, (model, whose) in OTHERS.items():
            if whose == name:
                dress(other, model, look)
    if only:
        unreal.log(f"Built {', '.join(only)} of Death's signs, and nothing else.")
        return
    # ON NO MODEL OF OURS: the game puts it on a copy of the weapon that the user holds.
    material("Copy", COPY, COPY_SKIN, True, noise)
    material("Pole", POLE, COPY_SKIN, True, noise)
    soul(noise)
    edge(noise)
    dull(noise)
    flown(noise)
    pall(noise)
    unreal.log(f"Built {len(SIGNS)} of Death's signs, the rime, rot and ash of a body, the linen wound round one, a soul that hangs out of one, and a blade's pale edge.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building Death's signs raised {type(error).__name__}: {error}")
        sys.exit(1)
