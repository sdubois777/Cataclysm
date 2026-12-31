"""A full stat block for every enemy, from its rarity and its archetype.

WHAT THIS IS FOR. `scoring.py` gives every enemy a Power Score, and that score is
authoritative and verified. It is a power RATING: nothing in it says how much
health an enemy has, how hard it hits, how often, or what it resists. Issue #97.

I checked the separate DungeonSimulator repository, where the scoring model
lives, across its whole history. It has never contained a damage or health number
in any commit, so there was nothing to port.

TWO LAYERS, AND THEY OWN DIFFERENT THINGS.

    RARITY scales magnitude, and nothing else.
        health, damage, armor, energy shield
        A Legendary Imp is a bigger Imp. It is not a different creature: it does
        not start critting more, resisting more, or moving differently.

    ARCHETYPE supplies the profile, and it does not change with rarity.
        attack interval, critical strike chance and multiplier, movement speed,
        evasion, energy shield as a fraction of health, resistances, and the
        multipliers that say how big this kind of thing is relative to average
        The Imp is fast whether it is Common or Legendary. The Corrupted
        Sentinel never moves. The Brute is always heavily armoured.

AN ENEMY HAS ONE RESISTANCE, APPLIED TO ALL INCOMING DAMAGE. It is not eight
figures, one per damage type.

A version of this file gave every enemy a profile across the eight damage types,
resisting some and taking extra from others. The project owner removed it, and
the reason is that player damage is ADAPTIVE: a weapon deals one damage number
rather than eight separate pools, because a weapon carrying eight damage types
would be unworkable to calculate. Once player damage adapts, an enemy's per-type
profile stops changing any outcome, so it is authoring work that buys nothing.

The player still has all eight resistances DEFENSIVELY. That is unchanged and
unrelated: eight Cataclysms attack the player, so the player needs eight
resistances. It is only the enemy side that collapses to one number.

An earlier version of this file put attack interval, criticals, movement and
resistance on the RARITY, which said a Cataclysm Boss winds up more slowly than
a Common enemy purely because it is rarer. That is a statement about what kind of
creature it is, so it belongs to the archetype. The project owner pointed this
out and it is now the other way round.

WHY THERE IS NO ENEMY PENETRATION HERE. An earlier version gave each rarity a
penetration figure so that over-capping resistance would be worth something.
`combat.py` already does that job, through Overwhelm: an enemy above the player's
Power Score strips the player's mitigation in proportion to the gap, and because
`scoring.RARITY_WEIGHTS` already spaces the rarities apart in score, that
produces a rarity ladder by itself. Measured at tier 8 against a player at the
tier's maximum score, Overwhelm strips 8.9% from a Common enemy and 21.4% from a
Cataclysm Boss. The hard-coded figures were a second copy of the same mechanic at
roughly double the size.

Overwhelm is the better of the two for two reasons. It responds to the player's
own power, so out-gearing the content shrinks it, where a fixed per-rarity number
punishes forever. And it strips ALL mitigation rather than only resistance, so an
armour or block or evasion build cannot sidestep it.

Over-capping resistance keeps its purpose under Overwhelm, and gets a cleaner
one: resistance above the 70% cap is exactly the headroom that Overwhelm eats
into. The player's own offensive Penetration stat is untouched by any of this.

ONE THING HERE IS FITTED TO THE PLAYER: ENEMY DAMAGE. Issue #108. Everything
else is set on the enemy's own terms and the player follows, which is the
ordering the project owner asked for. Damage cannot be, because it only means
something against what a character can survive, and that is four multiplying
mitigation layers deep. `reference_build.py` assembles a real geared character
and `tests/test_survivability.py` measures the two damage constants against it.

WHAT THIS DOES NOT COVER. Enemy abilities. The Hellhound's fire trail, the
Brute's stomp stun, the Gatekeeper's phases and the Abyssal Warden's ring are
behaviour, not statistics. They belong with the enemy design work in issues #29
and #39. This is the stat block each of them stands on. `enemy_abilities.py` is
where that behaviour goes as it is designed, one enemy at a time; six of the
seven are filled in and only the Gatekeeper (#354) is left.

THIS PARAGRAPH USED TO NAME THE ABYSSAL WARDEN'S POSITIONAL WEAK POINTS. The
project owner ruled them out on 2026-08-09 -- "we don't do positional weak
points. That's too tedious in a diablo like arpg" -- and nothing in the project
ever implemented damage that varies by where a creature is hit. What that
creature does instead is designed in `enemy_abilities.py` under issue #353.

ONE FIELD HERE IS A BODY MEASUREMENT RATHER THAN A COMBAT STATISTIC.
`body_radius` says how wide the creature is, and it exists because how many of a
swarm can stand around one player at once is a geometry question, not a combat
one. It lives here because it is fixed per archetype exactly like movement speed
and attack interval are.

EVERY DEFENSIVE LAYER LEAVES THIS FILE THROUGH `defender_for`, AND THAT IS THE
POINT OF IT. Until issue #481 there was no route at all: an enemy's armour,
evasion and energy shield were computed here, exported to
`game/Data/EnemyArchetypes.csv`, written onto engine attributes, checked for
sanity by the tests, and then consumed by no arithmetic anywhere, because nothing
in `sim/` ever built a `damage.Defender` from an `EnemyStats`. Only resistance
was applied, so "damage needed to kill" understated by 48% against the Abyssal
Warden and by 56% against the Gatekeeper.

`defender_for` is that route. `EnemyStats.damage_taken_fraction` resolves a probe
hit through `damage.resolve` against it, so it runs the same steps in the same
order as the player's side and as `UCataclysmDamageCalculation::Resolve` in the
engine. A defensive layer added to enemies later is wired in `defender_for` alone
and every figure downstream picks it up. Adding it to `EnemyStats` and not to
`defender_for` puts it back on the dead path.

THE ENGINE HAS ONE STEP THIS MODEL DOES NOT, AND LEAVING IT OUT IS DELIBERATE.
Issue #1026 gave the game a `damage_taken` stat, a ninth step sitting between flat
damage reduction and the mana step. Nothing in `sim/` can supply it: it comes from
passive tree nodes, and no passive tree exists here. A parameter that is always
100 would move no figure in any sweep and would have to be threaded through every
caller. If a class base or an affix ever grants it, it belongs in
`damage.resolve` beside the other layers and this note should go.

AN ENEMY HAS FOUR LAYERS AND THAT IS THE ANSWER, NOT A GAP. Evasion, armour,
resistance and an energy shield. Issue #488 asked for the two the player has and
an enemy does not -- block chance and flat damage reduction -- and was answered
no on 2026-08-17. The reasoning is in `docs/DECISIONS.md`; the short form is that
an enemy holds ONE untyped resistance, so step 4 already multiplies every hit by
`(1 - resistance/100)`, and a flat damage reduction at step 5 is the same
arithmetic with the player's penetration no longer biting it. Enemy block would
be the first enemy layer with no player answer at all, since block applies to
area damage and area damage is what the design names as evasion's answer.

Where an enemy needs to stop more, the answer is its resistance or its armour
share, which are the same arithmetic with a counter attached -- or a conditional
modifier, which is issue #674.

THERE IS A CEILING ON WHAT THOSE LAYERS MAY STOP TOGETHER, and it is a rule
about the combination rather than about any one of them. `ENEMY_MITIGATION_CEILING`
below is 89% of a hit, which is what a geared player stops, and
`_check_no_enemy_can_become_immune` holds every archetype under it. The per-field
caps cannot do that job: armour caps at 75% and resistance at 70%, so those two
alone reach 92.5% stopped with neither over its own limit. Until issue #483 the
check inspected `resistance` and nothing else, under a docstring saying it
checked the combination.
"""

from __future__ import annotations

from dataclasses import dataclass, replace

from . import damage, scoring
from .character import DAMAGE_TYPES

# --------------------------------------------------------------------------
# The rarity ladder: magnitude only
# --------------------------------------------------------------------------

#: In order, and matching `scoring.RARITY_WEIGHTS`, which is the authoritative
#: list. Note it has Herald and Cataclysm Boss and no Rare; the design document's
#: list is the superseded one. See issue #30.
RARITY_ORDER = ("Common", "Elite", "Legendary", "Herald", "Boss",
                "Cataclysm Boss")


def rarity_step(rarity: str) -> int:
    """How far above Common a rarity sits. Common is 0, Cataclysm Boss is 5."""
    if rarity not in RARITY_ORDER:
        raise ValueError(
            f"unknown rarity {rarity!r}; expected one of {list(RARITY_ORDER)}")
    return RARITY_ORDER.index(rarity)


#: HOW COMMON EACH RARITY IS AMONG THE ENEMIES ON ONE DUNGEON FLOOR, ITS OWN TABLE SINCE 2026-12-02 (issue #3047).
#:
#: THE OWNER, 2026-12-02: "Bosses should only appear at the end of every dungeon, or in the case of Elite dungeons, in a
#: boss room at the end of every floor guarding the stairs." So the Boss rung is never rolled, as Cataclysm Boss was
#: not: it is placed, at a floor's exit. Its 0.01 went to Herald and 0.01 came from Common, which keeps the average
#: rarity weight of a rolled creature where it was, 0.034 of a tier width (0.2 x 0.05 + 0.15 x 0.1 + 0.06 x 0.15), so a
#: floor's danger does not move. The coordinating session accepted these figures on 2026-12-02.
#:
#: UNTIL THEN THE SPAWN MIX WAS `scoring.DUNGEON_SCORE_MIX`, the Dungeon Score's weights. That mix is a port of the
#: private DungeonSimulator and is not edited here, so the Dungeon Score keeps it, Boss 0.01 included, and the two
#: tables now differ on purpose. `game/Data/EnemyRarities.csv`'s SpawnWeight column is generated from this one.
SPAWN_WEIGHTS: dict[str, float] = {
    "Common": 0.59,
    "Elite": 0.2,
    "Legendary": 0.15,
    "Herald": 0.06,
    "Boss": 0.0,
    "Cataclysm Boss": 0.0,
}


def spawn_weight(rarity: str) -> float:
    """How common this rarity is among the enemies on one dungeon floor: `SPAWN_WEIGHTS`.

    A BOSS AND A CATACLYSM BOSS HAVE WEIGHT ZERO AND ARE NOT ROLLED. Each is placed: the Boss at a floor's exit where
    the floor has one (issue #3047), the Cataclysm Boss once at the end of a Cataclysm dungeon.

    ISSUE #508 WAS FILED SAYING THESE WEIGHTS "DO NOT EXIST ANYWHERE". They did, as the Dungeon Score's mix; what did
    not exist was any way for the engine to read them, which the SpawnWeight column on `game/Data/EnemyRarities.csv`
    is. Since issue #3047 they are their own table.

    Raises for a name that is not a rarity at all, because that is a typo rather than a rarity that never spawns.
    """
    if rarity not in RARITY_ORDER:
        raise ValueError(
            f"unknown rarity {rarity!r}; expected one of {list(RARITY_ORDER)}")
    return SPAWN_WEIGHTS[rarity]


#: The first rung of the ladder that is a boss for the anti-stun-lock rule "a
#: boss cannot be stunned at all", section VI of the design document. Boss and
#: Cataclysm Boss are above the line; Herald -- the Abyssal Warden's reference
#: rarity, a mini-boss -- is deliberately below it.
FIRST_BOSS_RARITY = "Boss"


def is_boss_rarity(rarity: str) -> bool:
    """Whether the anti-stun-lock boss rule applies at this rarity.

    DERIVED FROM RARITY, NOT DECLARED PER ENEMY, and that is the decision
    rather than a convenience: the enemy generator assigns each enemy a rarity
    from the pool weights anyway, so boss-ness follows from what it already
    sets and there is no second flag to forget. Decided by the project owner on
    2026-08-10; `docs/DECISIONS.md` records it. The engine copy is
    `ACataclysmEnemyCharacter::IsBoss`, whose `FirstBossRarityStep` a test in
    `tools/tests/test_enemy_tables_match_the_model.py` pins to this ladder.
    `damage.py` consumes the answer through `Defender.is_boss`.
    """
    return rarity_step(rarity) >= rarity_step(FIRST_BOSS_RARITY)


