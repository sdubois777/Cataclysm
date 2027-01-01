"""The item bases: the page of 126 the owner approved, the four they approved that evening, the 55 bases of before, and how a base is found by its type.

THE OWNER, 2026-12-25: "We also need 4-6 different bases for each type of item that comes with different affixes so
bases will matter when gearing." And on 2026-12-30, to the page that lists all 126 with their numbers: "Yes, all
three". `docs/DECISIONS.md` has the entry of that day.

WHAT IS PINNED HERE, AND WHY IT IS TYPED OUT.

FOUR MORE CAME THE SAME EVENING, the Casque, the Shawl, the Wrappings and the Footwraps, so that every slot of armor
has six: "ok, your recommendations on the bases work for me". They stand in `PAGE` in the table's order and are named in
`THAT_EVENING`. This file keeps the name the first entry in `docs/DECISIONS.md` gives it.

`PAGE` is the page: each base's row name, the name a player reads, and its one or two built-in stats with the two
numbers the page shows, at +0 and at +10, a two-handed weapon's with its doubling counted. `game/Data/ItemBases.csv`
states one whole number at +0 and the game upgrades it, so the check is of what a player wears against what the owner
read, and not of the file against itself.

`BEFORE` is `game/Data/ItemBases.csv` as it stood with 55 bases, whole. A saved item holds its base's row name and
nothing of its built-in values, which the game reads from the table when the item is asked what it gives
(`UCataclysmItemModifiers::AccumulateInto`). So "everything you own keeps its base and is at least as good as before",
the page's fifth decision, is a statement about this table: each of the 55 row names is still there, 52 rows are the
same in every column, and the Mantle, the Epaulets and the Cord give more of the stat they gave.

THE GAME'S OWN TESTS OF THIS are `Cataclysm.ItemBases.` in `game/Source/Cataclysm/Tests/CataclysmItemBasesTests.cpp`,
which continuous integration does not run. Its table is held to `PAGE` below, so the two typed copies cannot part.
"""

from __future__ import annotations

import csv
import io
import pathlib
import re
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables as gen  # noqa: E402

DATA = REPO_ROOT / "game" / "Data"
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
GDD = REPO_ROOT / "docs" / "Cataclysm_GDD_v2.md"

