"""The Imp's skin in the material's own language: the same steps as `material` in `imp_models.py`. Read by `imp_import.py`, and by a test.

`Corner` is the colour of a corner as `colours` in `imp_shapes.py` writes it: how open it lies, how hot it is, how thick the ash is; and in alpha how
well the crust has held, 0 for an eye, whose glow stands in the picture.
"""

#: THE ONE NUMBER FOR THE GLOW: 1 alive, 0 dead, and all between while it dies.
BURN = "Burn"
#: THE GLOW GOES OUT BY THE CLOCK, so that nothing in the game runs for a dead one: the second of the world in which it dies, and in how many seconds it goes dark.
#: What the text below reads as `Burn` is this; `Burn` itself stays as a number for pictures and for other uses.
FALLS_AT, BURNS_OUT_IN, NEVER = "FallsAt", "BurnsOutIn", 1000000.0
CLOCK = "return saturate(Burn) * (1 - saturate((Now - FallsAt) / max(BurnsOutIn, 0.01)));"
#: 1 for the player's own imps: white with ash, and no glow but in the eyes.
SERVED = "Served"
#: How bright a coal's edge is, and the skin's tone.
STRENGTH, TONE = "GlowStrength", "Tone"
TONES = {"black": (0.85, 0.85, 0.88), "brown": (1.35, 1.10, 0.95), "grey": (1.55, 1.50, 1.45)}
#: How far below the crust the bare flesh lies in the picture. Unreal counts from above, so there it is further down by this.
BARE = 0.375

#: What the text answers besides the colour, and how many numbers each has.
ANSWERS = {"Normal": 3, "Rough": 1, "Shade": 1, "Light": 3}

CODE = """
// THE CRUST BREAKS OFF PLATE BY PLATE: where it is thin, its cracks show the flesh first.
float Held = saturate((Corner.a - 0.35 * CrustRest.b - 0.40) / 0.12);
float3 Rest = lerp(BareRest, CrustRest, Held);
float Open = Corner.r;
float Lies = max(Corner.b, Served * saturate((Open - 0.25) / 0.45)) * lerp(0.15, 1.0, saturate((Rest.g - 0.35) / 0.60));
float3 Skin = lerp(BareColour, CrustColour, Held) * Tone;
Skin = lerp(Skin, lerp(float3(0.150, 0.139, 0.130), float3(0.270, 0.255, 0.240), Served), 0.9 * Lies * lerp(0.35 + 0.6 * Served, 1.0, Held));
Skin = lerp(float3(0.003, 0.002, 0.002), Skin, saturate((Open - 0.05) / 0.55));
// ONLY THE EDGES OF THE COALS burn; as the creature dies they go dark one by one, the weakest first.
float Eye = saturate(1 - Corner.a / 0.15);
float Glow = saturate(2.3 * Corner.g * CrustRest.b) * max(Eye, 1 - Served);
Glow = saturate(Glow - (1 - Burn)) * saturate(Burn);
// THE LIGHT FALLS on what lies round it: the sockets' edges, and the plates over the coals.
float3 Falls = Skin * float3(1.0, 0.22, 0.035) * (3.0 * saturate(Corner.g - 0.5 * (1 - Burn)) * (1 - Eye) * (1 - Served) * saturate(Burn));
Normal = normalize(lerp(BareNormal, CrustNormal, Held));
Rough = Rest.r;
Shade = Rest.g;
Light = lerp(float3(0.55, 0.018, 0.002), float3(1.0, 0.26, 0.040), Glow) * (pow(Glow, 1.3) * (1 + 0.6 * Eye) * GlowStrength) + Falls * GlowStrength;
return lerp(Skin, float3(0.010, 0.003, 0.001), Glow);
"""