#: Health as a fraction of score for an average Common enemy, multiplied per step
#: of rarity. 1.85 per step takes a Cataclysm Boss to roughly 21 times a Common
#: enemy's health, which is what makes a boss fight last rather than a boss
#: simply hit harder.
HEALTH_AT_COMMON = 0.50
HEALTH_PER_STEP = 1.85

#: Damage. These two are the ONE PLACE in this file fitted to the player rather
#: than set on the enemy's own terms, and that is deliberate. Issue #108.
#:
#: WHY THIS ONE IS DIFFERENT. Enemy health is set freely and the damage a player
#: needs follows from it, which is the ordering the project owner asked for.
#: Enemy damage has no such freedom: it only means anything against what a player
#: can survive, and a player's survivability is four mitigation layers deep. A
#: geared character at tier 8 takes about a tenth of what is thrown at them --
#: 53% off from armour, 70% resistance, 28% block chance, 16% flat reduction --
#: so a figure chosen without reference to that is a figure chosen against
#: nothing.
#:
#: WHAT THEY WERE, AND WHY THEY MOVED. 0.09 and 1.55. Measured against the
#: reference build in `reference_build.py`, that left an average Common enemy
#: needing 176 hits to kill a geared character where the project owner had asked
#: for 8 to 10, while the Cataclysm Boss needed 8. Trash and elites did nothing
#: at all.
#:
#: 0.65 and 1.40 were solved for two targets against that same build: an average
#: Common enemy is a threat in a pack rather than alone, and the Gatekeeper kills
#: in a couple of hits. The growth per step falls from 1.55 to 1.40 because
#: raising the floor without lowering the slope would have made the boss a
#: guaranteed one-shot.
#:
#: The rarest enemies are MORE frightening than before, not less, even though the
#: growth rate fell: what a player feels is hits survived, and the Gatekeeper went
#: from 8 to about 2 while a Common enemy went from 176 to about 25.
#:
#: `sim/tests/test_survivability.py` measures all of this, so these two numbers
#: cannot drift from the mitigation they were fitted against.
DAMAGE_AT_COMMON = 0.65
DAMAGE_PER_STEP = 1.40

#: Armour. Unlike the two above, an average enemy carries a little of this and a
#: Common enemy is no longer automatically unarmoured -- a Common Brute is
#: described in the design as heavily armoured, and that is the archetype's call
#: to make, not the rarity's. An archetype with no armour sets its share to zero.
ARMOR_AT_COMMON = 0.10
ARMOR_PER_STEP = 1.35

#: How much bigger a creature is than a Common one, so a player can tell what
#: they are facing before it hits them. Issue #849.
#:
#: A FIFTH BIGGER EACH STEP, decided by the project owner on 2026-08-23.
#: Unlike the three stats above this is not a share of anything: a Common is
#: 1.0 and every rung multiplies that.
#:
#: IT WAS HALF AS BIG AGAIN A STEP UNTIL ISSUE #885. The project owner played
#: that version and said it was far too much. 20% is also where the genre
#: sits: issue #849 recorded, before the first version was built, that
#: Diablo IV and Last Epoch scale rare and champion enemies by ten to thirty
#: per cent a rung and keep dramatic size for actual bosses. 50% a step was
#: above that range at every rung and 20% is inside it. That range is the
#: issue's own claim and carries no source; see `docs/DECISIONS.md`.
#:
#: IT COMPOUNDS, AND THAT WAS CHECKED AGAINST THE DUNGEON RATHER THAN
#: ASSUMED. A creature's body is 96 cm across, the narrowest corridor the
#: floor generator will build is two 400 cm cells, and the player is 84 cm
#: wide. So the question is whether a player can get past one:
#:
#:     Common          1.00      96 cm    passable
#:     Elite           1.20     115 cm    passable
#:     Legendary       1.44     138 cm    passable
#:     Herald          1.73     166 cm    passable
#:     Boss            2.07     199 cm    passable
#:     Cataclysm Boss  2.49     239 cm    passable, 477 cm to spare
#:
#: EVERY RUNG FITS NOW, INCLUDING THE TOP ONE, and that is what changed here.
#: At 1.50 a step a Cataclysm Boss was 729 cm and did not fit at all. What
#: made that safe was its spawn weight of zero: it is placed in its own final
#: arena at the end of its dungeon rather than rolled onto a floor, which is
#: the project owner's answer of 2026-08-23. That is still the design and
#: `spawn_weight` still gives that rung zero. The size rule no longer leans
#: on it.
#:
#: THE GUARD THAT HELD THE TWO TOGETHER STAYS, and it is still worth having.
#: `tools/tests/test_rarity_scaling_matches_the_model.py` says any rung too
#: wide for the narrowest corridor beside a player must have a spawn weight
#: of zero. Today it has room to spare rather than nothing to catch, so it
#: fails if this constant is raised far enough to trap a player again.
#:
#: WRITTEN AS A GROWTH RATE HERE AND EXPANDED IN THE CSV, matching the three
#: above, so reading a creature's size at run time is a table lookup rather
#: than an exponent.
BODY_SCALE_AT_COMMON = 1.0
BODY_SCALE_PER_STEP = 1.20

#: WHAT EVERY CREATURE'S HEALTH AND DAMAGE ARE MULTIPLIED BY AT EACH DIFFICULTY TIER, tier 1 first, since
#: issue #2884: the enemy rebalance that ships with the whole-number affix ranges of issue #2883, so the
#: reference character re-fitted under the new affixes (`reference_build.py`) meets each tier as today's met it.
#:
#: HEALTH: each tier's factor is the reference character's damage per non-critical hit under the new affixes over
#: the old (`player_damage.damage_per_hit`), so an average Common takes as many hits as before at every tier, and
#: the damage target of 2 non-critical hits at tier 8 ("The Damage Target") holds within its 5%.
#: DAMAGE: each tier's factor is the tier's reference character's effective health (`fight.reference_player`:
#: health over the share of a hit that lands) under the new affixes over the old, so every creature takes as many
#: hits to kill it as before; at tier 8 that is the #108 fit re-solved (the Gatekeeper in 2, an Imp in 60).
#: FITTED TO THE RE-FIT WITH ITS 13 FREED SUFFIX SLOTS EMPTY, by the project owner's ruling on issue #2884,
#: 2026-11-24: "A middle build (Recommended)". Re-fitted on development db7427d7a on 2026-11-25 and unchanged.
#: TIER 1 IS 1.00 IN BOTH, deliberately: tier 1's damage is fitted to the starting character (#2749: no affixes, a
#: gear-level-0 Greataxe), which the affix change does not touch, so its ring scales and the opening guards stand.
#: `sim/analyse_enemy_rebalance_2884.py` on `analysis/enemy-rebalance-2884` measured every figure. The game holds
#: the same two tables beside `UCataclysmEnemyScore::DamageScale`; `tools/tests/test_enemy_rebalance_port.py` holds
#: them equal.
#: TIER 2'S STAYS 1.16 AFTER THE TIER 2 CURVE OF 2026-12-19 (`docs/DECISIONS.md`): no raise above it kept the tier 1
#: boss-beater's deaths per dungeon on tier 2's opening dungeons at the 0.13 the coordinating session ruled.
HEALTH_FACTOR_BY_TIER: tuple[float, ...] = (1.00, 1.16, 1.28, 1.29, 1.31, 1.42, 1.42, 1.44)
DAMAGE_FACTOR_BY_TIER: tuple[float, ...] = (1.00, 1.84, 2.52, 2.95, 3.65, 4.75, 5.12, 5.73)


def rebalance_factors(tier: int) -> tuple[float, float]:
    """The health and damage factors of issue #2884 at a difficulty tier, held to tiers 1 to 8."""
    held = min(max(int(tier), 1), len(HEALTH_FACTOR_BY_TIER))
    return HEALTH_FACTOR_BY_TIER[held - 1], DAMAGE_FACTOR_BY_TIER[held - 1]


# --------------------------------------------------------------------------
# Archetypes: what KIND of thing the enemy is
# --------------------------------------------------------------------------

@dataclass(frozen=True)
class Archetype:
    """One kind of enemy. Rarity scales this; it does not reshape it."""

    name: str
    role: str

    #: Which Cataclysm this enemy belongs to. Also the damage type it deals: the
    #: design gives each Cataclysm one damage type and its enemies use it.
    cataclysm: str = "Demonic"

    # How big this kind of thing is, relative to an average enemy of its rarity.
    health_share: float = 1.0
    damage_share: float = 1.0
    armor_share: float = 1.0

    # The profile. Fixed: the same at every rarity.
    attack_interval: float = 1.5      # seconds between attacks
    crit_chance: float = 5.0          # percent
    crit_multiplier: float = 150.0    # percent
    move_speed: float = 4.5           # metres per second
    evasion: float = 0.0              # percent, direct attacks only

    #: How fast it moves once it has noticed the player, in metres per second.
    #: Zero means it uses `move_speed` in both states, which is what every
    #: enemy but the Brute and the Hellhound does.
    #:
    #: A SECOND SPEED IS ORDINARY, not an invention for one creature. Diablo II
    #: gives every monster both a `Velocity` and a `Runvelocity` column in
    #: `monstats.txt`. A creature that patrols at one pace and commits at
    #: another is the normal shape; one pace for both is the special case.
    #:
    #: IT ALSO DECIDES WHETHER THE PLAYER CAN DISENGAGE, which is why it is a
    #: design figure and not an engine tuning value. Player movement is 3.5,
    #: 4.0 and 4.6 metres per second across the three Demonic classes, so a
    #: chase speed above 4.6 means no class can break away and the fight is
    #: mandatory once noticed.
    chase_speed: float = 0.0
    energy_shield_fraction: float = 0.0   # of this enemy's health

    #: How wide the creature's body is, as a radius in metres. It decides how
    #: many of this kind can stand around one player at once, which is the whole
    #: of the Imp's design: see `enemy_abilities.ring_capacity`.
    #:
    #: The default is 0.48 because that is `EnemyCapsuleRadius` in
    #: `game/Source/Cataclysm/Character/CataclysmEnemyCharacter.cpp`, which every
    #: enemy uses today. An archetype that has not had its own figure decided
    #: keeps that one, so nothing changes for the six enemies whose design issues
    #: are still open (#349 to #354).
    body_radius: float = 0.48

    #: How fast it can turn on the spot, in degrees per second. It is what
    #: decides whether a creature can be got behind, which is the whole of what
    #: the design means by "can be outmanoeuvred".
    #:
    #: The default is 480 because that is the `RotationRate` yaw every enemy is
    #: constructed with in
    #: `game/Source/Cataclysm/Character/CataclysmEnemyCharacter.cpp`. An
    #: archetype that has not had its own figure decided keeps that one.
    turn_rate_degrees: float = 480.0

    #: Percent of all incoming damage resisted, whatever its type. One figure,
    #: not eight: see the note at the top of this file. A negative value would
    #: mean the creature takes extra damage from everything, which is legal and
    #: currently unused.
    resistance: float = 0.0

    @property
    def damage_type(self) -> str:
        """What this enemy deals. The same as its Cataclysm, by design.

        This still matters, because it says which of the PLAYER's eight
        resistances applies to being hit by it.
        """
        return self.cataclysm


#: The abstract average enemy. Not a creature anyone fights: it exists so the
#: rarity ladder can be read on its own, with every archetype multiplier at 1 and
#: no thematic resistances. Every table in this file that shows "the rarity base
#: class" is showing this archetype at each rarity.
BASELINE = Archetype(name="Baseline", role="The average enemy, for reading the "
                                           "rarity ladder on its own")

