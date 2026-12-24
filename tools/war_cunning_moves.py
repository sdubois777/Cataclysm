"""The shader words that move what War's Dagger and Whip hold, throw and tie, and the smoke that lies on the floor. Plain text, so that a test can compile
them without the editor.

`tools/generate_war_cunning.py` puts them into materials. The models are made by `tools/models/war_cunning_gear.py`. They are told the same seven numbers as
War's signs, and what is written in `tools/war_sign_moves.py` about those holds here. What the three numbers of shape say stands above each.
"""

from war_close_moves import hangs
from war_sign_moves import END, MOVE_ASKS, MOVE_GIVES, PIECES, SKIN, SKIN_ASKS, SKIN_GIVES, SKIN_PICTURES

__all__ = ["ALL", "CLOSING", "MOVE_ASKS", "MOVE_GIVES", "REACH", "SEEN_THROUGH", "SKIN_ASKS", "SKIN_GIVES", "SKIN_PICTURES"]

#: Room round each model, in cm: the storm of blades reaches 7 m, twice that with its area doubled, and the swing 10 m.
REACH = 1500
#: Seconds each still needs after it was told to go. `CataclysmWarCunningLooks.cpp` holds the same numbers.
CLOSING = {"Pot": 0.05, "Smoke": 0.6, "LashWound": 0.9, "LashBlades": 0.35, "LashHook": 0.2}
#: WHAT IS DRAWN AS THIN AS SMOKE and not as a solid thing with holes.
SEEN_THROUGH = ("Smoke",)

#: SMOKE BOMB'S POT in the free hand. Shape: how far along the arm the hand is, in cm. It is gone in the moment it breaks on the floor.
POT = PIECES + """
To = P + float3(Shape.x, 0, 0);
if (Gone > 0) Shown = 0;
""" + END