#: The page: (row name, name, (stat, kind, at +0, at +10)[, the second built-in stat]).
PAGE = (
    ("Head_Helm", "Helm", ("armor", "flat", 80, 200)),
    ("Head_Hood", "Hood", ("evasion", "flat", 2, 5)),
    ("Head_Circlet", "Circlet", ("max_energy_shield", "flat", 22, 55), ("energy_shield_regen", "flat", 4, 10)),
    ("Head_Visage", "Visage", ("max_health", "flat", 28, 70), ("crowd_control_resistance", "flat", 2, 5)),
    ("Head_Diadem", "Diadem", ("cooldown_reduction", "flat", 3, 8), ("max_mana", "flat", 10, 25)),
    ("Head_Casque", "Casque", ("armor", "flat", 40, 100), ("max_health", "flat", 14, 35)),
    ("Chest_Cuirass", "Cuirass", ("armor", "flat", 176, 440)),
    ("Chest_Jerkin", "Jerkin", ("evasion", "flat", 3, 8)),
    ("Chest_Vestment", "Vestment", ("max_energy_shield", "flat", 48, 120), ("energy_shield_regen", "flat", 10, 25)),
    ("Chest_Hauberk", "Hauberk", ("max_health", "flat", 72, 180)),
    ("Chest_Carapace", "Carapace", ("armor", "flat", 88, 220), ("max_health", "flat", 36, 90)),
    ("Chest_Bonecoat", "Bonecoat", ("max_health", "flat", 36, 90), ("minion_health", "increased", 6, 15)),
    ("Shoulders_Pauldrons", "Pauldrons", ("armor", "flat", 66, 165)),
    ("Shoulders_Mantle", "Mantle", ("evasion", "flat", 2, 5)),
    ("Shoulders_Epaulets", "Epaulets", ("health_regen", "flat", 3, 8)),
    ("Shoulders_Spaulders", "Spaulders", ("retaliation", "flat", 4, 10)),
    ("Shoulders_Amice", "Amice", ("max_energy_shield", "flat", 20, 50), ("energy_shield_regen", "flat", 4, 10)),
    ("Shoulders_Shawl", "Shawl", ("minion_damage", "increased", 10, 25)),
    ("Gloves_Gauntlets", "Gauntlets", ("armor", "flat", 52, 130)),
    ("Gloves_Grips", "Grips", ("attack_speed", "increased", 4, 10)),
    ("Gloves_Handwraps", "Handwraps", ("crit_chance", "flat", 2, 5)),
    ("Gloves_Vambraces", "Vambraces", ("attack_damage", "flat", 5, 13)),
    ("Gloves_Bindings", "Bindings", ("minion_damage", "increased", 10, 25)),
    ("Gloves_Cerements", "Cerements", ("dot_damage", "increased", 4, 10)),
    ("Pants_Greaves", "Greaves", ("armor", "flat", 100, 250)),
    ("Pants_Leggings", "Leggings", ("evasion", "flat", 2, 5)),
    ("Pants_Kilt", "Kilt", ("max_health", "flat", 52, 130)),
    ("Pants_Trousers", "Trousers", ("max_energy_shield", "flat", 26, 65), ("energy_shield_regen", "flat", 5, 13)),
    ("Pants_Faulds", "Faulds", ("damage_reduction", "flat", 2, 5)),
    ("Pants_Wrappings", "Wrappings", ("max_health", "flat", 26, 65), ("minion_health", "increased", 6, 15)),
    ("Boots_Sabatons", "Sabatons", ("armor", "flat", 58, 145), ("movement_speed", "increased", 2, 5)),
    ("Boots_Treads", "Treads", ("movement_speed", "increased", 5, 13)),
    ("Boots_Striders", "Striders", ("evasion", "flat", 1, 3), ("movement_speed", "increased", 3, 8)),
    ("Boots_Sollerets", "Sollerets", ("max_health", "flat", 32, 80), ("movement_speed", "increased", 2, 5)),
    ("Boots_Slippers", "Slippers", ("max_mana", "flat", 16, 40), ("movement_speed", "increased", 3, 8)),
    ("Boots_Footwraps", "Footwraps", ("movement_speed", "increased", 2, 5), ("minion_attack_speed", "increased", 3, 8)),
    ("Belt_Girdle", "Girdle", ("max_health", "flat", 52, 130)),
    ("Belt_Sash", "Sash", ("max_mana", "flat", 24, 60)),
    ("Belt_Cord", "Cord", ("health_regen", "flat", 4, 10)),
    ("Belt_Cinch", "Cinch", ("armor", "flat", 60, 150)),
    ("Belt_Baldric", "Baldric", ("block_chance", "flat", 3, 8)),
    ("Belt_Purse", "Purse", ("magic_find", "flat", 6, 15)),
    ("Ring_Band", "Band", ("attack_damage", "flat", 4, 10)),
    ("Ring_Signet", "Signet", ("crit_multiplier", "flat", 6, 15)),
    ("Ring_Loop", "Loop", ("max_health", "flat", 24, 60)),
    ("Ring_Circle", "Circle", ("max_mana", "flat", 12, 30), ("mana_regen", "flat", 1, 3)),
    ("Ring_Coil", "Coil", ("minion_damage", "increased", 8, 20)),
    ("Ring_Halo", "Halo", ("max_energy_shield", "flat", 16, 40), ("energy_shield_regen", "flat", 3, 8)),
    ("Necklace_Amulet", "Amulet", ("max_mana", "flat", 24, 60)),
    ("Necklace_Pendant", "Pendant", ("crit_chance", "flat", 2, 5)),
    ("Necklace_Torc", "Torc", ("max_health", "flat", 38, 95)),
    ("Necklace_Locket", "Locket", ("max_energy_shield", "flat", 22, 55), ("energy_shield_regen", "flat", 4, 10)),
    ("Necklace_Talisman", "Talisman", ("minion_attack_speed", "increased", 4, 10)),
    ("Necklace_Charm", "Charm", ("dot_duration", "increased", 4, 10)),
    ("Relic_Idol", "Idol", ("crit_multiplier", "flat", 11, 28)),
    ("Relic_Fetish", "Fetish", ("area_of_effect", "increased", 4, 10)),
    ("Relic_Reliquary", "Reliquary", ("cooldown_reduction", "flat", 4, 10)),
    ("Relic_Effigy", "Effigy", ("dot_frequency", "increased", 4, 10)),
    ("Relic_Totem", "Totem", ("minion_damage", "increased", 14, 35)),
    ("Relic_Codex", "Codex", ("spell_damage", "increased", 14, 35)),
    ("Weapon_Sword", "Sword", ("attack_damage", "flat", 16, 40), ("attack_speed", "increased", 2, 5)),
    ("Weapon_Sword_Broadsword", "Broadsword", ("attack_damage", "flat", 16, 40), ("area_of_effect", "increased", 3, 8)),
    ("Weapon_Sword_Falchion", "Falchion", ("attack_damage", "flat", 16, 40), ("crit_multiplier", "flat", 4, 10)),
    ("Weapon_Sword_Flayer", "Flayer", ("attack_damage", "flat", 16, 40), ("dot_damage", "increased", 3, 8)),
    ("Weapon_Sword_Rune_Sword", "Rune Sword", ("attack_damage", "flat", 16, 40), ("cooldown_reduction", "flat", 2, 5)),
    ("Weapon_Dagger", "Dagger", ("attack_damage", "flat", 10, 25), ("crit_chance", "flat", 3, 8)),
    ("Weapon_Dagger_Stiletto", "Stiletto", ("attack_damage", "flat", 10, 25), ("penetration", "flat", 2, 5)),
    ("Weapon_Dagger_Kris", "Kris", ("attack_damage", "flat", 10, 25), ("dot_damage", "increased", 6, 15)),
    ("Weapon_Dagger_Dirk", "Dirk", ("attack_damage", "flat", 10, 25), ("attack_speed", "increased", 4, 10)),
    ("Weapon_Dagger_Athame", "Athame", ("attack_damage", "flat", 10, 25), ("cooldown_reduction", "flat", 4, 10)),
    ("Weapon_Axe", "Axe", ("attack_damage", "flat", 18, 45)),
    ("Weapon_Axe_Hatchet", "Hatchet", ("attack_damage", "flat", 16, 40), ("attack_speed", "increased", 2, 5)),
    ("Weapon_Axe_Cleaver", "Cleaver", ("attack_damage", "flat", 16, 40), ("dot_damage", "increased", 3, 8)),
    ("Weapon_Axe_Bearded_Axe", "Bearded Axe", ("attack_damage", "flat", 16, 40), ("penetration", "flat", 1, 3)),
    ("Weapon_Axe_Reaver", "Reaver", ("attack_damage", "flat", 16, 40), ("life_leech", "flat", 1, 3)),
    ("Weapon_Fist", "Fist", ("attack_damage", "flat", 12, 30), ("attack_speed", "increased", 4, 10)),
    ("Weapon_Fist_Knuckles", "Knuckles", ("attack_damage", "flat", 12, 30), ("crit_multiplier", "flat", 8, 20)),
    ("Weapon_Fist_Claws", "Claws", ("attack_damage", "flat", 12, 30), ("dot_damage", "increased", 5, 13)),
    ("Weapon_Fist_Cestus", "Cestus", ("attack_damage", "flat", 12, 30), ("area_of_effect", "increased", 4, 10)),
    ("Weapon_Fist_Blood_Wraps", "Blood Wraps", ("attack_damage", "flat", 12, 30), ("life_leech", "flat", 1, 3)),
    ("Weapon_Wand", "Wand", ("attack_damage", "flat", 15, 38), ("spell_damage", "increased", 7, 18)),
    ("Weapon_Wand_Bone_Wand", "Bone Wand", ("attack_damage", "flat", 15, 38), ("minion_damage", "increased", 8, 20)),
    ("Weapon_Wand_Focus_Wand", "Focus Wand", ("attack_damage", "flat", 15, 38), ("crit_multiplier", "flat", 8, 20)),
    ("Weapon_Wand_Ember_Wand", "Ember Wand", ("attack_damage", "flat", 15, 38), ("dot_damage", "increased", 5, 13)),
    ("Weapon_Wand_Siphon_Wand", "Siphon Wand", ("attack_damage", "flat", 15, 38), ("mana_leech", "flat", 1, 3)),
    ("Weapon_Whip", "Whip", ("attack_damage", "flat", 13, 33), ("area_of_effect", "increased", 5, 13)),
    ("Weapon_Whip_Scourge", "Scourge", ("attack_damage", "flat", 13, 33), ("dot_damage", "increased", 5, 13)),
    ("Weapon_Whip_Barbed_Lash", "Barbed Lash", ("attack_damage", "flat", 13, 33), ("life_leech", "flat", 1, 3)),
    ("Weapon_Whip_Chain_Whip", "Chain Whip", ("attack_damage", "flat", 13, 33), ("penetration", "flat", 2, 5)),
    ("Weapon_Whip_Quicklash", "Quicklash", ("attack_damage", "flat", 13, 33), ("attack_speed", "increased", 4, 10)),
    ("Weapon_Shield", "Shield", ("block_chance", "flat", 5, 13), ("armor", "flat", 104, 260)),
    ("Weapon_Shield_Tower_Shield", "Tower Shield", ("block_chance", "flat", 3, 8), ("armor", "flat", 160, 400)),
    ("Weapon_Shield_Buckler", "Buckler", ("block_chance", "flat", 4, 10), ("evasion", "flat", 3, 8)),
    ("Weapon_Shield_Spiked_Shield", "Spiked Shield", ("block_chance", "flat", 4, 10), ("retaliation", "flat", 6, 15)),
    ("Weapon_Shield_Kite_Shield", "Kite Shield", ("block_chance", "flat", 4, 10), ("max_health", "flat", 40, 100)),
    ("Weapon_Crossbow", "Crossbow", ("attack_damage", "flat", 15, 38), ("crit_multiplier", "flat", 8, 20)),
    ("Weapon_Crossbow_Repeater", "Repeater", ("attack_damage", "flat", 15, 38), ("attack_speed", "increased", 3, 8)),
    ("Weapon_Crossbow_Arbalest", "Arbalest", ("attack_damage", "flat", 15, 38), ("penetration", "flat", 2, 5)),
    ("Weapon_Crossbow_Barbed_Crossbow", "Barbed Crossbow", ("attack_damage", "flat", 15, 38), ("dot_damage", "increased", 5, 13)),
    ("Weapon_Crossbow_Trappers_Crossbow", "Trapper's Crossbow", ("attack_damage", "flat", 15, 38), ("cooldown_reduction", "flat", 3, 8)),
    ("Weapon_Greatsword", "Greatsword", ("attack_damage", "flat", 62, 155)),
    ("Weapon_Greatsword_Claymore", "Claymore", ("attack_damage", "flat", 54, 135), ("area_of_effect", "increased", 6, 15)),
    ("Weapon_Greatsword_Flamberge", "Flamberge", ("attack_damage", "flat", 54, 135), ("dot_damage", "increased", 6, 15)),
    ("Weapon_Greatsword_Executioners_Sword", "Executioner's Sword", ("attack_damage", "flat", 54, 135), ("crit_multiplier", "flat", 8, 20)),
    ("Weapon_Greatsword_Zweihander", "Zweihander", ("attack_damage", "flat", 54, 135), ("attack_speed", "increased", 4, 10)),
    ("Weapon_Greataxe", "Greataxe", ("attack_damage", "flat", 58, 145), ("crit_multiplier", "flat", 18, 45)),
    ("Weapon_Greataxe_Headsmans_Axe", "Headsman's Axe", ("attack_damage", "flat", 58, 145), ("penetration", "flat", 4, 10)),
    ("Weapon_Greataxe_Moon_Axe", "Moon Axe", ("attack_damage", "flat", 58, 145), ("area_of_effect", "increased", 10, 25)),
    ("Weapon_Greataxe_Bonecleaver", "Bonecleaver", ("attack_damage", "flat", 58, 145), ("minion_damage", "increased", 16, 40)),
    ("Weapon_Greataxe_Gorefeast", "Gorefeast", ("attack_damage", "flat", 58, 145), ("life_leech", "flat", 2, 5)),
    ("Weapon_Spear", "Spear", ("attack_damage", "flat", 52, 130), ("penetration", "flat", 4, 10)),
    ("Weapon_Spear_Partisan", "Partisan", ("attack_damage", "flat", 52, 130), ("area_of_effect", "increased", 10, 25)),
    ("Weapon_Spear_Harpoon", "Harpoon", ("attack_damage", "flat", 52, 130), ("dot_damage", "increased", 10, 25)),
    ("Weapon_Spear_Pike", "Pike", ("attack_damage", "flat", 52, 130), ("crit_multiplier", "flat", 16, 40)),
    ("Weapon_Spear_Glaive", "Glaive", ("attack_damage", "flat", 52, 130), ("attack_speed", "increased", 6, 15)),
    ("Weapon_Staff", "Staff", ("attack_damage", "flat", 52, 130), ("spell_damage", "increased", 26, 65)),
    ("Weapon_Staff_Crook", "Crook", ("attack_damage", "flat", 52, 130), ("minion_damage", "increased", 20, 50)),
    ("Weapon_Staff_Censer_Staff", "Censer Staff", ("attack_damage", "flat", 52, 130), ("dot_damage", "increased", 12, 30)),
    ("Weapon_Staff_Crosier", "Crosier", ("attack_damage", "flat", 52, 130), ("area_of_effect", "increased", 10, 25)),
    ("Weapon_Staff_Runestaff", "Runestaff", ("attack_damage", "flat", 52, 130), ("cooldown_reduction", "flat", 8, 20)),
    ("Weapon_Two_Handed_Crossbow", "Two-Handed Crossbow", ("attack_damage", "flat", 52, 130), ("crit_chance", "flat", 6, 15)),
    ("Weapon_Two_Handed_Crossbow_Windlass_Crossbow", "Windlass Crossbow", ("attack_damage", "flat", 52, 130), ("attack_speed", "increased", 6, 15)),
    ("Weapon_Two_Handed_Crossbow_Siege_Crossbow", "Siege Crossbow", ("attack_damage", "flat", 52, 130), ("area_of_effect", "increased", 10, 25)),
    ("Weapon_Two_Handed_Crossbow_Rampart_Crossbow", "Rampart Crossbow", ("attack_damage", "flat", 52, 130), ("penetration", "flat", 4, 10)),
    ("Weapon_Two_Handed_Crossbow_Wallbow", "Wallbow", ("attack_damage", "flat", 52, 130), ("crit_multiplier", "flat", 16, 40)),
    ("Weapon_Warhammer", "Warhammer", ("attack_damage", "flat", 68, 170)),
    ("Weapon_Warhammer_Maul", "Maul", ("attack_damage", "flat", 60, 150), ("area_of_effect", "increased", 6, 15)),
    ("Weapon_Warhammer_Rams_Head", "Ram's Head", ("attack_damage", "flat", 60, 150), ("penetration", "flat", 2, 5)),
    ("Weapon_Warhammer_Morning_Star", "Morning Star", ("attack_damage", "flat", 60, 150), ("dot_damage", "increased", 6, 15)),
    ("Weapon_Warhammer_Bell_Hammer", "Bell Hammer", ("attack_damage", "flat", 60, 150), ("cooldown_reduction", "flat", 4, 10)),
)