#: The seven Demonic Cataclysm enemies the design document names for the vertical
#: slice, Death's first creature of its own, the Wraith (2026-11-26), and War's first
#: three (2026-12-10). The Demonic roles are quoted from the design document; the
#: numbers are this file's.
ARCHETYPES: dict[str, Archetype] = {
    a.name: a for a in (
        BASELINE,
        Archetype(
            name="Imp",
            role="Fast, swarming melee. Weak individually",
            health_share=0.35, damage_share=0.45, armor_share=0.0,
            attack_interval=0.9, move_speed=6.5, evasion=25.0,
            # None at all. Swarm fodder should die to whatever the player has.
            resistance=0.0,
            # The smallest body in the slice, and the same as the lesser imp
            # minion's capsule in game/Source/Cataclysm/AbilitySystem/
            # CataclysmMinion.cpp, because it is the same creature. At 0.30 m
            # exactly twenty fit within the Imp's reach, which is the pack size
            # the design document already commits to. Issue #348.
            body_radius=0.30,
        ),
        Archetype(
            name="Succubus",
            role="Ranged caster. A quick bolt every second",
            # A BOLT EVERY SECOND, AT THE SAME DAMAGE PER SECOND. Issue #2808, the
            # owner's requirement of 2026-11-21: "give those quick enemy ranged
            # attacks a 1 second cooldown. They should be a basic attack sort of
            # thing." The coordinating session ruled the damage per second held:
            # the share was 1.60 at 2.6 seconds, and 1.60 x 1.0 / 2.6 is 0.6154.
            # Its role said "Slow but powerful attacks" until then.
            health_share=0.60, damage_share=0.6154, armor_share=0.20,
            attack_interval=1.0, crit_chance=10.0, crit_multiplier=200.0,
            move_speed=3.5, evasion=10.0, energy_shield_fraction=0.50,
            # Little of its own. What keeps it alive is the shield.
            resistance=10.0,
        ),
        # DEATH'S CASTER, THE LICH, since 2026-11-26: the owner approved the
        # design ("I'm happy with those enemy designs") and it escorts one group
        # in four in Death dungeons in place of the Succubus. A slow skeletal
        # caster that holds at 8 metres and raises what the player just killed.
        # Figures from the approved design: health 1.6 (Sentinel 1.3, Brute
        # 2.2), damage 0.60 at 1.0 s (the Succubus's 0.6154), armour 0.5, a
        # shield of 30% of health from PoE 2's Desiccated Lich, resistance 25.
        # Evasion 0, a judgement: the design states none and a slow skeleton in
        # robes has no reason to dodge.
        Archetype(
            name="Lich",
            role="Slow caster that raises the fallen. A bolt every second",
            cataclysm="Death",
            health_share=1.60, damage_share=0.60, armor_share=0.50,
            attack_interval=1.0, crit_chance=10.0, crit_multiplier=200.0,
            move_speed=3.0, evasion=0.0, energy_shield_fraction=0.30,
            resistance=25.0,
        ),
        Archetype(
            name="Hellhound",
            role="Aggressive charger that leaves fire trails",
            health_share=0.75, damage_share=0.95, armor_share=0.30,
            attack_interval=1.1, crit_chance=15.0, crit_multiplier=175.0,
            # IT PROWLS AT 2.0 UNTIL IT HAS NOTICED SOMEBODY and runs at 7.5
            # from then on. Ruled by the coordinating session on 2026-12-24;
            # it ran at 7.5 in both states until then.
            move_speed=2.0, chase_speed=7.5, evasion=20.0,
            # A beast. Tougher than an Imp, and it relies on speed rather than
            # on soaking hits.
            resistance=10.0,
        ),
        Archetype(
            name="Brute",
            role="Heavily armored slow melee. Can be outmaneuvered",
            health_share=2.20, damage_share=1.75, armor_share=3.00,
            # 1.2 SECONDS BETWEEN SWINGS, SET BY PLAYING IT on 2026-08-09. It
            # was 1.6, and 2.8 before that. The project owner found the swing
            # slow at 1.6 and settled 1.2 at the same time as the two ability
            # cooldowns below, because the three are one question: how many
            # ordinary swings fall between abilities.
            #
            # IT NO LONGER CLEARS THE SWING ANIMATION BY MUCH, and that is the
            # hard bound. Attack_Biped_Melee_A is 1.0000 seconds long, measured
            # in the editor on 2026-08-09, and nothing rate-scales it:
            # ACataclysmBruteCharacter::PlayAttackAnimation passes no window, so
            # the clip plays at its authored speed. At 1.2 there is a fifth of a
            # second between one swing ending and the next starting. Below 1.0
            # they would overlap.
            #
            # THE BRUTE NOW SWINGS FASTER THAN A GENERIC ENEMY, AND THAT
            # PROPERTY WAS GIVEN UP DELIBERATELY. ACataclysmEnemyCharacter
            # carries 1.5 seconds as its class default, so at 1.6 the Brute was
            # slower than anything unconfigured and at 1.2 it is faster.
            # "Heavily armored slow melee. Can be outmaneuvered" survives it:
            # that reading is carried by the 180 degree turn rate against every
            # other enemy's 480, and by the 2.5 m/s patrol speed. Swing speed
            # was a third supporting property and is now spent.
            attack_interval=1.2, crit_multiplier=200.0, move_speed=2.5,
            # Thick hide on top of the armour, which is its main defence.
            resistance=15.0,
            # 180 rather than every other enemy's 480, because "can be
            # outmanoeuvred" has to be a number. A player circling at the
            # Brute's own reach turns at 223 degrees per second even in the
            # slowest Demonic class, so anything under that can be got behind
            # by every build. Issue #351.
            turn_rate_degrees=180.0,
            # It lumbers at 2.5 while it has seen nothing and commits at 3.3
            # once it has.
            #
            # SLOWER THAN EVERY CLASS, whose slowest, the Ritualist, walks at
            # 3.5: a player can walk away from it, and its thrown rock answers
            # one who does. Issue #417, 2026-12-23. It was 5.0 from 2026-08-07,
            # set by the project owner by playing it against a player who ran at
            # 6.0; since issue #391 the player walks at 4.0, and nobody could
            # walk away from it.
            #
            # IT KEEPS ITS FOUR-LEGGED RUN. ABP_Brute chooses that gait above
            # 2.9 metres per second, 3.75 until the same change.
            #
            # "CAN BE OUTMANOEUVRED" HOLDS EITHER WAY, through the turn rate
            # rather than through footspeed. A player circling at the Brute's
            # reach sweeps 223 degrees per second and it turns at 180, so it can
            # be got behind by every build exactly as before.
            chase_speed=3.3,
        ),
        Archetype(
            name="Corrupted Sentinel",
            role="Slow ranged. Walks toward the player and plants to fire",
            # A BOLT EVERY SECOND, AT THE SAME DAMAGE PER SECOND, as the
            # Succubus's: issue #2808. The share was 1.10 at 2.0 seconds, and
            # 1.10 x 1.0 / 2.0 is 0.55. Its mortar's percentage doubled to 300
            # with it, so a shell is worth what it was.
            health_share=1.30, damage_share=0.55, armor_share=2.20,
            # IT WALKS, SINCE THE OWNER'S "Walk everywhere" OF 2026-11-27: toward the
            # player, planting to fire once it has a clear shot within its bolt's
            # range. 2.5 m/s is a judgement stated to the owner: slower than every
            # class (3.5, 4.0, 4.6), so a player can always walk away from one.
            # Until then it was 0, "Stationary ranged".
            attack_interval=1.0, move_speed=2.5, energy_shield_fraction=0.35,
            # 0.70, HALF THE WIDTH OF ITS OWN BODY over its paws, since 2026-12-23; it was
            # the unmeasured default of 0.48. Its mortar's least distance follows it.
            body_radius=0.70,
            # A construct rather than a living thing, so it is hard to hurt by
            # any means. It does not retreat, so it has to be able to take hits.
            resistance=20.0,
        ),
        Archetype(
            name="Abyssal Warden",
            role="Massive stone and lava demon. High damage resistance",
            health_share=3.50, damage_share=1.90, armor_share=3.50,
            attack_interval=2.4, crit_chance=10.0, crit_multiplier=200.0,
            move_speed=2.8,
            # The highest in the vertical slice, because the design describes
            # this one and only this one as having high damage resistance.
            resistance=35.0,
        ),
        # THIS ROW IS THE STRENGTH OF EVERY FLOOR'S BOSS AND NOT OF THE GATEKEEPER ALONE. In the game the Abyssal Warden and
        # the Champion as bosses build their health, damage and armour from it too, since 2026-12-23
        # (`ACataclysmEnemyCharacter::FiguresRow`), and so do the bosses of the Cataclysms' arenas, whose own row it is: the
        # Psyker, the Gatekeeper of the graveyard, the Warlord and the Void Nexus. A change here changes them all.
        Archetype(
            name="Gatekeeper",
            role="Multi-phase towering demon",
            health_share=5.00, damage_share=2.10, armor_share=2.50,
            attack_interval=3.0, crit_chance=15.0, crit_multiplier=250.0,
            move_speed=3.0,
            # High, but below the Abyssal Warden, which is the one the design
            # singles out for resistance. This one's threat is its phases.
            resistance=30.0,
        ),
        # DEATH'S FIRST CREATURE OF ITS OWN, 2026-11-26. The design the project owner approved that day ("I'm happy with
        # those enemy designs"), in place of the Hellhound in Death dungeons. A hooded scythe ghost that phases through
        # the player and reaps from the other side, so backing away does not save the player.
        Archetype(
            name="Wraith",
            cataclysm="Death",
            role="Fast scythe ghost. Phases through the player and reaps from the other side",
            # 0.70 between the Succubus's 0.60 and the Hellhound's 0.75: a fast melee creature that hunts in threes.
            health_share=0.70,
            # 0.75 A SECOND, the design's figure, under the Hellhound's 0.86: its threat is that it cannot be walked
            # away from, not that each swing is large. The design stated 1.20 a swing every 1.6 seconds; this is
            # the same 0.75 a second at 1.25 seconds, 0.9375 a swing. See `attack_interval` below.
            damage_share=0.9375,
            # NO ARMOUR, AND 13% EVASION. It was 30, the highest in the game, until the project owner said on
            # 2026-12-18 that "wraiths are evading attacks way too often, need to cut their dodge chance by 50-60%";
            # the coordinating session ruled 13, a 57% cut. The Imp's 25 is the highest again, and the Hellhound,
            # Diver, Archer and Legionary all have more than this. Area damage still lands on it every time.
            armor_share=0.0, evasion=13.0,
            # 1.25 SECONDS, NOT THE DESIGN'S 1.6, SO ITS 1.6 METRE SWING STAYS UNMARKED (a judgement, 2026-11-26).
            # By the Attack Telegraphs rules a 1.6 second cycle allows a 1.4 metre marker, so a 1.6 metre swing on
            # it would have to be marked; the design meant it unmarked, and measured the wind-up its own reach would
            # need instead of the largest marker its cycle allows. At 1.25 seconds the largest marker is 0.79
            # metres, under the one metre floor, so Reap draws none, as the Brute's 1.2 second slam does not.
            attack_interval=1.25, crit_chance=10.0, crit_multiplier=175.0,
            # Faster than every class (the Ravager's 4.6) and slower than the Imp's 6.5.
            move_speed=5.0,
            resistance=15.0,
        ),
        # WAR'S FIRST CREATURES OF ITS OWN, slice 1a of the War creatures plan (2026-12-10). The roster and roles are
        # docs/Proposal_War_Creatures.md (merged in #3194, with the owner's rulings of 2026-12-06): squads of a shield
        # line, ranged creatures behind it and flankers. Squads, formation and orders are later slices; slice 1a gives
        # three of the six heroes their bodies and their ordinary attacks.
        #
        # EVERY FIGURE BELOW IS A JUDGEMENT, BY ANALOGY TO AN EXISTING ARCHETYPE, as the proposal says they would be
        # ("Health, damage, attack intervals ... wait for the simulation's War archetypes"). The coordinating session
        # accepted them as tuning constants on 2026-12-10, to be moved by play.
        Archetype(
            name="Shieldbearer",
            cataclysm="War",
            role="Shield line. Slow axe swings, and a wide marked swing at whatever reaches it",
            # THE BRUTE'S BUILD WITH LESS DAMAGE (judgement): the front of a squad is there to be got round, not to
            # kill. Health 2.0 against the Brute's 2.2, armour 3.0 as the Brute's, damage 1.2 against its 1.75.
            health_share=2.00, damage_share=1.20, armor_share=3.00,
            # 1.4 SECONDS (judgement): its four swing clips run 1.133 to 1.333 seconds, read from their assets'
            # SequenceLength on 2026-12-10, so each plays at its authored speed inside the interval.
            attack_interval=1.4,
            # 4.6, THE FASTEST CLASS'S OWN SPEED (judgement): a melee creature slower than every class could be walked
            # away from and never fought, which `test_only_five_melee_enemies_cannot_catch_the_player` refuses for any
            # enemy without an answer of its own. A slow line that holds its ground belongs to the formation slice,
            # where a squad moves together; until then it walks as fast as the fastest player.
            move_speed=4.6,
            resistance=20.0,
        ),
        Archetype(
            name="Archer",
            cataclysm="War",
            role="Ranged. An arrow every second from behind the shield line",
            # THE SUCCUBUS'S BUILD WITHOUT ITS SHIELD (judgement): a ranged creature that dies when it is reached.
            health_share=0.60, damage_share=0.60, armor_share=0.20,
            attack_interval=1.0, move_speed=4.0, evasion=15.0,
            resistance=10.0,
        ),
        Archetype(
            name="Legionary",
            cataclysm="War",
            role="Flanker. Quick sword cuts, and a marked lunge onto the player",
            # THE HELLHOUND'S BUILD (judgement): a fast melee creature whose threat is closing the gap.
            health_share=0.90, damage_share=0.95, armor_share=0.80,
            # 1.0 SECOND (judgement): its three fast cuts run 0.6 to 0.767 seconds, so each plays at its authored speed.
            attack_interval=1.0,
            # Faster than every class (the Ravager's 4.6): a flanker that can be outrun is no flanker.
            move_speed=5.0, evasion=15.0,
            resistance=10.0,
        ),
        # WAR'S NEXT THREE, slice 1b of the War creatures plan (2026-12-10). Judgements by analogy, as above, accepted by
        # the coordinating session with the slice's plan as tuning constants to be moved by play.
        Archetype(
            name="Gunner",
            cataclysm="War",
            role="Ranged. A shotgun spread at close range, and a long shot down a marked lane",
            # THE BASELINE'S BUILD WITH A LITTLE LESS DAMAGE (judgement): it stands behind the shield line at the
            # squad's centre, sturdier than the Archer beside it because its spread is meant for a player who comes
            # close.
            health_share=1.00, damage_share=0.90, armor_share=1.00,
            # 1.5 SECONDS (judgement): its spread shot, `SpreadShot`, runs 1.233 seconds, read from the asset's
            # SequenceLength on 2026-12-10, so it plays at its authored speed inside the interval.
            attack_interval=1.5,
            # Slow, as the Succubus is slow: it reaches 6 metres, so it does not have to catch anybody.
            move_speed=3.0,
            resistance=15.0,
        ),
        Archetype(
            name="Diver",
            cataclysm="War",
            role="Flanker. Blade cuts, a marked dive onto the player, and a wing flap that pushes",
            # LIGHTER THAN THE LEGIONARY (judgement): a flanker that cannot be hit while it is in the air has its
            # defence there, so it has little armour and some evasion on the ground.
            health_share=0.80, damage_share=1.00, armor_share=0.30,
            # 1.1 SECONDS (judgement): its two cuts run 1.4 seconds each, so they play 1.27 times faster than authored,
            # under the 2.5 ceiling every creature clamps to.
            attack_interval=1.1,
            move_speed=5.0, evasion=20.0,
            resistance=10.0,
        ),
        Archetype(
            name="Centurion",
            cataclysm="War",
            role="Squad leader. A greatsword chain, and a sword thrown into the ground that it appears at",
            # BETWEEN THE BRUTE AND THE ABYSSAL WARDEN (judgement): the leader the squad stands round, killed first
            # once squads come. Health 2.5, damage 1.6, armour 2.0.
            health_share=2.50, damage_share=1.60, armor_share=2.00,
            # 1.6 SECONDS (judgement): its four greatsword swings run 1.200 to 1.467 seconds, so each plays at its
            # authored speed.
            attack_interval=1.6,
            # 4.6, THE FASTEST CLASS'S OWN SPEED, AND NOT THE PLAN'S 3.5, for the Shieldbearer's reason above:
            # `test_only_five_melee_enemies_cannot_catch_the_player` refuses a melee creature slower than every class.
            # Its sword throw and the appearance at the sword close ground as well; a leader that moves at its
            # squad's pace belongs to the formation slice.
            move_speed=4.6,
            resistance=25.0,
        ),
        # THE VOID'S FIRST CREATURE OF ITS OWN, step 5a of the Void plan the owner approved on 2026-12-21 ("Circles to
        # your side, rolls in and strikes twice"). It stands in the Hellhound's place in Void dungeons, as the Wraith
        # does in Death's. Every figure is a judgement by analogy to an existing creature, to be moved by play.
        Archetype(
            name="Rift Duelist",
            cataclysm="Void",
            role="Flanker. Runs round to the player's side, rolls in and strikes twice",
            # THE DIVER'S BUILD (judgement): a light creature whose defence is that it is seldom standing in front of
            # the player. Health 0.80, armour 0.30 and damage 1.00 are the Diver's own.
            health_share=0.80, damage_share=1.00, armor_share=0.30,
            # 1.2 SECONDS (judgement): its cut runs 0.400 seconds and its kick 0.967, read from the clips on
            # 2026-12-21, so each plays at its authored speed inside the interval. It allows a 0.7 metre marker, so an
            # ordinary attack that reaches 1.2 metres goes unmarked.
            attack_interval=1.2,
            # The Wraith's: a duelist's blow is the one that finds the gap.
            crit_chance=10.0, crit_multiplier=175.0,
            # Faster than every class (the Ravager's 4.6), as the Legionary: a flanker that can be outrun is no flanker.
            # A quarter of the way round a circle 4 metres from the player takes it 1.26 seconds.
            move_speed=5.0, evasion=15.0,
            resistance=10.0,
        ),
        # THE VOID'S SECOND, step 5b of the Void plan the owner approved on 2026-12-21 ("a small voidling"). EVERY
        # FIGURE IS THE IMP'S, by the ruling of 2026-09-25 that a voidling of the floor modifier Void Parasite has the
        # Imp's health, brain and attack: it was an Imp then, and one creature now stands for both. What makes it
        # dangerous is not its bite: within 1.5 metres of the player it clings, and each that clings takes 6% of the
        # player's damage, resistances and movement speed until the player stands in light. The game holds those
        # figures (`UCataclysmDungeonModifierEffects::VoidParasitePercentPerStack`), and no model reads them.
        Archetype(
            name="Voidling",
            cataclysm="Void",
            role="Small and fast. Runs at the player and clings, weakening them until they stand in light",
            health_share=0.35, damage_share=0.45, armor_share=0.0,
            attack_interval=0.9, move_speed=6.5, evasion=25.0,
            resistance=0.0,
            body_radius=0.30,
        ),
        # THE VOID'S ESCORT, in place of the Succubus as the Lich is Death's. The owner agreed to it on 2026-12-23. Its
        # damage per second is a third below those two's, which is the price of its pull. Every figure is a judgement.
        Archetype(
            name="Angler",
            cataclysm="Void",
            role="Ranged caster. Shoots, and drags the player into the nearest group",
            health_share=1.0, damage_share=0.60, armor_share=0.20,
            attack_interval=1.5, crit_chance=10.0, crit_multiplier=200.0,
            move_speed=3.0, evasion=0.0, energy_shield_fraction=0.30,
            resistance=15.0,
        ),
        # THE VOID'S HEAVY FIGHTER AND ITS FAR SHOOTER, agreed to by the owner on 2026-12-24 ("build the creatures"). THE FIGURES
        # CAME OUT OF `sim/analyse_six_new_creatures.py`, beside the demons they replace, ruled by the coordinating session that day.
        Archetype(
            name="Gorge",
            cataclysm="Void",
            role="Heavy fighter. Throws itself forward to bite, and is soft while its mouth stays open",
            health_share=3.0, damage_share=1.8, armor_share=3.5,
            attack_interval=2.0, move_speed=2.8, evasion=0.0,
            resistance=35.0, body_radius=0.70,
        ),
        Archetype(
            name="Splinterer",
            cataclysm="Void",
            role="Far shooter. Its shard flies out of a tear beside the player, and it steps away through another",
            health_share=1.0, damage_share=0.60, armor_share=0.0,
            attack_interval=2.5, move_speed=3.5, evasion=0.0, energy_shield_fraction=0.35,
            resistance=20.0,
        ),
        # DEATH'S SWARM, the same day and out of the same script. Its speed is the heap's; on its arms it crawls at 1.5.
        Archetype(
            name="Unburied",
            cataclysm="Death",
            role="Swarm. Runs under the ground as a heap of earth and bursts out beside the player",
            health_share=0.35, damage_share=0.40, armor_share=0.0,
            attack_interval=1.1, move_speed=5.0, evasion=0.0,
            resistance=0.0, body_radius=0.35,
        ),
        # DEATH'S HEAVY FIGHTER. He takes half of every blow while his coffin is on his back, which no share here says. His turn is
        # the Brute's, whose place he takes: the agreed page says only that he turns slowly.
        Archetype(
            name="Pallbearer",
            cataclysm="Death",
            role="Heavy fighter. Takes half damage while he carries his coffin, and all of it while it lies on the floor",
            health_share=2.2, damage_share=1.7, armor_share=2.5,
            attack_interval=1.8, move_speed=2.8, evasion=0.0,
            resistance=15.0, body_radius=0.50, turn_rate_degrees=180.0,
        ),
        # DEATH'S FAR SHOOTER. HIS INTERVAL COUNTS FROM THE FIRST NAIL, as the game counts it: with 0.8 seconds of warning before it,
        # one movement begins every 7.3 seconds, 4 seconds after the chains of the one before.
        Archetype(
            name="Nailer",
            cataclysm="Death",
            role="Far shooter. Throws three nails round the player and drags whoever stays between them to the middle",
            health_share=1.1, damage_share=0.55, armor_share=1.0,
            attack_interval=6.5, move_speed=3.0, evasion=0.0,
            resistance=20.0,
        ),
        # DEATH'S LARGE ONE. Its interval lies between its two attacks and is the Abyssal Warden's, whose place it takes. As wide as the
        # hill it is made of since 2026-12-31; it grows no more than 1.2 times at any rarity, which the game's class says.
        Archetype(
            name="Walking Grave",
            cataclysm="Death",
            role="Large, one alone. Throws its weight on the ground, and loses coffins with Unburied in them as it is struck",
            health_share=3.5, damage_share=1.8, armor_share=3.0,
            attack_interval=2.4, move_speed=2.0, evasion=0.0,
            resistance=35.0, body_radius=1.45,
        ),
    )
}


