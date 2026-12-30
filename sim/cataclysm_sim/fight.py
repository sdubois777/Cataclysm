"""The Corrupted Stalker against the tier's reference character, set beside a Boss on the same floor.

WHAT IT IS FOR. The game's Corrupted Stalker (issue #1308) carries a player's numbers: its entry's Ravager class line
at the tier's reference level, its eighteen pieces at the highest affix tier a drop carries and the reference
character's gear level, and thirteen passive points. Its health and attack damage are then multiplied by a table of eight values each,
`HEALTH_MULTIPLIERS` and `DAMAGE_MULTIPLIERS`, ruled by the coordinating session on 2026-10-26 from this model run
against the game's measured build (`fitted_to_the_game`). This model computes them: per tier, the health multiplier that makes the reference character take as long to kill the Stalker as to kill a Boss on
the same floor, and the damage multiplier that makes the Stalker kill the reference character as fast as that Boss
does.

THE BOSS IS THE ONE THE GAME BUILDS, since 2026-10-30: `enemy_stats.strength_on_floor("Boss", tier, "Basic", "None",
50, floor=25)`, the middle floor of a fifty-floor Basic dungeon. Until then it was `stats_on_floor`, the design's Boss,
with a reading recorded on 2026-10-26 that the game's creatures were not scaled by tier. Issue #1569 made them follow
the enemy score, eased by the tier relief and with damage scaled by the tier, so the coordinating session ruled the
tables re-fitted to that Boss: the principle of 2026-10-26 stands -- the Stalker is as dangerous as a Boss on the same
floor -- and only the numbers it derives moved. `docs/DECISIONS.md`, 2026-10-30.

ITS POTIONS ARE COUNTED, as ruled: it holds the player's four slots of thirty charges, ten a drink, each drink healing
35% of its maximum health over three seconds, one at a time. A fight as long as the Boss's leaves time for
`min(12, seconds // 3)` drinks, each adding 35% of its maximum health to what the player must deal. A JUDGEMENT: every
drink is taken as poured in full, which is the most the potions can add.

WHAT IT CANNOT KNOW. The game builds the Stalker through `UCataclysmPlayerClassStats::ApplyTo` and this through
`Character`; the two are pinned to the same class line and affixes elsewhere, but its built health and attack damage
here are not the game's measured ones. The game test
`Cataclysm.DungeonModifierEffects.WhatACorruptedStalkerIsBuiltWithAtEachTier` prints those, and they are copied below
as `GAME_BUILT_HEALTH`, `GAME_ARMOUR` and `GAME_BLOW`. Each affix is taken at a roll of one half, the mean of the
game's draw.

A STATED LIMIT: CRITICAL STRIKES ARE LEFT OUT ON BOTH SIDES, the Boss's and the Stalker's, in both multipliers.

Pure standard library, as the whole simulation is. Run it: `python -m cataclysm_sim.fight` from `sim/`.
"""

from __future__ import annotations

import dataclasses
import math
from collections import Counter
from dataclasses import dataclass

from . import affixes as af
from . import damage as dmg
from . import enemy_stats as es
from . import player_damage as pd
from . import player_power as pp
from . import reference_build as rb
from .character import DAMAGE_TYPES, Attributes, Character, Gear
from .classes import DEMONIC_CLASSES

#: The floor the Boss stands on: the middle of a fifty-floor Basic dungeon, ruled 2026-10-25.
BOSS_DUNGEON = ("Basic", "None", 50, 25)

#: The Stalker's seconds between two blows: `CorruptedStalkerSecondsBetweenSkillUses` in the game.
STALKER_SECONDS_BETWEEN_BLOWS = 0.75

#: The player's potion rules, as `UCataclysmPotions` states them.
POTION_SLOTS = 4
POTION_MAX_CHARGES = 30
POTION_CHARGES_PER_DRINK = 10
POTION_HEAL_SHARE = 0.35
POTION_HEAL_SECONDS = 3.0