#: `game/Data/ItemBases.csv` before 2026-12-30, at commit f8f503ca6.
BEFORE = """\
Name,BaseName,Slot,Hands,SubType,WeaponType,MaxDamageTypes,AttackSpeed,BasicShape,BasicShapeParams,CellsWide,CellsHigh,Implicit1Stat,Implicit1Kind,Implicit1Value,Implicit1AtZero,Implicit2Stat,Implicit2Kind,Implicit2Value,Implicit2AtZero
Head_Helm,Helm,Head,0,,,0,0.0,,,2,2,armor,flat,200.0,80,,,0.0,0
Head_Hood,Hood,Head,0,,,0,0.0,,,2,2,evasion,flat,4.0,2,,,0.0,0
Head_Circlet,Circlet,Head,0,,,0,0.0,,,2,2,max_energy_shield,flat,55.0,22,energy_shield_regen,flat,11.0,4
Head_Visage,Visage,Head,0,,,0,0.0,,,2,2,max_health,flat,70.0,28,crowd_control_resistance,flat,4.0,2
Chest_Cuirass,Cuirass,Chest,0,,,0,0.0,,,2,3,armor,flat,440.0,176,,,0.0,0
Chest_Jerkin,Jerkin,Chest,0,,,0,0.0,,,2,3,evasion,flat,8.0,3,,,0.0,0
Chest_Vestment,Vestment,Chest,0,,,0,0.0,,,2,3,max_energy_shield,flat,120.0,48,energy_shield_regen,flat,24.0,10
Chest_Hauberk,Hauberk,Chest,0,,,0,0.0,,,2,3,max_health,flat,180.0,72,,,0.0,0
Chest_Carapace,Carapace,Chest,0,,,0,0.0,,,2,3,armor,flat,220.0,88,max_health,flat,90.0,36
Shoulders_Pauldrons,Pauldrons,Shoulders,0,,,0,0.0,,,2,2,armor,flat,165.0,66,,,0.0,0
Shoulders_Mantle,Mantle,Shoulders,0,,,0,0.0,,,2,2,evasion,flat,3.5,1,,,0.0,0
Shoulders_Epaulets,Epaulets,Shoulders,0,,,0,0.0,,,2,2,health_regen,flat,1.1,1,,,0.0,0
Shoulders_Spaulders,Spaulders,Shoulders,0,,,0,0.0,,,2,2,retaliation,flat,11.0,4,,,0.0,0
Gloves_Gauntlets,Gauntlets,Gloves,0,,,0,0.0,,,2,2,armor,flat,130.0,52,,,0.0,0
Gloves_Grips,Grips,Gloves,0,,,0,0.0,,,2,2,attack_speed,increased,9.0,4,,,0.0,0
Gloves_Handwraps,Handwraps,Gloves,0,,,0,0.0,,,2,2,crit_chance,flat,5.0,2,,,0.0,0
Gloves_Vambraces,Vambraces,Gloves,0,,,0,0.0,,,2,2,attack_damage,flat,12.0,5,,,0.0,0
Pants_Greaves,Greaves,Pants,0,,,0,0.0,,,2,2,armor,flat,250.0,100,,,0.0,0
Pants_Leggings,Leggings,Pants,0,,,0,0.0,,,2,2,evasion,flat,5.0,2,,,0.0,0
Pants_Kilt,Kilt,Pants,0,,,0,0.0,,,2,2,max_health,flat,130.0,52,,,0.0,0
Pants_Trousers,Trousers,Pants,0,,,0,0.0,,,2,2,max_energy_shield,flat,65.0,26,energy_shield_regen,flat,13.0,5
Boots_Sabatons,Sabatons,Boots,0,,,0,0.0,,,2,2,armor,flat,145.0,58,movement_speed,increased,5.0,2
Boots_Treads,Treads,Boots,0,,,0,0.0,,,2,2,movement_speed,increased,12.0,5,,,0.0,0
Boots_Striders,Striders,Boots,0,,,0,0.0,,,2,2,evasion,flat,3.0,1,movement_speed,increased,8.0,3
Boots_Sollerets,Sollerets,Boots,0,,,0,0.0,,,2,2,max_health,flat,80.0,32,movement_speed,increased,6.0,2
Belt_Girdle,Girdle,Belt,0,,,0,0.0,,,2,1,max_health,flat,130.0,52,,,0.0,0
Belt_Sash,Sash,Belt,0,,,0,0.0,,,2,1,max_mana,flat,60.0,24,,,0.0,0
Belt_Cord,Cord,Belt,0,,,0,0.0,,,2,1,health_regen,flat,1.3,1,,,0.0,0
Belt_Cinch,Cinch,Belt,0,,,0,0.0,,,2,1,armor,flat,150.0,60,,,0.0,0
Ring_Band,Band,Ring,0,,,0,0.0,,,1,1,attack_damage,flat,10.0,4,,,0.0,0
Ring_Signet,Signet,Ring,0,,,0,0.0,,,1,1,crit_multiplier,flat,16.0,6,,,0.0,0
Ring_Loop,Loop,Ring,0,,,0,0.0,,,1,1,max_health,flat,60.0,24,,,0.0,0
Ring_Circle,Circle,Ring,0,,,0,0.0,,,1,1,max_mana,flat,30.0,12,mana_regen,flat,0.5,1
Necklace_Amulet,Amulet,Necklace,0,,,0,0.0,,,1,1,max_mana,flat,60.0,24,,,0.0,0
Necklace_Pendant,Pendant,Necklace,0,,,0,0.0,,,1,1,crit_chance,flat,6.0,2,,,0.0,0
Necklace_Torc,Torc,Necklace,0,,,0,0.0,,,1,1,max_health,flat,95.0,38,,,0.0,0
Necklace_Locket,Locket,Necklace,0,,,0,0.0,,,1,1,max_energy_shield,flat,55.0,22,energy_shield_regen,flat,11.0,4
Relic_Idol,Idol,Relic,0,,,0,0.0,,,1,2,crit_multiplier,flat,28.0,11,,,0.0,0
Relic_Fetish,Fetish,Relic,0,,,0,0.0,,,1,2,area_of_effect,increased,10.0,4,,,0.0,0
Relic_Reliquary,Reliquary,Relic,0,,,0,0.0,,,1,2,cooldown_reduction,flat,10.0,4,,,0.0,0
Relic_Effigy,Effigy,Relic,0,,,0,0.0,,,1,2,dot_frequency,increased,10.0,4,,,0.0,0
Weapon_Sword,Sword,Weapon,1,Slashing,Sword,4,1.3,Strike,Radius=1.8; Angle=90; MaxTargets=1,1,3,attack_damage,flat,40.0,16,attack_speed,increased,5.0,2
Weapon_Dagger,Dagger,Weapon,1,Piercing,Dagger,4,1.5,Strike,Radius=1.5; Angle=60; MaxTargets=1,1,3,attack_damage,flat,26.0,10,crit_chance,flat,8.0,3
Weapon_Axe,Axe,Weapon,1,Slashing,Axe,4,1.25,Strike,Radius=1.8; Angle=100; MaxTargets=1,1,3,attack_damage,flat,46.0,18,,,0.0,0
Weapon_Fist,Fist,Weapon,1,Blunt,Fist,4,1.45,Strike,Radius=1.5; Angle=60; MaxTargets=1,1,3,attack_damage,flat,30.0,12,attack_speed,increased,10.0,4
Weapon_Wand,Wand,Weapon,1,Magic,Wand,4,1.35,Projectile,Range=12; Radius=0.6; Pierce=0; Speed=2600,1,3,attack_damage,flat,38.0,15,spell_damage,increased,18.0,7
Weapon_Whip,Whip,Weapon,1,Slashing,Whip,4,1.4,Strike,Radius=3; Angle=45; MaxTargets=1,1,3,attack_damage,flat,32.0,13,area_of_effect,increased,12.0,5
Weapon_Shield,Shield,Weapon,1,Blunt,Shield,4,1.2,,,2,3,block_chance,flat,12.0,5,armor,flat,260.0,104
Weapon_Crossbow,Crossbow,Weapon,1,Piercing,Crossbow,4,1.35,Projectile,Range=14; Radius=0.4; Pierce=0; Speed=2400,1,3,attack_damage,flat,38.0,15,crit_multiplier,flat,20.0,8
Weapon_Greatsword,Greatsword,Weapon,2,Slashing,Greatsword,8,1.25,Strike,Radius=2.7; Angle=140; MaxTargets=1,2,6,attack_damage,flat,78.0,31,,,0.0,0
Weapon_Greataxe,Greataxe,Weapon,2,Slashing,Greataxe,8,1.28,Strike,Radius=2.4; Angle=120; MaxTargets=1,2,6,attack_damage,flat,72.0,29,crit_multiplier,flat,22.0,9
Weapon_Spear,Spear,Weapon,2,Piercing,Spear,8,1.35,Strike,Radius=3.3; Angle=40; MaxTargets=1,2,6,attack_damage,flat,64.0,26,penetration,flat,6.0,2
Weapon_Staff,Staff,Weapon,2,Magic,Staff,8,1.3,Projectile,Range=12; Radius=0.9; Pierce=0; Speed=2000,2,6,attack_damage,flat,66.0,26,spell_damage,increased,32.0,13
Weapon_Two_Handed_Crossbow,Two-Handed Crossbow,Weapon,2,Piercing,2H Crossbow,8,1.3,Projectile,Range=14; Radius=0.9; Pierce=0; Speed=1800,2,6,attack_damage,flat,66.0,26,crit_chance,flat,7.0,3
Weapon_Warhammer,Warhammer,Weapon,2,Blunt,Warhammer,8,1.2,Strike,Radius=2.1; Angle=80; MaxTargets=1,2,6,attack_damage,flat,84.0,34,,,0.0,0
"""