#: SMOKE BOMB'S CLOUD. Shape: how far it reaches in cm; where the hole is that a missed blow tore, along x and y from its middle in cm. When.z, its own number:
#: which way that hole runs, as a share of a whole turn; LESS THAN NOUGHT IS NO HOLE. The game shows it anew for a hole, so with one it is all there at once.
#: It rolls out in 0.45 s, thickest at its front, lies thin and higher toward its edge, and thins away at the end. WHAT `Told` SAYS IS ITS OWN: where in the cloud, in
#: metres; the time; and how thick it is there.
SMOKE = """
float t = Now - BornAt - When.x;
float Gone = Closing - min(When.y > 0 ? When.y - t : 1e9, ClosesAt + Closing - Now);
float k = floor(Piece.x + 0.5), Torn = When.z < 0 ? 0 : 1, Share = saturate(length(P.xy) / 100);
float Out = max(Torn, 1 - pow(1 - saturate(t / 0.45), 3));
float2 At = P.xy / 100 * Shape.x * Out;
// IT SWELLS as it lies, slowly and nowhere alike, and stands a little higher at its edge than round the one in its middle.
float Waves = sin(At.x * 0.011 + Now * 0.7 + k) + sin(At.y * 0.013 - Now * 0.55 + k * 2.1);
float High = P.z * (0.55 + 0.45 * Share) * (0.4 + 0.6 * Out) + 2.5 * Waves;
float Thick = (0.62 + 0.38 * smoothstep(0.1, 0.8, Share)) * (1 - smoothstep(0.80, 1.0, Share));
// ITS FRONT, for as long as it runs.
Thick *= 1 + 1.3 * (1 - Out) * smoothstep(0.5, 0.85, Share);
if (Torn > 0)
{
    // THE HOLE: from whom the blow missed toward whoever struck, 260 cm long and 110 wide, open in 0.08 s and shut after 1.3. What was in it is piled at its rim.
    float2 Way = float2(cos(When.z * 6.2831853), sin(When.z * 6.2831853)), L = At - Shape.yz;
    float Along = dot(L, Way), Aside = abs(dot(L, float2(-Way.y, Way.x)));
    float Open = saturate(t / 0.08) * (1 - smoothstep(0.45, 1.3, t));
    float Away = length(float2(max(abs(Along - 100) - 105, 0), Aside)) / (55 * max(Open, 0.05));
    Thick *= lerp(1, smoothstep(0.65, 1.15, Away), saturate(Open * 3));
    Thick *= 1 + 0.55 * Open * smoothstep(1.1, 1.4, Away) * (1 - smoothstep(1.5, 2.3, Away));
}
Thick *= saturate(t * 12 + Torn) * (1 - smoothstep(0, 1, saturate(Gone / Closing)));
if (t <= 0 || Gone >= Closing) Thick = 0;
Bent = N;
Told = float4(At / 100, fmod(Now, 600) + k * 37, Thick * (1 - 0.6 * See));
return float3(At, High) * (Thick > 0 ? 1 : 0) - P * 1;
"""
#: ITS SKIN: brown and dirty, in rags that crawl outward past one another. NEVER MORE THAN A THIRD OF WHAT IS UNDER IT IS HIDDEN by one of the three sheets, so
#: that a warning on the floor and an enemy's legs are seen through all of them.
SMOKE_SKIN = """
struct Rags
{
    float One(float2 At) { return frac(sin(dot(At, float2(127.1, 311.7))) * 43758.5453); }
    float Soft(float2 At)
    {
        float2 i = floor(At), f = frac(At);
        f = f * f * (3 - 2 * f);
        return lerp(lerp(One(i), One(i + float2(1, 0)), f.x), lerp(One(i + float2(0, 1)), One(i + float2(1, 1)), f.x), f.y);
    }
    float Rag(float2 At) { return 0.55 * Soft(At) + 0.29 * Soft(At * 2.1 + 7.3) + 0.16 * Soft(At * 4.3 + 3.1); }
} Its;
float T = Told.z;
float2 At = Told.xy + 0.35 * float2(Its.Soft(Told.xy * 0.9 + T * 0.13), Its.Soft(Told.xy * 0.9 - T * 0.11 + 19));
float Low = Its.Rag(At * 0.8 + float2(T * 0.10, -T * 0.07)), Fine = Its.Rag(At * 1.9 - float2(T * 0.13, T * 0.05));
float Is = saturate((Low * 0.65 + Fine * 0.35 - 0.30) * 2.6);
Glow = 0;
Skin = N;
Rough = 1;
Metal = 0;
Cover = saturate(Told.w * Is * 0.36);
return lerp(float3(0.060, 0.048, 0.036), float3(0.200, 0.166, 0.126), saturate(0.25 + 0.75 * Fine + 0.0 * (Lift + Back + UV.x + Corner.x + Where.x)));
"""

#: ENTANGLE. Shape: seconds between two steps, at each of which it is a turn tighter; how high the model's zero is above the floor in cm; how much wind.
#: The windings spin on from below, one after another, wide first and then tight. At the end they spring open, drop and lie in rings.
WOUND = PIECES + """
if (k < 3.5)
{
    float s = t - 0.045 * k, In = saturate(s / 0.12), Late = 1 - In, Step = max(Shape.x, 0.3), Since = fmod(max(s - 0.2, 0), Step);
    // EACH STEP jerks it tighter, by less each time, and the one that jerks goes from below upward.
    float Steps = min(floor(max(s - 0.2, 0) / Step), 6), Tight = 1 - 0.012 * Steps - 0.04 * exp(-14 * Since) * (Steps > 0 ? 1 : 0);
    float Falls = min(490 * Gone * Gone, Hang.z - 2), Flat = Hang.z > 2 ? saturate(Falls / (Hang.z - 2)) : 1;
    float Wide = (1 + 1.1 * Late * Late) * Tight * (1 + (0.35 + 0.25 * Lot.x) * smoothstep(0, 1, saturate(Gone / 0.2)));
    float A = -4.5 * Late * Late, C = cos(A), S = sin(A);
    To = float3(P.xy * Wide, Hang.z + (P.z - Hang.z) * lerp(1, 0.12, Flat) - Falls - 8 * smoothstep(Closing - 0.3, Closing, Gone));
    To = float3(To.x * C - To.y * S, To.x * S + To.y * C, To.z);
    Bent = float3(N.x * C - N.y * S, N.x * S + N.y * C, N.z);
    if (s <= 0) Shown = 0;
}
""" + hangs("1", "Shape.z", "1").replace("else\n{", "if (k > 3.5)\n{", 1) + END