#: The Demonic entry's pieces: base, and its two affixes. `ACataclysmCorruptedStalkerCharacter`'s `DemonicEntry`.
DEMONIC_PIECES: tuple[tuple[str, tuple[af.StatAffix, af.StatAffix]], ...] = (
    ("Helm", (af.FLAT_HEALTH, af.INCREASED_ARMOR)),
    ("Cuirass", (af.FLAT_HEALTH, af.INCREASED_ARMOR)),
    ("Pauldrons", (af.FLAT_HEALTH, af.FLAT_ARMOR)),
    ("Gauntlets", (af.FLAT_DAMAGE, af.INCREASED_DAMAGE)),
    ("Greaves", (af.FLAT_HEALTH, af.FLAT_ARMOR)),
    ("Sabatons", (af.FLAT_HEALTH, af.FLAT_ARMOR)),
    ("Girdle", (af.FLAT_HEALTH, af.INCREASED_ARMOR)),
    ("Amulet", (af.FLAT_DAMAGE, af.INCREASED_DAMAGE)),
    ("Idol", (af.FLAT_DAMAGE, af.INCREASED_DAMAGE)),
) + (("Band", (af.FLAT_HEALTH, af.INCREASED_HEALTH)),) * 8 + (
    ("Greataxe", (af.FLAT_DAMAGE, af.INCREASED_DAMAGE)),
)

#: Thick Hide in full, twelve points: +1% increased armour and +0.5% increased maximum health a point.
THICK_HIDE = {"armor": 0.12, "max_health": 0.06}

#: What window ar-w1 measured in the game (2026-11-25, `17f79489a`), tiers 1 to 8, at the reference gear level: the
#: Stalker's maximum health before its multiplier, its armour, and what its basic attack took from a target with no
#: armour and no resistance. Printed by `Cataclysm.DungeonModifierEffects.WhatACorruptedStalkerIsBuiltWithAtEachTier`
#: and recorded in `docs/DECISIONS.md`. MEASURED AGAIN FOR THE WHOLE-NUMBER AFFIX RANGES AND THE ENEMY REBALANCE (issues
#: #2883 and #2884): the Stalker wears the Demonic entry's eighteen pieces, whose affixes those ranges raised, and its
#: blow is built from the rebalanced enemy damage. Window w60's figures were 945.6 ... 6902.3, 1155.3 ... 3243.8 and
#: 348 ... 2101.
GAME_BUILT_HEALTH = (1684.8, 2961.9, 4725.7, 6866.4, 9840.8, 13982.5, 16460.1, 19068.6)
GAME_ARMOUR = (1530.2, 1934.6, 2471.3, 3042.0, 3831.5, 4831.4, 5416.5, 6052.2)
GAME_BLOW = (366.7, 505.2, 733.7, 1038.8, 1433.3, 2119.9, 2354.6, 2658.6)

