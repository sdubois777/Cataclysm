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
    "Death": {
        "Sword": ("Cold Blood", "Mercy Stroke", "Danse Macabre", "Pale Stride", "Death Warrant"),
        "Greatsword": ("Grave Muster", "Gravebell", "Barrow Guard", "Barrow Leap", "Wailing Host"),
        "Dagger": ("Grave Shroud", "Gravepoint", "Reaping Hour", "Veilstep", "Wraith Knife"),
        "Fist": ("Hemlock", "Gravetouch", "Quietus", "Severing Rush", "Nightshade"),
        "Greataxe": ("Death Rattle", "Grim Swath", "Exhume", "Open Grave", "Shallow Graves"),
        "Spear": ("Grim Reach", "Reaping Arc", "Pale Rider", "Pale Vault", "Soul Lance"),
        "Staff": ("Grasping Dead", "Marrow Lance", "Bone Choir", "Wraithwalk", "Grave Mouth"),
        "Wand": ("Soul Snare", "Hungering Soul", "Requiem", "Grave Return", "Restless Spirits"),
        "Whip": ("Death Grip", "Soul Lash", "Last Toll", "Soul Herd", "Gallows Chain"),
        "Crossbow": ("Carrion Crows", "Coffin Nail", "None Spared", "Parting Shot", "Effigy"),
        "All": ("Pall of Ending",),
    },
    "Void": {
        "Greatsword": ("Swallowed Light", "Erasure", "Collapse", "Fall Inward", "Dark Star"),
        "Dagger": ("Hollow Edge", "Absent Cut", "Under Its Skin", "Slip Out", "Trade Places"),
        "Spear": ("Long Dark", "Lance of Nothing", "Axis", "Vanishing Point", "Anchor"),
        "Fist": ("Appetite", "Beckon", "Swallow", "Pounce", "Rip Away"),
        "Wand": ("Unmaking", "Null Bolt", "Silence", "Step Between", "Dread Whisper"),
        "Staff": ("Gravity Well", "Crush", "No Way Out", "Fold Space", "Shard Rain"),
        "Whip": ("Grasping Dark", "Crack Together", "Many Arms", "Dragged Under", "Snatch"),
        "Warhammer": ("Weight", "Fault", "Fallen Moon", "Gravity Drop", "Dent"),
        "All": ("Feeding Dark",),
    },
    "War": {
        "Sword": ("Combat Stance", "Rending Strike", "Bladestorm", "Lunge", "Skirmish"),
        "Greatsword": ("War Shout", "Executioner's Arc", "Warlord's Decree", "Leaping Cleave", "Sundering Throw"),
        "Shield": ("Braced Guard", "Shield Bash", "Fortress", "Shield Charge", "Shield Wall"),
        "Axe": ("Battle Rage", "Cleaving Blow", "Skull Splitter", "Headlong Charge", "Thrown Axe"),
        "Greataxe": ("Blood Frenzy", "Sundering Arc", "Annihilator", "Savage Leap", "Spinning Axe"),
        "Warhammer": ("Warcry", "Earthquake", "Worldbreaker", "Shockwave Leap", "Catapult Stone"),
        "Spear": ("Phalanx Stance", "Impaler", "Iron Fortress", "Cavalry Charge", "Ballista"),
        "Dagger": ("Smoke Bomb", "Gut Wire", "Death by a Thousand Cuts", "Vanishing Trap", "Proximity Mine"),
        "Whip": ("Entangle", "Flaying Lash", "Whirlwind of Steel", "Whip Swing", "Snare Line"),
        "Crossbow": ("Suppressing Fire", "Armor Piercing Bolt", "Artillery Barrage", "Grapple", "Bolt Turret"),
        "2H Crossbow": ("Fortify", "Siege Bolt", "Artillery Strike", "Recoil Dash", "Bolt Trap"),
        "Fist": ("Iron Skin", "Haymaker", "Unchained Fury", "Bull Rush", "Bolas"),
        "All": ("Blood and Iron",),
    },
}
#: The twelve of the first sheet, which `skillpic_sheet.py` puts together.
SAMPLE = ("slipstream", "emberpierce", "everywhere_at_once", "ashwalk", "echo", "pall_of_ending", "groundbreaker", "molten_crush", "break_the_world", "crater", "upthrust", "conflagration")
#: Weapons with a picture of their basic attack.
BASIC = ("Dagger", "Warhammer", "Axe", "Fist", "Greataxe", "Greatsword", "Spear", "Staff", "Sword", "Wand", "Whip", "Crossbow", "2H Crossbow")


def file_name(skill):
    return skill.lower().replace("'", "").replace(" ", "_")


def all_names():
    return tuple(file_name(k) for weapons in SKILLS.values() for skills in weapons.values() for k in skills) + tuple(f"basic_{file_name(k)}" for k in BASIC)