#: The four the owner approved on the evening of the page's day.
THAT_EVENING = {"Head_Casque", "Shoulders_Shawl", "Pants_Wrappings", "Boots_Footwraps"}

#: The three of the 55 the page makes stronger, "and none gets weaker".
STRONGER = {"Shoulders_Mantle", "Shoulders_Epaulets", "Belt_Cord"}

#: The 14 weapon types, and the row name of the base each had before, which is still the one a type stands for.
TYPE_BASES = {
    "Sword": "Weapon_Sword", "Dagger": "Weapon_Dagger", "Axe": "Weapon_Axe", "Fist": "Weapon_Fist",
    "Wand": "Weapon_Wand", "Whip": "Weapon_Whip", "Shield": "Weapon_Shield", "Crossbow": "Weapon_Crossbow",
    "Greatsword": "Weapon_Greatsword", "Greataxe": "Weapon_Greataxe", "Spear": "Weapon_Spear",
    "Staff": "Weapon_Staff", "2H Crossbow": "Weapon_Two_Handed_Crossbow", "Warhammer": "Weapon_Warhammer",
}

TYPE_FIELDS = ("Slot", "Hands", "SubType", "MaxDamageTypes", "AttackSpeed", "BasicShape", "BasicShapeParams",
               "CellsWide", "CellsHigh")


