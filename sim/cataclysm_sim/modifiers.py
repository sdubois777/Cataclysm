"""Dungeon modifiers, a copy of `game/Data/DungeonModifiers.csv`.

Each entry is (name, score). The sheet's 'Weight' column is used as the
modifier's score, which feeds straight into calculateScores' modifierScore.

THIS IS A COPY AND IT DRIFTED. It held 116 rows against the data file's 117
from issue #504 until issue #1282, missing the Corrupted Stalker, and nothing
compared the two. `tools/tests/test_dungeon_modifier_port.py` now does, in the
shape of the four guards that already existed for the power model, the day
clock, the surge scheduler and the empire map. Add a row here and to the data
file together, or that guard fails.

THE WEIGHT COLUMN IS A DANGER SCORE, higher being more dangerous, which is what
this module has always consumed it as. Settled by issue #1298 after the project
owner delegated it. `game/Source/Cataclysm/Data/CataclysmDataRows.h` described it
as "Selection weight. Higher is more common." and is corrected; it never read the
field to decide how often a modifier appears, so nothing behaved on the wrong
reading. See docs/DECISIONS.md, "The dungeon modifier Weight column is a danger
score".
"""

from __future__ import annotations

#: The Cataclysm Type meaning "every Cataclysm draws this", rather than one.
#: `tools/generate_datatables.py` already lists it in its own CATACLYSM_TYPES,
#: and ten enemy modifiers use it the same way. The project owner chose it for
#: the Corrupted Stalker on 2026-08-14 -- see docs/DECISIONS.md, "The Corrupted
#: Stalker is a Generic dungeon modifier at weight 20".
GENERIC = "Generic"

MODIFIERS: dict[str, list[tuple[str, float]]] = {
    'Celestial': [
        ('Edict of Silence', 20),
        ('Edict of Temperance', 20),
        ('Divine Resurgence', 15),
        ('Edict of Abstinence', 15),
        ('Edict of Humility', 15),
        ('Edict of Patience', 15),
        ('Edict of Vigil', 15),
        ('Eternal Chorus', 15),
        ('Forced Tithes', 15),
        ('Holy Repercussions', 15),
        ('Sanctioned Passage', 15),
        ('Angelic Wardens', 10),
        ('Divine Wrath', 10),
        ('Edict of Stillness', 10),
        ('Hallowed Groundfall', 10),
        ('Heaven’s Quake', 10),
        ('Lightforged Walls', 10),
        ('Trial of Endurance', 10),
        ('Golden Spires', 5),
        ('Judgment Zones', 5),
        ('Wings of the Host', 5),
    ],
    'Chaos': [
        ('Fragmented Reality', 20),
        ('Reality Twister', 20),
        ('Chaos Touched', 15),
        ('Rule of Chaos', 15),
        ('Unstable Portal', 15),
        ('Chaotic Loot', 10),
        ("Pandora's Box", 10),
        ('Trick or Treat', 10),
        ('Unstable Dimensions', 10),
        ('Volatile Evolution', 10),
        ('Wild Magic', 10),
        ('Echo Chamber', 5),
        ('Illusory Enemies', 5),
        ('Reality Rifts', 5),
        ('The Labrynth', 5),
    ],
    'Death': [
        ('The Reaper', 20),
        ('Echoes of the Past', 15),
        ('Mortal Decay', 15),
        ('Dead Rising', 10),
        ("Death's Embrace", 10),
        ('Dirge Resonance', 10),
        ('Grave Tide', 10),
        ('Necrotic Bloom', 10),
        ('Necrotic Ground', 10),
        ('Obsidian Sarcophagi', 10),
        ('Soul Chains', 10),
        ('Vengful Wraiths', 10),
        ('Cryptquake', 5),
        ('Funereal Procession', 5),
        ('Grim Totems', 5),
    ],
    'Demonic': [
        ('Blood Bond', 20),
        ('Brand of the Aggressor', 20),
        ('Blood Altar', 15),
        ('Abyssal Rifts', 10),
        ('Blood Gates', 10),
        ('Demonic Guide', 10),
        ('Hellfire', 10),
        ('Infernal Beacons', 10),
        ('Infernal Rain', 10),
        ('Infernal Seals', 10),
        ('Soul Harvest', 10),
        ('Blood Price', 5),
        ('Demon Prince', 5),
        ('Pact of Temptation', 5),
    ],
    'Famine': [
        ('Hard Mode', 20),
        ('Starvation', 20),
        ('Dehydration', 15),
        ('Ravenous Hoard', 15),
        ('Scarcity', 15),
        ('Wasting Sickness', 15),
        ('Desperate Measures', 10),
        ('Diminishing Returns', 10),
        ('Famished Beasts', 10),
        ('Starvation Curse', 10),
        ('Suffering Aura', 10),
        ('Swarm of Locusts', 10),
        ('Luxury Hoarders', 5),
        ('Recession', 5),
        ('Withered Ground', 5),
    ],
    # One row, and the only Generic dungeon modifier. No Cataclysm draws it:
    # `pool_for` below leaves it out, and `Simulation._carries_the_corrupted_
    # stalker` grants it outside the slots.
    'Generic': [
        ('Corrupted Stalker', 20),
    ],
    'Pestilence': [
        ('Plague Convergence', 20),
        ('Infection Bloom', 15),
        ('The Plaguebearer', 15),
        ('Carrion Feast', 10),
        ('Contagious Touch', 10),
        ('Epidemic', 10),
        ('Infested Veins', 10),
        ('Leech Spores', 10),
        ('Pestilent Empowerment', 10),
        ('Plague Harbingers', 10),
        ('Raw Sewage', 10),
        ('Spore Clouds', 10),
        ('Fungal Overgrowth', 5),
        ('Quarantine Breach', 5),
        ('The Infested Hoard', 5),
    ],
    'Void': [
        ('The Blackest Shadow', 20),
        ('Those in the Dark', 20),
        ('Insanity Bursts', 15),
        ('Shadowy Enemies', 15),
        ('Singularity Wells', 15),
        ("The Nihil's Embrace", 15),
        ('Anti-Magic Zones', 10),
        ('Mind-Shattering Illusions', 10),
        ('Nothing Is Forgotten', 10),
        ('Portal Unleashing', 10),
        ('Void Parasite', 10),
        ('Grasping Tentacles', 5),
    ],
    'War': [
        ('Supply Lines', 20),
        ('Battlefield Relics', 10),
        ('Siege Lines', 10),
        ('Blood Debt', 10),
        ('Blood-Forged Champions', 10),
        ('Field Medic', 10),
        ('March of Progress', 10),
        ('Royal Guard', 10),
        ('War Banner', 10),
        ('Warzone Control Points', 10),
        ('Artillery Strike', 5),
        ("Commander's Aura", 5),
        ('Fog of War', 5),
        ('Forced March', 5),
        ('Morale Break', 5),
    ],
}