def _check_every_archetype_deals_a_real_damage_type() -> None:
    """An enemy's own damage type says which of the PLAYER's eight resistances
    applies when it hits them, so a typo would silently bypass all of them."""
    for kind in ARCHETYPES.values():
        assert kind.cataclysm in DAMAGE_TYPES, (
            f"{kind.name} belongs to Cataclysm {kind.cataclysm!r}, which is not "
            f"one of the eight damage types: {list(DAMAGE_TYPES)}")


def _check_no_enemy_resists_more_than_the_cap_allows() -> None:
    """A resistance at or above the cap is a figure that does not mean what it
    says.

    `damage.effective_resistance` caps every resistance at
    `damage.RESISTANCE_CAP`, so an archetype declaring 95% would behave exactly
    as one declaring 70% and the extra 25 points would be a number in a table
    that changes no outcome anywhere.

    THIS IS A DIFFERENT RULE FROM THE CEILING ON THE COMBINATION further down,
    and neither implies the other. This one is about one field being read as
    smaller than it is written; that one is about how much every layer stops
    together. An archetype with no armour and 69% resistance passes this and
    passes that; one at 60% resistance and heavy armour passes this and fails
    that. Until issue #483 only this one existed, under a docstring that claimed
    to be the other.
    """
    for kind in ARCHETYPES.values():
        assert kind.resistance < damage.RESISTANCE_CAP, (
            f"{kind.name} resists {kind.resistance}% of all damage, at or above "
            f"the {damage.RESISTANCE_CAP:.0f}% the design caps resistance at, so "
            "everything above the cap would change nothing")


def _check_every_creature_can_turn() -> None:
    """A turn rate of zero would mean a creature that can never face anything,
    which is a bug rather than a design and would make every melee enemy
    harmless by walking half a step."""
    for kind in ARCHETYPES.values():
        assert kind.turn_rate_degrees > 0.0, (
            f"{kind.name} turns at {kind.turn_rate_degrees} degrees per second, "
            "so it can never face what it is fighting")


def _check_every_body_has_a_width() -> None:
    """A body radius of zero would let unlimited enemies stand on one point.

    `enemy_abilities.ring_capacity` divides by it, and it is what caps how many
    of a swarm can reach the player at once. Zero or a negative value removes
    that cap silently rather than raising anywhere useful.
    """
    for kind in ARCHETYPES.values():
        assert kind.body_radius > 0.0, (
            f"{kind.name} has a body radius of {kind.body_radius}, so any "
            "number of them could stand on the same point")