def rows(name: str = "ItemBases.csv") -> list[dict]:
    with (DATA / name).open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def before() -> list[dict]:
    return list(csv.DictReader(io.StringIO(BEFORE)))


def worn(at_zero: int, gear_level: int, hands: int) -> int:
    """`UCataclysmItemValues::ImplicitValueAtLevel`: 15% of the +0 value a level, doubled in two hands, to the nearest
    whole number with a half rounded up."""
    return (at_zero * (100 + 15 * gear_level) * (2 if hands == 2 else 1) + 50) // 100


def built_in(row: dict) -> list[tuple[str, str, int, int]]:
    """A row's built-in stats as the page shows them: (stat, kind, at +0, at +10)."""
    hands = int(row["Hands"])
    return [(row[f"Implicit{n}Stat"], row[f"Implicit{n}Kind"],
             worn(int(row[f"Implicit{n}AtZero"]), 0, hands), worn(int(row[f"Implicit{n}AtZero"]), 10, hands))
            for n in (1, 2) if row[f"Implicit{n}Stat"]]


# --------------------------------------------------------------------------
# The table is the page
# --------------------------------------------------------------------------

def test_the_table_holds_the_approved_bases_with_their_numbers():
    by_name = {row["Name"]: row for row in rows()}
    assert len(PAGE) == 130 and len({entry[0] for entry in PAGE}) == 130
    assert len({entry[0] for entry in PAGE} - THAT_EVENING) == 126, "the page's own 126, whose names a save may hold"
    assert set(by_name) == {entry[0] for entry in PAGE}
    for key, name, *stats in PAGE:
        row = by_name[key]
        assert row["BaseName"] == name, key
        assert built_in(row) == [tuple(stat) for stat in stats], (
            f"{name}: the table gives {built_in(row)}, the page {stats}")


def test_the_count_by_slot_and_weapon_type_is_the_pages():
    """Six for each of the ten armor and jewelry types, and five for each of the 14 weapon types. The page had five
    helmets, shoulders, pants and boots; the four of that evening made each six."""
    by_slot: dict[str, int] = {}
    by_type: dict[str, int] = {}
    for row in rows():
        by_slot[row["Slot"]] = by_slot.get(row["Slot"], 0) + 1
        if row["WeaponType"]:
            by_type[row["WeaponType"]] = by_type.get(row["WeaponType"], 0) + 1
    assert by_slot == {"Head": 6, "Chest": 6, "Shoulders": 6, "Gloves": 6, "Pants": 6, "Boots": 6, "Belt": 6,
                       "Ring": 6, "Necklace": 6, "Relic": 6, "Weapon": 70}
    assert by_type == dict.fromkeys(TYPE_BASES, 5)


