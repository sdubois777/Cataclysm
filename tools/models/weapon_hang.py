"""How the game's material hangs the whip's coils, in the material's own language. Read by `weapon_import.py`, and by a test.

`weapon_shapes.py` needs numpy, which the editor's Python has not, so the two numbers and the steps both sides share stand here.

UNREAL IS LEFT-HANDED AND THE MODEL WAS MADE RIGHT-HANDED: its import turned every model's Y round. So `Across` is made the other way
round here than at `hanging` in `weapon_shapes.py`, or the coils would be drawn inside out.
"""

#: Where on the handle the coils hang, in centimetres from the hand's middle.
HANG = 13.6

#: The number that hides the coils while the skill's effect draws the lash: 1 draws them, 0 takes them into the handle's end.
COILS = "Coils"

CODE = """
// Corner.r says how far a corner may sway, Corner.g when it begins. One.xy and Two.x: where it hangs, along the handle, across it, up. Two.y: how much.
float Size = length(Along);
float3 Up = float3(0, 0, 1);
float3 Flat = Along + 0.6 * Side;
Flat.z = 0;
Flat /= max(length(Flat), 0.001);
float3 Across = cross(Flat, Up);
float2 Swing = Sway * Corner.r * float2(sin(6.2832 * (Clock * 0.45 + Corner.g)), 0.6 * sin(6.2832 * (Clock * 0.31 + Corner.g * 1.7)));
float3 Hung = ToHang + saturate(Coils) * Size * (Flat * (One.x + Swing.x) + Across * (One.y + Swing.y) + Up * Two.x);
return Two.y * Hung;
"""