def archetype(name: str) -> Archetype:
    if name not in ARCHETYPES:
        raise ValueError(
            f"unknown archetype {name!r}; expected one of {sorted(ARCHETYPES)}")
    return ARCHETYPES[name]


# --------------------------------------------------------------------------
# The stat block
# --------------------------------------------------------------------------

#: The hit `damage_taken_fraction` resolves to read the mitigation multiplier off,
#: and the health it resolves against.
#:
#: THE HEALTH IS ENORMOUS ON PURPOSE. `damage.resolve` reports what one hit
#: actually dealt, so it clamps the answer to the health remaining. That clamp is
#: correct there and would silently cap the multiplier here, which is reading a
#: ratio rather than killing anything. A pool far above the probe cannot clamp.
_PROBE_DAMAGE = 1000.0
_PROBE_HEALTH = 1e12


@dataclass(frozen=True)
class EnemyStats:
    """One enemy's complete stat block."""

    archetype: Archetype
    rarity: str
    score: float

    #: The difficulty tier this enemy stands at. CARRIED RATHER THAN USED to set
    #: any magnitude here: the score already contains the tier, so nothing in the
    #: block below is computed from it.
    #:
    #: IT IS HERE BECAUSE ARMOUR HAS NO VALUE WITHOUT IT. `damage.armor_reduction`
    #: divides by `800 x tier`, so the same armour figure means very different
    #: things at different tiers -- the Abyssal Warden's 5,954 removes 75.00% of a
    #: hit at tier 1 and 48.19% at tier 8. Asking the caller to supply a tier at
    #: the moment of use instead would allow a block built at tier 8 to be judged
    #: at tier 1 with nothing to notice, and would be wrong by a factor of two.
    #: There is one tier per stat block and it cannot disagree with itself.
    tier: int

    # Scaled by rarity.
    health: float
    damage_per_hit: float
    armor: float
    energy_shield: float

    # Taken unchanged from the archetype.
    attack_interval: float
    crit_chance: float
    crit_multiplier: float
    move_speed: float
    evasion: float
    resistance: float

    @property
    def name(self) -> str:
        if self.archetype is BASELINE:
            return self.rarity
        return f"{self.rarity} {self.archetype.name}"

    @property
    def effective_health(self) -> float:
        """Health plus shield. What the player's damage has to chew through."""
        return self.health + self.energy_shield

    @property
    def damage_per_second(self) -> float:
        return self.damage_per_hit / self.attack_interval

    @property
    def average_damage_per_hit(self) -> float:
        """Including critical strikes, over many hits."""
        chance = self.crit_chance / 100.0
        multiplier = self.crit_multiplier / 100.0
        return self.damage_per_hit * (1.0 - chance + chance * multiplier)

    @property
    def damage_type(self) -> str:
        """What this enemy deals, which says which player resistance applies."""
        return self.archetype.cataclysm

    def defender_for(self) -> damage.Defender:
        """This enemy in the shape `damage.resolve` resolves hits against.

        THE ONLY ROUTE FROM THIS FILE INTO THE DAMAGE MODEL. See the note at the
        top of the file: before issue #481 there was none, so armour, evasion and
        the energy shield were computed and never applied to anything.

        ONE RESISTANCE BECOMES EIGHT IDENTICAL ENTRIES. `damage.Defender` holds a
        resistance per damage type because the player needs eight; an enemy has
        one figure applied to all incoming damage, so the same number goes in
        every slot. That is the mapping, not a loss of information.

        BLOCK CHANCE AND FLAT DAMAGE REDUCTION ARE LEFT AT ZERO, AND THAT IS THE
        DECISION RATHER THAN A GAP. Issue #488 asked for both as fields on an
        archetype and was answered no on 2026-08-17. An enemy holds one untyped
        resistance, so step 4 already multiplies every hit by
        `(1 - resistance/100)`; a flat damage reduction at step 5 does the same
        arithmetic with nothing to penetrate it, which is a second copy of the
        mechanic with the counterplay removed. Enemy block would be the first
        enemy layer with no player answer at all, because block applies to area
        damage and area damage is the answer the design names for evasion.

        A creature that should stop more gets more resistance or a larger armour
        share. A creature that should stop more only sometimes gets a modifier,
        which is issue #674.
        """
        return damage.Defender(
            health=self.health,
            energy_shield=self.energy_shield,
            armor=self.armor,
            evasion=self.evasion,
            resistances={kind: self.resistance for kind in DAMAGE_TYPES},
            tier=self.tier,
            is_boss=is_boss_rarity(self.rarity),
        )

    def damage_taken_fraction(self, penetration: float = 0.0,
                              armor_penetration: float = 0.0,
                              is_area: bool = False) -> float:
        """Share of a player's hit that reaches this enemy's health and shield.

        Every mitigation layer the enemy has, in the order `damage.resolve`
        applies them, which is the order the engine applies them in too. Before
        issue #481 this applied resistance alone and nothing else.

        THE SHIELD IS NOT COUNTED HERE, and that is not an oversight. An energy
        shield sits after all of these layers and is part of the pool a player
        chews through rather than a per-hit reduction, so it belongs to
        `effective_health` and counting it in both places would count it twice.

        EVASION IS COUNTED, AS ITS EXPECTATION. It is a per-hit avoidance roll
        and not a proportional reduction, so folding it into a single fraction
        means averaging over the roll, which is what `damage.average_damage_taken`
        already does on the player's side. Two reasons for including it. The
        figure this feeds answers "damage per swing needed to kill in so many
        swings", and a player counts swings: an Imp that avoids a quarter of them
        genuinely takes a third more damage per swing to kill on schedule. And
        evasion is the Imp's and the Hellhound's designed defence -- leaving it
        out would make swarm fodder that dodges identical to swarm fodder that
        does not.

        `is_area` is how a caller says the hit cannot be evaded. The design gives
        evasion to direct attacks only and lets area damage land regardless, so
        an area attack against the same enemy gets a larger share through.

        PENETRATION IS CLAMPED AT THE ENEMY'S OWN RESISTANCE, and this file no
        longer does the clamping itself. It used to, because
        `damage.effective_resistance` let penetration overshoot into negative
        resistance and turn over-stacking into a damage multiplier, which the
        design document forbids. Issue #482 fixed that at the shared definition,
        so the clamp here would now be a second copy of a rule that has one, and
        it was removed. The behaviour is unchanged: over-stacked penetration
        stops at zero resistance either way.
        """
        against = replace(self.defender_for(),
                          health=_PROBE_HEALTH, energy_shield=0.0)
        hit = damage.Attacker(
            damage=_PROBE_DAMAGE,
            damage_type=self.damage_type,
            penetration=penetration,
            armor_penetration=armor_penetration,
            is_area=is_area,
        )
        return damage.average_damage_taken(hit, against) / _PROBE_DAMAGE


def stats_for(rarity: str, score: float,
              kind: Archetype | str = BASELINE, *, tier: int) -> EnemyStats:
    """The whole stat block for one enemy.

    `rarity` sets how big it is, `kind` sets what it is, `score` is what
    `scoring.py` says the encounter is worth, and `tier` is the difficulty tier
    it stands at.

    `tier` MULTIPLIES HEALTH AND DAMAGE BY ISSUE #2884'S FACTORS
    (`rebalance_factors`), since that issue; until then it changed nothing this
    function computed. It has no default: armour is worth twice as much at tier
    1 as at tier 8 (see the field's own note on `EnemyStats`), so a defaulted
    tier would be a wrong answer that looks like a right one. Requiring it means
    every caller states which tier its figures are about.
    """
    kind = archetype(kind) if isinstance(kind, str) else kind
    n = rarity_step(rarity)
    score = max(0.0, score)
    health_factor, damage_factor = rebalance_factors(tier)

    health = max(1.0, score * HEALTH_AT_COMMON * HEALTH_PER_STEP ** n
                 * kind.health_share * health_factor)

    return EnemyStats(
        archetype=kind,
        rarity=rarity,
        score=score,
        tier=tier,
        health=health,
        damage_per_hit=(score * DAMAGE_AT_COMMON * DAMAGE_PER_STEP ** n
                        * kind.damage_share * damage_factor),
        armor=(score * ARMOR_AT_COMMON * ARMOR_PER_STEP ** n
               * kind.armor_share),
        energy_shield=health * kind.energy_shield_fraction,
        attack_interval=kind.attack_interval,
        crit_chance=kind.crit_chance,
        crit_multiplier=kind.crit_multiplier,
        move_speed=kind.move_speed,
        evasion=kind.evasion,
        resistance=kind.resistance,
    )


def stats_on_floor(rarity: str, tier: int, dungeon_type: str = "Basic",
                   subtype: str = "None", total_floors: int = 50,
                   floor: int | None = None,
                   modifier_score: float = 0.0,
                   kind: Archetype | str = BASELINE) -> EnemyStats:
    """The stat block for an enemy standing on a particular dungeon floor."""
    floor = total_floors if floor is None else floor
    scores = scoring.enemy_scores(tier, dungeon_type, subtype, total_floors,
                                  floor, modifier_score)
    return stats_for(rarity, scores[rarity], kind, tier=tier)


