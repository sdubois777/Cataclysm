"""The Corrupted Sentinel's two materials in the material's own language. Read by `sentinel_import.py`, and by a test.

THE FLESH is the imps' skin (`imp_skin.py`) with two rules more. THE WARNING: each corner knows two numbers besides its colour, in the second set of picture
places: how hot it gets, and at which moment of the warning. `Warning` runs from 0 to 1 while the mortar loads, so the light goes from the belly up the tail into
the barrel; afterwards `WarningLeft` goes from 1 to 0 and all of it dies down together. CALM: on the large planes, where a corner's red is above 0.65, the skin
loses most of its fine grain.

THE IRON is black forged metal; blue at a corner says that it is the bare bone of the skull, which shares the iron's picture.
"""

import imp_skin

#: 0 at rest; 0 to 1 over the 1.2571 s in which the mortar loads. And how much of that glow is left: 1, and to 0 within 0.8 s after the shot.
WARNING, LEFT = "Warning", "WarningLeft"
#: How much of its fine grain the skin loses on a large plane (`CALM` in `sentinel_models.py`).
CALM = 0.75

HOT = """
// THE WARNING. Unreal counts the second number from above, so it is turned round here.
float Share = saturate((Warning * 1.12 - (1 - Later.y)) / 0.12) * WarningLeft;
float4 Corner = Cold;
Corner.g = lerp(Cold.g, Later.x, Share);
Corner.b = Cold.b * saturate(1 - 3 * Corner.g) / max(saturate(1 - 3 * Cold.g), 0.001);
Corner.a = lerp(Cold.a, max(Cold.a, 0.2 + 0.8 * saturate(5 * Corner.g)), step(0.15, Cold.a));
"""
FLAT = "Normal = normalize(lerp(BareNormal, CrustNormal, Held));"
SKIN = HOT + imp_skin.CODE.replace(FLAT, FLAT + f"\nNormal = normalize(lerp(Normal, float3(0, 0, 1), {CALM} * saturate((Open - 0.65) / 0.35)));")

IRON = """
float Share = saturate((Warning * 1.12 - (1 - Later.y)) / 0.12) * WarningLeft;
float Hot = lerp(Cold.g, Later.x, Share);
float Dark = saturate((Cold.r - 0.05) / 0.55) * saturate((IronRest.g - 0.1) / 0.8);
// Deep in the bore lies slag; it goes dark as the creature dies.
float Glow = saturate(saturate(Hot * IronRest.b) - (1 - Burn)) * saturate(Burn);
Normal = IronNormal;
Rough = IronRest.r;
Metal = 0.75 * (1 - Cold.b);
Light = lerp(float3(0.55, 0.018, 0.002), float3(1.0, 0.26, 0.040), Glow) * Glow * GlowStrength;
return lerp(float3(0.002, 0.002, 0.002), IronColour, Dark);
"""
IRON_ANSWERS = {"Normal": 3, "Rough": 1, "Metal": 1, "Light": 3}