#: The multipliers in the game, tiers 1 to 8: `fitted_to_the_game` to two decimals, ruled by the coordinating session
#: on 2026-10-26 and re-fitted on 2026-10-30 to the Boss the game now builds (issue #1569). They were health 0.49, 0.76,
#: 0.91, 1.07, 1.15, 1.15, 1.32, 1.33 and damage 1.12, 2.12, 2.76, 3.04, 3.08, 2.95, 3.32, 3.68. The game's copies are
#: `CorruptedStalkerHealthMultipliers` and `CorruptedStalkerDamageMultipliers`. TIER 1'S DAMAGE RE-FITTED 2026-11-19,
#: 0.22 to 0.06 (0.0559 to two decimals), when issue #2749 cut tier 1's damage scale from 0.20 to 0.05 and so the Boss's
#: damage; tiers 2 to 8 and every health figure did not move.
#: RE-FITTED ON 2026-11-25 FROM WINDOW AR-W1's MEASUREMENT, for the whole-number affix ranges and the enemy rebalance
#: (issues #2883 and #2884), by the two-window order the coordinating session ruled: health 0.49, 0.77, 0.87, 1.01,
#: 1.06, 1.04, 1.19, 1.15 and damage 0.06, 0.58, 1.01, 1.39, 1.68, 1.86, 2.40, 2.97 until then. The rebalance's
#: proposal estimated 0.22 to 0.50 and 0.05 to 13.43 from the simulation alone; the game's measurement gives these.
#: TIERS 3 TO 8 RE-FITTED 2026-12-21 by the same rule, when they were scaled from tier 2 (`enemy_stats.
#: DAMAGE_SCALE_FROM_THIRD_TIER_BY_RING` and `HEALTH_SCALE_BY_TIER`): health 0.42, 0.46, 0.45, 0.51, 0.49, 0.46 and damage
#: 2.20, 3.43, 5.11, 6.93, 9.80, 13.43 until then. Tier 3's damage is 0.5750 before rounding.
#: TIERS 3 TO 8'S HEALTH RE-FITTED 2026-12-30 by the same rule, when the owner's play re-fitted those tiers: 0.36, 0.37,
#: 0.38, 0.46, 0.49 and 0.47 until then. Their damage hardly moved (tier 8's 1.26 to 1.27), because the Boss rung keeps
#: its blows (`enemy_stats.BOSS_DAMAGE_CUT_BY_TIER`).
HEALTH_MULTIPLIERS = (0.23, 0.38, 0.47, 0.50, 0.56, 0.56, 0.60, 0.62)
#: TIER 2'S DAMAGE RE-FITTED 2026-12-19, 1.00 to 0.07 (`fitted_to_the_game` gives 0.9952 before and 0.0659 after), when
#: tier 2's damage scale fell from 0.314 to 0.0208: the same rule, as dangerous as the Boss on the same floor. Tier 2's
#: health multiplier stays 0.38 (0.3761), since tier 2's health factor did not move. AND 0.07 TO 0.05 LATER THAT DAY
#: (0.0497), when tier 2's Outpost scale fell to 0.0157 as tier 2 began to rise by ring; `damage_multiplier` then gives
#: tier 2 tier 1's four figures. AND 0.05 TO 0.58 ON 2026-12-20 (0.5833), when tier 2's ordinary damage rose 11.7 times,
#: the owner's "Flat 11.7x now". The rule ties the Stalker to the Boss rung on an ordinary floor, which rises with the
#: ordinary scale, and not to the arena boss, which is held at its old plain hit. Its time to kill the reference player
#: falls from 750 s to 64 s.
DAMAGE_MULTIPLIERS = (0.05, 0.58, 0.58, 0.60, 0.66, 0.68, 0.93, 1.27)


def damage_multiplier(tier: int, ring=es.DEFAULT_RING) -> float:
    """The Stalker's damage multiplier on a dungeon rolled on `ring`: the table's, which was fitted on an Outpost's
    damage scale, times that ring's damage scale over an Outpost's at the same tier. ISSUE #2749'S RING SLICE, ruled by
    the coordinating session on 2026-11-19: the Stalker is as dangerous as a Boss on the same floor, a Boss's damage is
    multiplied by `enemy_stats.damage_scale(tier, ring)`, and the fit is linear in the Boss's damage, so the ratio
    carries the fit to every ring with no second table. At tier 1: 0.05 on an Outpost, 0.10 on a Bulwark, 0.12 on a
    Sanctuary, 0.07 on the Pillar since the re-fit of 2026-11-25 (0.06, 0.12, 0.144 and 0.084 before it); the same at tier
    2 since 2026-12-19, and at tiers 3 to 8 since 2026-12-21, when their damage scale began to rise by ring. The game's copy is
    `UCataclysmDungeonModifierEffects::CorruptedStalkerDamageMultiplier(Tier, Ring)`."""
    held = min(max(tier, 1), 8)
    return (DAMAGE_MULTIPLIERS[held - 1] * es.damage_scale(held, ring)
            / es.damage_scale(held, es.DEFAULT_RING))


def _defender(hero: Character, tier: int) -> dmg.Defender:
    return dmg.Defender(
        health=hero.stat("max_health"),
        energy_shield=hero.stat("max_energy_shield"),
        armor=hero.stat("armor"),
        evasion=hero.stat("evasion"),
        block_chance=hero.stat("block_chance"),
        damage_reduction=hero.stat("damage_reduction"),
        resistances={d: hero.stat(f"resistance_{d.lower()}") for d in DAMAGE_TYPES},
        crowd_control_resistance=hero.stat("crowd_control_resistance"),
        tier=tier,
    )


def reference_player(tier: int) -> Character:
    """The tier's reference character: the reference build at the tier's level, affix tier and gear level.

    Its 100 attribute points are spread as the reference build's 60 vitality and 40 constitution, in proportion to
    the level, so a level-12 character spends twelve.
    """
    level = pp.reference_character(tier).level
    attributes = Attributes(vitality=round(60 * level / 100), constitution=round(40 * level / 100))
    return Character(DEMONIC_CLASSES[rb.CLASS_NAME], level=level, attributes=attributes,
                     gear=rb.gear(affix_tier=pd.affix_tier_at(tier), gear_level=pd.gear_level_at(tier)))