#: Every key of MODIFIERS, which INCLUDES `Generic`. That is not the roster of
#: eight Cataclysms a run picks from -- `config.CATACLYSM_ROSTER` is. Nothing
#: reads this today; it is kept because the data file has the same column.
CATACLYSM_TYPES = tuple(sorted(MODIFIERS))


def pool_for(active_types) -> list[tuple[str, float]]:
    """Every modifier the given Cataclysms can draw from.

    THE RULE LIVES HERE AND NOT IN ITS CALLERS. Issue #1282 is a table that
    drifted from its source because there were two copies of it; there were also
    two copies of this rule, in `engine.Simulation.__init__` and in
    `analyse_dungeons.pool_for`. One rule, one place -- which is why issue #1303
    was a one-function change.

    GENERIC MODIFIERS ARE NOT IN THIS POOL, ON PURPOSE. The project owner ruled
    on 2026-09-05 that the Corrupted Stalker, the only Generic dungeon modifier,
    is "granted separately" and does not compete for one of a dungeon's modifier
    slots. A dungeon carries one modifier per difficulty tier and draws them from
    here, so anything in here competes for a slot by construction.

    Issue #1282 put it in here, on the reading that "drawable by every
    Cataclysm" meant "in every pool". That reading was recorded as a reading
    rather than a decision, and issue #1303 is the owner rejecting it.

    IT IS GRANTED OUTSIDE THE POOL, since 2026-10-25 (issue #1308). What
    causes it to appear was decided by the project owner on 2026-09-05 and
    recorded on 2026-10-24: every dungeon has an independent 5% chance of
    carrying it, outside the modifier slots (`docs/DECISIONS.md`, "2026-09-05
    (recorded 2026-10-24) -- The Corrupted Stalker is granted by a flat 5%
    chance on any dungeon, outside the modifier slots", and Section VIII of
    `docs/Cataclysm_GDD_v2.md`). `Simulation._carries_the_corrupted_stalker`
    makes that roll, and `TuningConfig.corrupted_stalker_chance` is the 5%.

    WHEN THAT RULE ARRIVES IT MUST CARRY THE WEIGHT WITH IT. The same section
    says "Each dungeon modifier carries a weight, and the sum of the weights on
    a dungeon is the Modifier Score", so a separately granted Corrupted Stalker
    still adds its 20 to the dungeon it lands on. Granted separately is not
    granted weightlessly.
    """
    return [m for t in active_types for m in MODIFIERS.get(t, [])]