def test_no_base_gives_everything_another_of_its_kind_gives():
    """The page, decision 3: "None is a better version of another, so no base is ever outgrown." So the Casque is half a
    Helm and half the Visage's health, and a build that wants only armor or only health keeps the one it had."""
    kinds: dict[tuple[str, str], dict[str, dict]] = {}
    for row in rows():
        kinds.setdefault((row["Slot"], row["WeaponType"]), {})[row["BaseName"]] = {
            (stat, kind): ten for stat, kind, _, ten in built_in(row)}
    for kind, bases in kinds.items():
        for name, gives in bases.items():
            for other, theirs in bases.items():
                assert name == other or any(gives.get(stat, 0) < value for stat, value in theirs.items()), (
                    f"{kind}: the {name} gives everything the {other} gives")
    head = kinds["Head", ""]
    armor, health = ("armor", "flat"), ("max_health", "flat")
    assert 2 * head["Casque"][armor] == head["Helm"][armor]
    assert 2 * head["Casque"][health] == head["Visage"][health]


def test_no_name_is_longer_than_the_longest_of_before():
    """The inventory cell, the gear panel, the forge, the merchant and the tooltip print a base's name, and each was
    laid out with "Two-Handed Crossbow" in it. No new name is longer, so none needs more room than the game already
    gives: "Executioner's Sword" is as long, "Trapper's Crossbow" one letter shorter."""
    longest_before = max(len(row["BaseName"]) for row in before())
    assert longest_before == len("Two-Handed Crossbow") == 19
    names = [row["BaseName"] for row in rows()]
    assert max(len(name) for name in names) == 19
    assert sorted(name for name in names if len(name) == 19) == ["Executioner's Sword", "Two-Handed Crossbow"]
    assert len(set(names)) == 130, "two bases a player could not tell apart by name"


# --------------------------------------------------------------------------
# Everything owned keeps its base and is at least as good
# --------------------------------------------------------------------------

def test_the_55_bases_of_before_keep_their_row_names_and_52_are_the_same_but_for_their_size():
    """The size in cells is the bag's, given anew on 2026-12-31 (`test_inventory_screen_design.py`)."""
    today = {row["Name"]: row for row in rows()}
    old = before()
    assert len(old) == 55
    same = 0
    for row in old:
        assert row["Name"] in today, f"a saved {row['BaseName']} names {row['Name']}, which the table no longer has"
        if row["Name"] in STRONGER:
            continue
        size = {column: today[row["Name"]][column] for column in ("CellsWide", "CellsHigh")}
        assert today[row["Name"]] == {**row, **size}, row["Name"]
        same += 1
    assert same == 52


def test_the_mantle_the_epaulets_and_the_cord_give_more_of_what_they_gave():
    """The page: "Three weak ones get stronger (Mantle, Epaulets, Cord) and none gets weaker." A Mantle gave 1 evasion
    at +0 and 3 at +10, the Epaulets and the Cord 1 health a second at +0 and 3 at +10."""
    today = {row["Name"]: row for row in rows()}
    was = {row["Name"]: built_in(row) for row in before() if row["Name"] in STRONGER}
    assert was == {"Shoulders_Mantle": [("evasion", "flat", 1, 3)],
                   "Shoulders_Epaulets": [("health_regen", "flat", 1, 3)],
                   "Belt_Cord": [("health_regen", "flat", 1, 3)]}
    now = {name: built_in(today[name]) for name in STRONGER}
    assert now == {"Shoulders_Mantle": [("evasion", "flat", 2, 5)],
                   "Shoulders_Epaulets": [("health_regen", "flat", 3, 8)],
                   "Belt_Cord": [("health_regen", "flat", 4, 10)]}
    # AND AT EVERY LEVEL BETWEEN, not only at the two the page prints.
    for row in before():
        if row["Name"] not in STRONGER:
            continue
        for level in range(11):
            assert (worn(int(today[row["Name"]]["Implicit1AtZero"]), level, 0)
                    > worn(int(row["Implicit1AtZero"]), level, 0)), (row["Name"], level)
    # ONLY THE TWO VALUE COLUMNS MOVED.
    for row in before():
        if row["Name"] in STRONGER:
            moved = {column for column, value in row.items() if today[row["Name"]][column] != value}
            assert moved == {"Implicit1Value", "Implicit1AtZero"}, (row["Name"], moved)


def test_a_saved_item_holds_its_bases_name_and_none_of_its_built_in_values():
    """So the stronger Mantle needs no step that upgrades a save, and `SchemaVersionNow` stays 23.

    `FCataclysmItem` is what a save writes of an item (every field of it is marked `SaveGame`), and it has no field for
    an implicit. The values are read from the base's row when the item is asked what it gives."""
    header = (SOURCE / "Items" / "CataclysmItem.h").read_text(encoding="utf-8")
    start = header.index("struct CATACLYSM_API FCataclysmItem\n")
    struct = header[start:header.index("\n};", start)]
    fields = re.findall(r"^\t(?:[A-Za-z_0-9<>:, ]+?)\s+(\w+)(?: = [^;]+)?;$", struct, flags=re.MULTILINE)
    assert "Base" in fields and "GearLevel" in fields
    assert not [field for field in fields if "Implicit" in field], fields

    source = (SOURCE / "Items" / "CataclysmItem.cpp").read_text(encoding="utf-8")
    gives = source[source.index("void UCataclysmItemModifiers::AccumulateInto("):]
    gives = gives[:gives.index("\n}\n")]
    assert "BaseTable->FindRow<FCataclysmItemBaseRow>(Item.Base" in gives
    assert "Base->Implicit1AtZero, Base->Implicit2AtZero" in gives

    records = (SOURCE / "Save" / "CataclysmSaveRecords.h").read_text(encoding="utf-8")
    run = records[records.index("class CATACLYSM_API UCataclysmRunSave"):]
    assert re.search(r"static constexpr int32 SchemaVersionNow = (\d+);", run).group(1) == "23"


# --------------------------------------------------------------------------
# A weapon type and its bases
# --------------------------------------------------------------------------

