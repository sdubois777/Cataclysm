"""Which pictures there are: every skill of a Cataclysm by weapon, spelled as in game/Data/WeaponSkills.csv, and one basic attack for each weapon.

A picture's file name is the skill's name in small letters, without apostrophes, `_` for a blank: Butcher's Bill is butchers_bill.png.
"""

SKILLS = {
    "Demonic": {
        "Dagger": ("Slipstream", "Emberpierce", "Everywhere at Once", "Ashwalk", "Echo"),
        "Warhammer": ("Groundbreaker", "Molten Crush", "Break the World", "Crater", "Upthrust"),
        "Axe": ("Butcher's Heat", "Carom", "Butcher's Bill", "Emberhaul", "Harrower"),
        "Fist": ("Martyr's Ember", "Searing Hook", "Living Pyre", "Cinder Rush", "Blood Pyre"),
        "Greataxe": ("Burning Wrath", "Molten Cleave", "Pyroclasm", "Infernal Plunge", "Emberhurl"),
        "Greatsword": ("Unbroken", "Backswing", "The Whole Weight", "Inexorable", "Buried Fire"),
        "Spear": ("Impale", "Nail Down", "Skewer", "Held Fast", "Thicket"),
        "Staff": ("Quarry", "Compel", "Subjugate", "Vesselstep", "Summon Imp"),
        "Sword": ("Ashen Edge", "Quench", "Extinction", "Flashpoint", "Touch Off"),
        "Wand": ("Hex of Cinders", "Malefice", "Anathema", "Foul Wake", "Whisper of Madness"),
        "Whip": ("Coil of Embers", "Searing Lash", "The Gathering", "Reel", "Tether"),
        "All": ("Conflagration",),
    },
    "Death": {"All": ("Pall of Ending",)},
}
#: Weapons with a picture of their basic attack.
BASIC = ("Dagger", "Warhammer", "Axe", "Fist", "Greataxe", "Greatsword", "Spear", "Staff", "Sword", "Wand", "Whip")


def file_name(skill):
    return skill.lower().replace("'", "").replace(" ", "_")


def all_names():
    return tuple(file_name(k) for weapons in SKILLS.values() for skills in weapons.values() for k in skills) + tuple(f"basic_{k.lower()}" for k in BASIC)
