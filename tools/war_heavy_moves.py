"""The shader words of the stones that War's Warhammer throws up. Plain text, so that a test can compile them without the editor.

`tools/generate_war_heavy.py` puts them into `M_War_Rock`, which the seventeen stones of `tools/generate_ground_looks.py` wear here. That
file's own stones stay up until the ground closes and have glowing seams; these have none, and most of them drop back by themselves.

EACH STONE IS TOLD SIX NUMBERS ONCE (`ACataclysmGroundLook::AddStone`): `Its.x` how late it comes, `Its.y` how far it rises in cm, `Its.z` a number
of its own from 0 to 1, and three in `Fly`:
- RISES AND DROPS BACK: `Its.y` and `Fly.z` above nought. `Fly.z` is how many seconds all of it takes, `Fly.xy` which way it tips and how far, in
  radians. Its place is the floor, flat. IN ITS LAST FIFTH OF A SECOND IT SLIDES INTO THE FLOOR, one edge first, so the floor is whole again without a jump.
- STAYS UP AND GRINDS until the ground closes: `Fly.z` nought. `Fly.x` is how far it rolls to and fro, in radians.
- IS THROWN: `Its.y` nought; `Fly` is the speed it leaves with. It bounces once, and lies where its place is until the ground closes.
"""

MOVES = """
float t = Now - BornAt - Its.x, Closing = Now - ClosesAt - Its.z * 0.5, Sinks = smoothstep(0.0, 0.5, Closing);
float3 Off = 0, Axis = float3(0, 0, 1);
float A = 0;
if (Its.y > 0 && Fly.z > 0)
{
    float Lies = max(Fly.z - 0.32, 0.1), u = saturate(t / Lies);
    // UP FAST AND DOWN AS A STONE FALLS, and once more by a little as it hits the floor.
    float s = pow(u, 0.62), Up = 4 * s * (1 - s), h = saturate((t - Lies) / 0.11);
    float High = Its.y * Up + 5 * h * (1 - h) * 4 * 0.6;
    float Tips = length(Fly.xy);
    Axis = Tips > 0.001 ? normalize(float3(-Fly.y, Fly.x, 0)) : float3(1, 0, 0);
    // ITS TOP LIES TWO CENTIMETRES OVER THE FLOOR when it has landed. IT SLIDES UNDER WITH ONE EDGE FIRST: level, all of it would be gone at once.
    float e = saturate((t - Fly.z + 0.2) / 0.2);
    A = Tips * Up + 0.13 * smoothstep(0, 0.3, e);
    Off.z = High + 2 + Its.z - 20 * pow(e, 1.6);
    if (t <= 0 || t >= Fly.z) Off.z = -300;
}
else if (Its.y > 0)
{
    float r = saturate(t / 0.2) - 1, Up = 1 + 2.2 * r * r * r + 1.2 * r * r;
    Off.z = -(Its.y + 40) * (1 - Up) - (Its.y + 40) * Sinks;
    if (t <= 0) Off.z = -300;
    // PLATES THAT GRIND ON EACH OTHER: short jerks, and between them it stands still.
    float Beat = Now * 2.7 + Its.z * 17, Jerk = pow(0.5 + 0.5 * sin(Beat), 4) * sin(Now * 41 + Its.z * 60);
    Axis = normalize(float3(cos(Its.z * 40), sin(Its.z * 40), 0));
    A = (0.045 * Jerk + Fly.x * sin(Now * (1.7 + 1.6 * Its.z) + Its.z * 30)) * saturate(t * 3 - 0.6) * (1 - Sinks);
    Off.z += 2.2 * abs(Jerk) * (1 - Sinks);
}
else
{
    float Lands = max(Fly.z / 490, 0.05), f = clamp(t, 0, Lands), Hop = Lands * 0.28, h = clamp(t - Lands, 0, Hop);
    Off = float3(Fly.xy * (f - Lands + 0.35 * (h - Hop)), Fly.z * f - 490 * f * f + 490 * h * (Hop - h));
    A = (Lands - f) * 11 + (Hop - h) * 6;
    Axis = normalize(float3(-Fly.y, Fly.x, 1));
    Off.z -= 60 * Sinks + (t <= 0 ? 300 : 0);
}
float C = cos(A), S = sin(A);
Turned = Axis * A;
return Off + P * C + cross(Axis, P) * S + Axis * dot(Axis, P) * (1 - C) - P;
"""

#: `S` is the stones' picture: R its own shade, G where the floor's old top is still on it, B how open to the light, A its seams, which stay dark here.
#: THE TOP IS LIGHTER THAN THE FLOOR IN THE SUN AND THE BROKEN SIDES ABOUT AS LIGHT AS THE FLOOR'S STONE: `SIDES_AT_LEAST` times their own colour, which
#: is a quarter of the top's. At that colour alone (until 2026-12-30) a thrown stone of 8 to 20 cm was a dark cube from the game's camera. WHO ASKS FOR
#: MORE THAN THAT (`Sides`: the Greatsword's plates, at 5) GETS WHAT HE ASKED FOR, as before.
#: Tried in the dungeon's light in Blender on 2026-12-23: twice as light a top was near white on that floor.
SIDES_AT_LEAST = 2.2
STONE = """
float A = length(Turned);
float3 Axis = A > 0.0001 ? Turned / A : float3(0, 0, 1);
float C = cos(A), T = sin(A);
Skin = normalize(N * C + cross(Axis, N) * T + Axis * dot(Axis, N) * (1 - C));
float3 Broken = float3(0.030, 0.025, 0.019) * (0.25 + 1.7 * S.r), Top = float3(0.108, 0.100, 0.087) * (0.5 + 0.9 * S.r);
// EARTH STILL HANGS UNDER IT: the darkest where it faces down.
Broken *= 0.6 + 0.4 * saturate(Skin.z + 0.6);
return lerp(Broken * max(Sides, SIDES_AT_LEAST), Top * Tops, saturate(S.g * 1.1)) * (0.35 + 0.65 * S.b) * (1 - 0.35 * S.a);
""".replace("SIDES_AT_LEAST", str(SIDES_AT_LEAST))
MOVE_ASKS = {"Now": 1, "BornAt": 1, "ClosesAt": 1, "Its": 3, "Fly": 3, "P": 3}
MOVE_GIVES = {"Turned": 3}
STONE_ASKS = {"S": 4, "N": 3, "Turned": 3, "Tops": 1, "Sides": 1}
STONE_GIVES = {"Skin": 3}
