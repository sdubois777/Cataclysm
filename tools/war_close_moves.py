"""The shader words that move what War's Axe and Fist wear, throw and burst. Plain text, so that a test can compile them without the editor.

`tools/generate_war_close.py` puts them into materials. The models are made by `tools/models/war_close_gear.py`. They are told the same seven numbers as War's
signs, and what is written in `tools/war_sign_moves.py` about those holds here: nothing fades as a whole, and what falls stays where it fell. What the
three numbers of shape say stands above each.
"""

from war_sign_moves import END, HANGS, MOVE_ASKS, MOVE_GIVES, PIECES, REACH, SKIN, SKIN_ASKS, SKIN_GIVES, SKIN_PICTURES

__all__ = ["ALL", "CLOSING", "MOVE_ASKS", "MOVE_GIVES", "REACH", "SKIN_ASKS", "SKIN_GIVES", "SKIN_PICTURES"]

#: Seconds each still needs after it was told to go. `CataclysmWarCloseLooks.cpp` holds the same numbers. THE CHAIN'S IS THE TIME IN WHICH ITS LINKS FLY AND LIE.
CLOSING = {"Strip": 0.7, "Bands": 1.4, "Chain": 1.5, "Loose": 0.7, "BolasFly": 0.3, "BolasWound": 1.0}


def hangs(long: str, blows: str, thick: str = "0.5") -> str:
    """What hangs from its upper edge, with words of our own for how long it is and how much wind there is; a chain keeps its thickness."""
    return HANGS.replace("Shape.x", long).replace("Shape.z", blows).replace("L.y * 0.5", f"L.y * {thick}")


#: BATTLE RAGE'S STRIP. Shape: in how many seconds it comes undone; how high the arm is above the floor in cm; how much wind.
#: Pulled tight in 0.12 s. Then the winding gets shorter turn by turn, and its loose end longer by the same. A kill shows it anew, and so it jerks tight.
STRIP = PIECES + """
float On = saturate(0.35 + t / 0.18), Undone = saturate((t - 0.4) / max(Shape.x, 0.5)), Off = saturate(Gone / 0.25);
// TURN BY TURN, with a rest after each: five little slips and not one smooth run.
float Turn = Undone * 5, Slips = (floor(Turn) + smoothstep(0.55, 1, frac(Turn))) / 5;
float Until = 21 * min(On, 1 - 0.9 * Slips) * (1 - Off), Long = lerp(0.16, 1, Slips);
if (k < 0.5)
{
    To = float3(min(P.x, Until), P.yz * (1 + 0.4 * (1 - On) + 0.06 * exp(-16 * t) * sin(70 * t)));
    if (Until < 0.3) Shown = 0;
}
""" + hangs("Long", "Shape.z") + """
if (k > 0.5) To.x += Until;
""" + END

#: IRON SKIN'S BANDS. Shape: 0 they come, 1 they are there and have just been struck; how high the model's zero is above the floor in cm; nothing.
#: Four bands clap shut from below, one after another. Struck, they shake like a bell and the cloth ends whip for three seconds. At the end they spring open,
#: fall and lie.
BANDS = PIECES + """
float Struck = Shape.x > 0.5 ? 1 : 0, Band = floor(k / 2), Blows = 0.22 + 0.95 * Struck * (1 - smoothstep(2.6, 3.2, t));
float High = max(Shape.y - dot(Hang, Down) - 1, 1), Lands = sqrt(High / 490);
if (k < 7.5)
{
    float s = t - 0.08 * Band, In = max(Struck, saturate(s / 0.09)), Rings = Struck > 0 ? 1.7 * exp(-3.2 * t) * sin(62 * t + Band * 1.7) : 0.9 * exp(-16 * max(s - 0.09, 0)) * sin(80 * max(s - 0.09, 0));
    float g = max(Gone - 0.05 * (3 - Band), 0), Turned = min(g / Lands, 1), A = -1.25 * Turned, C = cos(A), S = sin(A);
    float3 L = P - Hang;
    To = Hang + L * C + cross(Beside, L) * S + Beside * dot(Beside, L) * (1 - C);
    Bent = N * C + cross(Beside, N) * S + Beside * dot(Beside, N) * (1 - C);
    To += Way * (15 * (1 - In * In) + Rings + (24 + 20 * Lot.z) * Turned) + Down * (min(490 * g * g, High) + 6 * smoothstep(Closing - 0.25, Closing, Gone));
    if (s <= 0 && Struck < 0.5) Shown = 0;
}
else if (k < 8.5)
{
    // THE CLOTH UNDER THEM slides down when nothing holds it, and lies in folds.
    float Falls = min(490 * Gone * Gone, High), Flat = Falls / High;
    To = Hang + (P - Hang) * float3(1 + 0.12 * (1 - saturate(t / 0.15)) * (1 - Struck) + 0.5 * Flat, 1 + 0.12 * (1 - saturate(t / 0.15)) * (1 - Struck) + 0.4 * Flat, 1 - 0.9 * Flat);
    To += Down * (Falls + 8 * smoothstep(Closing - 0.4, Closing, Gone));
}
// WHAT WAS THERE BEFORE THE BLOW does not run out anew.
t += Struck;
""" + hangs("1", "Blows").replace("else\n{", "if (k > 8.5)\n{", 1) + END

