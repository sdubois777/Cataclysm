"""The shader words of the banner's cloth where War Shout's echo throws it on the floor. Plain text, so that a test can compile and reckon them.

IT IS SOLID CLOTH AND HAS TO LOOK LIKE IT: flat, pale and with a shine it was taken for glass in the films of 2026-12-30, though nothing is seen through it.
So it lies in folds, its long left edge stands higher than the other and throws a shadow, it is dull, and darker than the floor's stones.
At its end IT SINKS BETWEEN THE STONES, the torn ends first, as `Gone` goes from 0 to 1. Nothing of it fades.
"""

#: How much larger the game shows the hanging cloth's model: across, and along (`ACataclysmGreatswordPiece::Place`).
WIDER, LONGER = 1.35, 1.25
LONG_CM, HALF_WIDE_CM = 165.0, 66.0

#: Its height above the floor in cm, `a` cm along the cloth from the edge that was at the pole and `c` cm across it from its middle. ONE NUMBER A LINE.
HEIGHT = """
w = 0.5 + 0.5 * sin(c * 0.085 + 1.1 * sin(a * 0.031 + 0.7) + 0.4);
v = 0.5 + 0.5 * sin(a * 0.105 + 1.3 * sin(c * 0.045 + 2.0) + 1.9);
e = smoothstep(14.0, 64.0, c + 9.0 * sin(a * 0.05));
h = 7.0 * w * w + 3.5 * v * v + 1.2 + 1.2 * sin(c * 0.23 + a * 0.05) + 19.0 * e * (0.6 + 0.4 * sin(a * 0.045 + 0.6));
d = 0.5 * (1.0 - saturate(a / 165.0)) + 0.25 * (1.0 - w) + 0.25 * e;
s = smoothstep(0.0, 1.0, (Gone * 1.6 - d) / 0.6);
h = h * (1.0 - s) - 13.0 * s;
"""

#: At the corner, a little further along, and a little further across.
_THREE = """
float3 High = 0;
float w = 0, v = 0, e = 0, h = 0, d = 0, s = 0, a = 0, c = 0;
[unroll] for (int i = 2; i >= 0; --i)
{
    a = -P.z * %s + (i == 1 ? 2.0 : 0.0);
    c = P.y * %s + (i == 2 ? 2.0 : 0.0);
%s    High[i] = h;
}
float3 U = normalize(Up), A = normalize(Along), C = normalize(Across);
""" % (LONGER, WIDER, "".join(f"    {line}\n" for line in HEIGHT.strip().splitlines()))

#: THE EDGE THAT WAS AT THE POLE IS NOT STRAIGHT any more, and the edge that stands up is drawn inward.
MOVE = _THREE + """
float Pole = 1 - smoothstep(0.0, 60.0, a);
return U * h + A * Pole * (9.0 * sin(c * 0.075 + 1.0) + 4.0 * sin(c * 0.19)) - C * 13.0 * e * e;
"""

#: BLUE-GREY AND DULL. The picture gives it only its dirt: its pale stripes were what shone.
SKIN = _THREE + """
Skin = normalize(U - A * (High.y - High.x) * 0.5 - C * (High.z - High.x) * 0.5);
float2 Ux = DDX(UV), Uy = DDY(UV);
float Dirt = saturate(dot(Colour.SampleGrad(ColourSampler, UV, Ux, Uy).rgb, float3(1.6, 2.0, 1.6)));
float3 Dye = lerp(float3(0.030, 0.036, 0.044), float3(0.074, 0.088, 0.104), Dirt);
// DARKER IN THE FOLDS AND TOWARD THE TORN ENDS.
return Dye * lerp(0.5, 1.0, saturate(h / 7.0)) * lerp(1.0, 0.72, smoothstep(70.0, 160.0, a));
"""
MOVE_ASKS = {"P": 3, "Up": 3, "Along": 3, "Across": 3, "Gone": 1}
SKIN_ASKS = MOVE_ASKS | {"UV": 2}
SKIN_GIVES = {"Skin": 3}