def test_the_first_base_of_a_weapon_type_is_the_one_it_had_and_has_the_smallest_row_name():
    """`UCataclysmItemModifiers::FirstBaseOfWeaponType` answers the smallest row name of a type, because a table's row
    order is not something the game may read. That is the base of before only while every later base's row name starts
    with it."""
    by_type: dict[str, list[str]] = {}
    for row in rows():
        if row["WeaponType"]:
            by_type.setdefault(row["WeaponType"], []).append(row["Name"])
    assert {weapon_type: min(names) for weapon_type, names in by_type.items()} == TYPE_BASES
    assert {weapon_type: names[0] for weapon_type, names in by_type.items()} == TYPE_BASES, "nor is it the first row"
    for weapon_type, names in by_type.items():
        assert all(name == TYPE_BASES[weapon_type] or name.startswith(TYPE_BASES[weapon_type] + "_")
                   for name in names), weapon_type
    assert {row["WeaponType"]: row["Name"] for row in before() if row["WeaponType"]} == TYPE_BASES

    item = (SOURCE / "Items" / "CataclysmItem.cpp").read_text(encoding="utf-8")
    first = item[item.index("FName UCataclysmItemModifiers::FirstBaseOfWeaponType("):]
    first = first[:first.index("\n}\n")]
    assert "Key.LexicalLess(First)" in first
    # THE THREE THAT NAME "A" WEAPON OF A TYPE ASK IT.
    for function in ("float UCataclysmItemModifiers::WeaponDamageForType(",
                     "float UCataclysmItemModifiers::WeaponAttackSpeedForType("):
        body = item[item.index(function):]
        assert "FirstBaseOfWeaponType(BaseTable, WeaponType)" in body[:body.index("\n}\n")], function
    creation = (SOURCE / "Character" / "CataclysmCharacterCreation.cpp").read_text(encoding="utf-8")
    body = creation[creation.index("FName UCataclysmCharacterCreation::ItemBaseFor("):]
    assert "FirstBaseOfWeaponType(BaseTable, WeaponType.ToString())" in body[:body.index("\n}\n")]


def test_every_base_of_a_weapon_type_has_its_types_rate_reach_hands_and_size():
    """The page, decision 1: "On a weapon, speed, reach and skills stay those of its type." The game reads a type's
    basic attack, its sub-type and its hands off whichever row of the type it meets first
    (`UCataclysmWeaponSkills::BasicAttackFor`, `UCataclysmWeaponSlotsComponent::SubTypeOfWeaponType`)."""
    by_name = {row["Name"]: row for row in rows()}
    checked = 0
    for row in rows():
        if not row["WeaponType"]:
            continue
        first = by_name[TYPE_BASES[row["WeaponType"]]]
        assert {field: row[field] for field in TYPE_FIELDS} == {field: first[field] for field in TYPE_FIELDS}, (
            row["Name"])
        checked += 1
    assert checked == 70


class TestTheGeneratorNamesAndHoldsALaterBase:
    """`tools/generate_datatables.py`, on a sheet of its own so the refusals can be seen to fire."""

    HEADERS = ["Base Name", "Slot", "Hands", "Sub-Type", "Weapon Type", "Max Damage Types", "Implicit 1 Stat",
               "Implicit 1 Kind", "Implicit 1 Value", "Attack Speed", "Basic Shape", "Basic Shape Params",
               "Cells Wide", "Cells High", "Implicit 2 Stat", "Implicit 2 Kind", "Implicit 2 Value",
               "Implicit 1 At +0", "Implicit 2 At +0"]
    MESH_HEADERS = ["Base Name", "Mesh", "Scale", "Grip X", "Grip Y", "Grip Z", "Grip Pitch", "Grip Yaw", "Grip Roll"]

    def armed(self, **changes) -> list:
        """One row of the Item Bases sheet: the Sword, with the columns named changed."""
        row = ["Sword", "Weapon", 1, "Slashing", "Sword", 4, "attack_damage", "flat", 40.0, 1.3,
               "Strike", "Radius=1.8; Angle=90; MaxTargets=1", 1, 3, None, None, None, 16, None]
        for column, value in changes.items():
            row[self.HEADERS.index(column)] = value
        return row

    def book(self, tmp_path, bases: list[list], meshes: list[list] | None = None) -> "openpyxl.Workbook":
        sheets = {"Item Bases": [self.HEADERS, *bases],
                  "Tags": [["Tag Name", "Description"], ["Element.War", "Physical"]]}
        if meshes is not None:
            sheets["Weapon Meshes"] = [self.MESH_HEADERS, *meshes]
        made = openpyxl.Workbook()
        made.remove(made.active)
        for name, lines in sheets.items():
            sheet = made.create_sheet(name)
            for line in lines:
                sheet.append(line)
        made.save(tmp_path / "bases.xlsx")
        return openpyxl.load_workbook(tmp_path / "bases.xlsx", data_only=True)

    def sheet(self, tmp_path, *bases) -> "openpyxl.Workbook":
        return self.book(tmp_path, list(bases))

    def with_meshes(self, tmp_path, meshes: list[list]) -> "openpyxl.Workbook":
        return self.book(tmp_path, [self.armed(), self.armed(**{"Base Name": "Falchion"}),
                                    self.armed(**{"Base Name": "Dagger", "Weapon Type": "Dagger"})], meshes)

    def test_a_later_base_of_a_type_is_named_after_the_first_and_an_apostrophe_is_dropped(self, tmp_path):
        made = gen.item_bases(self.sheet(
            tmp_path, self.armed(), self.armed(**{"Base Name": "Falchion"}),
            self.armed(**{"Base Name": "Executioner's Sword"})))
        assert [row["Name"] for row in made] == [
            "Weapon_Sword", "Weapon_Sword_Falchion", "Weapon_Sword_Executioners_Sword"]
        assert [row["BaseName"] for row in made] == ["Sword", "Falchion", "Executioner's Sword"]

    @pytest.mark.parametrize("column, value", [
        ("Attack Speed", 1.5), ("Hands", 2), ("Sub-Type", "Piercing"), ("Max Damage Types", 8),
        ("Basic Shape Params", "Radius=2.5; Angle=90; MaxTargets=1"), ("Cells High", 4)])
    def test_a_later_base_that_differs_from_its_type_is_refused(self, tmp_path, column, value):
        with pytest.raises(gen.DataError, match=f"the Falchion is a Sword and its {column} is"):
            gen.item_bases(self.sheet(
                tmp_path, self.armed(), self.armed(**{"Base Name": "Falchion", column: value})))

    def test_the_same_differences_are_allowed_between_two_types(self, tmp_path):
        """THE CONTROL: the refusal is about one type's bases, not about weapons."""
        made = gen.item_bases(self.sheet(
            tmp_path, self.armed(),
            self.armed(**{"Base Name": "Dagger", "Weapon Type": "Dagger", "Attack Speed": 1.5})))
        assert [row["Name"] for row in made] == ["Weapon_Sword", "Weapon_Dagger"]

    def test_two_bases_that_would_share_a_row_name_are_refused(self, tmp_path):
        """Until 2026-12-30 the second was renamed `Weapon_Sword_1` without a word. A saved item holds the row name."""
        with pytest.raises(gen.DataError, match="two bases would share the row name Weapon_Sword"):
            gen.item_bases(self.sheet(tmp_path, self.armed(), self.armed()))

    def test_a_base_the_mesh_sheet_does_not_name_is_drawn_as_the_first_of_its_type(self, tmp_path):
        made = gen.weapon_meshes(self.with_meshes(tmp_path, [
            ["Sword", "/Game/Meshes/SM_Sword", 1.0, 0, 0, 69.5, 0, 0, 180],
            ["Dagger", "/Game/Meshes/SM_Dagger", 1.0, 0, 0, 0, 0, 0, 0]]))
        assert [row["Name"] for row in made] == ["Weapon_Sword", "Weapon_Dagger", "Weapon_Sword_Falchion"]
        sword, _, falchion = made
        assert falchion == {**sword, "Name": "Weapon_Sword_Falchion", "BaseName": "Falchion"}

    def test_a_base_with_a_row_of_its_own_keeps_it(self, tmp_path):
        made = gen.weapon_meshes(self.with_meshes(tmp_path, [
            ["Sword", "/Game/Meshes/SM_Sword", 1.0, 0, 0, 69.5, 0, 0, 180],
            ["Falchion", "/Game/Meshes/SM_Falchion", 1.1, 0, 0, 50, 0, 0, 180],
            ["Dagger", "/Game/Meshes/SM_Dagger", 1.0, 0, 0, 0, 0, 0, 0]]))
        by_name = {row["Name"]: row for row in made}
        assert len(made) == 3 and by_name["Weapon_Sword_Falchion"]["Mesh"] == "/Game/Meshes/SM_Falchion"

    def test_a_type_whose_first_base_has_no_mesh_row_is_refused(self, tmp_path):
        with pytest.raises(gen.DataError, match="Dagger"):
            gen.weapon_meshes(self.with_meshes(tmp_path, [
                ["Sword", "/Game/Meshes/SM_Sword", 1.0, 0, 0, 69.5, 0, 0, 180]]))