# --------------------------------------------------------------------------
# What a creature in the game is built with: the design's score, eased
# --------------------------------------------------------------------------
#
# ISSUE #1569. The project owner, 2026-09-11: creature health and damage come from
# the design's enemy score on each floor. Three rulings of 2026-10-30 shape what
# the game builds from that score, and all three live here and in the game's copy
# (`UCataclysmEnemyScore::StrengthScoreFor` and `UCataclysmEnemyStrength`), never
# in `scoring.py`, which is a copy of another repository's file:
#
#   1. THE TIER RELIEF (#1425) is subtracted from the score. `TuningConfig.
#      content_relief` tier widths: none at tier 1, 0.19 at tier 2 to 0.97 at 8.
#   2. A MINIMUM: never less than the same creature scores on floor 1 of a
#      12-floor dungeon of the same kind, after the relief. Without it the first
#      floors of a deep dungeon score nothing -- depth tension is negative below
#      the middle floor -- and their creatures had 1 health and 0 damage.
#   3. DAMAGE IS SCALED BY THE TIER: x0.05 at tier 1 (an Outpost's; 4 below has
#      the other rings), tier 2's own figure since 2026-12-19 (5 to 7 below) and
#      each later tier's own since 2026-12-21 (8 below); until then a line, x0.429
#      at tier 3 rising evenly to x1.00 at tier 8. The project owner, "Scale damage to a
#      target" and then "Approve": the tier 8 figures this module's damage
#      constants were fitted to (issue #108) are unchanged. TIER 1 WAS x0.20,
#      the first point of the same even line, fitted so a level 20 character
#      beat a full 10-Imp pack on every floor of a 12-floor tier-1 Basic dungeon
#      with at least 10% of its health left. ISSUE #2749 refitted tier 1 ALONE
#      to a character that starts at level 1 and levels: the starting Ravager,
#      levelling as it kills half of each floor's creatures, wins every floor
#      of every first-surge Outpost dungeon the engine's seeds 0 to 299 make,
#      with at least 10% of its health left on the last floor. Tiers 2 to 8
#      stayed on the line from x0.20 then, as the coordinating session ruled on
#      2026-11-19: a new character always begins at tier 1.
#      `sim/analyse_opening.py` is the measurement.
#   4. AT TIER 1 THE DAMAGE SCALE RISES BY CITY RING, since issue #2749's ring
#      slice. The project owner, 2026-11-19, chose "Rise by city ring" among
#      that, a rise with character level, and leaving it flat: Outpost dungeons
#      stay at x0.05, Bulwark and Sanctuary dungeons hit harder. The ring is the
#      one the dungeon's depth was rolled on (`Dungeon.city_tier`, the game's
#      `FCataclysmDungeon::CityTier`), not the one a Quest dungeon stands on
#      after it moves. Each figure is the largest step of 0.01 at which every
#      dungeon of that ring the tier 1 campaigns clear, walked again from the
#      level the character held when it entered, is won with at least 10% of its
#      health left: x0.10 on a Bulwark, x0.12 on a Sanctuary, and x0.07 on the
#      Pillar, where only the Cataclysm boss dungeon stands -- the one exception
#      to "rises by ring", because it is reached soonest by the characters that
#      win soonest. Tiers 2 to 8 did not rise by ring until 6 and
#      8 below, ruled the same day.
#      `sim/analyse_opening.py` section 5 is the measurement. THE THREE WERE
#      x0.11, x0.13 AND x0.10 UNTIL ISSUE #2865 (2026-11-24): the surge rulings
#      of 2026-11-23 and 2026-11-24 brought more waves, the campaigns reached
#      the inner rings at lower levels, and the same rule found these, fitted on
#      seeds 0 to 59 and checked on 60 to 119. PROVISIONAL until the gear drop
#      rarity fix (issue #2853) lands; sweep them again then.
#   5. TIER 2 IS ITS OWN FIGURE, x0.0208, SINCE 2026-12-19. The owner, after
#      beating tier 1's Cataclysm boss and moving to tier 2: "clearing the
#      cataclysm boss and moving to the next tier shouldn't result in them getting
#      wrecked every dungeon." The line's x0.314 lost all 127 of tier 2's opening
#      dungeons to the character that just beat tier 1's arena boss. x0.0208 is
#      the largest scale at which that character dies in 0.13 dungeons in each,
#      the rate it dies at in tier 1's last surge; fitted with the Herald and
#      Legendary cut kept at a half at tier 2. Tiers 3 to 8 were fitted the same
#      way and NOT adopted: their figures (x0.0111 to x0.0036) would break the
#      design's tier 8 figures, and that character, with dropped gear only, is
#      far weaker than the reference character those figures were fitted to.
#      `docs/DECISIONS.md`, 2026-12-19, has the measurement and the open
#      question.
#
#   6. TIER 2 RISES BY RING SINCE LATER ON 2026-12-19, as tier 1 does, with tier
#      1's ratios on a base of x0.0157: x0.0157 on an Outpost, x0.0314 on a
#      Bulwark, x0.0377 on a Sanctuary and x0.0220 on the Pillar. The owner,
#      after the tier 2 boss was raised: "same with normal mobs" -- tier 2's
#      ordinary enemies should hit harder by the tier's end, as the player gears
#      up through it. At the flat x0.0208 a Common's mean hit was 18.7 in tier
#      2's first fifth of clears and 18.9 in its last; tier 1's rises x2.04,
#      mostly from its ring figures, because deeper dungeons stand on inner
#      rings. x0.0157 keeps the opening at 0.126 deaths per dungeon. This
#      REVERSES, FOR TIER 2, the coordinating session's ruling of 2026-11-19
#      that tiers 2 to 8 are the same on every ring; tiers 3 to 8 were until 8 below.
#      `docs/DECISIONS.md`, 2026-12-19.
#
#   7. TIER 2 IS 11.7 TIMES THAT SINCE 2026-12-20, on every ring: x0.1842 on an
#      Outpost, x0.368 on a Bulwark, x0.442 on a Sanctuary and x0.258 on the
#      Pillar. The project owner chose it from the coordinating session's
#      options: "Flat 11.7x now". The figures are the fit to the owner's own
#      character at 1,497 damage per second: one Horde sample, defences assumed
#      to be its dropped gear's, energy shield estimated. A character entering
#      tier 2 at level 18 may find it hard; the owner chose it knowing that.
#      `docs/DECISIONS.md`, 2026-12-20.
#
#   8. TIERS 3 TO 8 ARE SCALED FROM TIER 2 SINCE 2026-12-21, and rise by ring
#      with tier 1's ratios. The project owner, after playing tier 2: "the t2
#      difficulty felt good. Probably good to scale it through the rest of the
#      tiers". The owner's character grew x1.47 in health and about x1.35 in
#      damage a blow from tier 1's boss win (level 18) to tier 2's middle floors
#      (levels 25 and 26), read from the owner's logs; that growth is CARRIED to
#      every later tier, a judgement, because nobody has played past tier 2. Each
#      tier's Common then hits x1.05 and has x1.10 the health, against that
#      carried character, of the tier before: the coordinating session's rulings
#      of 2026-12-21 on the owner's "ordinary enemies also hit harder" and
#      "health may rise a little more". The line from x0.20 that tiers 3 to 8
#      stood on made tier 3's Common hit 5.9 times tier 2's. Each tier is to be
#      re-fitted from the owner's play when the owner reaches it.
#      `docs/DECISIONS.md`, 2026-12-21.
#
#   9. TIERS 3 TO 8 ARE RE-FITTED FROM THE OWNER'S PLAY SINCE 2026-12-30. The
#      owner, 2026-12-27: "Definitely need to fix the difficulty in tiers 3+. It
#      feels like i'm just breezing through 3 and 4. Same with the bosses". Point
#      8's carried growth was far too small: the owner's logs show the first blow
#      killing 85% of tier 3's Commons against 57% in the good part of tier 2, and
#      enemies dealing 26% and 14% of the owner's pool a minute against 48%. So
#      tier 3's health and damage are each x2.0 of point 8's, and tiers 4 to 8
#      take x2.5 health and x2.8 damage, on every ring. TIERS 5 TO 8 CARRY TIER
#      4'S STEP, a judgement: nobody has played them. A floor's own Boss gets the
#      health and keeps its blows (`BOSS_DAMAGE_CUT_BY_TIER` below), because its
#      big blows already land. Tiers 1 and 2 did not move.
#      `docs/DECISIONS.md`, 2026-12-30.
#
# `stats_on_floor` ABOVE IS LEFT THE DESIGN'S FIGURE, deliberately. `affixes.py`
# anchors every offensive number on a Common enemy's health from it, and the
# relief exists to make tiers easier: re-deriving the player's damage from the
# eased creature would take the ease straight back out. So the anchor stays the
# design's creature and the game builds the eased one, from here.
# `docs/DECISIONS.md`, 2026-10-30.

#: Damage is multiplied by these at difficulty tier 1, by the ring the dungeon was rolled on (`CityTier`'s values). The
#: game's copies are `UCataclysmEnemyScore::DamageScaleAtFirstTier` and the three `DamageScaleAtFirstTierOn...`
#: constants; `tools/tests/test_content_relief_port.py` holds them equal. Issue #2749.
DAMAGE_SCALE_AT_FIRST_TIER_BY_RING = {"Outpost": 0.05, "Bulwark": 0.10, "Sanctuary": 0.12, "Pillar": 0.07}
#: An Outpost's: what every tier 1 floor had before the ring slice, and what a floor with no empire dungeon behind it
#: still has. 0.20 until issue #2749.
DAMAGE_SCALE_AT_FIRST_TIER = DAMAGE_SCALE_AT_FIRST_TIER_BY_RING["Outpost"]
#: The ring a creature is on when nothing says otherwise: the game's sandbox and any walk with no empire dungeon bound.
DEFAULT_RING = "Outpost"
#: The last difficulty tier.
LAST_TIER = 8
#: Tier 2's damage scale by ring, off the line since 2026-12-19 (points 5 and 6 above): tier 1's ratios to an Outpost on
#: a base of 0.0157, each rounded to three significant figures. The game's copies are the four
#: `UCataclysmEnemyScore::DamageScaleAtSecondTierOn...` constants; `tools/tests/test_the_second_tier_curve.py` holds them
#: equal. A flat 0.0208 on every ring until the owner's "same with normal mobs". 11.7 TIMES THOSE SINCE 2026-12-20, the
#: owner's "Flat 11.7x now" (point 7 above); 0.0157, 0.0314, 0.0377 and 0.0220 until then.
DAMAGE_SCALE_AT_SECOND_TIER_BY_RING = {"Outpost": 0.1842, "Bulwark": 0.368, "Sanctuary": 0.442, "Pillar": 0.258}
#: Tiers 3 to 8's damage scale by ring, tier 3 first (points 8 and 9 above). Each Outpost figure is the scale at which the
#: median Common's hit, over twelve floor positions in dungeons of 12, 25, 38 and 50 floors, is tier 2's Outpost hit times
#: (1.47 x 1.05) for each tier past 2, and that times the re-fit of 2026-12-30: 2.0 at tier 3, 2.8 at tiers 4 to 8. The
#: other rings are tier 1's ratios to it (x2.0, x2.4, x1.4), each rounded to four decimal places. NOT MONOTONIC,
#: deliberately: the design's score grows unevenly between tiers, and the hit this builds rises every tier. The game's
#: copy is `UCataclysmEnemyScore::DamageScaleFromThirdTier`; `tools/tests/test_tiers_scaled_from_tier_2.py` holds them
#: equal. An Outpost's were 0.1121, 0.0949, 0.0847, 0.0753, 0.0837 and 0.0937 until 2026-12-30.
DAMAGE_SCALE_FROM_THIRD_TIER_BY_RING = {
    "Outpost": (0.2242, 0.2657, 0.2372, 0.2108, 0.2344, 0.2624),
    "Bulwark": (0.4484, 0.5314, 0.4743, 0.4217, 0.4687, 0.5247),
    "Sanctuary": (0.5381, 0.6377, 0.5692, 0.5060, 0.5625, 0.6297),
    "Pillar": (0.3139, 0.3720, 0.3320, 0.2952, 0.3281, 0.3673),
}
#: WHAT A BUILT CREATURE'S HEALTH IS MULTIPLIED BY, tier 1 first (points 8 and 9 above): the median Common's health is tier
#: 2's times (1.35 x 1.10) for each tier past 2, times the re-fit of 2026-12-30, 2.0 at tier 3 and 2.5 at tiers 4 to 8
#: (0.7266, 0.6878, 0.7194, 0.7391, 0.8519 and 1.0121 at tiers 3 to 8 until then). It multiplies the eased creature
#: the game builds (`strength_on_floor`) and NOT `HEALTH_FACTOR_BY_TIER`, because `stats_on_floor` is the design's
#: creature that `affixes.py` anchors every offensive number on: moving the factor would move the player's damage with
#: the creature's health and take the change straight back out. Energy shield follows health. The game's copy is
#: `UCataclysmEnemyScore::HealthScaleByTier`; `tools/tests/test_tiers_scaled_from_tier_2.py` holds them equal.
HEALTH_SCALE_BY_TIER = (1.0, 1.0, 1.453, 1.720, 1.799, 1.848, 2.130, 2.530)


def health_scale(tier: int) -> float:
    """What a built creature's health and energy shield are multiplied by at this tier, held to tiers 1 to 8."""
    return HEALTH_SCALE_BY_TIER[min(max(int(tier), 1), LAST_TIER) - 1]

#: The minimum strength is what the creature scores on floor 1 of a dungeon this deep.
MINIMUM_STRENGTH_REFERENCE_FLOORS = 12

#: THE CATACLYSM BOSS RUNG'S DAMAGE CUT, tier 1 first: 1.00, then 0.82 at tier 2 rising by 0.03 a tier to 1.00 at tier 8.
#: The project owner, 2026-12-12, chose "No cap, readable attacks" after the Death boss and the Warlord each killed their
#: tier 2 character from full health; the option cut the Cataclysm boss's plain hit by x0.82 at tier 2. A PROTOTYPE FIGURE,
#: fitted to one character's inferred landing share: the owner's level 24 character let about 34.5% of a blow through, so a
#: plain Cataclysm Boss hit landed about 61% of its 3,164 health and energy shield, and 0.82 brings that to about half. The
#: straight line to 1.00 at tier 8 is a judgement: no character was measured at tiers 3 to 7, and at tier 8 the reference
#: character already takes 49% of its health from that hit, which the design's table of hits to kill was fitted to. Only
#: the Cataclysm Boss rung, step 5: the Boss rung's plain hit already landed about 40%. `docs/DECISIONS.md`, 2026-12-12.
#: The game's copy is `UCataclysmEnemyScore::CataclysmBossDamageCutByTier`; `tools/tests/test_the_cataclysm_boss_damage_cut.py`
#: holds them equal.
CATACLYSM_BOSS_DAMAGE_CUT_BY_TIER = (1.00, 0.82, 0.85, 0.88, 0.91, 0.94, 0.97, 1.00)


def cataclysm_boss_damage_cut(rarity: str, tier: int) -> float:
    """What a creature of this rarity's damage is multiplied by at this tier for the Cataclysm Boss rung's cut: the
    table's figure for a Cataclysm Boss, held to tiers 1 to 8, and 1.0 for every other rarity."""
    if rarity != "Cataclysm Boss":
        return 1.0
    return CATACLYSM_BOSS_DAMAGE_CUT_BY_TIER[min(max(tier, 1), LAST_TIER) - 1]