def _stalker_pieces(tier: int) -> tuple[Counter[str], Counter[str]]:
    """The Demonic entry's pieces at the highest affix tier a drop carries, roll one half, at the reference
    character's gear level (`player_damage.gear_level_at`), as the game's `PiecesAt` has carried them since
    2026-10-25. Until then this built them at gear level nought while `fight` took the Stalker's hit from
    `player_damage.damage_per_hit`, which is at the reference gear level, so its health and damage columns were at
    different gear levels."""
    flat: Counter[str] = Counter()
    increased: Counter[str] = Counter(THICK_HIDE)
    affix_tier = af.max_affix_tier_on_a_drop(tier)
    gear_level = pd.gear_level_at(tier)
    for base_name, pair in DEMONIC_PIECES:
        base = af.base_named(base_name)
        for implicit in base.implicits:
            value = implicit.value_at(gear_level, two_handed=base.value_multiplier != 1.0)
            (flat if implicit.kind == "flat" else increased)[implicit.stat] += (
                value if implicit.kind == "flat" else value / 100.0)
        for affix in pair:
            value = affix.value_at(affix_tier, roll=0.5, gear_level=gear_level,
                                   two_handed=base.value_multiplier != 1.0)
            if affix.kind == "flat":
                flat[affix.stat] += value
            else:
                increased[affix.stat] += value / 100.0
    return flat, increased


def stalker_gear(tier: int) -> Gear:
    """The Demonic entry's pieces as `Gear`, without their attack damage, which `stalker_hit` composes."""
    flat, increased = _stalker_pieces(tier)
    flat.pop("attack_damage", None)
    increased.pop("attack_damage", None)
    return Gear(flat=dict(flat), increased=dict(increased),
                weapon_base={"attack_speed": af.attack_speed_of(af.base_named("Greataxe"))})


def stalker_hit(tier: int) -> float:
    """One non-critical blow of its basic attack: every flat attack damage its pieces carry, times one plus every
    increase, the three-bucket pipeline with no more multiplier and the basic attack's 100%.

    FROM ITS OWN PIECES, AS THE GAME BUILDS IT. Until 2026-10-26 this was `player_damage.damage_per_hit` for a Greataxe
    with four damage affixes, which is the reference player's hit and not the Stalker's, and it fell about a third
    short of the game's measured blow (224.6 against 348.0 at tier 1). Three terms were missing, each found by
    reading: the eight Bands' implicit flat attack damage; the Greataxe's two affixes doubled, as a two-handed weapon's
    are; and every affix at a roll of one half and the highest affix tier a drop carries, where `damage_per_hit` takes
    a full roll at the reference affix tier. With all three it is within 1.5% of the game's at every tier; the rest is
    not measured.
    """
    flat, increased = _stalker_pieces(tier)
    return flat["attack_damage"] * (1.0 + increased["attack_damage"])


def stalker(tier: int) -> Character:
    """The Stalker as the simulation builds it: the Ravager line at the reference level, no attribute points."""
    return Character(DEMONIC_CLASSES[rb.CLASS_NAME], level=pp.reference_character(tier).level,
                     attributes=Attributes(), gear=stalker_gear(tier))


def _landed(hit: float, damage_type: str, against: dmg.Defender) -> float:
    """The share of a hit of this size and type that reaches the defender's health."""
    attacker = dmg.Attacker(damage=hit, damage_type=damage_type)
    return dmg.average_damage_taken(attacker, against) / hit if hit > 0 else 0.0


@dataclass(frozen=True)
class StalkerFight:
    tier: int
    boss_seconds_to_kill: float
    boss_seconds_to_kill_the_player: float
    stalker_built_health: float
    stalker_hit: float
    drinks: int
    health_multiplier: float
    damage_multiplier: float
    player_dps_on_stalker: float

    def stalker_seconds_to_kill(self) -> float:
        """How long the reference character takes to kill the Stalker at its health multiplier, drinks included."""
        healed = POTION_HEAL_SHARE * self.drinks
        return self.stalker_built_health * self.health_multiplier * (1.0 + healed) / self.player_dps_on_stalker


