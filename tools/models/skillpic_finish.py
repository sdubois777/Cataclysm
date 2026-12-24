"""From what Blender saw to the finished picture of the skill bar: fire, glow, dark ground, dark edge. numpy and Pillow, no Blender.

    python tools/models/skillpic_finish.py <folder with the .npz files> <folder for the pictures> <name> [<name> ...]

The top stays dark because the key is written there, and the two lower corners because the skill's level and its uses are.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np
import skillpic_fire as fire
from PIL import Image
from skillpic_names import SAMPLE, SKILLS, file_name

SIZE = 256
#: The size all of it is worked out at: twice the picture. Larger takes three times as long and shows nothing more.
WORK = 512
#: For each picture: the fires behind and in front (what `burn` takes; lengths are shares of the picture's width), how strong the thin line is,
#: `mist` lies where the first layer says: its colour, how thick, how far it spreads and how far it rises. How much light spreads, the colour of the ground's own glow, where it lies (across, down, how wide) and how bright all of it is.
DEFAULT = {"back": ({"tall": 0.42, "tongue": 0.045},), "front": ({"tall": 0.22, "tongue": 0.035},), "line": 1.0, "spread": 0.55, "haze": (0.30, 0.045, 0.008), "at": (0.5, 0.6, 0.42), "light": 1.0,
           "sparks": 60, "ramp": fire.EMBER}
LOOKS = {
    "slipstream": {"back": ({"tall": 0.34, "tongue": 0.030, "way": (0.65, 0.8), "thin": 0.05, "base": 0.35}, {"tall": 0.16, "tongue": 0.016, "way": (0.6, 0.8)}), "sparks": 26},
    "emberpierce": {"front": ({"tall": 0.17, "tongue": 0.026, "way": (0.75, 0.25)}, {"tall": 0.10, "tongue": 0.02, "way": (0.2, 0.9)}), "line": 2.4, "sparks": 46},
    "everywhere_at_once": {"back": ({"tall": 0.12, "tongue": 0.026},), "line": 1.1, "sparks": 40},
    "ashwalk": {"back": ({"tall": 0.34, "tongue": 0.03, "way": (-1.0, 0.25), "thin": 0.25},), "front": ({"tall": 0.12, "tongue": 0.02, "way": (-1.0, 0.3)},), "sparks": 90},
    "echo": {"back": ({"tall": 0.40, "tongue": 0.05, "base": 0.35},), "spread": 0.45},
    "groundbreaker": {"front": ({"tall": 0.09, "tongue": 0.018},), "line": 1.6, "spread": 0.20, "sparks": 34},
    "molten_crush": {"back": ({"tall": 0.26, "tongue": 0.04},), "front": ({"tall": 0.07, "tongue": 0.022},), "line": 1.3, "sparks": 90},
    "break_the_world": {"back": (), "front": ({"tall": 0.05, "tongue": 0.016},), "sparks": 26, "spread": 0.40, "mist": ((0.20, 0.155, 0.12), 0.80, 0.075, 0.05)},
    "crater": {"front": ({"tall": 0.20, "tongue": 0.03, "thin": 0.3},), "sparks": 110},
    "upthrust": {"back": ({"tall": 0.22, "tongue": 0.035},), "front": ({"tall": 0.12, "tongue": 0.026},), "sparks": 60},
    "conflagration": {"back": ({"tall": 0.42, "tongue": 0.05, "base": 0.35},), "front": ({"tall": 0.26, "tongue": 0.045, "base": 0.3},), "light": 0.8, "at": (0.5, 0.62, 0.40)},
    # Axe, Fist, Greataxe
    "carom": {"back": ({"tall": 0.10, "tongue": 0.022},), "line": 1.5, "sparks": 40, "spread": 0.4},
    "harrower": {"torn": 0.6, "back": (), "front": ({"tall": 0.11, "tongue": 0.02},), "sparks": 14, "spread": 0.35, "haze": (0.10, 0.018, 0.006)},
    "butchers_heat": {"back": ({"tall": 0.42, "tongue": 0.05, "base": 0.3},), "ramp": fire.BLOOD, "smoke": {"tall": 0.55, "tongue": 0.10, "base": 0.4}, "sparks": 6, "haze": (0.10, 0.008, 0.004), "spread": 0.3},
    "butchers_bill": {"torn": 0.5, "back": ({"tall": 0.12, "tongue": 0.03},), "sparks": 70},
    "emberhaul": {"torn": 0.5, "back": ({"tall": 0.09, "tongue": 0.018},), "line": 1.3, "sparks": 30, "spread": 0.45, "haze": (0.12, 0.022, 0.006)},
    "searing_hook": {"torn": 0.5, "rough": 1.0, "line": 0.35, "back": ({"tall": 0.22, "tongue": 0.035}, {"tall": 0.12, "tongue": 0.02, "way": (-0.8, 0.5)}), "sparks": 60},
    "blood_pyre": {"torn": 0.7, "rough": 1.0, "back": ({"tall": 0.13, "tongue": 0.022},), "line": 1.0, "sparks": 16, "spread": 0.35, "haze": (0.10, 0.010, 0.005)},
    "martyrs_ember": {"back": (), "sparks": 10, "spread": 0.4, "haze": (0.05, 0.010, 0.004)},
    "living_pyre": {"torn": 0.7, "back": ({"tall": 0.55, "tongue": 0.055, "base": 0.35}, {"tall": 0.30, "tongue": 0.03}), "front": ({"tall": 0.22, "tongue": 0.03, "thin": 0.35},), "sparks": 90, "light": 0.9},
    "cinder_rush": {"torn": 0.3, "back": ({"tall": 0.20, "tongue": 0.03, "way": (-1.0, 0.25)},), "smoke": {"tall": 0.45, "tongue": 0.08, "way": (-1.0, 0.35), "base": 0.4}, "line": 1.2, "sparks": 40, "spread": 0.4, "haze": (0.10, 0.018, 0.006)},
    "molten_cleave": {"back": (), "front": ({"tall": 0.05, "tongue": 0.016},), "sparks": 34, "spread": 0.35},
    "emberhurl": {"back": ({"tall": 0.07, "tongue": 0.02, "way": (-0.7, -0.2)},), "line": 1.4, "sparks": 30, "spread": 0.35, "haze": (0.12, 0.022, 0.006)},
    "burning_wrath": {"back": ({"tall": 0.42, "tongue": 0.05, "base": 0.3},), "ramp": fire.BLOOD, "smoke": {"tall": 0.50, "tongue": 0.10, "base": 0.35}, "sparks": 16, "haze": (0.10, 0.008, 0.004), "spread": 0.35},
    "pyroclasm": {"back": ({"tall": 0.12, "tongue": 0.03, "way": (0.1, 1)},), "sparks": 90},
    "infernal_plunge": {"back": ({"tall": 0.32, "tongue": 0.045},), "front": ({"tall": 0.06, "tongue": 0.02},), "sparks": 50, "spread": 0.45},
    "basic_dagger": {"back": ({"tall": 0.03, "tongue": 0.012},), "sparks": 9, "spread": 0.25, "haze": (0.07, 0.020, 0.010)},
    "basic_warhammer": {"back": (), "mist": ((0.27, 0.225, 0.18), 1.3, 0.035, 0.035), "sparks": 5, "spread": 0.2, "haze": (0.05, 0.022, 0.014)},
    "basic_axe": {"torn": 0.5, "back": ({"tall": 0.06, "tongue": 0.02, "way": (0.3, 1)},), "sparks": 26, "spread": 0.3, "haze": (0.08, 0.020, 0.008)},
    "basic_fist": {"back": (), "front": ({"tall": 0.04, "tongue": 0.014},), "sparks": 8, "spread": 0.35, "haze": (0.07, 0.020, 0.010)},
    "basic_greataxe": {"torn": 0.6, "back": ({"tall": 0.07, "tongue": 0.02, "way": (-0.6, 0.6)},), "ramp": fire.BLOOD, "sparks": 24, "spread": 0.3, "haze": (0.07, 0.014, 0.008)},
    # Greatsword, Spear, Staff, Sword
    "unbroken": {"back": ({"tall": 0.05, "tongue": 0.018},), "torn": 0.5, "sparks": 14, "spread": 0.35, "haze": (0.08, 0.018, 0.008)},
    "backswing": {"torn": 0.55, "back": ({"tall": 0.12, "tongue": 0.025, "way": (-0.6, 0.8)},), "sparks": 30, "spread": 0.6},
    "the_whole_weight": {"back": ({"tall": 0.34, "tongue": 0.045}, {"tall": 0.16, "tongue": 0.025}), "front": ({"tall": 0.12, "tongue": 0.022, "thin": 0.4},), "sparks": 70},
    "inexorable": {"back": ({"tall": 0.36, "tongue": 0.05, "base": 0.3},), "sparks": 70, "light": 0.95},
    "buried_fire": {"back": (), "sparks": 14, "spread": 0.4, "haze": (0.12, 0.022, 0.008)},
    "impale": {"back": (), "front": ({"tall": 0.12, "tongue": 0.022},), "sparks": 20, "spread": 0.4, "haze": (0.12, 0.022, 0.008)},
    "nail_down": {"back": (), "sparks": 22, "spread": 0.4, "haze": (0.10, 0.018, 0.006)},
    "skewer": {"back": ({"tall": 0.12, "tongue": 0.025},), "front": ({"tall": 0.05, "tongue": 0.016},), "line": 1.5, "sparks": 40},
    "held_fast": {"back": ({"tall": 0.12, "tongue": 0.022},), "line": 1.4, "sparks": 24, "spread": 0.45, "haze": (0.12, 0.022, 0.008)},
    "thicket": {"back": ({"tall": 0.10, "tongue": 0.022},), "sparks": 40, "spread": 0.4, "haze": (0.16, 0.026, 0.007)},
    "quarry": {"torn": 0.8, "rough": 0.9, "back": (), "front": ({"tall": 0.07, "tongue": 0.02},), "ramp": fire.BLOOD, "lit": (3.4, 0.55, 0.10), "smoke": {"tall": 0.3, "tongue": 0.08}, "sparks": 10, "spread": 0.5, "haze": (0.09, 0.008, 0.005)},
    "compel": {"back": ({"tall": 0.05, "tongue": 0.016},), "ramp": fire.BLOOD, "lit": (3.8, 0.85, 0.18), "line": 1.3, "sparks": 18, "spread": 0.45, "haze": (0.10, 0.010, 0.006)},
    "subjugate": {"back": ({"tall": 0.09, "tongue": 0.02},), "ramp": fire.BLOOD, "smoke": {"tall": 0.4, "tongue": 0.1}, "sparks": 14, "spread": 0.4, "haze": (0.10, 0.009, 0.005)},
    "vesselstep": {"back": ({"tall": 0.62, "tongue": 0.045, "base": 0.35}, {"tall": 0.30, "tongue": 0.03}), "front": ({"tall": 0.16, "tongue": 0.025, "thin": 0.3},), "ramp": fire.BLOOD, "torn": 0.8, "lit": (3.2, 0.5, 0.09), "sparks": 26, "spread": 0.5, "haze": (0.08, 0.007, 0.004)},
    "summon_imp": {"back": ({"tall": 0.34, "tongue": 0.05},), "ramp": fire.BLOOD, "smoke": {"tall": 0.5, "tongue": 0.1, "base": 0.3}, "sparks": 24, "spread": 0.45, "haze": (0.10, 0.010, 0.005)},
    "ashen_edge": {"back": (), "sparks": 0, "spread": 0.4, "haze": (0.05, 0.030, 0.022)},
    "quench": {"back": ({"tall": 0.12, "tongue": 0.022, "way": (0.2, 1)},), "torn": 0.5, "mist": ((0.42, 0.44, 0.46), 0.34, 0.07, 0.16), "sparks": 20, "spread": 0.4, "haze": (0.08, 0.030, 0.020)},
    "extinction": {"torn": 0.45, "back": ({"tall": 0.09, "tongue": 0.022},), "ramp": ((0.0, (0, 0, 0)), (0.3, (0.16, 0.12, 0.10)), (0.6, (0.85, 0.74, 0.64)), (1.0, (3.0, 2.8, 2.6))), "sparks": 0, "spread": 0.6, "haze": (0.016, 0.014, 0.014)},
    "flashpoint": {"torn": 0.55, "back": ({"tall": 0.10, "tongue": 0.022, "way": (-1, 0.15)},), "line": 1.2, "sparks": 30},
    "touch_off": {"torn": 0.4, "back": ({"tall": 0.10, "tongue": 0.022},), "front": ({"tall": 0.06, "tongue": 0.018},), "line": 1.4, "sparks": 20, "spread": 0.4, "haze": (0.08, 0.018, 0.008)},
    "basic_greatsword": {"back": ({"tall": 0.03, "tongue": 0.012},), "sparks": 3, "spread": 0.25, "haze": (0.07, 0.020, 0.010)},
    "basic_spear": {"back": ({"tall": 0.03, "tongue": 0.012},), "sparks": 5, "spread": 0.3, "haze": (0.07, 0.020, 0.010)},
    "basic_staff": {"back": ({"tall": 0.13, "tongue": 0.03, "way": (-0.9, 0.35)},), "front": ({"tall": 0.05, "tongue": 0.018},), "ramp": fire.BLOOD, "torn": 0.9, "smoke": {"tall": 0.50, "tongue": 0.10, "way": (-1.0, 0.3), "base": 0.5}, "sparks": 5, "spread": 0.35, "haze": (0.10, 0.012, 0.007)},
    "basic_sword": {"back": ({"tall": 0.04, "tongue": 0.014},), "sparks": 14, "spread": 0.3, "haze": (0.07, 0.020, 0.010)},
    # Wand, Whip
    "hex_of_cinders": {"back": ({"tall": 0.07, "tongue": 0.018},), "ramp": fire.BLOOD, "lit": (3.8, 0.75, 0.14), "sparks": 16, "spread": 0.5, "haze": (0.10, 0.009, 0.005)},
    "malefice": {"back": ({"tall": 0.06, "tongue": 0.018},), "ramp": fire.BLOOD, "lit": (3.8, 0.75, 0.14), "line": 1.2, "sparks": 12, "spread": 0.45, "haze": (0.16, 0.013, 0.007)},
    "anathema": {"back": ({"tall": 0.09, "tongue": 0.02},), "front": ({"tall": 0.05, "tongue": 0.016},), "ramp": fire.BLOOD, "lit": (3.8, 0.75, 0.14), "sparks": 12, "spread": 0.5, "haze": (0.09, 0.008, 0.005)},
    "foul_wake": {"torn": 0.6, "back": ({"tall": 0.13, "tongue": 0.03},), "front": ({"tall": 0.12, "tongue": 0.028},), "ramp": fire.BLOOD, "smoke": {"tall": 0.55, "tongue": 0.10, "base": 0.5}, "sparks": 8, "spread": 0.35, "haze": (0.08, 0.010, 0.006)},
    "whisper_of_madness": {"torn": 0.4, "back": ({"tall": 0.10, "tongue": 0.03},), "front": ({"tall": 0.07, "tongue": 0.025},), "ramp": fire.BLOOD, "lit": (2.6, 0.30, 0.10), "smoke": {"tall": 0.30, "tongue": 0.08}, "sparks": 0, "spread": 0.45, "haze": (0.10, 0.008, 0.006)},
    "basic_wand": {"back": ({"tall": 0.05, "tongue": 0.016},), "ramp": fire.BLOOD, "lit": (3.6, 0.7, 0.13), "smoke": {"tall": 0.16, "tongue": 0.04, "way": (-0.8, 0.2)}, "sparks": 4, "spread": 0.35, "haze": (0.06, 0.008, 0.005)},
    "coil_of_embers": {"torn": 0.5, "back": ({"tall": 0.07, "tongue": 0.02},), "line": 1.2, "sparks": 34, "spread": 0.45, "haze": (0.12, 0.022, 0.007)},
    "searing_lash": {"torn": 0.5, "back": ({"tall": 0.07, "tongue": 0.02},), "line": 1.3, "sparks": 30, "spread": 0.45, "haze": (0.10, 0.020, 0.007)},
    "the_gathering": {"torn": 0.5, "back": ({"tall": 0.05, "tongue": 0.018},), "smoke": {"tall": 0.2, "tongue": 0.06}, "line": 1.1, "sparks": 30, "spread": 0.4, "haze": (0.10, 0.018, 0.007)},
    "reel": {"torn": 0.5, "back": ({"tall": 0.06, "tongue": 0.02},), "line": 1.3, "sparks": 24, "spread": 0.4, "haze": (0.10, 0.018, 0.007)},
    "tether": {"back": ({"tall": 0.07, "tongue": 0.02},), "line": 1.1, "sparks": 20, "spread": 0.5, "haze": (0.10, 0.018, 0.007)},
    "basic_whip": {"torn": 0.5, "back": ({"tall": 0.03, "tongue": 0.012},), "sparks": 7, "spread": 0.3, "haze": (0.07, 0.020, 0.010)},
    "pall_of_ending": {"back": (), "front": (), "light": 1.1, "haze": (0.030, 0.060, 0.082), "ramp": fire.COLD, "sparks": 0, "spread": 0.3},
}
#: Death: no fire, no sparks, a little pale ice blue; the breath of the cold rises short and slow. Below, what a picture has otherwise.
DEATH = {"back": ({"tall": 0.07, "tongue": 0.030},), "front": ({"tall": 0.05, "tongue": 0.024},), "ramp": fire.COLD, "lit": (0.62, 1.05, 1.35), "sparks": 0, "spread": 0.25, "haze": (0.030, 0.042, 0.052)}
LOOKS |= {k: DEATH for k in ("cold_blood", "mercy_stroke", "danse_macabre", "pale_stride", "death_warrant", "gravebell", "barrow_guard", "barrow_leap", "wailing_host", "gravepoint", "reaping_hour", "wraith_knife", "hemlock", "gravetouch",
                             "quietus", "severing_rush", "nightshade", "death_rattle", "grim_swath", "exhume", "open_grave", "shallow_graves", "grim_reach", "reaping_arc", "pale_rider", "pale_vault", "soul_lance", "grasping_dead",
                             "marrow_lance", "bone_choir", "grave_mouth", "soul_snare", "hungering_soul", "requiem", "grave_return", "restless_spirits", "death_grip", "soul_lash", "last_toll", "soul_herd", "gallows_chain", "coffin_nail",
                             "none_spared", "parting_shot", "effigy")}
#: Black things need a ground they stand out from.
LOOKS |= {k: {**DEATH, "haze": (0.075, 0.100, 0.120)} for k in ("wraithwalk",)}
LOOKS["carrion_crows"] = {**DEATH, "back": (), "haze": (0.130, 0.170, 0.200)}
LOOKS |= {k: {**DEATH, "back": (), "haze": (0.075, 0.100, 0.120), "mist": ((0.150, 0.185, 0.215), 1.1, 0.030, 0.015)} for k in ("grave_muster", "grave_shroud", "veilstep")}
#: The Void: a little deep violet that hangs in the air behind the form, no sparks.
VOID = {"back": ({"tall": 0.06, "tongue": 0.035},), "front": ({"tall": 0.03, "tongue": 0.02},), "ramp": fire.VOID, "lit": (0.42, 0.17, 2.1), "sparks": 0, "spread": 0.30, "haze": (0.052, 0.044, 0.110)}
LOOKS |= {k: VOID for k in ("swallowed_light", "erasure", "collapse", "fall_inward", "dark_star", "hollow_edge", "absent_cut", "under_its_skin", "slip_out", "trade_places", "long_dark", "lance_of_nothing", "axis", "vanishing_point",
                            "anchor", "appetite", "beckon", "swallow", "pounce", "rip_away", "unmaking", "null_bolt", "silence", "step_between", "dread_whisper", "gravity_well", "crush", "no_way_out", "fold_space", "shard_rain",
                            "grasping_dark", "crack_together", "many_arms", "dragged_under", "snatch", "weight", "fault", "fallen_moon", "gravity_drop", "dent", "feeding_dark")}

#: War: nothing glows. What burns elsewhere is brown dust here, that hangs and rolls; the thin line is bare steel or a white spark.
WAR = {"back": ({"tall": 0.10, "tongue": 0.055, "base": 0.6},), "front": ({"tall": 0.07, "tongue": 0.045, "base": 0.6},), "ramp": fire.DUST, "torn": 0.55, "lit": (1.75, 1.60, 1.40), "sparks": 0, "spread": 0.25, "haze": (0.085, 0.066, 0.050)}
LOOKS |= {file_name(k): WAR for skills in SKILLS["War"].values() for k in skills}
LOOKS |= {k: WAR for k in ("basic_crossbow", "basic_2h_crossbow")}


def resized(a):
    if a.shape[0] == WORK:
        return a
    return np.stack([np.asarray(Image.fromarray(a[..., k]).resize((WORK, WORK), Image.BOX if a.shape[0] > WORK else Image.BILINEAR)) for k in range(a.shape[2])], -1)


def gaps(shape, torn, seed):
    """1 where a broad burning place burns, less where it is torn open."""
    return np.clip(1 - torn * (0.55 - 1.25 * fire.layered(shape, shape[0] / 16, seed + 700, 4)), 0, 1)


def fires(source, wants, wide, seed, ramp, torn=0.0):
    """`torn`: how much of a broad burning place is gaps, 0 to 1; without it a broad one looks like a ribbon."""
    total = np.zeros((*source.shape, 3), np.float32)
    if source.max() < 0.02:
        return total
    if torn:
        source = source * gaps(source.shape, torn, seed)
    source = fire.blurred(source, max(1, wide // 200))
    for k, want in enumerate(wants):
        # TWO SHEETS for each fire, the second finer and shorter, so that one sees tongues inside the flames.
        for q, (long, fine, strong) in enumerate(((1.0, 1.0, 0.62), (0.66, 0.5, 0.50))):
            given = {**want, "tall": want["tall"] * wide * long, "tongue": want["tongue"] * wide * fine, "lump": want.get("lump", 0.10) * wide}
            heat = fire.burn(source * 0.95, seed=seed + 10 * k + q, steps=int(min(90, given["tall"] / 2.2 + 8)), **given)
            total += fire.glowing(heat ** 1.25, ramp) * strong
    return total


def sparks(shape, many, light, seed):
    """Small glowing bits that fly off where it is bright."""
    rng = np.random.default_rng(seed)
    out = np.zeros((*shape, 3), np.float32)
    if not many:
        return out
    near = fire.blurred(light.sum(-1), shape[0] // 14).ravel().astype(float) + 1e-6
    for spot in rng.choice(near.size, int(many * 0.7), p=near / near.sum()):
        y, x = divmod(int(spot), shape[1])
        y -= int(rng.uniform(0, 0.12) * shape[0])
        small = rng.random() ** 2
        long, r = (0.002 + 0.017 * small) * shape[0], (0.0016 + 0.0028 * small) * shape[0]
        # NO TWO CROSS, or they would look like letters: all lean nearly the same way.
        a = 0.35 + rng.uniform(-0.15, 0.15)
        for t in np.linspace(-1, 1, 12):
            cy, cx = y - t * long * np.cos(a), x + t * long * np.sin(a)
            i0, j0 = int(cy - 3 * r), int(cx - 3 * r)
            i, j = np.mgrid[i0:i0 + int(6 * r) + 2, j0:j0 + int(6 * r) + 2]
            ok = (i >= 0) & (j >= 0) & (i < shape[0]) & (j < shape[1])
            shine = np.exp(-(((i - cy) ** 2 + (j - cx) ** 2) / (r * r)))[ok]
            np.maximum.at(out, (i[ok], j[ok]), shine[:, None] * np.array((3.2, 1.0, 0.16), np.float32))
    return out


def flying(shape, many, light, seed):
    """The sparks of all pictures after the first twelve: most are small and some long; the head is bright, the tail thin and red, and each
    leans a little as the air there moves. Before, all were the same short dash."""
    rng = np.random.default_rng(seed)
    n = shape[0]
    out = np.zeros((*shape, 3), np.float32)
    if not many:
        return out
    near = fire.blurred(light.sum(-1), n // 14).ravel().astype(float) + 1e-6
    air = fire.layered(shape, n / 3, seed + 33, 2)
    for spot in rng.choice(near.size, int(many * 1.15), p=near / near.sum()):
        y, x = divmod(int(spot), shape[1])
        lean = 0.30 + 0.75 * float(air[y, x]) + rng.uniform(-0.12, 0.12)
        y -= int(rng.uniform(0, 0.14) * n)
        big = rng.random() ** 4
        long, r, bent = (0.003 + 0.040 * big) * n, (0.0011 + 0.0020 * big + 0.0006 * rng.random()) * n, rng.uniform(-0.5, 0.5)
        hot = rng.uniform(0.35, 1.0)
        for t in np.linspace(0, 1, 26):
            a = lean + bent * t
            cy, cx, w = y + t * long * np.cos(a), x - t * long * np.sin(a), r * (1 - 0.75 * t)
            i0, j0, m = int(cy - 3 * w), int(cx - 3 * w), int(6 * w) + 2
            i, j = np.mgrid[i0:i0 + m, j0:j0 + m]
            ok = (i >= 0) & (j >= 0) & (i < n) & (j < shape[1])
            shine = np.exp(-(((i - cy) ** 2 + (j - cx) ** 2) / (w * w)))[ok] * hot * (1 - 0.8 * t)
            np.maximum.at(out, (i[ok], j[ok]), shine[:, None] * np.array((3.6, 1.15 * (1 - 0.6 * t), 0.20 * (1 - t)), np.float32))
    return out


def toned(light):
    """Straight light to what a screen shows. Each colour fills up by itself, so what glows goes from red over orange and yellow to white, as hot
    things do; half of the light keeps its colour to the end."""
    alone = 1 - np.exp(-1.15 * light)
    top = light.max(-1, keepdims=True)
    kept = (1 - np.exp(-1.15 * top)) * light / np.maximum(top, 1e-6)
    out = 0.52 * alone + 0.48 * kept
    return np.clip(np.where(out <= 0.0031308, out * 12.92, 1.055 * np.maximum(out, 1e-6) ** (1 / 2.4) - 0.055), 0, 1)


def finish(name, folder):
    look = {**DEFAULT, **LOOKS.get(name, {})}
    seed = sum(map(ord, name))
    with np.load(folder / f"{name}.npz") as given:
        form, fuel = resized(given["form"].astype(np.float32)), resized(given["fuel"].astype(np.float32))
    n = form.shape[0]
    y, x = np.mgrid[0:n, 0:n].astype(np.float32) / n
    ax, ay, wide = look["at"]
    # THE GROUND: nearly black, with a slow glow behind the form and the smoke that one sees in it.
    smoke = 0.55 + 0.45 * fire.layered((n, n), n / 4, seed + 7, 4)
    haze = np.exp(-(((x - ax) ** 2 + (y - ay) ** 2) / wide**2) * 1.6) * smoke
    light = np.array((0.0060, 0.0052, 0.0055), np.float32) + haze[..., None] * np.array(look["haze"], np.float32) * 0.55
    light = light + fires(fuel[..., 0], look["back"], n, seed, look["ramp"], look.get("torn", 0))
    if "smoke" in look:
        # BLACK SMOKE behind the form: it rises where the first layer burns and is only a little lighter than the ground.
        want = {**look["smoke"], "tall": look["smoke"]["tall"] * n, "tongue": look["smoke"]["tongue"] * n, "lump": 0.12 * n}
        thick = fire.blurred(fire.burn(fire.blurred(fuel[..., 0], max(1, n // 60)), seed=seed + 90, streaks=0.1, steps=70, **want), n // 170) * np.clip(0.45 + 0.75 * fire.layered((n, n), n / 9, seed + 91, 4), 0, 1)
        thick = np.clip(thick * 1.5, 0, 0.92)[..., None]
        fold = np.clip(0.5 + 0.9 * fire.layered((n, n), n / 14, seed + 92, 4), 0, 1)[..., None]
        light = light * (1 - thick) + (np.array((0.011, 0.009, 0.009), np.float32) * (1 - fold) + np.array((0.085, 0.066, 0.058), np.float32) * fold) * thick
    cover = np.clip(form[..., 3:], 0, 1)
    light = light * (1 - cover) + form[..., :3] * look["light"]
    if "mist" in look:
        colour, thick, spread, rise = look["mist"]
        cloud = fire.blurred(np.roll(fuel[..., 0], -int(rise * n), 0), spread * n) * np.clip(0.15 + 1.5 * fire.layered((n, n), n / 4, seed + 3, 4), 0, 1.4)
        cloud = np.clip(cloud * thick, 0, 0.9)[..., None]
        light = light * (1 - cloud) + np.array(colour, np.float32) * cloud
    burning = fires(fuel[..., 1], look["front"], n, seed + 50, look["ramp"], look.get("torn", 0))
    line = fire.blurred(fuel[..., 2], max(1, n // 260))
    if look.get("rough"):
        # A BROAD LINE is torn like the fire, and only its hottest places stay: otherwise it lies there as a flat band.
        line = (line * gaps(line.shape, look["rough"], seed)) ** 1.6
    line = line[..., None] * np.array(look.get("lit", (3.6, 1.7, 0.5)), np.float32) * look["line"]
    light = light + burning + line
    # WHERE THE KEY IS WRITTEN no spark may lie; the first twelve were approved with theirs and keep them.
    here = np.clip((0.31 - y) / 0.05, 0, 1) * np.clip((0.44 - np.abs(x - 0.5)) / 0.08, 0, 1)
    light = light + (sparks((n, n), look["sparks"], np.maximum(light - 0.5, 0), seed) if name in SAMPLE else flying((n, n), look["sparks"], np.maximum(light - 0.5, 0), seed) * (1 - here[..., None]))
    bright = np.minimum(np.maximum(light - 0.55, 0), 6)
    for r, share in ((0.012, 0.30), (0.035, 0.22), (0.10, 0.16)):
        light = light + fire.blurred(bright, r * n) * share * look["spread"]
    # THE EDGE: dark all round, darker where the bar writes.
    edge = np.minimum(np.minimum(x, 1 - x), np.minimum(y, 1 - y))
    shade = np.clip(edge / 0.10, 0, 1) ** 0.6 * 0.75 + 0.25
    shade = shade * (1 - 0.72 * np.clip(1 - y / 0.24, 0, 1) ** 1.2 * np.exp(-(((x - 0.5) / 0.42) ** 4)))
    for corner in (0, 1):
        shade = shade * (1 - 0.6 * np.exp(-(((x - corner) ** 2 + (y - 1) ** 2) / 0.20**2)))
    light = light * shade[..., None]
    # WHERE THE KEY IS WRITTEN nothing may be so bright that white letters are lost on it. The light itself is taken back, so that yellow
    # becomes orange and not a dirty green.
    for _ in range(4):
        shine = toned(light) ** 2.2 @ np.array((0.2126, 0.7152, 0.0722), np.float32)
        # SMOOTHED, or the brightest core of a flame would end up darker than its edge.
        less = fire.blurred(np.minimum(1, 0.17 / np.maximum(shine, 1e-4)), n // 40)
        light = light * (1 - here * (1 - less))[..., None]
    picture = toned(light)
    small = np.asarray(Image.fromarray((picture * 255 + 0.5).astype(np.uint8)).resize((SIZE, SIZE), Image.LANCZOS), np.float32)
    small = np.clip(small + 0.45 * (small - fire.blurred(small, 1)), 0, 255)
    small[[0, -1]] = small[:, [0, -1]] = (8, 7, 7)
    return Image.fromarray(small.astype(np.uint8))


def main():
    folder, out, *names = sys.argv[1:]
    out = pathlib.Path(out)
    out.mkdir(parents=True, exist_ok=True)
    for name in names:
        finish(name, pathlib.Path(folder)).save(out / f"{name}.png", optimize=True)


if __name__ == "__main__":
    main()
