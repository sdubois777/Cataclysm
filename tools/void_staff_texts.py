"""What the materials of the Void's Staff and of its Greatsword work out, as text for the engine's shader compiler (`generate_void_staff.py`).

THE GAME TELLS EACH FORM THE SAME SEVEN NUMBERS as every other (`AGE` in `generate_void_forms.py`): `When` is how late it comes, how long it lasts and its
own number, and the script puts that text before each that moves something; `Shape` is its length, its size and one number more; `See` is how much of it is
dissolved in fine dots. What the three of `Shape` mean here stands above each text. THE CORNERS OF WHAT MOVES FAST STAND STILL AS LONG AS THEY CAN, or the engine finds nothing of them in the picture before.
"""
from __future__ import annotations

#: HOW WIDE A BALL IS AT THIS MOMENT. `Shape` is how wide it is at its end, how wide at its widest, and what it does: at 0 it stays as it is until it is
#: ended and is then gone at once, because what it ends with is shown where it ended; at 2 (`bDark`) it stands for a fourth of its time and then shrinks,
#: slowly and then faster, until it is as wide as its end, and then HANGS THERE for its last `Hangs` seconds
#: (`FCataclysmVoidFormAsk::HangsSeconds`), and `Hung` runs from 0 to 1 while it does. AT 3 IT ENDS (`bEnds`): from as wide as its first number it swells in 0.08
#: seconds to its second, stands, and in the last tenth of a second of its time shrinks to nothing, slowly and then fast. AT 4 (`bBeforeABody`)
#: it ends in the same way, and the lens draws its point longer and all of it to its own measure.
WIDE = """
const float Hangs = 0.2;
bool Ends = Shape.z > 2.5, Dark = Shape.z > 1.5 && !Ends;
float Done = When.y > 0 ? saturate(t / max(When.y - (Dark ? Hangs : 0), 0.05)) : 0, Fall = saturate((Done - 0.25) / 0.75);
float Hung = Dark ? saturate((t - (When.y - Hangs)) / Hangs) : 0;
float Wide = Dark ? lerp(Shape.y, Shape.x, Fall * Fall * (1.6 - 0.6 * Fall)) * smoothstep(0.0, 0.10, t) * smoothstep(0.0, 0.05, Left)
    : Shape.y * smoothstep(0.0, 0.14, t) * smoothstep(0.37, 0.44, Left);
float Swell = smoothstep(0.0, 0.08, t), Pull = saturate((t - (When.y - 0.10)) / 0.10);
if (Ends) { Fall = Pull; Wide = lerp(Shape.x, Shape.y, Swell) * (1 - pow(Pull, 1.5)) * (t > 0 && Left > 0 ? 1 : 0); }
"""
#: A BLACK BALL, AND ROUND (the coordinating session, 2026-12-30: torn into tongues, with threads behind it, it was a flat star, a comic's splat). It grows
#: from nothing and is never dissolved in dots as it comes. All else that is seen of the Staff's shot is drawn round it by the lens.
BALL = WIDE + """
Bent = N;
On = UV;
Told = float4(See, t, Fall, Wide);
return P / 100 * Wide - P;
"""
#: A HOLE THROWS NOTHING BACK: no shine, no wet edge, no skin, and the light that falls on it is gone. Its own colour is the little that keeps it from being cut
#: out of the picture. The one arc before it is the lens's. It stands alone and not behind the wet skin of the other forms.
BALL_SKIN = """
float Dots = InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8);
Cover = Told.x > Dots || Told.y <= 0 || Told.w < 0.5 ? 0 : 1;
Skin = normalize(N);
Rough = 1;
Spec = 0;
Glow = float3(0.0016, 0.0013, 0.0022);
return float3(0, 0, 0);
"""
#: THE LENS ROUND A BALL, whose third number says what it is, as the ball's does. ROUND THE STAFF'S SHOT (0) it is 2.5 m wide and the ball in it as wide as
#: its first number; AT AN END (3) the ball swells to its first number from 0.57 of that, and the lens outlasts it by 0.14 seconds: 0.02 for a point
#: of light and 0.12 for one ripple. CRUSH'S OWN (2) is as wide as the blow, shrinks to a fist whose middle rises over the floor as it does, and hangs.
#: `Told` is which of them (and for an end, added to the 3 or the 4, how long it lasts, which is less than a second), how long it is there, how far Crush's has shrunk AND ON TOP OF THAT how far it
#: has hung or else half the ball's width in cm at this moment, and how large the lens is.
LENS = WIDE + """
Bent = N;
On = UV;
float Drawn_ = saturate((t - (When.y - 0.24)) / 0.10);
float Half = Ends ? 0.5 * Shape.x * lerp(0.57, 1, Swell) * (1 - pow(Drawn_, 1.5)) : 0.5 * Shape.x * Wide / max(Shape.y, 1);
float Big = Ends ? Shape.y * (t > 0 && Left > 0 ? 1 : 0) : Wide;
// A BALL AS WIDE AS A WELL'S HOLE IS HOLLOW, and that is told by the sign of its size: whoever stands in it has to be seen.
Told = float4(Ends ? Shape.z + When.y : Shape.z, t, Dark ? Fall + Hung : Half, Big * (Shape.x > 120 ? -1 : 1));
return P / 100 * Big + float3(0, 0, Dark ? 95 * Fall * Fall : 0) - P;
"""
#: HOW MUCH SPACE IS PRESSED THERE, from 0 to 1: most where the line of sight goes through the middle, nothing at the rim, AND NOTHING WHERE IT MEETS THE FLOOR, by
#: how far that line still has to the floor: so it has no edge anywhere, and no line where a ball would cut the floor. The picture is shifted and darkened by it.
PRESSED = """
float3 Nn = normalize(N);
bool Crush = Told.x > 1.5 && Told.x < 2.5;
float Face = saturate(dot(Nn, V)), Out = sqrt(1 - Face * Face), R = max(0.5 * abs(Told.w), 1), Fall = saturate(Told.z), Hung = saturate(Told.z - 1);
float Floor = Crush ? saturate(max(Nn.z * R + 95 * Fall * Fall, 0) / max(V.z, 0.2) / R) : 1;
float Space = Face * Face * Face * Floor * Floor;
// AN END BEFORE A BODY is nearer to the camera and so made smaller: what follows counts in centimetres as seen where the body was struck, `Near` times those of its own place.
bool Before = Told.x > 3.99;
float Near = Before ? R / 135 : 1;
// HOW ITS SKIN LEANS AWAY FROM WHOEVER LOOKS, across the picture: nought in its middle wherever it stands. By the camera's own axes a ball at the picture's
// edge leaned as a whole, so its arc was gone on one side and all behind it was pushed aside.
float3 Leans = Nn - V * dot(Nn, V);
float2 Side = float2(dot(Leans, View.ViewRight), dot(Leans, View.ViewUp));
"""
#: WHAT IS SEEN OF IT. CRUSH'S is darker toward its middle: no line, no ring, no disc. AS IT CLOSES, short thin dark streaks and wider smears of the floor's
#: dust run INTO it, each at its own place, time and speed, a third of the places empty, and none reaches its middle: they are not rays. THAT IT IS A BALL IS SEEN
#: ABOVE THE ENEMIES TOO (the coordinating session, 2026-12-30): twelve places round it, in ten of which dust runs down over its surface from the top to the floor,
#: each a narrow arc of its own width, brightness and speed, grey to dark violet, with gaps, never a line all the way and never brighter than 150 of 255.
#: ROUND THE STAFF'S SHOT AND AT ITS END, AND AT CRUSH'S END, IT DRAWS WHAT EVERYBODY KNOWS AS A BLACK HOLE (the same, 2026-12-30; the approved line is "a slow
#: black ball in a ring of bent light"). THE BALL shows the floor round it pressed into a thin crescent in its outer third, on the side the dungeon's light
#: comes from, the upper left of the picture, and next to nothing on the other; its inner two thirds are black. ROUND IT A DISC OF DUST, tilted: 0.36 as high
#: as wide in the picture and leaning a little; it begins AT the ball's edge, where it is densest and palest (violet-grey, 160 of 255 at most), and is thinner
#: and darker outward as far as 2.3 times the ball's radius at most, and torn there: it ends at another distance at each place round it. It is a grain laid round the middle, eight times as long along the turn as
#: across, with a finer one in it and specks, that turns one and a half times a second inside and a third as fast outside, so that it winds up; eaten away
#: by a coarser one that turns the other way, and cut through by three gaps that wind outward and turn against it: dense and ragged, and nothing in it runs
#: further than a third of the way round. One side is twice as bright as the other. ITS NEAR HALF RUNS BEFORE THE BALL'S LOWER THIRD; ITS
#: FAR HALF IS BEHIND THE BALL, AND THE BENT LIGHT LIFTS IT: a narrow arch, torn and of uneven height, that hugs the ball's upper edge from side to side. That arch is the ring of
#: bent light. A loose tail of dust hangs 1.2 m behind a shot that flies. AT AN END the grain is drawn out toward the ball as that shrinks, and what falls in
#: glows: from violet-grey to pale violet (235 at most) over a tenth of a second; then ONE POINT of violet-white, 12 cm, with five rays of unequal length, 40 cm
#: at most, for 0.02 seconds and fading for 0.03 more so that a film of thirty pictures a second holds it; before a body (the basic attack) for 0.08 and 0.05, so
#: that three pictures do, while its ripple runs (the coordinating session, 2026-12-30: the end was weaker than the flash it replaced). The light it throws, and the dust and crumbs that
#: jump out with the ripple, are an effect (`NS_Void_FallsIn`, `NS_Void_GoesOut`). It comes out of `return`, how much of it covers what is behind out of `Clear`.
LENS_LIGHT = PRESSED + """
float Round = atan2(Side.y, Side.x);
bool Ends = Told.x > 2.5;
float3 Black = float3(0.002, 0.0015, 0.003), Dust = float3(0.022, 0.020, 0.018);
float Dark = Crush ? Space * lerp(0.72, 0.97, Fall) : 0;
// HOLLOW (`LENS`): strong where it is seen from the side, torn there, and next to nothing in its middle. `Through` is how much of it may cover what is behind.
bool Hollow = Told.w < 0;
float Torn_ = 0.72 + 0.28 * sin(Round * 3 + 1.1) * sin(Round * 7 + 0.4 + Told.y * 2), Through = lerp(0.28, 1, smoothstep(0.56, 0.84, Out));
Dark = Crush && Hollow ? saturate(Floor * 2.5) * max(0.24, lerp(0.7, 0.92, Fall) * Torn_ * smoothstep(0.60, 0.88, Out) * smoothstep(1.0, 0.96, Out)) * smoothstep(1.0, 0.985, Out) : Dark;
// WHAT RUNS IN: seventeen places round it.
float Cell = (Round + 0.35 * sin(Round * 2 + 0.8)) / 6.2831853 * 17, Lot = frac(sin(floor(Cell) * 12.9 + 4.1) * 437.5453), Is = step(0.33, frac(Lot * 7.3 + 0.2));
float Beside = abs(frac(Cell) - 0.5 - 0.5 * (Lot - 0.5)) / 17 * 6.2831853 * Out * R;
float Runs = frac(Out * 2.5 + Told.y * (2.5 + 3.5 * Lot) + Lot * 7.3), Closing = Crush ? smoothstep(0.03, 0.3, Fall) * (1 - Hung) * pow(Space, 0.25) * smoothstep(0.12, 0.35, Out) : 0;
float Streak = smoothstep(1.5 + 0.012 * R, 0.4, Beside) * smoothstep(0.6, 1.0, Runs) * Is * Closing;
float Smear = smoothstep(7 + 0.04 * R, 2, Beside) * smoothstep(0.3, 0.7, Runs) * smoothstep(1.0, 0.8, Runs) * (1.4 - Is) * Closing * 0.22;
// WHAT RUNS DOWN OVER IT: by where the surface faces in the world, so it lies on the ball and not on the picture.
float Lower = 1 - saturate(Nn.z), Lane = atan2(Nn.y, Nn.x) / 6.2831853 * 12 + 0.25 * sin(Lower * 5 + 1.7), Mine = frac(sin(fmod(floor(Lane) + 12, 12) * 12.9 + 7.7) * 437.5453);
float Aside = abs(frac(Lane) - 0.5 - 0.4 * (Mine - 0.5)) / 12 * 6.2831853 * sqrt(saturate(1 - Nn.z * Nn.z)) * R, Sinks = frac(Lower * 1.2 - Told.y * (0.5 + 0.6 * Mine) + Mine * 7.3);
float Over = Crush ? smoothstep(2.0 + 3.0 * frac(Mine * 3.7), 0.6, Aside) * smoothstep(0.35, 0.7, Sinks) * smoothstep(1.0, 0.9, Sinks) * step(0.17, frac(Mine * 7.3 + 0.2))
    * smoothstep(0.03, 0.2, Lower) * saturate(Floor * 6) * (1 - Hung) * (0.45 + 0.55 * frac(Mine * 5.3)) * smoothstep(0.02, 0.2, Fall) : 0;
float3 Carried = lerp(float3(0.19, 0.156, 0.14), float3(0.115, 0.045, 0.30), frac(Mine * 9.1));
float A = saturate(max(max(Dark, 0.7 * Streak), max(Smear, 0.6 * Over)));
A = Hollow ? min(A, Through) : A;
float3 C = lerp(lerp(Black, Dust, saturate(Smear * 3) * (1 - Streak)), Carried, saturate(Over * 3) * (1 - Streak));
#define VOIDOVER(K, S) { float s_ = saturate(S), a_ = s_ + A * (1 - s_); C = ((K) * s_ + C * A * (1 - s_)) / max(a_, 0.0001); A = a_; }
#define VOIDLOT(c) frac(sin(dot(c, float2(127.1, 311.7))) * 43758.5453)
#define VOIDROW(x, y, n) lerp(VOIDLOT(float2(fmod(floor(x) + 64 * (n), n), y)), VOIDLOT(float2(fmod(floor(x) + 1 + 64 * (n), n), y)), smoothstep(0.0, 1.0, frac(x)))
#define VOIDGRAIN(p, n) lerp(VOIDROW((p).x, floor((p).y), n), VOIDROW((p).x, floor((p).y) + 1, n), smoothstep(0.0, 1.0, frac((p).y)))
[branch] if (!Crush)
{
    const float Tilt = 0.36, Leans_ = -0.2, Reach = 2.3;
    float Half = Told.z / Near, Total = Told.x - (Before ? 4 : 3), Since = Told.y, Gone = Total - 0.14;
    float Pull = Ends ? saturate((Since - (Gone - 0.10)) / 0.10) : 0, Lit = Ends ? saturate((Since - (Gone - 0.08)) / 0.10) : 0;
    float2 Cm = Side * R / Near, Way = Side / max(Out, 0.0001);
    float Far = length(Cm), B = Far / max(Half, 0.01);
    bool Is = Half > 0.3, InBall = Is && B < 1;
    // A SOFT SHADE ROUND IT, three ball's radii wide, with no edge.
    VOIDOVER(Black, Is ? (Hollow ? 0.10 : 0.25) * smoothstep(3.2, 1.0, B) : 0)
    // THE TAIL, behind a shot that flies: specks of dust, fewer and smaller the further back.
    float3 Goes = Flies - V * dot(Flies, V);
    float2 Flew = normalize(float2(dot(Goes, View.ViewRight), dot(Goes, View.ViewUp)) + float2(0.00001, 0));
    float Back = -dot(Cm, Flew), Off = dot(Cm, float2(-Flew.y, Flew.x));
    float2 Speck = float2(Back / 7 + Now * 2.2, Off / 5);
    float Lot_ = VOIDLOT(floor(Speck)), Dot_ = length(frac(Speck) - 0.5 - 0.3 * (VOIDLOT(floor(Speck) + 7.3) - 0.5));
    float Tail = Ends || !Is ? 0 : smoothstep(0.08 + 0.22 * Lot_, 0.04, Dot_) * step(0.55, Lot_) * smoothstep(Half, Half + 15, Back) * saturate(1 - Back / 125)
        * smoothstep(5 + 0.12 * Back, 2 + 0.06 * Back, abs(Off));
    VOIDOVER(float3(0.15, 0.125, 0.11), 0.8 * Tail)
    // THE BALL: black, but for the crescent, where the bent floor is seen (`LENS_BENDS` takes it from outside the ball).
    float Lights = 0.05 + 0.95 * pow(saturate(dot(Way, float2(-0.707, 0.707))), 1.5);
    float Crescent = Ends ? 0 : pow(smoothstep(0.62, 1.0, B), 1.4) * Lights;
    VOIDOVER(Black, InBall ? (Hollow ? lerp(0.15, 0.95, smoothstep(0.60, 0.92, B)) : 1 - Crescent) : 0)
    // THE DISC, by its own two measures: 1 at its outer edge, and round it by turns.
    float2 D = float2(Cm.x * cos(Leans_) + Cm.y * sin(Leans_), (Cm.y * cos(Leans_) - Cm.x * sin(Leans_)) / Tilt) / max(Half * Reach, 0.01);
    float About = atan2(D.y, D.x) / 6.2831853, In = (length(D) * Reach - 1) / (Reach - 1), Drawn_ = In * (1 - 0.8 * Pull);
    float Dense = pow(saturate(1 - In), 1.2), Turns = About + Now * lerp(1.5, 0.5, saturate(In));
    float Grain = 0.6 * VOIDGRAIN(float2(Turns * 8, Drawn_ * 5), 8) + 0.4 * VOIDGRAIN(float2(Turns * 24 + 1.7, Drawn_ * 14 + 3.1), 24);
    float Eaten = 0.6 * VOIDGRAIN(float2((About - Now * 0.35) * 5 + 0.37, In * 2.6 + 0.2), 5) + 0.4 * VOIDGRAIN(float2((About + Now * 0.2) * 13 + 0.7, In * 4 + 1.1), 13);
    float Fine = VOIDLOT(float2(fmod(floor(Turns * 90) + 9000, 90), floor(Drawn_ * 30)));
    float Ends_ = 0.3 + 0.7 * VOIDGRAIN(float2((About - Now * 0.25) * 7 + 4.4, 0.5), 7);
    float Gaps = saturate((abs(frac(About * 3 - Now * 0.4 + In * 0.8) - 0.5) - 0.06) * 12);
    float Lies = 0.85 * Gaps * saturate((Grain - 0.45 + 0.5 * Dense) * 3) * saturate((Eaten - 0.35) * 3) * smoothstep(Ends_, Ends_ - 0.3, In) * smoothstep(-0.06, 0.04, In)
        * (0.55 + 0.45 * Fine);
    float Brighter = (1.5 - 0.5 * cos(About * 6.2831853 - 2.6)) / 2;
    float3 Pale = lerp(float3(0.33, 0.29, 0.35), float3(0.72, 0.60, 0.83), Lit * saturate(1 - In));
    float3 Matter = lerp(Pale, float3(0.09, 0.04, 0.22), saturate(In)) * Brighter;
    // ITS FAR HALF IS BEHIND THE BALL, and lifted over it as an arch.
    float Lifted = VOIDGRAIN(float2((Round / 6.2831853 + Now * 0.9) * 8, 0.5), 8), Torn = VOIDGRAIN(float2((Round / 6.2831853 - Now * 0.5) * 13 + 2.2, 1.5), 13);
    float High = 0.06 + 0.5 * Lifted * Lifted;
    float Arch = Is ? smoothstep(1 + High, 1 + 0.3 * High, B) * step(1.0, B) * smoothstep(-0.15, 0.35, Way.y) * (0.1 + 0.9 * saturate((Torn - 0.3) * 2.5)) : 0;
    VOIDOVER(Pale, 0.9 * Arch)
    VOIDOVER(Matter, Is && (D.y < 0 || !InBall) ? (Hollow ? 0.25 : 0.95) * Lies : 0)
    // A HOLLOW ONE COVERS NOBODY IN ITS MIDDLE, whatever lies over it there.
    A = Hollow && InBall ? min(A, lerp(0.28, 1, smoothstep(0.56, 0.84, B))) : A;
    // THE POINT AND ITS RAYS, off the middle of nothing round.
    float Shines = Ends ? step(Gone, Since) * (Before ? smoothstep(Gone + 0.13, Gone + 0.08, Since) : smoothstep(Gone + 0.05, Gone + 0.02, Since)) : 0;
    float Rays = 0;
    const float2 Ray[5] = {float2(0.5, 38), float2(1.9, 21), float2(2.7, 30), float2(4.0, 14), float2(5.2, 26)};
    [unroll] for (int i = 0; i < 5; ++i)
    {
        float Aside_ = abs(atan2(sin(Round - Ray[i].x), cos(Round - Ray[i].x))) * Far;
        Rays = max(Rays, smoothstep(1.3 * (1 - Far / Ray[i].y) + 0.25, 0.1, Aside_) * smoothstep(Ray[i].y, 0.2 * Ray[i].y, Far));
    }
    VOIDOVER(float3(0.32, 0.15, 0.95), 0.45 * Shines * smoothstep(22.0, 0.0, Far))
    VOIDOVER(float3(0.79, 0.60, 1.0), Shines * Rays)
    VOIDOVER(float3(1.0, 0.91, 1.0), Shines * smoothstep(6.0, 3.0, length(float2(Cm.x * 0.8 + Cm.y * 0.3, Cm.y * 1.15 - Cm.x * 0.2))))
}
// ROUND A CLOT (`FCataclysmVoidFormAsk::bBendsAlone`) IT ONLY BENDS, and draws a soft shade with no edge and nothing of all that stands above.
if (Told.x > 0.5 && Told.x < 1.5)
{
    float From = Out * R / max(Told.z, 1);
    C = Black;
    A = 0.24 * smoothstep(2.6, 1.0, From) * smoothstep(0.95, 1.10, From);
}
Clear = A * (Told.y > 0 ? 1 : 0);
return C;
"""
#: HOW FAR IT SHIFTS THE PICTURE: what is drawn at a place is taken from FURTHER OUT, so all that is behind it is seen nearer its middle, pressed together; by
#: more the nearer the middle as a share of the way there, and by nothing at its rim or where it meets the floor. Through Crush's by at most 60 centimetres, more
#: as it closes. AT CRUSH'S SURFACE, A BAND OF 35 CM, THE PICTURE IS BENT SHARPLY, AS AT THE EDGE OF A GLASS
#: BALL (the coordinating session, 2026-12-30): by 42 cm and more in its middle, by nothing at its very rim and inside it, less the nearer the floor and nothing
#: on it; the band goes inward with the ball. It is a bend alone: no line, no light. ROUND THE STAFF'S BALL the floor is bent as far as 70 cm from its middle, by
#: 15 cm at most, and at its end as far as 120 and by up to 41; IN THE BALL'S OUTER THIRD the picture is taken from outside the ball, the further out the nearer
#: its middle, which is its crescent. AFTER THE POINT ONE RIPPLE runs outward to the lens's rim: one wave 20 cm wide that bends by up to 45 cm, unevenly round it so that it is no ring, and nothing else.
#: THE ENGINE TAKES THIS with x to the right and y upward, multiplies it by 0.00023, by the picture's
#: width and by how narrow the view is, and adds it to the place it reads, as a share of the screen (`DistortionCommon.ush`, `DistortApplyScreenPS.usf`, read
#: 2026-12-30 in 5.9): so it is divided by that here. Until then it bent inward to the sides and outward above and below, by a third of what was written.
LENS_BENDS = PRESSED + """
bool Ends = Told.x > 2.5;
float Cm = Crush ? min(lerp(0.5, 0.9, Fall) * R, 210) * (1 - Hung) : 0;
float Band = min(35.0 / R, 0.5);
float Edge = Crush ? smoothstep(1 - Band, 1 - 0.45 * Band, Out) * smoothstep(1.0, 1 - 0.30 * Band, Out) * sqrt(Floor) * 42.0 / max(Out, 0.2) * (1 - Hung) : 0;
float Half = Crush ? 0 : Told.z / Near, Total = Told.x - (Before ? 4 : 3), Since = Told.y, Gone = Total - 0.14, Far = Out * R / Near, B = Far / max(Half, 0.01);
float Swell = Ends ? smoothstep(0.0, 0.08, Since) : 0, Pull = Ends ? saturate((Since - (Gone - 0.10)) / 0.10) : 0;
float Reach = 70 + 50 * Swell, Share = Far / Reach;
float Most = Ends ? (15 + 14 * Swell + 12 * sin(Pull * 3.14159)) * step(Since, Gone + 0.05) : 15 * saturate(Half / 15);
float Pinch = Most * 2.6 * Share * pow(saturate(1 - Share * Share), 1.5);
float Crescent = B > 0.62 && !Ends ? (1 + (1 - B) * 9) * Half - Far : 0;
float Went = Ends ? saturate((Since - (Total - 0.12)) / 0.12) : 0;
float Round = atan2(Side.y, Side.x);
float Ripple = Went > 0 ? 45 * (0.6 + 0.25 * sin(Round * 3 + 1.0) + 0.15 * sin(Round * 7 + 2.3)) * sin(clamp((Far - R / Near * pow(Went, 0.7)) / 10, -1, 1) * 3.14159) * sqrt(saturate(1 - pow(Went, 0.7))) : 0;
// ROUND A CLOT: as far as the lens goes, by 32 cm at most, and by nothing on the clot itself, whose own lumps are seen.
if (Told.x > 0.5 && Told.x < 1.5)
{
    Crescent = 0;
    Pinch = 32 * 2.6 * Out * pow(saturate(1 - Out * Out), 1.5) * smoothstep(1.0, 1.3, B);
}
float2 Shift = Crush ? Side * (Space * Cm + Edge) : Side / max(Out, 0.0001) * ((Half > 0.3 && B < 1 ? Crescent : Pinch) + Ripple) * Near;
return Shift * Drawn * View.ViewSizeAndInvSize.zw / (0.00023 * View.ViewSizeAndInvSize.x * View.ViewToClip[0][0]) * (Told.y > 0 ? 1 : 0);
"""
#: STONES AND DUST DRAWN INTO A HOLE. `Shape` is how far out they begin, how wide the hole is, and whether it is A HOLE IN THE FLOOR (0) or CRUSH'S FIST (1).
#: INTO A HOLE: they start where the well ends; how large it is the floor itself shows (`ECataclysmFloorKind::Well`). A stone creeps inward, turns a little about
#: the middle, goes faster the nearer it is, tips over the edge and falls, each in its own time, again and again.
#: INTO THE FIST, ONCE: small crumbs of the floor, each from its own place in the blow's width and at its own moment, slowly and then fast, rising to the fist
#: as they near it; all are in it as the blow falls, which is 0.2 seconds before their time ends: it hangs that long (`WIDE`).
STONES = """
float k = floor(UV.x);
bool Chip = k > 17.5, Fist = Shape.z > 0.5;
float3 Lot = frac(sin(float3(k * 12.9 + Seed * 78.2, k * 39.3 + Seed * 11.1, k * 73.1 + Seed * 45.7)) * 43758.5453);
float Beat = Now / (Chip ? 2.2 + 1.6 * Lot.y : 3.6 + 2.6 * Lot.y) + Lot.z, Ends = max(When.y - 0.2, 0.1), Starts = (0.08 + 0.5 * Lot.y) * Ends;
float Way = Fist ? saturate((t - Starts) / max(Ends - Starts, 0.05)) : frac(Beat), Nth = Fist ? 0 : floor(Beat);
float3 New = frac(sin(float3(k * 3.7 + Nth * 17.3, k * 9.1 + Nth * 5.9, k * 5.3 + Nth * 29.7) + Seed * 31) * 43758.5453);
float Hole = 0.5 * Shape.y, From = Shape.x * (Fist ? 0.3 + 0.7 * sqrt(New.x) : lerp(0.93, 1.0, New.x)), Goes = Way * Way * (Fist ? Way : 0.55 + 0.45 * Way);
float Far = Fist ? From * (1 - Goes) : lerp(From, Hole * 0.72, saturate(Goes * 1.12)), Turn = New.y * 6.2831853 + 0.9 * Goes;
float Falls = Fist ? smoothstep(0.86, 1.0, Way) : saturate((Hole * 0.98 - Far) / (Hole * 0.26));
float Big = (Fist ? (Chip ? 0.5 + 0.4 * Lot.x : 0.55 + 0.6 * Lot.x) : Chip ? 0.45 + 0.35 * Lot.x : 1.3 + 1.7 * Lot.x) * smoothstep(0.0, 0.10, Way) * (1 - Falls * Falls) * saturate(t / 0.3) * smoothstep(0.0, 0.3, Left);
// IT ROLLS AS IT IS DRAGGED, by jerks.
float Rolls = (From - Far) / (Chip ? 9 : 17) + 0.4 * sin(Now * 5 + k), c = cos(Rolls), n = sin(Rolls), C = cos(Turn), S = sin(Turn);
float3 Q = float3(P.x * c + P.z * n, P.y, P.z * c - P.x * n), M = float3(N.x * c + N.z * n, N.y, N.z * c - N.x * n);
float3 To = float3(Q.x * C - Q.y * S, Q.x * S + Q.y * C, Q.z) * Big + float3(C * Far, S * Far, 1.6 * Big + (Fist ? 95 * Goes * Goes : -60 * Falls * Falls));
Bent = float3(M.x * C - M.y * S, M.x * S + M.y * C, M.z);
On = float2((P.x + P.z) * 0.05 + k * 0.37, P.y * 0.07);
Told = float4(See, t, k, Fist ? 0 : Falls);
return To - P;
"""
#: Pieces of the floor: dull grey stone, wet and black where the slime has it already.
STONES_SKIN = """
float Slimed = saturate(0.35 + 0.5 * Told.w + 0.8 * (Deep - 0.5));
Skin = normalize(lerp(Nn, Skin, 0.5));
Rough = lerp(0.85, 0.22, Slimed);
Spec = lerp(0.2, 0.5, Slimed);
Glow *= Slimed * 0.6;
return lerp(float3(0.085, 0.080, 0.078) * (0.6 + 0.6 * Deep), Skins, Slimed);
"""
#: A SKIN THAT RISES AT THE EDGE, RUNS INWARD AND CLOSES IN THE MIDDLE. `Shape` is how high its front is, how wide it stands, and which half of it this is: 0 the
#: rising, 1 the closing, 2 both. THE CLOSING BEGINS AS THE RISING ENDS, in the same shape, because the blow falls between them; so what is uneven in it
#: does not go by its own number. IT HIDES NOBODY: until it is `CLOSES` from the middle its front is no higher than a hip, and what it drags behind it lies in low
#: folds. Only there it stands up and shuts. Seven tenths of `UV.y` lie on the floor, the rest is the front, a line bent by `k` in all: as long as `L` it comes in
#: by L (1 - cos k) / k and up by L sin k / k.
SACK = """
float Half = Shape.z < 0.5 ? 0 : Shape.z < 1.5 ? 1 : 2, Takes = max(When.y * (Half < 0.5 ? 1 : 0.80), 0.05), Part = saturate(t / Takes);
float Up = Half < 0.5 ? smoothstep(0.0, 0.7, Part) : Half < 1.5 ? 1 : smoothstep(0.0, 0.25, Part);
float Runs = Half < 0.5 ? 0 : Half < 1.5 ? Part : saturate((Part - 0.25) / 0.75);
// IT SHUTS IN A FOURTH OF ITS TIME, STANDS SHUT FOR A FIFTH, and falls down on whoever is in it.
float Edge = 0.5 * Shape.y, Near = min(200, Edge * 0.6), In = saturate(Runs / 0.52), Shut = smoothstep(0.52, 0.76, Runs);
float Drops = Half < 0.5 ? 0 : smoothstep(0.0, 0.16, t - Takes * 0.97);
float Front = lerp(lerp(Edge, Near, In * In * (1.5 - 0.5 * In)), min(160, Edge * 0.5), Shut);
float Ending = saturate((ClosesAt + ClosingSeconds - Now) / ClosingSeconds);
bool Taken = Half < 0.5 && Part > 0.9 && Ending < 0.999;
Up *= Half < 0.5 ? smoothstep(0.0, 1.0, Ending) : 1;
float Melts = Half < 0.5 ? 1 : smoothstep(0.0, 0.14, Left);
float3 At[3];
[unroll] for (int i = 0; i < 3; ++i)
{
    float a = UV.x * 6.2831853 + (i == 1 ? 0.02 : 0), v = UV.y + (i == 2 ? 0.02 : 0);
    float Uneven = 1 + 0.20 * sin(a * 3 + 0.7) + 0.13 * sin(a * 7 + 2.1) + 0.09 * sin(a * 13 + 4.0) + 0.05 * sin(a * 23 + Now * 3);
    float Pleats = (0.55 + 0.45 * sin(a * 3 + 1.9)) * sin(a * 17 + 2.2 * sin(a * 2 + 0.6)) + 0.55 * sin(a * 9 + 1.6 * sin(a * 5) + 2.7);
    // NO PART OF IT RUNS AS FAST AS THE NEXT, so its line is never a circle.
    float Reach = Front * (1 + 0.07 * In * (1 - 0.6 * Shut) * Pleats + 0.05 * sin(a * 5 + 1.0) * In);
    float Behind = min(Edge - Reach, 240 * (1 - 0.7 * Shut)), s = saturate((v - 0.7) / 0.3);
    float Off, High;
    if (v < 0.7)
    {
        float q = saturate(v / 0.7);
        Off = Reach + max(Behind, 0) * (1 - q);
        // THE FOLDS COME AND GO round it and run into one another, or they would be rings.
        float Fold = pow(0.5 + 0.5 * sin(q * 10 - Now * 6 + 2.6 * sin(a * 3 + 0.4) + 1.7 * sin(a * 7 + q * 3) + 0.8 * sin(a * 19)), 2);
        High = (7 + 26 * Fold * (0.25 + 0.75 * pow(0.5 + 0.5 * sin(a * 5 + q * 5 + 1.3), 1.5)) + 7 * Pleats * q) * smoothstep(0.0, 0.25, q) * saturate(Behind / 60) * Up * (0.7 + 0.3 * Uneven);
    }
    else
    {
        // SHUT IT ENDS IN ONE POINT over the middle, gathered in folds, and is as full as a sack: whoever stands 90 cm from the middle has the head in it too.
        float L = lerp(Shape.x * Uneven, Reach * 1.74, Shut) * Up, k = max(lerp(0.35 + 0.75 * In, 1.50, Shut) * s, 0.001);
        Off = max(Reach - L * s * (1 - cos(k)) / k, 0);
        High = L * s * sin(k) / k * lerp(1, 1.35, Shut) + 9 * saturate(Behind / 60) * (1 - s);
    }
    At[i] = float3(cos(a) * Off, sin(a) * Off, High * (1 - 0.9 * Drops) * Melts * (1 + 0.05 * sin(a * 9 - Now * 4)) - 3);
}
float3 Round = At[1] - At[0], Rises = At[2] - At[0];
Bent = normalize(cross(Round, Rises) + float3(cos(UV.x * 6.2831853), sin(UV.x * 6.2831853), 0.2) * 0.0001);
float Rim = Edge * 6.2831853;
On = float2(UV.x * max(round(Rim / 160), 4), UV.y * 5 - Now * 0.06);
// WHERE IT STANDS UP between the camera and the fight it is dissolved in fine dots, but for the moment it is shut: then it is one black sack.
float2 Camera = normalize(-View.ViewForward.xy + float2(0.0001, 0));
float Before = smoothstep(-0.25, 0.55, dot(float2(cos(UV.x * 6.2831853), sin(UV.x * 6.2831853)), Camera)) * (UV.y > 0.7 ? 1 : 0) * (1 - Shut);
Told = float4(max(See, 0.45 * Before), Taken ? -1 : t, UV.y, Shut);
return At[0] - P;
"""
#: BLACK AND WET, and nothing on it is gray: it is not lit by the room as cloth is, but by a few narrow lights of its own, on less than a tenth of it. VIOLET LIES ONLY DEEP IN ITS
#: FOLDS, never along its edge: with that the low wall of the first moment was one lilac band (2026-12-30). Its upper edge is torn.
SACK_SKIN = """
float Torn = Told.z + 0.10 * (H / 1.5 - 0.5);
Cover = Torn > 0.985 && Told.w < 0.5 ? 0 : Cover;
Skin = normalize(lerp(Nn, Skin, 0.5));
Rough = 0.60;
Spec = 0.10;
float Lights = saturate(dot(reflect(-V, Skin), normalize(float3(0.25, -0.3, 0.92))));
float Folds = pow(1 - Deep, 4);
Glow = float3(0.66, 0.68, 0.78) * (0.55 * pow(Lights, 90) + 0.020 * pow(Lights, 6) * (0.4 + 0.6 * Deep)) * Sheen + Violet * Violet * Folds * 0.05;
return float3(0.0045, 0.0040, 0.0055) * (0.5 + Deep);
"""
#: THE FLOOR FOLDS UP LIKE PAPER. `Shape` is how long the strip is and how wide. Its folds lie across the way, five of them. THEY STAND AT ONCE, because the player is
#: there at once, and sink from the side they came from toward them: in 0.55 seconds all of it lies flat. At its two ends and at both sides it lies on the
#: floor, so that nobody sees where it begins.
FOLD = """
float Sinks = 0.15 + 0.15 * UV.x, Up = smoothstep(0.0, 0.05, t) * (1 - smoothstep(Sinks, Sinks + 0.25, t));
float Which = UV.x * 5, Slope = abs(frac(Which) * 2 - 1), Side = 0.5 - abs(UV.y - 0.5);
// NO TWO AS HIGH.
float Tall = 0.82 + 0.18 * sin(floor(Which) * 2.4 + 1);
float High = min(0.80 * Shape.x / 10, 46) * (1 - Slope) * Up * Tall * smoothstep(0.02, 0.30, Side);
Bent = float3(0, 0, 1);
On = float2(Which, UV.y);
Told = float4(High, t, Side, Up);
// AND NONE STRAIGHT: a crease runs a little askew across the way.
float Askew = 0.022 * sin(UV.y * 3.6 + UV.x * 7) * sin(UV.x * 3.14159);
return float3((P.x / 100 + Askew) * Shape.x, P.y / 100 * Shape.y, High + 1.5) - P;
"""
#: WHERE THE FLOOR UNDER THIS PIXEL IS ON THE SCREEN AS IT LAY BEFORE IT ROSE: the strip shows the game's own floor, bent, and lays none of its own.
FOLD_WHERE = """
float4 Lay = mul(float4(Where - float3(0, 0, Told.x), 1), View.TranslatedWorldToClip);
return saturate(float2(Lay.x, -Lay.y) / max(Lay.w, 0.001) * 0.5 + 0.5);
"""
#: ONE SLOPE IN SHADOW, THE NEXT IN LIGHT, a black line where it is creased below, a pale one where it is creased above: that is what makes it paper.
FOLD_SKIN = """
float Slope = abs(frac(On.x) * 2 - 1), Rose = saturate(Told.x / 18 + Told.w * 0.6) * smoothstep(0.0, 0.05 + 0.13 * (0.5 + 0.5 * sin(On.x * 2.9 + 1)), Told.z);
float Turned = frac(On.x) < 0.5 ? 0.34 : 1.18, Below = smoothstep(0.86, 1.0, Slope), Above = 1 - smoothstep(0.0, 0.07, Slope);
float Light = lerp(1, Turned * (1 - 0.8 * Below) + 0.35 * Above, Rose);
Clear = smoothstep(0.0, 0.05, Told.z) * smoothstep(0.0, 0.12, Told.w) * (Told.y > 0 ? 1 : 0);
return Floor * Light + Violet * Violet * Below * Rose * 0.03;
"""
#: A ROUND PIECE OF THE FLOOR TURNS OVER LIKE A PAGE (Fold Space changes the two places): the half on the far side rises, goes over and comes down on the near one,
#: its rim first and the line it turns about last, so that it is bent as paper is. It rises less than half as high as it is wide, or it would hide the fight.
#: `Shape` is how wide the whole piece is, and its third number says that this is the DARK PLACE the half lay in. `Moves` is how far each corner has come, for
#: where the floor is seen that lies on it.
PAGE = """
float R = 0.5 * Shape.x, Round = (UV.y - 0.5) * 3.14159265, Part = saturate(t / max(When.y, 0.05));
// NO CIRCLE: it is torn out of the floor.
float Rim = 1 + 0.035 * sin(Round * 5 + 0.8) + 0.022 * sin(Round * 11 + 2.0) + 0.014 * sin(Round * 23 + 1.1);
float3 Lay = float3(-cos(Round), sin(Round), 0) * UV.x * R * Rim;
float Turn = 3.14159265 * smoothstep(0.0, 1.0, saturate(saturate(Part / 0.82) * 1.45 - 0.45 * (1 - UV.x)));
bool Bed = Shape.z > 0.5;
float3 To = Bed ? Lay + float3(0, 0, 1.0) : float3(Lay.x * cos(Turn), Lay.y, 0.62 * abs(Lay.x) * sin(Turn) + 2.0);
Bent = To - Lay;
On = float2(UV.x, Round);
Told = float4(Part, t, Bed ? -1 : Turn / 3.14159265, To.z);
return To - P;
"""
#: WHERE THE FLOOR THAT LIES ON THIS PAGE IS ON THE SCREEN.
PAGE_WHERE = """
float4 Lay = mul(float4(Where - Moves, 1), View.TranslatedWorldToClip);
return saturate(float2(Lay.x, -Lay.y) / max(Lay.w, 0.001) * 0.5 + 0.5);
"""
#: ITS UPPER SIDE IS THE FLOOR, in less light the steeper it stands; ITS UNDERSIDE IS THE VOID'S: nearly black, with a few torn strings of violet, and it is
#: gone as it has come down. Its rim is a pale broken line, which is what is seen of a page.
PAGE_SKIN = """
float Torn = 0.5 + 0.5 * sin(On.y * 9 + On.x * 5) * sin(On.y * 17 + 1.3), Edge = smoothstep(0.945, 0.985, On.x) * (0.35 + 0.65 * Torn);
if (Told.z < -0.5)
{
    // IT LIES ON THE FLOOR, under everybody's feet.
    Clear = 0.5 * smoothstep(0.02, 0.2, Told.x) * (1 - smoothstep(0.45, 0.95, Told.x)) * (1 - smoothstep(0.86, 1.0, On.x)) * (Told.y > 0 ? 1 : 0);
    return Violet * Violet * 0.03 * Torn;
}
float Stands = sin(Told.z * 3.14159265), Over = smoothstep(0.47, 0.53, Told.z);
float Veins = pow(saturate(1 - abs(sin(On.y * 7 + 3 * sin(On.x * 6)) * sin(On.x * 15 + On.y * 2))), 12);
float3 Under = float3(0.006, 0.005, 0.009) + Violet * Violet * 0.10 * Veins;
// THIN FROM THE MOMENT IT STANDS ON ITS EDGE, 0.35 seconds after it began (the coordinating session, 2027-01-01): it goes over ten metres of enemies.
Clear = lerp(0.95, 0.55, smoothstep(20, 120, Told.w)) * lerp(1, 0.29, smoothstep(0.20, 0.35, Told.y)) * smoothstep(0.0, 0.06, Told.x) * (1 - smoothstep(0.80, 1.0, Told.x)) * (Told.y > 0 ? 1 : 0);
return lerp(Floor * lerp(1, 0.38, Stands), Under, Over) + float3(0.30, 0.28, 0.36) * Edge * (0.25 + 0.75 * Stands);
"""
#: A HEAVY LUMPY BALL OF SLIME, the Greatsword's: Dark Star, and the drop its user falls as. Its three numbers are how wide it is as it begins to burst, how wide it
#: is, and what it does (`ECataclysmVoidClot`): at 0 it grows and stays, AT 1 IT BURSTS: it swells in 0.16 seconds, its lumps turn into hollows as it does, which is the
#: inside coming out, and is gone in the last 0.08; at 2 it was there already; at 3 it is a drop, drawn out behind and above. UNLIKE THE STAFF'S BALL, which is
#: smooth and a hole that throws nothing back, it is wet, rolls forward over its lumps and sags. No lot of its own is in its shape, so that one that
#: takes another's place (the star that stops and sinks) has the same lumps.
CLOT = """
bool Bursts = Shape.z > 0.5 && Shape.z < 1.5, Was = Shape.z > 1.5 && Shape.z < 2.5, Drops = Shape.z > 2.5;
float Swell = Bursts ? smoothstep(0.0, 0.16, t) : 0, Goes = saturate((t - (When.y - 0.08)) / 0.08);
float Wide = Bursts ? lerp(Shape.x, Shape.y, Swell) * (1 - Goes * Goes) : Shape.y * (Was ? 1 : smoothstep(0.0, 0.14, t)) * smoothstep(0.33, 0.44, Left);
Wide *= t > 0 && Left > 0 ? 1 : 0;
float Roll = Drops ? 0 : Now * 1.5, c = cos(Roll), n = sin(Roll);
float3 U = normalize(P), Along = normalize(cross(U, float3(0.31, 0.22, 0.92))), Beside = cross(U, Along);
float3 At[3];
[unroll] for (int i = 0; i < 3; ++i)
{
    float3 D = normalize(U + 0.06 * (i == 1 ? Along : i == 2 ? Beside : float3(0, 0, 0)));
    float3 Q = float3(D.x * c + D.z * n, D.y, D.z * c - D.x * n);
    float Lump = 0.13 * sin(Q.x * 3.4 + 1.1 + 1.3 * sin(Q.y * 2.6 + 0.4)) + 0.10 * sin(Q.y * 5.1 + 2.0 + 1.1 * sin(Q.z * 3.2)) + 0.07 * sin(Q.z * 7.3 + 0.7 + 1.4 * sin(Q.x * 2.1));
    Lump = Drops ? 0.35 * Lump + 1.05 * pow(saturate(dot(D, float3(-0.64, 0, 0.77))), 5) : lerp(Lump, -1.5 * Lump, Swell);
    // IT IS HEAVY: below it sags, and trembles.
    // A DROP STANDS HIGHER THAN IT IS WIDE, so that the whole body is in it, its head too.
    At[i] = D * (Drops ? float3(0.95, 0.95, 1.35) : float3(1, 1, 1)) * (1 + Lump + 0.10 * pow(saturate(-D.z), 2) * (1 + 0.4 * sin(Now * 6)));
}
Bent = normalize(cross(At[1] - At[0], At[2] - At[0]));
On = float2(UV.x / 0.96 * 4, UV.y * 2);
Told = float4(See, t, Swell, Wide);
return At[0] * 0.5 * Wide - P;
"""
#: BLACK AND WET, with a little violet deep in its folds; as it bursts its inside shows as THIN VEINS, no wider than a finger, torn and never all over it: in patches as bright as these were it was a cow's hide
#: (the coordinating session, 2027-01-01).
CLOT_SKIN = """
float Open = saturate(Told.z), Finest = max(length(float2(Hx, Hy)), 0.001);
float Vein = 1 - smoothstep(0.022, 0.022 + 1.2 * Finest + 0.02, abs(H - 0.74)), Second = 1 - smoothstep(0.012, 0.012 + 1.2 * Finest + 0.02, abs(H - 0.96));
float Torn = smoothstep(0.25, 0.75, 0.5 + 0.5 * sin(On.x * 5.1 + 2.3 * sin(On.y * 7.7 + 1.1)));
Cover = Told.w < 0.5 ? 0 : Cover;
Glow = Glow * (1 - 0.4 * Open) + Violet * Violet * pow(1 - Deep, 3) * 0.07 + Violet * Open * (Vein * Torn + 0.6 * Second * (1 - Torn)) * 0.24;
return Skins * (1 - 0.5 * Open);
"""
#: THE EIGHT FOLDS OF THE CLOTH, NO TWO ALIKE (the coordinating session, 2027-01-01: 13 equal ones were a flower round the user). Each has its way in turns, how far from the middle it ends, how
#: long it runs and how wide it is out there, all in cm on a cloth of 10 meters; then how far its far end bends aside as a share of its length, how high it is, and how much later than the first it
#: comes. `At` is a place on the cloth, `Rim` how far out its edge is, `T` the time. What comes out: `High` in cm; `Lit`, over nought on the side that is turned to the light and under it on the other;
#: `Shade`, the crease on both sides of a fold; `Gather`, how far the floor beside a fold has been drawn away from it; `Line`, a thin violet line along two of them. Smaller cloths have them smaller,
#: and a dip has seven.
CLOTH_FOLDS = """
static const float4 Fold[8] = {float4(0.030, 90, 340, 64), float4(0.118, 190, 170, 34), float4(0.262, 120, 480, 86), float4(0.371, 240, 220, 40),
    float4(0.508, 80, 390, 54), float4(0.655, 210, 150, 30), float4(0.742, 150, 500, 76), float4(0.905, 110, 270, 46)};
static const float3 Kind[8] = {float3(0.20, 22, 0.02), float3(-0.30, 12, 0.07), float3(-0.13, 25, 0.0), float3(0.34, 14, 0.09), float3(-0.24, 18, 0.03), float3(0.16, 11, 0.12), float3(0.26, 24, 0.05), float3(-0.19, 15, 0.08)};
float High = 0, Lit = 0, Shade = 0, Line = 0, Small = min(Rim / 1000, 1.2), Runs = Dips ? 0.10 : 0.24, Lies = Dips ? smoothstep(0.16, 0.55, T) : smoothstep(0.42, 0.85, T);
float2 Gather = 0;
[unroll] for (int k = 0; k < 8; ++k)
{
    float2 D = float2(cos(Fold[k].x * 6.2831853), sin(Fold[k].x * 6.2831853)), Side = float2(-D.y, D.x);
    float u = (dot(At, D) / Small - Fold[k].y) / Fold[k].z, Off = dot(At, Side) / Small - Kind[k].x * Fold[k].z * u * u;
    float n = Off / (Fold[k].w * lerp(0.35, 1.0, saturate(u))), Front = 1.0 - 1.4 * saturate((T - Kind[k].z) / Runs);
    float Here = smoothstep(0.0, 0.15, u) * smoothstep(1.0, 0.45, u) * smoothstep(Front - 0.25, Front + 0.05, u) * (1 - Lies) * (Dips && k == 5 ? 0 : 1), Back = exp(-n * n) * Here;
    High = max(High, Kind[k].y * (Dips ? 0.55 : 1.0) * min(Small, 1) * Back);
    float Turned = n * dot(Side, float2(-0.60, 0.80));
    Lit += 4.2 * Turned * Back;
    Shade += exp(-9 * (abs(n) - 1.3) * (abs(n) - 1.3)) * Here * (Turned < 0 ? 1.0 : 0.1);
    Gather += Side * Off * 0.8 * Back * Small;
    Line += (k == 2 || k == 6 ? 1 : 0) * exp(-(Off - 1.3 * Fold[k].w * lerp(0.35, 1.0, saturate(u))) * (Off - 1.3 * Fold[k].w * lerp(0.35, 1.0, saturate(u))) / 6) * Here;
}
"""
#: THE FLOOR ITSELF AS A CLOTH. Its second number is how wide it is, its third what it does: AT 0 (Collapse) it is drawn to the middle: folds run in from the edge in
#: a third of a second, the light goes out before them, and all of it lies flat again at 0.85; AT 1 (Fall Inward) it dips under what lands on it, with lower folds, and is flat at
#: 0.55. THE FLOOR SLIDES INWARD, unevenly round the middle, and is gathered into the folds: what is drawn at a place is taken from as far away as `Moves` says. At its edge it neither rises nor
#: slides, so nobody sees where it begins, and its edge is no circle. NO FOLD IS HIGHER THAN 25 CM.
CLOTH = """
bool Dips = Shape.z > 0.5;
float Round = UV.x * 6.2831853, c = cos(Round), s = sin(Round), Out = UV.y, T = t;
float Rim = 0.5 * Shape.y * (0.93 + 0.04 * sin(Round * 3 + 0.9) + 0.03 * sin(Round * 7 + 2.3)), Far = Out * Rim;
float2 At = float2(c, s) * Far;
""" + CLOTH_FOLDS + """
float Slides = smoothstep(1 - saturate(t / Runs) - 0.12, 1 - saturate(t / Runs) + 0.20, Out) * smoothstep(0.0, 0.05, t) * (1 - Lies);
float Pull = min(0.10 * Rim, Dips ? 45.0 : 95.0) * sin(3.14159265 * pow(Out, 0.65)) * Slides * (0.70 + 0.18 * sin(Round * 2 + 0.7) + 0.12 * sin(Round * 3 + 2.6));
float3 To = float3(At, High + 1.5);
Bent = float3(0, 0, High + 1.5) - float3(float2(c, s) * Pull + Gather, 0);
On = At;
// A DIP IS KNOWN BY THE SIGN of how far its edge is.
Told = float4(High + 1.5, t, Out, Dips ? -Rim : Rim);
return To - P;
"""
#: WHERE THE FLOOR THAT LIES ON THIS PLACE OF THE CLOTH IS ON THE SCREEN.
CLOTH_WHERE = """
float4 Lay = mul(float4(Where - Moves, 1), View.TranslatedWorldToClip);
return saturate(float2(Lay.x, -Lay.y) / max(Lay.w, 0.001) * 0.5 + 0.5);
"""
#: ONLY THE FLOOR MOVES (the coordinating session, 2027-01-01): an enemy, a stone, the player and whatever else stands on it look as they would without the cloth. TWO PLACES ARE ASKED HOW
#: HIGH THEY ARE OVER THE FLOOR, by how far away the game drew them: what is behind this pixel, and what is at the place the picture would be taken from. THE FLOOR IS THE PLANE THE CLOTH LIES
#: IN, which leans as the floor does (`FCataclysmVoidForms::FloorFaces`), and `Up` is the way out of it. Where the first stands 7 cm over it or lies 14 under it nothing is drawn (`Is`),
#: and over the 6 cm before that it thins, so that it ends softly where the floor is no plane; where the second stands higher than 4 cm or lies 14 lower, this pixel's own picture is taken
#: and not that one's. Red warnings are drawn after it, over it.
CLOTH_TAKES = """
float3 Lay = Where - Moves, Seen = Where * Behind / max(dot(Where, View.ViewForward), 1), SeenThat = Lay * BehindThat / max(dot(Lay, View.ViewForward), 1);
float Here = dot(Seen - Where, Up) + Told.x, There = dot(SeenThat - Lay, Up);
Is = smoothstep(7, 1, Here) * smoothstep(-14, -8, Here);
float4 Own = mul(float4(Where, 1), View.TranslatedWorldToClip);
return There < 4 && There > -14 ? That : saturate(float2(Own.x, -Own.y) / max(Own.w, 0.001) * 0.5 + 0.5);
"""
#: LIGHT AND SHADE ALONE: the same light from the upper left falls on all the folds, so one side of each is lit and the other dark, and the crease beside it is darkest. Worked out for each pixel,
#: from the same folds as the corners. COLLAPSE'S LIGHT GOES OUT FROM THE EDGE INWARD: a dark that runs in ahead of the folds with a torn front that is no ring; then only the middle stays dark.
#: WIDER THAN 3 METERS IT TAKES AT MOST 0.55 OF THE LIGHT in the first 0.2 seconds and 0.3 from 0.35 on. NO VIOLET SURFACE: a line two centimetres wide along two of the folds is all there is.
CLOTH_SKIN = """
bool Dips = Told.w < 0;
float Rim = abs(Told.w), T = Told.y, Out = Told.z;
float2 At = On;
""" + CLOTH_FOLDS + """
float Up = (1 - Lies) * smoothstep(0.0, 0.10, T);
float Front = 1 - saturate(T / 0.35) + 0.07 * sin(At.x / 130 + 1.3 * sin(At.y / 170)) + 0.05 * sin(At.y / 90 + 2.0);
float Dark = Dips ? 0.24 * smoothstep(0.55, 0.0, Out) * Up : 0.34 * smoothstep(Front - 0.10, Front + 0.04, Out) * smoothstep(Front + 0.75, Front + 0.10, Out) * smoothstep(0.0, 0.06, T);
Dark = max(Dark, Dips ? 0.0 : 0.22 * smoothstep(0.45, 0.05, Out) * Up);
Dark = saturate(Dark + 0.55 * saturate(Shade) + 0.62 * saturate(-Lit));
Dark = min(Dark, lerp(0.55, 0.30, smoothstep(0.20, 0.35, T)));
Clear = Is * smoothstep(1.0, 0.94, Out) * (T > 0 ? 1 : 0);
return Floor * (1 - Dark) * (1 + 1.1 * saturate(Lit)) + Violet * 0.10 * saturate(Line);
"""
#: AN EYE IN THE STEEL OF A BLADE: Swallowed Light's four and Fall Inward's large one. ITS OWN X IS OUT OF THE FLAT, Y toward the point, Z across the blade, and it stands in the blade's middle, so
#: that its back lies in the back of the one on the other flat. Its first number is how long it is along the blade, its second how wide across, its third where it looks: at 0 about it in small
#: jumps, else toward the point (1) or the hand (-1). THE LIDS LIE IN THE STEEL AND OPEN like a slit; it winks. NOTHING HANGS FROM IT OR STANDS OUT OF IT: its highest place is `Top` over the middle.
BLADE_EYE = """
const float Flat = 0.7, Top = 3.1;
float Turn = UV.x * 6.2831853, c = cos(Turn), s = sin(Turn), Ball = min(UV.y, 1), Lid = saturate(UV.y - 1);
float There = smoothstep(0.0, 0.12, t) * smoothstep(0.0, 0.14, Left), Wink = frac(Now * 0.23 + Seed * 7);
float Opens = smoothstep(0.04, 0.32, t) * smoothstep(0.04, 0.28, Left) * (1 - 0.95 * smoothstep(0.955, 0.970, Wink) * smoothstep(0.995, 0.980, Wink));
float Half = 0.5 * Shape.y * There, Long = 0.5 * Shape.x * There, Gap = 0.80 * Half, Bow = sign(s) * pow(abs(s), 1.25);
float2 Inner = float2(c * Long * 0.88, Bow * Gap * Opens), Outer = float2(c * Long, sign(s) * pow(abs(s), 1.1) * Half * lerp(0.45, 1.0, Opens));
float2 Lies = UV.y < 1 ? Inner * Ball : lerp(Inner, Outer, Lid);
float Edge = Flat + 0.50 * Top, High = UV.y < 1 ? lerp(Flat + Top * lerp(0.6, 1.0, Opens), Edge, Ball * Ball) : lerp(Edge, 0, Lid * Lid) + 0.36 * Top * sin(3.14159265 * pow(Lid, 0.7));
Bent = normalize(UV.y < 1 ? float3(1, 0.25 * c * Ball, 0.7 * Bow * Ball) : float3(1.05 - Lid, c * (0.2 + Lid), s * (0.2 + Lid)));
// MEASURED IN HALF THE WIDTH OF ITS OPENING, so that the lids come over the iris and do not press it flat.
On = Lies / max(Gap, 0.1);
float Beat = Now * 1.1 + Seed * 31, Whole = floor(Beat);
float2 Jump = frac(sin(float2(Whole, Whole + 1) * 12.9898 + Seed * 7) * 43758.5453) - 0.5;
Told = float4(See, t, UV.y, abs(Shape.z) > 0.1 ? 0.5 * Shape.z : 0.7 * lerp(Jump.x, Jump.y, smoothstep(0.85, 1.0, Beat - Whole)));
return float3(High * There, Lies) - P;
"""
#: A LARGE LIGHT VIOLET IRIS WITH A BLACK SLIT, in a black lid: from the game's camera the whole eye is 7 pixels wide, so the iris fills it from lid to lid and has light of its own. Anything finer is only seen near.
BLADE_EYE_SKIN = """
if (Told.z < 1)
{
    float2 Q = float2((On.x - Told.w) * 0.88, On.y);
    float Out = length(Q), Turns = atan2(Q.y, Q.x), Slit = 0.31 * sqrt(saturate(1 - Q.y * Q.y / 0.85));
    float Iris = smoothstep(1.00, 0.90, Out) * smoothstep(Slit - 0.03, Slit + 0.05, abs(Q.x));
    Glow = lerp(Violet, float3(1, 1, 1), 0.25) * 0.85 * Iris * lerp(1.0, 0.55, smoothstep(0.55, 1.0, Out)) * (0.88 + 0.12 * sin(Turns * 19 + 2.5 * sin(Turns * 5))) + Shine * Sheen * 0.5;
    Skin = normalize(Nn + 0.15 * (Skin - Nn));
    Rough = 0.12;
    return float3(0.004, 0.003, 0.006);
}
Glow *= 0.6;
return Skins;
"""