def fight(tier: int) -> StalkerFight:
    """The multipliers that set the Stalker beside the Boss at a tier."""
    player = reference_player(tier)
    player_defender = _defender(player, tier)
    player_dps = pd.damage_per_second(tier)

    boss = es.strength_on_floor("Boss", tier, *BOSS_DUNGEON[:3], floor=BOSS_DUNGEON[3])
    boss_seconds = boss.effective_health / (player_dps * boss.damage_taken_fraction())
    boss_hit = boss.average_damage_per_hit
    boss_dps_on_player = boss_hit * _landed(boss_hit, boss.damage_type, player_defender) / boss.attack_interval
    boss_kills_in = player_defender.health / boss_dps_on_player

    hunter = stalker(tier)
    hunter_defender = _defender(hunter, tier)
    built_health = hunter.stat("max_health")
    player_hit = pd.damage_per_hit(tier)
    player_dps_on_stalker = player_dps * _landed(player_hit, "Demonic", hunter_defender)
    drinks = min(POTION_SLOTS * POTION_MAX_CHARGES // POTION_CHARGES_PER_DRINK,
                 int(boss_seconds // POTION_HEAL_SECONDS))
    health_multiplier = boss_seconds * player_dps_on_stalker / (built_health * (1.0 + POTION_HEAL_SHARE * drinks))

    hit = stalker_hit(tier)
    landed = _landed(hit, "Demonic", player_defender)
    damage_multiplier = boss_dps_on_player * STALKER_SECONDS_BETWEEN_BLOWS / (hit * landed)
    return StalkerFight(tier, boss_seconds, boss_kills_in, built_health, hit, drinks, health_multiplier,
                        damage_multiplier, player_dps_on_stalker)


def fitted_to_the_game(tier: int) -> StalkerFight:
    """`fight`, with the Stalker's built health, armour and blow replaced by the game's measured ones. The ruled
    tables are this to two decimals."""
    row = fight(tier)
    player_defender = _defender(reference_player(tier), tier)
    hunter_defender = dataclasses.replace(_defender(stalker(tier), tier), health=GAME_BUILT_HEALTH[tier - 1],
                                          armor=GAME_ARMOUR[tier - 1])
    player_dps = pd.damage_per_second(tier)
    player_dps_on_stalker = player_dps * _landed(pd.damage_per_hit(tier), "Demonic", hunter_defender)
    built_health = GAME_BUILT_HEALTH[tier - 1]
    health_multiplier = row.boss_seconds_to_kill * player_dps_on_stalker / (
        built_health * (1.0 + POTION_HEAL_SHARE * row.drinks))
    boss_dps_on_player = player_defender.health / row.boss_seconds_to_kill_the_player
    hit = GAME_BLOW[tier - 1]
    damage_multiplier = boss_dps_on_player * STALKER_SECONDS_BETWEEN_BLOWS / (
        hit * _landed(hit, "Demonic", player_defender))
    return StalkerFight(tier, row.boss_seconds_to_kill, row.boss_seconds_to_kill_the_player, built_health, hit,
                        row.drinks, health_multiplier, damage_multiplier, player_dps_on_stalker)


def table() -> list[StalkerFight]:
    return [fight(tier) for tier in range(1, 9)]


def report() -> str:
    lines = ["tier  boss TTK s  boss kills s  stalker health  stalker hit  drinks  health x (game-fitted, ruled)"
             "  damage x (game-fitted, ruled)"]
    for row in table():
        game = fitted_to_the_game(row.tier)
        lines.append(f"{row.tier:>4}  {row.boss_seconds_to_kill:>10.1f}  {row.boss_seconds_to_kill_the_player:>12.1f}"
                     f"  {row.stalker_built_health:>14.0f}  {row.stalker_hit:>11.1f}  {row.drinks:>6}"
                     f"  {row.health_multiplier:>6.2f} ({game.health_multiplier:.2f}, "
                     f"{HEALTH_MULTIPLIERS[row.tier - 1]:.2f})"
                     f"  {row.damage_multiplier:>6.2f} ({game.damage_multiplier:.2f}, "
                     f"{DAMAGE_MULTIPLIERS[row.tier - 1]:.2f})")
    return "\n".join(lines)


if __name__ == "__main__":
    print(report())
    if not all(math.isfinite(r.health_multiplier) and math.isfinite(r.damage_multiplier) for r in table()):
        raise SystemExit("a multiplier is not finite")