# --------------------------------------------------------------------------
# The drop, read from the source: continuous integration compiles no C++
# --------------------------------------------------------------------------

def test_a_drop_draws_the_weapon_type_before_the_base():
    """The page, decision 4. `RollItem` makes every item that is made without a wish, and takes its base from
    `RollBase`: a kill's, a chest's and a dungeon reward's through the drop spawner, the merchant's stock, the boss's
    hoard."""
    source = (SOURCE / "Items" / "CataclysmDropRoll.cpp").read_text(encoding="utf-8")
    source = re.sub(r"//[^\n]*", "", source)
    body = source[source.index("FName UCataclysmDropRoll::RollBase("):]
    body = body[:body.index("\n}\n")]
    type_draw = body.index("Types[Stream.RandRange(0, Types.Num() - 1)]")
    base_draw = body.index("Bases[Stream.RandRange(0, Bases.Num() - 1)]")
    assert body.index("if (Types.Num() > 1)") < type_draw < base_draw
    assert body.count("Stream.RandRange(") == 2
    # SORTED BEFORE EACH DRAW, so one seed gives one item whatever order the table hands its rows over in.
    assert body.index("Types.Sort();") < type_draw and body.index("Bases.Sort(FNameLexicalLess());") < base_draw

    roll_item = source[source.index("bool UCataclysmDropRoll::RollItem("):]
    assert "RollBase(BaseTable, Slot, Stream, WeaponType)" in roll_item[:roll_item.index("\n}\n")]
    callers = sorted(path.name for path in SOURCE.rglob("*.cpp")
                     if "Tests" not in path.parts and "UCataclysmDropRoll::RollBase(" in path.read_text(encoding="utf-8")
                     and path.name != "CataclysmDropRoll.cpp")
    assert callers == [], f"an item's base is rolled outside RollItem, in {callers}"


def test_the_whips_rope_is_drawn_for_a_whip_of_any_base():
    """The one place the game compared a WORN base with a name. A Scourge is a whip."""
    player = (SOURCE / "Character" / "CataclysmPlayerCharacter.cpp").read_text(encoding="utf-8")
    assert "UCataclysmWhipRopeComponent::Dress(*Hand.Value, WeaponMesh ? Worn->Base : FName(NAME_None));" in player
    assert "Worn->Base == UCataclysmWhipRopeComponent::Base" not in player
    rope = (SOURCE / "Items" / "CataclysmWhipRope.cpp").read_text(encoding="utf-8")
    assert "IsAWhip(WornBase) ? UCataclysmWeaponMeshes::AssetPathFor" in rope


# --------------------------------------------------------------------------
# The typed copies of the page
# --------------------------------------------------------------------------

def test_the_games_own_test_holds_the_same_page():
    text = (SOURCE / "Tests" / "CataclysmItemBasesTests.cpp").read_text(encoding="utf-8")
    one = r'\{TEXT\("(\w+)"\), (true|false), (\d+), (\d+)\}'
    found = re.findall(r'^\t\t\t\{TEXT\("(\w+)"\), TEXT\("([^"]+)"\), ' + one + r', (?:' + one + r'|\{\})\},$', text,
                       flags=re.MULTILINE)
    typed = []
    for key, name, *stats in found:
        entry = [key, name]
        for stat, increased, nought, ten in (stats[:4], stats[4:]):
            if stat:
                entry.append((stat, "increased" if increased == "true" else "flat", int(nought), int(ten)))
        typed.append(tuple(entry))
    assert tuple(typed) == PAGE


def test_the_design_documents_table_of_bases_is_the_page():
    """`docs/Cataclysm_GDD_v2.md`, "Item Bases and Implicits": one row a base, its name and each built-in stat as
    "+0 → +10". Read back here so the document cannot drift from the table the game reads."""
    text = GDD.read_text(encoding="utf-8")
    section = text[text.index("### **Item Bases and Implicits**"):]
    section = section[:section.index("\n### ", 10)]
    found: dict[str, list[tuple[int, int]]] = {}
    for line in section.splitlines():
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        numbers = re.findall(r"(\d+) → (\d+)", cells[2]) if len(cells) == 4 else []
        if not numbers:
            continue
        name = cells[1].replace("**", "")
        assert name not in found, f"{name} is in the document twice"
        found[name] = [(int(a), int(b)) for a, b in numbers]
    assert found == {name: [(stat[2], stat[3]) for stat in stats] for _, name, *stats in PAGE}