#: UNCHAINED FURY'S CHAIN. Shape: nothing; how high the model's zero is above the floor in cm; nothing. IT IS TOLD ITS WHOLE TIME: it bursts `CLOSING` seconds before that.
#: It pulls tight in 0.22 s and trembles, harder and harder; then every link flies on its own, strikes the floor and lies.
CHAIN = PIECES + """
float On = saturate(t / 0.22), Tight = On * On * (3 - 2 * On), g = max(Gone, 0), Up = 90 + 210 * (Lot.x + 0.5);
float High = max(Shape.y - dot(Hang, Down) - 1.5, 1), Lands = (Up + sqrt(Up * Up + 1960 * High)) / 980, f = min(g, Lands), Slides = saturate((g - Lands) / 0.3);
float A = (16 + 14 * Lot.z) * f, C = cos(A), S = sin(A);
float3 Axis = normalize(Beside + 0.9 * Lot), L = P - Hang;
To = Hang + L * C + cross(Axis, L) * S + Axis * dot(Axis, L) * (1 - C);
Bent = N * C + cross(Axis, N) * S + Axis * dot(Axis, N) * (1 - C);
To += Way * (6 * (1 - Tight) + (Gone > 0 ? 0 : 0.5 * saturate(t * 2) * sin(Now * 95 + k * 2.4)));
// THEY FLY MOSTLY OUTWARD, and slip on a little where they land.
To += (Way * (190 + 250 * (Lot.y + 0.5)) + Beside * 170 * Lot.z) * (f + 0.10 * Slides * (2 - Slides)) + Down * (490 * f * f - Up * f + 6 * smoothstep(Closing - 0.25, Closing, Gone));
""" + END

#: ITS LOOSE ENDS ON THE WRISTS. Shape: nothing; how high the arm is above the floor in cm; how much wind. They are there at once, from under the chain that burst.
LOOSE = PIECES + """
if (k < 0.5)
{
    float High = max(Shape.y - dot(Hang, Down) - 1, 1), Falls = min(490 * Gone * Gone, High);
    To = P + Down * (Falls + 6 * smoothstep(Closing - 0.2, Closing, Gone));
}
""" + hangs("1", "Shape.z", "(k < 1.5 ? 1 : 0.5)") + END

#: BOLAS IN THE AIR. Shape: how many turns they make in a second; nothing; nothing. The balls run out on their ropes in 0.12 s. They are gone when their flight is.
BOLAS_FLY = PIECES + """
float Out = 0.25 + 0.75 * saturate(t / 0.12), A = 6.2831853 * Shape.x * t + Seed * 6.28, C = cos(A), S = sin(A);
if (k > 0.5)
{
    float r = dot(P, Way), Rope = saturate(r / 31);
    To = P + Way * (Rope * 31 * (Out - 1)) + float3(0, 0, 2.5 * Rope * sin(A * 2 + k * 2));
}
To = float3(To.x * C - To.y * S, To.x * S + To.y * C, To.z);
Bent = float3(N.x * C - N.y * S, N.x * S + N.y * C, N.z);
if (Gone > 0) Shown = 0;
""" + END

#: BOLAS ROUND TWO LEGS. Shape: how many of the three balls; from how far away they come in cm; from how high above. The model stands on the floor.
#: They run round the legs once more and closer, the ropes with them, and drive their spikes into the floor at 0.26 s. At the end the ropes tear and drop, and the balls roll off.
BOLAS_WOUND = PIECES + """
float In = saturate(t / 0.26), Late = 1 - In, s = max(t - 0.26, 0), Rolls = saturate(Gone / 0.35), Ease = 1 - (1 - Rolls) * (1 - Rolls);
if (k > Shape.x + 0.5) Shown = 0;
float A = -5.5 * Late * Late, C = cos(A), Si = sin(A);
if (k < 0.5)
{
    // FROM BELOW UPWARD, wide first and then tight.
    float Wide = 1 + 0.9 * Late * Late;
    To = float3(P.xy * Wide, P.z);
    if (t < 0.10) Shown = 0;
    // TORN: it springs open and lies on the floor.
    To = lerp(To, float3(P.xy * (1.25 + 0.3 * sin(P.z * 0.7)), 1.2), smoothstep(0, 1, saturate(Gone / 0.22)));
}
else
{
    float3 L = P - Hang;
    float Q = 0.10 * exp(-12 * s) * sin(70 * s) * In + 1.9 * Ease, Cq = cos(Q), Sq = sin(Q);
    To = Hang + L * Cq + cross(Beside, L) * Sq + Beside * dot(Beside, L) * (1 - Cq);
    Bent = N * Cq + cross(Beside, N) * Sq + Beside * dot(Beside, N) * (1 - Cq);
    // THE ROPE'S UPPER END lets go of the leg and falls to the ball.
    To.z = lerp(To.z, min(To.z, 9), Ease);
    To += Way * (Shape.y * Late + (16 + 14 * Lot.x) * Ease) + float3(0, 0, max(Shape.z, 26) * Late * (2 - Late) * (Shape.z > 0 ? Late : 1));
}
To = float3(To.x * C - To.y * Si, To.x * Si + To.y * C, To.z - 12 * smoothstep(Closing - 0.4, Closing, Gone));
Bent = float3(Bent.x * C - Bent.y * Si, Bent.x * Si + Bent.y * C, Bent.z);
""" + END

#: As in `tools/war_sign_moves.py`: the models, what moves them, their skin, whether both sides are drawn.
ALL = {"Strip": (("ArmStrip",), STRIP, SKIN, True), "Bands": (("IronBands",), BANDS, SKIN, True), "Chain": (("ChainChest", "ChainArm"), CHAIN, SKIN, False),
       "Loose": (("LooseChain",), LOOSE, SKIN, True), "BolasFly": (("BolasFly",), BOLAS_FLY, SKIN, False), "BolasWound": (("BolasWound",), BOLAS_WOUND, SKIN, False)}