#: WHIRLWIND OF STEEL. Shape: seconds of one turn; how far it reaches in cm; at which part of a turn it begins, in whole turns. It hangs at the middle of whoever turns and
#: does not turn with them. The lash unrolls in 0.25 s, the blades spring out one after another, and at the end all of it is drawn in.
BLADES = PIECES + """
float On = saturate(t / 0.25), Reach = Shape.y / 700, Drawn = saturate(Gone / Closing), Long = On * On * (3 - 2 * On) * (1 - Drawn * Drawn);
// THE WAY OF THE PLAYER'S OWN TURN: from their right over the front to their left is less than nought here, and the lash trails behind that.
float A = -6.2831853 * (t / max(Shape.x, 0.1) + Shape.z), C = cos(A), S = sin(A);
float3 L = P - Hang;
if (k > 0.5)
{
    // EACH BLADE stands out of the leather a moment after that has reached its place, a little too far, and settles.
    float s = t - 0.06 - 0.012 * k, r = saturate(s / 0.08) - 1, Size = (1 + 2.7 * r * r * r + 1.7 * r * r) * (1 - Drawn), Q = 0.28 * exp(-7 * max(s, 0)) * sin(38 * s) + 0.10 * sin(Now * 31 + k * 1.9);
    float Cq = cos(Q), Sq = sin(Q);
    L = (L * Cq + cross(Way, L) * Sq + Way * dot(Way, L) * (1 - Cq)) * Size;
    Bent = N * Cq + cross(Way, N) * Sq + Way * dot(Way, N) * (1 - Cq);
    if (s <= 0) Shown = 0;
}
// SHORTENED, THE LASH IS BENT MORE: it is still as long as it was made.
To = float3(Hang.xy * Reach * Long, Hang.z) + (k > 0.5 ? L : float3(L.xy * Reach * Long, L.z));
To.z += 5 * sin(length(To.xy) * 0.011 - Now * 9) * saturate(length(To.xy) / 200);
To = float3(To.x * C - To.y * S, To.x * S + To.y * C, To.z);
Bent = float3(Bent.x * C - Bent.y * S, Bent.x * S + Bent.y * C, Bent.z);
""" + END

#: WHIP SWING. Shape: how far the user went, in cm; how far the way bows to the side at its middle; how many seconds that takes. THE MODEL'S ZERO IS THE HOOK'S POINT in the
#: enemy, and +x leads to where the user set off. The user is seen to go round it, so the lash follows their hands: from there, by `Side` cm out of the straight line at the
#: middle, to where they land. The hook lets go as the boots land.
HOOKED = PIECES + """
float u = saturate(t / max(Shape.z, 0.05));
// AS `ACataclysmPlayerCharacter::FlyTheBodyHereFrom` DOES IT: the same share of the way at the same time.
float Rest = 1 - u;
float3 Hands = float3(Shape.x * Rest + 45 * u, Shape.y * 4 * u * Rest, 14 + 26 * 4 * u * Rest);
float Far_ = max(length(Hands), 40);
float3 X = Hands / Far_, Y = normalize(cross(float3(0, 0, 1), X)), Z = cross(X, Y);
if (k < 0.5) To = X * P.x + Y * P.y + Z * P.z;
else
{
    float a = saturate((P.x - 36) / 100), Taut = exp(-20 * t) * sin(90 * t);
    To = X * (36 + a * (Far_ - 36)) + Y * P.y + Z * (P.z + 7 * Taut * sin(3.14159 * a) * (1 + a));
}
Bent = X * N.x + Y * N.y + Z * N.z;
// TORN FREE it drops.
To += Down * 490 * max(Gone, 0) * max(Gone, 0);
""" + END

#: As in `tools/war_sign_moves.py`: the models, what moves them, their skin, whether both sides are drawn.
ALL = {"Pot": (("ClayPot",), POT, SKIN, False), "Smoke": (("LyingSmoke",), SMOKE, SMOKE_SKIN, True), "LashWound": (("WoundLash",), WOUND, SKIN, True),
       "LashBlades": (("BladedLash",), BLADES, SKIN, True), "LashHook": (("Hook",), HOOKED, SKIN, True)}