#: THE BOSS RUNG'S DAMAGE CUT, tier 1 first, since 2026-12-30: nothing at tiers 1 and 2, 0.50 at tier 3 and 0.36 at tiers 4
#: to 8. It takes back what the re-fit of that day (point 9 above) put on the damage scale, 1 / 2.0 and 1 / 2.8, so a
#: floor's own Boss gets the health of the re-fit and strikes as it did: in the owner's logs one of its critical blows
#: already took 35% of the owner's pool in tier 3, and the simulation's figure for x2.8 on it was a death from full.
#: NOT READ IN A CATACLYSM BOSS DUNGEON, where the bosses of every arena but the last stand at the Boss rung: their
#: blows are sized by the arena's own multiples (`CataclysmArenaBossDamageMultiplierByTier`). `docs/DECISIONS.md`,
#: 2026-12-30. The game's copy is `UCataclysmEnemyScore::BossDamageCutByTier`; `tools/tests/test_the_boss_damage_cut.py`
#: holds them equal.
BOSS_DAMAGE_CUT_BY_TIER = (1.00, 1.00, 0.50, 0.36, 0.36, 0.36, 0.36, 0.36)


def boss_damage_cut(rarity: str, tier: int, dungeon_type: str = "Basic") -> float:
    """What a creature of this rarity's damage is multiplied by at this tier for the Boss rung's cut: the table's figure
    for a Boss outside a Cataclysm boss dungeon, held to tiers 1 to 8, and 1.0 for every other creature."""
    if rarity != "Boss" or dungeon_type == "Cataclysm":
        return 1.0
    return BOSS_DAMAGE_CUT_BY_TIER[min(max(tier, 1), LAST_TIER) - 1]


#: THE HERALD AND LEGENDARY CUT, tier 1 first: half at every tier since 2026-12-21, when tiers 3 to 8 were scaled from
#: tier 2 (point 8 above) and the coordinating session ruled the half held through tier 8; nothing from tier 3 until then,
#: which would have doubled those two rarities at tier 3 alone. TIER 2'S HALF SINCE
#: 2026-12-19, with tier 2's damage scale: the coordinating session ruled it stays a half at tier 2 (`docs/DECISIONS.md`,
#: 2026-12-19). It was nothing at tier 2 until then. It multiplies a Legendary or Herald
#: enemy's health and damage, and its energy shield with its health. The project owner, 2026-12-16, chose "Halve
#: Herald/Legendary (Recommended)" from four options, after the pack fight's floor sequence found a Herald group the
#: cause of about nine deaths in ten at tier 1. Spawn weights, drops, experience and armour are not moved.
#: `docs/DECISIONS.md`, 2026-12-16. The game's copy is `UCataclysmEnemyScore::HeraldAndLegendaryCutByTier`, read where a
#: creature's rung ratio is applied (`ACataclysmEnemyCharacter::RarityScaling`); `tools/tests/
#: test_the_herald_and_legendary_cut.py` holds them equal.
HERALD_AND_LEGENDARY_CUT_BY_TIER = (0.50, 0.50, 0.50, 0.50, 0.50, 0.50, 0.50, 0.50)

#: The rarities the cut reads, the game's steps 2 and 3.
HERALD_AND_LEGENDARY_CUT_RARITIES = ("Legendary", "Herald")


def herald_and_legendary_cut(rarity: str, tier: int) -> float:
    """What a creature of this rarity's health and damage are multiplied by at this tier: the table's figure for a
    Legendary or a Herald, held to tiers 1 to 8, and 1.0 for every other rarity."""
    if rarity not in HERALD_AND_LEGENDARY_CUT_RARITIES:
        return 1.0
    return HERALD_AND_LEGENDARY_CUT_BY_TIER[min(max(tier, 1), LAST_TIER) - 1]

#: What one tick of Hellfire Aura's burn deals, once a second, as a share of its carrier's weapon damage. Issue #2749's
#: enemy burn slice, ruled by the coordinating session on 2026-11-19: an enemy-applied damage over time is sized from
#: what applies it. It was the status table's flat 25 a tick, which no tier, ring or floor scaled. The largest step of
#: 0.01 at which a new character wins every floor of all 3,057 first-surge Outpost dungeons with 10% health left while
#: standing in an Elite Abyssal Warden's aura on every floor; 0.1 left 3 short. The game's copy is
#: `UCataclysmEnemyModifiers::HellfireAuraBurnShareOfWeaponDamage`; `tools/tests/test_enemy_damage_over_time_port.py`
#: holds them equal and `tools/tests/test_the_starting_character_survives_a_pack.py` is the guard.
HELLFIRE_AURA_BURN_SHARE_OF_WEAPON_DAMAGE = 0.09


def hellfire_aura_burn_per_tick(carrier_damage_per_hit: float) -> float:
    """One tick of a Hellfire Aura carrier's burn, before the target's defences: its hit times the share."""
    return max(0.0, carrier_damage_per_hit) * HELLFIRE_AURA_BURN_SHARE_OF_WEAPON_DAMAGE


def damage_scale(tier: int, ring=DEFAULT_RING) -> float:
    """What a creature's damage is multiplied by at this difficulty tier on a dungeon rolled on this ring: at tier 1,
    0.05 on an Outpost, 0.10 on a Bulwark, 0.12 on a Sanctuary and 0.07 on the Pillar; at tier 2, 0.1842, 0.368, 0.442
    and 0.258 (0.0157, 0.0314, 0.0377 and 0.0220 until 2026-12-20); at tiers 3 to 8, `DAMAGE_SCALE_FROM_THIRD_TIER_BY_RING`
    (re-fitted from the owner's play on 2026-12-30). `ring` is a `CityTier`
    or its value; an unknown one raises rather than reading as an Outpost."""
    ring = getattr(ring, "value", ring)
    if ring not in DAMAGE_SCALE_AT_FIRST_TIER_BY_RING:
        raise ValueError(f"no ring named {ring!r}; the rings are {tuple(DAMAGE_SCALE_AT_FIRST_TIER_BY_RING)}")
    tier = min(max(tier, 1), LAST_TIER)
    if tier == 1:
        return DAMAGE_SCALE_AT_FIRST_TIER_BY_RING[ring]
    if tier == 2:
        return DAMAGE_SCALE_AT_SECOND_TIER_BY_RING[ring]
    return DAMAGE_SCALE_FROM_THIRD_TIER_BY_RING[ring][tier - 3]


def strength_score(rarity: str, tier: int, dungeon_type: str = "Basic",
                   subtype: str = "None", total_floors: int = 50,
                   floor: int | None = None,
                   modifier_score: float = 0.0) -> float:
    """The score the game builds a creature from: the design's score on this
    floor less the tier relief, and never below the same creature on floor 1 of
    a 12-floor dungeon of the same kind, nor below nothing."""
    from .config import TuningConfig
    floor = total_floors if floor is None else floor
    relief = TuningConfig().content_relief(tier) * scoring.tier_width(tier)
    here = scoring.enemy_scores(tier, dungeon_type, subtype, total_floors,
                                floor, modifier_score)[rarity] - relief
    least = scoring.enemy_scores(tier, dungeon_type, subtype,
                                 MINIMUM_STRENGTH_REFERENCE_FLOORS, 1,
                                 modifier_score)[rarity] - relief
    return max(0.0, here, least)


def strength_on_floor(rarity: str, tier: int, dungeon_type: str = "Basic",
                      subtype: str = "None", total_floors: int = 50,
                      floor: int | None = None,
                      modifier_score: float = 0.0,
                      kind: Archetype | str = BASELINE,
                      ring=DEFAULT_RING) -> EnemyStats:
    """The stat block the game builds for a creature on this floor: `stats_for`
    at `strength_score`, with its damage multiplied by `damage_scale(tier, ring)`.
    The ring moves the damage only: health, armour and the score do not read it. A Cataclysm Boss's damage is then
    multiplied by `cataclysm_boss_damage_cut`, a Boss's by `boss_damage_cut`, a Legendary's or Herald's health, energy shield and damage by
    `herald_and_legendary_cut`, and every creature's health and energy shield by `health_scale`."""
    built = stats_for(rarity, strength_score(rarity, tier, dungeon_type, subtype,
                                             total_floors, floor, modifier_score),
                      kind, tier=tier)
    cut = herald_and_legendary_cut(rarity, tier)
    lives = cut * health_scale(tier)
    return replace(built, health=built.health * lives, energy_shield=built.energy_shield * lives,
                   damage_per_hit=built.damage_per_hit * damage_scale(tier, ring)
                   * cataclysm_boss_damage_cut(rarity, tier) * boss_damage_cut(rarity, tier, dungeon_type)
                   * cut)


# --------------------------------------------------------------------------
# The ceiling on what an enemy may stop
# --------------------------------------------------------------------------

#: The most of a hit any enemy may stop with every defensive layer it has, as a
#: percentage. The design document states the RULE and no number, so this is the
#: number, and it is one the project already had rather than a new one.
#:
#: THE RULE IS "NO ENEMY STOPS MORE THAN THE PLAYER DOES".
#: `docs/Cataclysm_GDD_v2.md`, "How Long a Geared Character Survives", totals the
#: reference geared character's four layers at 89.9% of a hit stopped: 53.3% from
#: armour, 70% resistance, 14.0% from a 28% block chance because a block removes
#: half a hit rather than all of it, and 15.9% flat reduction.
#: `reference_build.damage_taken_fraction(8)` measures the same character at
#: 89.87%.
#:
#: THIS FILE CANNOT COMPUTE THAT FIGURE, so it is stated here and pinned by a
#: test. `reference_build` imports `affixes` and `affixes` imports this module,
#: so importing it here would be a cycle. See the note at the top of
#: `reference_build.py`, which chose that direction deliberately.
#: `sim/tests/test_survivability.py` is where both modules can be imported at
#: once, and it holds this constant below what the reference character stops and
#: within two points of it, so it can neither become unreachable nor quietly
#: stop meaning what it says.
#:
#: WHY THE PLAYER'S TIER 8 FIGURE. Their own total falls as the tier rises,
#: because armour is divided by 800 x tier: they stop 94.58% at tier 1 and 89.87%
#: at tier 8, which is the last tier in the game. Taking their weakest is what
#: makes the rule hold at every tier rather than only at the one it was measured
#: at.
#:
#: WHY A WHOLE PERCENT BELOW IT rather than 89.87 exactly. The design document
#: publishes the player's figure rounded to 89.9%, so a ceiling at the measured
#: value would leave a gap an enemy could sit in and stop more than the player
#: while still matching the published number. It also stops this constant
#: churning every time an affix is tuned.
#:
#: IT BINDS BEFORE THE PER-LAYER CAPS DO, and that is the whole point of it.
#: Armour caps at 75% and resistance at 70%, so those two alone reach 92.5%
#: stopped with neither one over its own cap. "No combination of these layers
#: reaches immunity" is a statement about the combination, and until issue #483
#: nothing checked the combination.
#:
#: ITS RULE SINCE 2026-11-25: BELOW WHAT THE REFERENCE CHARACTER STOPS, AND 89%.
#: The re-fit of the reference character for the whole-number affix ranges
#: (issue #2883; the middle build, the owner's ruling on #2884 of 2026-11-24)
#: stops 97.05% at tier 8, so "the whole percent below the player" would now be
#: 97%. The owner ruled on #2884 (ruling 4) to keep the ceiling at 89% and
#: restate the rule rather than raise it. The figures above are the history it
#: was set from.
ENEMY_MITIGATION_CEILING = 89.0

#: An armour figure large enough to sit at `damage.ARMOR_REDUCTION_CAP` at any
#: tier. Not a stat block anyone fights: it is how `most_damage_stopped` reads an
#: upper bound instead of a sample.
_SATURATING_ARMOR = 1e9