#: The Corrupted Stalker's row: its name and its weight, read from the table
#: rather than written again, so the weight it adds is the one the table holds.
CORRUPTED_STALKER: tuple[str, float] = MODIFIERS[GENERIC][0]

#: The Demonic Guide's name in Demonic's column, which a Rift at tier 1 never
#: draws (`TuningConfig.rift_without_the_guide_up_to_tier`). Checked against
#: the column here, so a renamed row stops the import rather than leaving the
#: exclusion matching nothing.
DEMONIC_GUIDE = 'Demonic Guide'
assert any(name == DEMONIC_GUIDE for name, _ in MODIFIERS['Demonic']), DEMONIC_GUIDE

#: The rows a Hollow never draws, since 2026-12-23: the first shuts the way
#: between its seals, the second opens chasms that would skip them, the third
#: has a cart to walk beside, which nobody can who holds a seal. And the Reaper:
#: the owner, 2026-12-27, "make it so the reaper can't spawn on the void quest
#: dungeons". The game's `UCataclysmDungeonModifierRules::HollowPoolFor`.
HOLLOW_NEVER_DRAWS = ('Lightforged Walls', 'Those in the Dark', 'Supply Lines',
                      'The Reaper')
assert any(name == HOLLOW_NEVER_DRAWS[0] for name, _ in MODIFIERS['Celestial'])
assert any(name == HOLLOW_NEVER_DRAWS[1] for name, _ in MODIFIERS['Void'])
assert any(name == HOLLOW_NEVER_DRAWS[2] for name, _ in MODIFIERS['War'])
assert any(name == HOLLOW_NEVER_DRAWS[3] for name, _ in MODIFIERS['Death'])

#: The rows the siege, War's Quest dungeon, never draws, since 2027-01-01: the
#: first four do nothing on War's battlefield, where all its floors are, and the
#: fifth opens chasms that would skip an army or a siege weapon. By Morale Break
#: soldiers flee and are gone, and only the dead may open the stairs of an army's
#: floor (the coordinator, 2027-01-01). The game's
#: `LeftOutOf(WarField)` and `UCataclysmDungeonModifierRules::SiegePoolFor`.
SIEGE_NEVER_DRAWS = ('Lightforged Walls', 'Fragmented Reality', 'Soul Chains',
                     'The Labrynth', 'Those in the Dark', 'Morale Break')
assert all(any(name == row for rows in MODIFIERS.values() for name, _ in rows)
           for row in SIEGE_NEVER_DRAWS)

#: The rows a Horde never draws: the first five need a floor made of halls
#: (2026-12-24), and the others need a way to go, stairs, or a last wave that can
#: be killed to the last enemy, none of which its one arena of waves has. The
#: owner, 2026-12-27, of Supply Lines, Blood Bond and the Demonic Guide:
#: "shouldn't spawn in horde dungeons". The game's
#: `UCataclysmDungeonModifierRules::RowsAHordeNeverHas`, in its order. A
#: Cataclysm dungeon draws none at all: its boss's arenas hold no modifier.
HORDE_NEVER_DRAWS = ('Lightforged Walls', 'Fragmented Reality', 'Soul Chains',
                     'The Labrynth', 'Siege Lines',
                     'Supply Lines', 'Demonic Guide', 'Funereal Procession',
                     'Blood Bond', 'Blood Gates', 'Infernal Seals',
                     'Sanctioned Passage', 'Unstable Portal', 'Abyssal Rifts',
                     'Those in the Dark', 'Trial of Endurance',
                     'Plague Convergence')
assert all(any(name == row for column in MODIFIERS.values() for name, _ in column)
           for row in HORDE_NEVER_DRAWS)