def most_damage_stopped(kind: Archetype | str, rarity: str) -> float:
    """The largest share of a hit this creature could ever stop, as a percentage.

    AN UPPER BOUND RATHER THAN A MEASUREMENT, and it has to be one. An enemy's
    armour is a share of its Power Score, and a score has no maximum: a deeper
    floor, a higher tier and every dungeon modifier all add to it. So there is no
    largest real armour figure to check.

    There is a largest EFFECT, though, and that is what this reads. Armour is the
    only defensive layer that grows with the score; every other one is fixed per
    archetype. `damage.armor_reduction` rises with armour and stops at
    `damage.ARMOR_REDUCTION_CAP`, and no later step in the order can undo a
    larger reduction at an earlier one. So this archetype at the armour cap stops
    at least as much as the same archetype at any score it could really have.

    An archetype whose `armor_share` is zero never gets armour at all, however
    large its score. The Imp is the one, and its bound is read with no armour
    rather than with the cap.

    IT GOES THROUGH `damage_taken_fraction` LIKE EVERY OTHER FIGURE HERE, rather
    than multiplying the layers out locally. A second copy of the mitigation
    order would not see a layer added to `defender_for` later, which is exactly
    the failure the note at the top of this file is about.
    """
    kind = archetype(kind) if isinstance(kind, str) else kind
    saturated = replace(
        stats_for(rarity, 0.0, kind, tier=1),
        armor=_SATURATING_ARMOR if kind.armor_share > 0.0 else 0.0)
    return 100.0 * (1.0 - saturated.damage_taken_fraction())


def _check_no_enemy_can_become_immune() -> None:
    """No creature's defensive layers stop more of a hit than the player's do.

    THE CHECK IS ON THE COMBINATION, not on any one field, because the rule it
    enforces is about the combination. `docs/Cataclysm_GDD_v2.md`: "No
    combination of these layers reaches immunity. Each has either a cap or a
    curve that cannot reach zero damage." Every field here is inside its own cap
    and armour and resistance alone still reach 92.5% stopped, so a per-field
    check cannot enforce that sentence however many fields it inspects.

    UNTIL ISSUE #483 THIS FUNCTION CHECKED `resistance` AND NOTHING ELSE, under a
    docstring that said it checked the combination. The three other layers an
    enemy already had -- armour, evasion and the energy shield -- were invisible
    to it.

    IT SWEEPS RARITY AS WELL AS ARCHETYPE. Rarity changes no mitigation today, so
    every rarity gives the same answer for one archetype. It is swept anyway
    because `defender_for` already reads rarity for `is_boss`, and a layer that
    varied by rarity would otherwise be checked at one rarity only.
    """
    for kind in ARCHETYPES.values():
        for rarity in RARITY_ORDER:
            stopped = most_damage_stopped(kind, rarity)
            assert stopped < ENEMY_MITIGATION_CEILING, (
                f"{kind.name} at {rarity} rarity could stop {stopped:.2f}% of a "
                f"hit with every defensive layer it has, at or above the "
                f"{ENEMY_MITIGATION_CEILING:.0f}% ceiling, which is what the "
                "reference geared character stops")


# All five run here rather than beside their own definitions, because the
# immunity check resolves a probe hit through a whole stat block and so cannot
# run until `stats_for` above it exists. Splitting them would leave four checks
# firing at one point in the file and the fifth at another, for no reason a
# reader could see.
_check_every_archetype_deals_a_real_damage_type()
_check_no_enemy_resists_more_than_the_cap_allows()
_check_every_body_has_a_width()
_check_every_creature_can_turn()
_check_no_enemy_can_become_immune()


# --------------------------------------------------------------------------
# Reported, not asserted: what this implies for a player
# --------------------------------------------------------------------------
#
# The enemy side is set on its own terms and gear will be fitted to it, so these
# two functions answer questions and enforce nothing. An earlier version of the
# test file asserted player survival targets directly, which is what kept
# producing conflicts with the gear work.

def hits_to_kill_player(enemy: EnemyStats, player_effective_health: float,
                        mitigation_fraction: float = 0.0) -> float:
    """How many of this enemy's hits a player survives, counting criticals."""
    per_hit = enemy.average_damage_per_hit * (1.0 - mitigation_fraction)
    return player_effective_health / max(per_hit, 1e-9)


def player_damage_to_kill_in(enemy: EnemyStats, hits: float,
                             penetration: float = 0.0,
                             armor_penetration: float = 0.0,
                             is_area: bool = False) -> float:
    """The damage per hit a player needs to kill this enemy in so many hits.

    This is the number gear has to produce, and it is an OUTPUT of the enemy
    design rather than an input to it. EVERY defensive layer the enemy has is
    counted, and the player's resistance penetration and armour penetration each
    cut into the layer they are for.

    `hits` MEANS SWINGS ATTEMPTED, NOT BLOWS LANDED, because evasion is counted.
    Against an enemy that avoids nothing the two are the same thing.

    IT USED TO COUNT RESISTANCE AND NOTHING ELSE, which understated it by 48%
    against the Abyssal Warden and by 56% against the Gatekeeper -- the two most
    armoured creatures in the vertical slice. Issue #481.

    It used to take a damage type, because enemies resisted the eight types
    separately. They do not any more: player damage is adaptive, so one enemy
    resistance figure applies whatever the player is wielding.
    """
    through = enemy.damage_taken_fraction(penetration, armor_penetration,
                                          is_area)
    return enemy.effective_health / (max(hits, 1e-9) * max(through, 1e-9))


if __name__ == "__main__":
    TIER = 8
    print("Enemy stat blocks. Issue #97.")
    print()
    print("Rarity scales magnitude. Archetype supplies the profile.")
    print()

    print(f"The rarity ladder on its own, tier {TIER}, last floor of a 50-floor")
    print("Cataclysm dungeon. This is the baseline archetype, every multiplier")
    print("at 1, so it shows what rarity alone does:")
    print()
    print(f"    {'rarity':<15} {'score':>6} {'health':>9} {'hit':>8} {'armor':>7}")
    print("    " + "-" * 50)
    for rarity in RARITY_ORDER:
        e = stats_on_floor(rarity, TIER, "Cataclysm")
        print(f"    {rarity:<15} {e.score:>6,.0f} {e.health:>9,.0f} "
              f"{e.damage_per_hit:>8,.0f} {e.armor:>7,.0f}")
    print()

    common = stats_on_floor("Common", TIER, "Cataclysm")
    cb = stats_on_floor("Cataclysm Boss", TIER, "Cataclysm")
    print(f"    A Cataclysm Boss has {cb.health / common.health:.0f}x a Common enemy's health "
          f"and hits {cb.damage_per_hit / common.damage_per_hit:.1f}x as hard.")
    print("    Health still grows faster, so the rarest things are long fights")
    print("    AND dangerous, rather than only one or the other.")
    print()

    print("=" * 78)
    print("The seven Demonic Cataclysm enemies, each at the rarity it is")
    print(f"normally met at, tier {TIER}:")
    print()
    AT = (("Imp", "Common"), ("Hellhound", "Common"), ("Succubus", "Elite"),
          ("Brute", "Elite"), ("Corrupted Sentinel", "Legendary"),
          ("Abyssal Warden", "Herald"), ("Gatekeeper", "Cataclysm Boss"))
    print(f"    {'enemy':<28} {'health':>9} {'shield':>8} {'hit':>9} "
          f"{'every':>6} {'armor':>8} {'resist':>7} {'speed':>6} {'evade':>6}")
    print("    " + "-" * 94)
    for name, rarity in AT:
        e = stats_on_floor(rarity, TIER, "Cataclysm", kind=name)
        print(f"    {e.name:<28} {e.health:>9,.0f} {e.energy_shield:>8,.0f} "
              f"{e.damage_per_hit:>9,.0f} {e.attack_interval:>5.1f}s "
              f"{e.armor:>8,.0f} {e.resistance:>6.0f}% {e.move_speed:>6.1f} "
              f"{e.evasion:>5.0f}%")
    print()
    print("    Same rarity, different creature: an Elite Succubus and an Elite")
    print("    Brute share a score and share nothing else.")
    print()

    print("    Resistance is ONE figure applied to all incoming damage, not one")
    print("    per damage type. Player damage is adaptive -- a weapon deals one")
    print("    number rather than eight pools -- so a per-type profile would")
    print("    change no outcome. The player still has all eight defensively,")
    print("    because eight Cataclysms attack them.")
    print()
    print("    That one figure is what the player's resistance penetration")
    print("    works on, against the hardest thing in the vertical slice:")
    print()
    warden = stats_on_floor("Herald", TIER, "Cataclysm", kind="Abyssal Warden")
    for pen in (0.0, 10.0, 20.0, 35.0):
        through = warden.damage_taken_fraction(pen)
        print(f"      {pen:>4.0f} penetration -> {through:>5.0%} of the player's "
              f"hit lands, {player_damage_to_kill_in(warden, 30.0, pen):>7,.0f} "
              "needed to kill it in 30")
    print()
    print("    Resistance is not the only layer, and until issue #481 it was")
    print("    the only one anything read. Every layer this creature has, in")
    print("    the order a hit meets them:")
    print()
    bare = warden.defender_for()
    for label, effect in (
        (f"armour {warden.armor:,.0f} at tier {TIER}",
         f"removes {damage.armor_reduction(warden.armor, TIER):.1f}% of the hit"),
        (f"resistance {warden.resistance:.0f}%",
         f"removes {warden.resistance:.1f}% of what is left"),
        (f"evasion {warden.evasion:.0f}%",
         f"avoids {warden.evasion:.1f}% of direct attacks entirely"),
        (f"block {bare.block_chance:.0f}%, "
         f"flat reduction {bare.damage_reduction:.0f}%",
         "an enemy has neither, decided on 2026-08-17, issue #488"),
    ):
        print(f"      {label:<34} {effect}")
    print(f"      {'TOGETHER':<34} {warden.damage_taken_fraction():.1%} of the "
          "hit reaches its health and shield")
    print()

    print("=" * 78)
    print("The ceiling on the combination, issue #483. A creature's armour is a")
    print("share of its Power Score and a score has no maximum, so the column")
    print("below is each archetype at the 75% armour cap: the most it could ever")
    print("stop, not what it stops at any particular tier and rarity.")
    print()
    print(f"    {'archetype':<20} {'stops at most':>14} {'headroom':>10}")
    print("    " + "-" * 46)
    for name in ARCHETYPES:
        most = most_damage_stopped(name, RARITY_ORDER[-1])
        print(f"    {name:<20} {most:>13.2f}% "
              f"{ENEMY_MITIGATION_CEILING - most:>9.2f}")
    print()
    print(f"    The ceiling is {ENEMY_MITIGATION_CEILING:.0f}%, which is what the")
    print("    reference geared character stops at tier 8. No enemy may stop")
    print("    more than the player does.")
    print()
    print("    Armour caps at 75% and resistance at 70%, so those two alone")
    print("    reach 92.5% stopped with neither one over its own cap. That is")
    print("    why the check is on the combination and not on any one field.")
    print()

    print("    Armour alone is why the figure below nearly doubled. Reading")
    print("    resistance and nothing else said 3,929 where the answer is "
          f"{player_damage_to_kill_in(warden, 30.0):,.0f}.")
    print()

    print("=" * 78)
    print("What this implies for the player. REPORTED, NOT ASSERTED.")
    print()
    from .character import Attributes, Character
    from .classes import DEMONIC_CLASSES

    rav = Character(DEMONIC_CLASSES["Ravager"], level=100,
                    attributes=Attributes(vitality=100))
    pool = rav.stat("max_health") + rav.stat("max_energy_shield")
    print(f"    A level 100 Ravager with no gear has {pool:,.0f} effective health,")
    print("    and no gear is not a real state at tier 8. It is a floor.")
    print()
    print(f"    {'enemy':<28} {'its hits you survive':>21} {'lands for':>11} "
          f"{'per hit to kill it in 30':>26}")
    print("    " + "-" * 90)
    for name, rarity in AT:
        e = stats_on_floor(rarity, TIER, "Cataclysm", kind=name)
        print(f"    {e.name:<28} {hits_to_kill_player(e, pool):>21.1f} "
              f"{e.damage_taken_fraction():>10.1%} "
              f"{player_damage_to_kill_in(e, 30.0):>26,.0f}")
    print()
    print("    The Gatekeeper one-shots a gearless character several times over,")
    print("    which is what the project owner asked for. What gear has to")
    print("    supply is the last column, and it is an output of this file")
    print("    rather than an input to it.")
    print()
    print("    The middle column is every mitigation layer the creature has,")
    print("    multiplied together. Until issue #481 it read resistance alone,")
    print("    so the last column was too low everywhere and worst against the")
    print("    two most armoured creatures: the Abyssal Warden by 48% and the")
    print("    Gatekeeper by 56%.")
