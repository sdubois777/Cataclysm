"""What each enemy DOES, in the same vocabulary a player skill is written in.

WHAT THIS IS FOR. `enemy_stats.py` gives every enemy health, damage, armour,
attack interval, movement speed, evasion and resistance. None of that says what
an enemy does with its turn. Issue #29 is the epic that asks, and it is split one
enemy at a time: #348 the Imp, #349 the Succubus, #350 the Hellhound, #351 the
Brute, #352 the Corrupted Sentinel, #353 the Abyssal Warden, #354 the Gatekeeper.

**All seven are filled in: the Imp, the Succubus, the Hellhound, the Brute, the
Corrupted Sentinel, the Abyssal Warden and the Gatekeeper.** An archetype with no
entry here has no designed abilities yet,
and asking for one raises rather than returning an empty list, so a missing
design cannot be mistaken for a finished one.

THE VOCABULARY IS THE PLAYER'S, DELIBERATELY. An ability is a `Shape` plus
`Params`, the same two columns `game/Data/WeaponSkills.csv` already carries for
player skills, in the same units: radii and ranges in metres, durations in
seconds. `docs/Cataclysm_GDD_v2.md` section V lists the seven shapes and section
X's Attack Telegraphs subsection already draws an enemy's ground marker from
those same numbers. Reusing them means an enemy ability needs no second executor
in the engine and no second authoring format.

WHERE THIS ENDS UP. Issue #355 publishes the archetype numbers as a table under
`game/Data/` that the engine can load. These rows go with them. Until that lands
this module is the single machine-readable copy, and
`tools/tests/test_enemy_abilities.py` checks the design document against it
rather than the other way round.

WHY THE RING MATHS IS HERE AND NOT IN THE DOCUMENT. `ring_capacity` and
`attackers_within_reach` are the whole of the Imp's pack design. They take the
body radius from `enemy_stats.py` and produce the number of attackers, so the
design document's pack figures are recomputed rather than restated. If somebody
changes a body radius, the count changes here and the document's table stops
matching, which is the failure this arrangement exists to cause.
"""

from __future__ import annotations

import math
from dataclasses import dataclass, field

from .enemy_stats import ARCHETYPES, Archetype, archetype

#: The eight shapes from `docs/Cataclysm_GDD_v2.md` section V, spelled the way
#: the `Shape` column of `game/Data/WeaponSkills.csv` spells them.
#:
#: `Deployable` was the eighth, added with issue #338. No enemy ability uses it,
#: and it is listed here anyway because this tuple has to hold every shape the
#: skill data uses: a test compares the two and fails when they drift apart.
SHAPES = ("Strike", "Projectile", "SelfBuff", "Movement", "Summon", "Deployable",
          "Aura", "Debuff")

#: Which parameter names each shape reads. Same names and same meanings as the
#: player skill rows use. A key outside its shape's list is a typo that would be
#: read as nothing by whatever executes the shape.
#:
#: THIS IS A COPY. `SHAPE_PARAMS` in `tools/generate_datatables.py` is the same
#: table and is what validates the player skill sheet. The two are checked
#: against each other by `tools/tests/test_enemy_abilities.py`, because a copy
#: in this project has silently drifted before.
#:
#: A PROJECTILE STATES `Speed` OR `Arc`, NOT BOTH. `Speed` is centimetres per
#: second and describes something travelling flat, which is every one of the 398
#: player projectile rows. `Arc` describes a LOB following real projectile motion
#: onto the point it was aimed at: steady speed across the ground and a descent
#: that accelerates. It is how high the shot rises above the straight line to
#: where it lands, as a fraction of the distance thrown, so the shape holds at
#: every range.
#:
#: A LOB HAS NO SINGLE SPEED TO STATE, because it is slowest at the top of its
#: arc and fastest as it lands. Issue #465 established that and stated a FLIGHT
#: TIME instead. Issue #474 replaced the flight time with this, because gravity
#: and a fixed time together fix the whole vertical part of the trajectory
#: whatever the distance, so every short lob became a near-vertical mortar. The
#: flight time is now derived: a parabola sags `g * t * t / 8` below its own
#: chord, so an arc of `Arc * range` is in the air for
#: `sqrt(8 * Arc * range / g)`.
SHAPE_PARAMS: dict[str, tuple[str, ...]] = {
    # `Detonates` and `CommandStrike` joined on 2026-11-24 with the Death skills
    # (issue #2885, the draft's N3 and N4), for the Greatsword's Gravebell; the
    # caster's minions explode, so no enemy ability uses either.
    # `KillFervour` joined the same day with slice DS3 (the draft's N6) on
    # Strike, Projectile, Movement and Debuff: extra Fervour for a kill. No
    # enemy ability uses it.
    # `SpendsAllFervour` and `CashInRadius` joined the same day with slice DS4
    # (the draft's N13 and N15): the Wand's Requiem spends every Fervour held,
    # and the Fist's Quietus cashes in its caster's ailments. No enemy ability
    # uses either.
    # `BurstPercentOfMaximumHealth` joined with slice DS5 (N14, the Fist's
    # Gravetouch). No enemy ability uses it.
    "Strike": ("Radius", "Angle", "MaxTargets", "Duration", "Interval",
               "DisarmsUntilRecalled", "Detonates", "CommandStrike",
               "KillFervour", "SpendsAllFervour", "CashInRadius",
               "BurstPercentOfMaximumHealth",
               # `WallImpactPercent` joined on 2026-11-28 with the War weapon
               # skills (issue #2972, Haymaker's impact). No enemy ability uses it.
               "WallImpactPercent",
               # `MoreAgainstHeavilyArmoured` joined the same day (Sundering
               # Arc's more against a heavily armoured archetype). No enemy
               # ability uses it.
               "MoreAgainstHeavilyArmoured",
               # The three keys of W8, a trap that casts its own row, joined on
               # 2026-11-28 with the War weapon skills' slice WS3 (issue #2972:
               # Proximity Mine, Snare Line, Impaler, Gut Wire). No enemy
               # ability places a trap.
               "PlacesTrap", "TriggerRadius", "ArmingSeconds",
               # Gut Wire's line a metre ahead and Shield Bash's bonus after a
               # block, joined on 2026-12-23. No enemy ability uses any.
               "LaidAsWire", "LaidAhead", "BlockedDamageWithin",
               # Executioner's Arc's execute and gated stagger, and a share of
               # armour each blow ignores, joined on 2026-11-29 with slice WS4a
               # (issue #2972). No enemy ability uses them.
               "KillsBelowPercent", "StaggerAbovePercent", "ArmourIgnored",
               # Skull Splitter's gore, the ailment a killing blow's explosion
               # lays, joined on 2026-11-29 with slice WS4c (issue #2972). No
               # enemy ability uses it.
               "OnDeathAilment", "OnDeathAilmentMagnitude",
               # The Void Warhammer's Fault, whose blow lands again later,
               # joined on 2026-12-21. No enemy ability uses it.
               "StrikesAgainAfter",
               # The Void Fist's Rip Away, whose blow gives a share of its
               # damage back as health, joined the same day. No enemy ability
               # uses it.
               "LifeLeech",
               # The Void Wand's Silence, whose blow leaves what it hit only its
               # basic attack, and the Void Whip's Crack Together, whose pull
               # draws to the farthest enemy hit, joined the same day. No enemy
               # ability uses either.
               "SilenceSeconds", "PullsToFarthest"),
    # A PROJECTILE MAY REPEAT since 2026-09-01. Butcher's Bill throws thirty
    # axes over ten seconds, which needs the Count, Duration and Interval a
    # Summon has always had. No enemy ability uses them on a projectile yet.
    "Projectile": ("Range", "Radius", "Pierce", "Returns", "Speed", "Arc",
                   "Count", "Duration", "Interval", "TargetMode",
                   "ScalesWithAttackSpeed", "Bounces", "SpreadCurses",
                   "CommandStrike",
                   "TetherTargets", "TetherLength", "TetherDuration",
                   # N3, issue #2885: the Staff's Marrow Lance.
                   "Detonates",
                   # N6, slice DS3: Restless Spirits and Hungering Soul.
                   "KillFervour",
                   # N19, slice DS5: the Spear's Soul Lance.
                   "HitFervour", "HitFervourPerCast",
                   # The Crossbow draft's C1, slice DS5: Coffin Nail.
                   "CritChanceAgainst", "CritChanceAgainstMax",
                   # `DisarmsUntilRecalled` joined Projectile on 2026-11-28 with
                   # the War weapon skills (issue #2972, Sundering Throw). No
                   # enemy ability uses it.
                   "DisarmsUntilRecalled",
                   # W8's three keys joined the same way (issue #2972, slice
                   # WS3: Bolt Trap). No enemy ability places a trap.
                   "PlacesTrap", "TriggerRadius", "ArmingSeconds",
                   # A delayed cast at a marked point, a rack scattered over
                   # it and a trap where each throw lands joined the same
                   # slice (Artillery Barrage). No enemy ability uses them.
                   "CastDelay", "ScatterRadius", "LeavesTrapWhereItLands",
                   "TrapBlastRadius",
                   # Armor Piercing Bolt's share of armour ignored joined with
                   # slice WS4a (issue #2972). No enemy ability uses it.
                   "ArmourIgnored",
                   # Worldbreaker's channel, the caster held while the use
                   # waits out its delay, joined with slice WS4d (issue #2972).
                   # No enemy ability uses it.
                   "HoldsDuringDelay",
                   # A straight shot that ends at the aimed point rather than
                   # flying its whole range joined on 2026-12-02 (Dark Star,
                   # Bile Flask, Nightshade, Blood Pyre, Sundering Throw). No
                   # enemy ability uses it: enemies fire their own shots.
                   "LandsAtAim",
                   # A pull toward where the area lands, and one made as the
                   # delay begins, joined on 2026-12-21 with the first Void
                   # weapon skills (No Way Out, Fallen Moon). No enemy ability
                   # uses either.
                   "PullsToLandingPoint", "PullsAtDelayStart",
                   # The Void Spear's Anchor, whose shot draws the enemies near
                   # the one it strikes, joined the same day. No enemy ability
                   # uses it.
                   "PullsNeighboursWithin"),
    # `Interval` joined on 2026-09-02 with the Spear's Held Fast, which is
    # the first self buff that repeats. No enemy ability states it yet.
    # `HoldsFervour` joined on 2026-11-24 with slice DS3 (the Death draft's N8,
    # Cold Blood). No enemy ability uses it.
    # `MeleeReachMetres` and `EveryBlow` joined with slice DS4 (N21 and N17,
    # Grim Reach, Hemlock and Death Grip). No enemy ability uses either.
    # `StrikesOnCritical` joined with slice DS5 (the Crossbow draft's C2,
    # Carrion Crows). No enemy ability uses it.
    # `Grants` and `KillRefreshesDuration` joined on 2026-11-28 with the War
    # weapon skills (issue #2972, W6 and Battle Rage's refill). No enemy ability
    # uses either.
    # `Taunts` joined SelfBuff the same day (Warcry: the enemies within the
    # row's Radius of the caster are taunted for `Taunts` seconds at the cast).
    # No enemy ability uses it.
    "SelfBuff": ("Duration", "Interval", "Radius", "RangeIncrease",
                 # The Greatsword's Unbroken, 2026-12-23. No enemy ability uses them.
                 "MostMoreDamage", "MovingLosesMoreDamage",
                 "HoldsFervour", "MeleeReachMetres", "EveryBlow",
                 "StrikesOnCritical", "Grants", "KillRefreshesDuration",
                 "Taunts",
                 # Iron Skin's stagger turned into a damage bonus joined on
                 # 2026-11-29 with slice WS4a (issue #2972). No enemy ability
                 # uses it.
                 "StaggerBecomesDamage", "StaggerBecomesDamageSeconds",
                 # Figures laid on allies at the cast, a gadget's health
                 # raised, blocked damage stored and reflected, and a share of
                 # maximum health on every hit, joined the same day with slice
                 # WS4b (issue #2972). No enemy ability uses them.
                 "AllyRadius", "AllySharePercent", "AllyDamageTakenLess",
                 "AllyGadgetsOnly", "GadgetHealthPercent",
                 "StoresBlockedDamage", "ReflectsBlockedPercent",
                 "HitBonusOfMaximumHealth",
                 # A ring of traps left at the cast, their own ailment, its
                 # magnitude held while the buff runs and the rest set off when
                 # it ends, joined the same day with slice WS4c (issue #2972,
                 # Death by a Thousand Cuts). No enemy ability uses them.
                 "LeavesTrapsInARing", "RingRadius", "TrapBlastRadius",
                 "TriggerRadius", "ArmingSeconds", "TrapAilment",
                 "TrapAilmentMagnitude", "TrapMagnitudeWhileBuffRuns",
                 "TrapsGoOffAtEnd",
                 # Shield Wall's shelter behind the wall the buff raises,
                 # joined the same day with slice WS4d (issue #2972). No enemy
                 # ability uses it.
                 "WallSheltersPercent",
                 # The Void Warhammer's Weight, whose every blow draws the
                 # enemies near the one struck, joined on 2026-12-21. No enemy
                 # ability uses it.
                 "PullsNeighboursWithin",
                 # The Void Fist's Appetite, whose holder's blows kill what they
                 # leave below a share of its health, joined the same day. No
                 # enemy ability uses it.
                 "KillsBelowPercent",
                 # The Void Dagger's Hollow Edge, whose holder's hits come again
                 # a moment later, joined on 2026-12-22. No enemy ability uses
                 # either.
                 "HitsAgainPercent", "HitsAgainAfter"),
    # `MaxTargets` JOINED ON 2026-09-01, and the engine had always read it: all
    # three movement modes that hit anything hand it straight to the targeting
    # search. The Spear's Nail Down impales "the first enemy you reach" where the
    # Whip's Reel takes "every enemy the line crosses", and without this the two
    # charges have no way to differ. No enemy ability states it yet.
    # `Detonates` joined on 2026-11-24 (issue #2885, N3): Barrow Leap, Open Grave
    # and Grave Return. No enemy ability uses it.
    # `MaxDuration` joined with slice DS3 (N10, Danse Macabre). No enemy ability
    # uses it.
    "Movement": ("Mode", "Range", "Radius", "MaxTargets", "Duration", "Interval",
                 "RearHits", "Detonates", "KillFervour", "MaxDuration",
                 # A blink away from the aim, the War weapon skills' W12 (issue
                 # #2972, 2026-11-28): Recoil Dash. No enemy ability states it.
                 "Backward",
                 # `SetsOffTrapsWithin` joined the same day (W11, Cavalry
                 # Charge's trap set-off). No enemy ability states it.
                 "SetsOffTrapsWithin",
                 # A trap left at the departure point joined with slice WS3
                 # (Grapple). No enemy ability leaves a trap.
                 "LeavesTrapAtDeparture", "TrapBlastRadius",
                 # A departure trap left only when the move passed an enemy,
                 # standing its own life, striking each enemy once and laying
                 # its own ailment, with W8's two figures, joined with slice
                 # WS4c (issue #2972, Vanishing Trap). No enemy ability leaves
                 # a trap.
                 "TriggerRadius", "ArmingSeconds", "DepartureTrapNeedsEnemyWithin",
                 "TrapLifeSeconds", "TrapStrikesEach", "TrapAilment",
                 "TrapAilmentMagnitude",
                 # The Void Spear's Vanishing Point, a blink that draws what it
                 # struck to the place it left, joined on 2026-12-21. No enemy
                 # ability uses it.
                 "PullsToStart",
                 # The Void Wand's Step Between, a blink that silences, and the
                 # Void Whip's Dragged Under, one that takes the enemies near it
                 # along, joined the same day. No enemy ability uses either.
                 "SilenceSeconds", "TakesEnemiesAlong",
                 # Foul Wake's ground, only where the blink began, joined on
                 # 2026-12-23. No enemy ability uses it.
                 "GroundAtStartOnly",
                 # The Void Dagger's Trade Places, a swap with an enemy, joined
                 # on 2026-12-22. No enemy ability uses it.
                 "SwapsWithEnemy",
                 # Whom Shockwave Leap and Whip Swing stun, joined on
                 # 2026-12-23. No enemy ability uses either.
                 "StunRadius", "StunTargets"),
    # `Taunts` joined on 2026-11-24 with the Death skills (issue #2885, the
    # Crossbow draft's C3) on Summon and Deployable: what a row raises or places
    # taunts the enemies within the row's Radius of it. No enemy ability uses it.
    # `Permanent` and `MinionsLayEffect` joined the same day with slice DS2 (the
    # draft's N1 and N11), for the permanent raises. No enemy ability uses them.
    # `CollapseBursts` joined with slice DS4 (N12, Grave Mouth). No enemy ability
    # uses it.
    "Summon": ("Range", "Radius", "Count", "MaxActive", "Duration", "Interval",
               "Minions", "MaxTargets", "Possess", "FervourReserve",
               "HealthThresholdPercent", "Taunts", "Permanent",
               "MinionsLayEffect", "CollapseBursts"),
    # `FervourReserve` joined on 2026-09-08, when the project owner ruled that
    # every minion and gadget skill reserves Fervour rather than only the one
    # that takes thralls. Bolt Turret, Ballista and Iron Fortress are all
    # Deployable and all three gained the key. No enemy ability uses it.
    # `SiphonsAround` joined on 2026-11-26 with the Death Crossbow's Effigy (the
    # Death finish slice A): what the row places widens its placer's Siphon. No
    # enemy ability uses it.
    # `TrapFervourReserve` joined on 2026-12-02 with the Saboteur rework's slice
    # (a): what each trap a Deployable row places reserves (Iron Fortress's spike
    # traps). No enemy ability uses it.
    # `RingRadius` joined on 2026-12-23: Iron Fortress's five stand round its
    # user. No enemy ability uses it.
    "Deployable": ("Range", "Radius", "Count", "MaxActive", "Duration",
                   "Interval", "Minions", "HealthPercent", "FervourReserve",
                   "TrapFervourReserve", "Taunts", "SiphonsAround",
                   "RingRadius"),
    # `RearHitsSeconds` joined on 2026-12-21 (issue #2885, Grave Shroud): the
    # caster's hits count as from behind for that long. No enemy ability uses it.
    # The last three joined on 2026-12-22 (Feeding Dark): what a death inside pays,
    # and how much a Boss loses for the same. No enemy ability uses them.
    "Aura": ("Radius", "Duration", "Interval", "RearHitsSeconds", "DeathHealthPercent", "DeathCooldownSeconds",
             "BossHealthStepPercent"),
    # `SpreadWhen` and `SpreadRadius` joined on 2026-09-02 with the
    # Wand's Hex of Cinders. No enemy ability states either yet.
    # `KillFervour` joined on 2026-11-24 with slice DS3 (N6), for the Sword's
    # Death Warrant. No enemy ability states it.
    # `RisesAs` joined the same day (N5, Death Rattle). No enemy ability uses it.
    # `FearSeconds` joined on 2026-12-21 (the Void Wand's Dread Whisper). No
    # enemy ability uses it: a creature that frightens states its own figure.
    "Debuff": ("Range", "Radius", "MaxTargets", "Duration",
               "SpreadWhen", "SpreadRadius", "KillFervour", "RisesAs", "FearSeconds"),
}

#: Riders any shape may carry, from the same section of the design document.
#: Also a copy of `SHAPE_RIDERS` in `tools/generate_datatables.py`.
#:
#: `Knockback` MOVED HERE FROM `Strike` on 2026-08-15, issue #626. Displacement
#: is not specific to one kind of skill: a strike, a leap, a charge and an enemy
#: slam can all shove. While it was a Strike parameter, Shockwave Leap knocked
#: back in its prose and could not say so in its data, and two of the three enemy
#: abilities that will displace the player are charges, which are Movement.
#: `GroundHitsAllies` IS IN THE VOCABULARY AND NO ABILITY USES IT. The
#: Hellhound's trail and the Gatekeeper's Soulfall both carried it until
#: 2026-08-20, when the project owner set the rule that a creature does not
#: burn itself or its own side. The word is kept rather than deleted, by the
#: owner's choice, so that the option is on the record as considered and
#: rejected rather than never thought of.
#: `test_nothing_burns_its_own_side` refuses an ability that sets it.
#: `ForcedMovement` JOINED ON 2026-09-01 and does not replace `Knockback`. A
#: shove is metres away from the caster and that is all Knockback ever meant;
#: the new rider carries the verbs a distance cannot say -- knockdown, launch,
#: pull, drag and pin. No enemy ability writes it yet.
RIDERS = ("GroundRadius", "GroundDuration", "GroundPercent", "GroundHitsAllies",
          # `GroundAcrossArc` joined on 2026-12-18 with Molten Cleave's line of
          # slag across its arc. No enemy ability states it.
          "GroundAcrossArc",
          "Burn", "Effect", "StunSeconds", "FinalHitPercent",
          # `BurnsAttackers` joined on 2026-09-02 with the Greataxe's Burning
          # Wrath, which says "any enemy that strikes you in melee is set
          # alight". `Burn` above says a skill burns; this says whom. No enemy
          # ability states it yet.
          "BurnsAttackers",
          "HealthCostPercent", "Knockback",
          "MoreDamagePer", "IncreasedDamagePer", "DurationPer", "ScalingSource",
          # `MoreDamageFromBehind` joined on 2026-09-02 with the Dagger's
          # Emberpierce. No enemy ability states it yet.
          "MoreDamageFromBehind",
          "ForcedMovement", "ForcedMovementDistance", "ForcedMovementDuration",
          "Terrain", "TerrainSize", "TerrainDuration",
          "Requires", "EffectDuration", "EffectMagnitude",
          # `AllyIncreasedDamage` joined on 2026-09-02 with Conflagration,
          # "allies within it deal 8% increased fire damage". It is the one
          # rider that gives rather than takes, and the only one so far that an
          # enemy ability could not sensibly state: nothing in the game buffs a
          # creature's allies. Issue #1182.
          "AllyIncreasedDamage",
          # THE DAMAGE-TYPE AURAS' OWN, 2026-11-25: Pall of Ending's More, Conflagration's burn passing at a
          # death, and Blood and Iron's four. Player rows only, as `AllyIncreasedDamage` is; listed so the two
          # vocabularies stay one.
          "AllyMoreDamage", "BurnPassesOnDeath", "EnemyArmourRemoved", "EnemyMovementSpeedReduced",
          "AllyMovementSpeed", "AllyImmune",
          # `HealthFromHitTaken` joined on 2026-09-02 with Living Pyre,
          # "returns health equal to 25% of the damage that hit dealt". It is
          # the other half of the event `ScalingSource=HitTaken` reads. No
          # enemy ability states it yet. Issue #1162.
          "HealthFromHitTaken",
          # The three store keys joined on 2026-09-02 with Martyr's Ember,
          # which holds a share of the damage its holder takes and gives it
          # back on the blows it lands. No enemy ability states any of them
          # yet. Issue #1162.
          "StoresFromHitTaken", "StoreCapPercent", "StoreSpentPerHit",
          # `OwnGroundRegenPercent` joined on 2026-09-02 with Blood Pyre,
          # "standing in your own pyre doubles your health regeneration". It is
          # the one thing a patch of burning ground gives the person who left
          # it. No enemy ability states it yet. Issue #1162.
          "OwnGroundRegenPercent",
          # `HoldForbids` joined on 2026-09-02 with The Whole Weight, "you
          # cannot move, act or be healed". Moving is refused for every held
          # swing and needs no key; this carries the other two. No enemy
          # ability states it yet. Issue #1162.
          "HoldForbids",
          # Immune joined on 2026-09-02 with the Greatsword. Seven rows
          # across four weapons state one. No enemy ability does yet.
          "Immune",
          "OnDeath", "OnDeathRange", "ConsumeBurn", "ConsumeRadius",
          "SpreadWhen", "SpreadRadius",
          "MaxDamagePercent", "MinDamagePercent",
          "ChargeTime", "ChargeBreaksOn", "RefundsCooldown", "Untargetable",
          # RefundsMana joined on 2026-12-16 with Mercy Stroke, whose Heavy lost
          # its cooldown: a kill returns the mana the use cost. No enemy ability does.
          "RefundsMana",
          # PassesThroughEnemies joined on 2026-11-26 with the Death skills merge:
          # the Staff's Wraithwalk walks through enemy bodies. No enemy ability does.
          "PassesThroughEnemies",
          # `LandsAtAim` joined on 2026-12-02 with the ruling that a straight
          # player shot flies its whole range. No enemy ability states it.
          "LandsAtAim",
          # Four joined on 2026-11-17 for the Corrupted Stalker's weapon kits,
          # issue #2580: a stated ailment, a damage roll's two ends, and a
          # random pick among named effects. No enemy ability states any yet.
          "Ailment", "DamageRollMin", "DamageRollMax", "EffectPick",
          # Eight joined on 2026-11-28 with the War weapon skills' slice WS1,
          # issue #2972: an ailment's chance and magnitude, armour removed, damage
          # taken increased and a stagger. No enemy ability states any yet.
          "AilmentChance", "AilmentMagnitude", "ArmourRemoved", "ArmourRemovedDuration",
          "ArmourRemovedCap", "DamageTakenIncreased", "DamageTakenIncreasedDuration", "Stagger",
          # `GroundAilment` joined on 2026-11-28 with the War weapon skills'
          # slice WS2 (issue #2972, Sundering Throw's embedded sword). No enemy
          # ability states it.
          "GroundAilment",
          # `GroundPullSpeed` joined on 2026-12-21 with the Void Staff's Gravity
          # Well, whose ground draws enemies in. No enemy ability states it.
          "GroundPullSpeed")

#: How long a target is immune to being stunned again, from the anti-stun-lock
#: rule in section VI of `docs/Cataclysm_GDD_v2.md`. Any ability that stuns has
#: to sit at least this far apart, whatever slot it is in, or it spends its uses
#: on a target that cannot be stunned.
STUN_IMMUNITY_WINDOW = 5.0

#: The longest stun any designed player skill grants, Shield Bash's. An
#: enemy ability that held the player still for longer than the player's own
#: best hold would be the failure the anti-stun-lock section is written
#: against. The four skills that stun run 0.75, 0.75, 1.0 and 1.5 seconds.
LONGEST_DESIGNED_STUN = 1.5

#: The six values a Movement shape's `Mode` may take. Three were added on
#: 2026-09-01 with the Demonic verb rewrite: `Swap` exchanges the caster's
#: position with a minion's, `Recall` returns to a mark left earlier rather than
#: departing, and `Flicker` repeats, arriving at one enemy after another. No
#: enemy ability uses any of the three.
MOVEMENT_MODES = ("Leap", "Charge", "Blink", "Swap", "Recall", "Flicker", "Inside")

#: The seven slots in `game/Data/SkillSlots.csv`. An enemy ability declares one
#: for the same reason a player skill does: the slot says what kind of thing it
#: is and, for everything except Basic, what its cooldown band is. Only Basic
#: runs on the archetype's attack interval; only Aura is held on with no
#: cooldown at all.
SLOTS = ("Basic", "Heavy", "Special", "Support", "Aura", "Ultimate", "Movement")

#: The four shapes the Attack Telegraphs subsection of the design document gives
#: a ground marker to. An ability in one of the other three -- SelfBuff, Summon,
#: Debuff -- has no marker to draw, so it is read off the caster's animation and
#: answered by interrupting rather than by walking out of it.
TELEGRAPHED_SHAPES = ("Strike", "Projectile", "Aura", "Movement")

#: The player's capsule radius in metres. `CapsuleRadius` is 42 centimetres in
#: `game/Source/Cataclysm/Character/CataclysmPlayerCharacter.cpp`. Every ring of
#: enemies is measured from the player's centre, and the innermost one starts at
#: the player's own edge, so this is the offset every ring sits on top of.
PLAYER_BODY_RADIUS = 0.42

#: A marker smaller than this is smaller than the creature standing in it, so
#: there is nowhere to walk. Stated in the Attack Telegraphs subsection of
#: `docs/Cataclysm_GDD_v2.md` and repeated here because `is_telegraphed` applies
#: it. `tools/tests/test_enemy_telegraphs.py` owns the same figure.
SMALLEST_USEFUL_MARKER_METRES = 1.0

#: The reaction allowance in the walk-out wind-up formula, and the slowest class
#: in metres per second. Both from the Attack Telegraphs subsection.
REACTION_ALLOWANCE = 0.4
WALK_OUT_SPEED = 3.5

#: How long a QUICK CAST takes from the decision to fire to the bolt leaving, in
#: seconds. Issue #2808, from the owner's playtest of 2026-11-21: "sometimes
#: enemies should be able to just shoot a fireball at you as long as you can see
#: it". The second kind of attack in the Attack Telegraphs subsection of
#: `docs/Cataclysm_GDD_v2.md`: a flat bolt narrow enough to be stepped around
#: after it is fired draws no lane, and the bolt in flight is the warning.
#:
#: A JUDGEMENT, BOUNDED BY THE GENRE. Path of Exile's caster monsters fire a
#: Fireball after a cast of 0.85 to 1.33 seconds and its player gem casts in
#: 0.75 (poedb.tw, recorded with the decision in `docs/DECISIONS.md`). Half a
#: second is quicker than all of them, which is what the owner asked for, and
#: it is the reaction allowance plus a tenth, so the cast itself is long enough
#: to be seen. `quick_cast_dodge_distance` is what makes it fair.
QUICK_CAST_SECONDS = 0.5


@dataclass(frozen=True)
class Ability:
    """One thing an enemy can do.

    `shape` and `params` are exactly what a player skill row carries, so an
    ability can be executed by the same code and its telegraph marker drawn from
    its own numbers.
    """

    name: str
    shape: str

    #: Which of the seven slots in `game/Data/SkillSlots.csv` it behaves like.
    #: Basic runs on the archetype's attack interval; Aura is held on while the
    #: creature lives; everything else runs on `cooldown`.
    slot: str
    params: dict[str, float | str] = field(default_factory=dict)

    #: Seconds before it may be used again. Zero for a Basic attack, which runs
    #: on the archetype's attack interval, and for an Aura, which is held on.
    cooldown: float = 0.0

    #: A QUICK CAST: a flat Projectile fired `QUICK_CAST_SECONDS` after the
    #: decision, drawing no lane. The bolt in flight is the warning, so it must
    #: be narrow enough to step around once it is seen; see
    #: `quick_cast_dodge_distance` and `_check_every_quick_cast_can_be_stepped_
    #: around_in_flight`. Issue #2808.
    quick_cast: bool = False

    #: How long its animation takes, at the speed it was made at, from its first
    #: frame to the blow or the release, in seconds. The wind-up is never shorter
    #: than this: see `warning_seconds` and issue #416. Zero where the animation
    #: fits inside the wind-up its Radius gives, and for the few attacks still
    #: played faster to fit, which `docs/DECISIONS.md` lists under 2026-12-21.
    animation_seconds: float = 0.0

    #: How far the player must walk to leave the marker, in metres, for one that
    #: is never laid with them in its middle. Zero means its Radius. The Angler's
    #: Pull alone has one, 2026-12-23.
    way_out_metres: float = 0.0

    #: A lane narrower than two metres that its creature marks itself. The rule
    #: of one metre is about a circle with nowhere to walk; out of a narrow lane
    #: one steps aside. 2026-12-24.
    narrow_lane: bool = False

    #: Said to have no marker by the page the owner agreed to, though its reach
    #: and its interval would ask for one: the arm is seen to rise for 0.6
    #: seconds. The Gorge's Slap, 2026-12-24.
    unmarked_by_ruling: bool = False

    #: The first phase this ability is available from. 1 for every ability of
    #: every single-phase enemy, which is six of the seven.
    #:
    #: WHAT A PHASE IS ALLOWED TO OWN, AND IT IS ONLY THIS. Research across ten
    #: bosses in Path of Exile 1 and 2 and Last Epoch (recorded with issue #354
    #: in docs/DECISIONS.md) found not one that gains damage, armour, attack
    #: speed or crit at a phase transition. Escalation is done by adding a named
    #: ability or using an existing one more often. So a phase selects WHICH
    #: abilities are in the rotation and nothing else, and the two-layer rule --
    #: rarity scales magnitude, archetype sets behaviour -- survives a
    #: multi-phase boss untouched. An ability available from phase N stays
    #: available in every later phase; phases add, they do not take away.
    phase: int = 1

    #: What it does, in one line. This is the design, not flavour text.
    note: str = ""

    @property
    def is_basic_attack(self) -> bool:
        return self.slot == "Basic"

    @property
    def is_held_on(self) -> bool:
        """An Aura is on for as long as the creature is alive. Killing it is
        what turns the effect off, which is the whole point of a support enemy.
        """
        return self.slot == "Aura"

    def cycle_seconds(self, kind: Archetype) -> float:
        """The interval a telegraph for this ability is measured against.

        The design document's rule: an ability on a cooldown is telegraphed
        against its own cooldown, and a basic attack against the archetype's
        attack interval. An ability that is held on has no cycle, so it returns
        zero and is never telegraphed.
        """
        if self.is_basic_attack:
            return kind.attack_interval
        return 0.0 if self.is_held_on else self.cooldown


def largest_telegraphed_radius(seconds: float) -> float:
    """The biggest marker whose wind-up fits inside half of `seconds`.

    The Attack Telegraphs subsection of `docs/Cataclysm_GDD_v2.md` states the
    wind-up as 0.4 + Radius / 3.5 seconds and requires it to fit inside half the
    cycle. Rearranged, that is what this returns. It can be negative, which means
    the cycle is too short for any marker at all.
    """
    return WALK_OUT_SPEED * (seconds / 2.0 - REACTION_ALLOWANCE)


def is_telegraphed(ability: Ability, kind: Archetype | str) -> bool:
    """Whether this ability gets a ground marker, by the document's own rules.

    Three conditions, all from the Attack Telegraphs subsection.

    Its marker table covers four of the seven shapes, so an ability in one of
    the other three has no marker to draw at all and is read off the caster
    instead.

    The ability's OWN marker has to be at least a metre in radius. "A marker
    smaller than 1 metre is not a telegraph. It is smaller than the creature
    standing in it, so there is nowhere to walk." That applies to the marker an
    ability actually draws, not only to the largest one its cycle would allow.
    The Brute used to be the case that showed the difference, and no longer is.
    Its attack interval has been shortened twice by play testing -- 2.8 to 1.6
    on 2026-08-07, and 1.6 to 1.2 on 2026-08-09 -- and the marker its cycle
    allows shrank with it each time: 3.50 metres, then 1.40, and now 0.70. At
    0.70 the interval is below the one metre floor on its own, so the Brute's
    ordinary slam now fails BOTH conditions rather than only the one about its
    own radius. The distinction this paragraph draws is still real; the Brute is
    simply no longer an example of it.

    And the wind-up for that marker has to fit inside half the cycle.
    """
    kind = archetype(kind) if isinstance(kind, str) else kind
    # A QUICK CAST DRAWS NO MARKER, by design rather than by the numbers: the
    # bolt in flight is its warning. Issue #2808.
    if ability.quick_cast or ability.unmarked_by_ruling:
        return False
    if ability.shape not in TELEGRAPHED_SHAPES:
        return False
    if ability.narrow_lane:
        return True
    if float(ability.params.get("Radius", 0.0)) < SMALLEST_USEFUL_MARKER_METRES:
        return False
    return (largest_telegraphed_radius(ability.cycle_seconds(kind))
            >= SMALLEST_USEFUL_MARKER_METRES)


#: The longest any telegraph may warn for, in seconds.
#:
#: THIS IS THE ONE NUMBER IN THE TELEGRAPH RULES THAT NOTHING DERIVES, and it is
#: a judgement rather than a calculation. It was chosen on 2026-08-09 and
#: `docs/DECISIONS.md` records why: 2.0 seconds is already the longest telegraph
#: in the game, so adopting it as the ceiling changed no existing ability, and no
#: shipped game in the genre publishes a telegraph duration to check it against.
#:
#: WHAT IT IS FOR. Without a ceiling the wind-up formula gives the player back
#: exactly as much ground as a bigger radius takes away, so the escape margin is
#: 2.3 metres at EVERY radius and a bigger marker is not harder to escape. That
#: property is stated in the Attack Telegraphs subsection of
#: `docs/Cataclysm_GDD_v2.md` and it is what made "make the ring bigger" a
#: request the rules could not satisfy. Above the radius at which the wind-up
#: reaches this ceiling the warning stops growing while the ground to cross keeps
#: growing, so the margin falls by one metre per metre of radius. That is what
#: makes radius mean difficulty.
MAXIMUM_WIND_UP_SECONDS = 2.0


def wind_up_seconds(radius: float) -> float:
    """How long a marker of this radius is on the ground before its attack lands.

    The Attack Telegraphs subsection of `docs/Cataclysm_GDD_v2.md` states the
    wind-up as 0.4 + Radius / 3.5 seconds, held to a ceiling of
    `MAXIMUM_WIND_UP_SECONDS`.
    """
    return min(REACTION_ALLOWANCE + radius / WALK_OUT_SPEED,
               MAXIMUM_WIND_UP_SECONDS)


def warning_seconds(ability: Ability) -> float:
    """How long this ability's marker is on the ground before it lands.

    THE LONGER OF THE MARKER'S OWN RULE AND ITS ANIMATION. `wind_up_seconds` is
    the least time a player needs to walk clear; the animation that shows the
    attack can need more, and a clip played faster to fit looks hurried. The
    Brute's rock throw was played at 1.67 times its speed inside one second, and
    the project owner judged it by playing on 2026-08-09: "his arms do move too
    fast". Ruled on 2026-12-21, issue #416. The Attack Telegraphs subsection of
    `docs/Cataclysm_GDD_v2.md` states the rule.
    """
    way_out = ability.way_out_metres or float(ability.params.get("Radius", 0.0))
    return max(wind_up_seconds(way_out), ability.animation_seconds)


def quick_cast_dodge_distance(ability: Ability) -> float:
    """How far from its caster a quick cast can still be stepped around, in metres.

    THE WALK-OUT RULE WITH THE FLIGHT COUNTED. A marked attack must leave the
    slowest class `REACTION_ALLOWANCE` plus the time to walk the marker's width.
    A quick cast has no marker, so the same rule is asked of the time from the
    cast beginning to the bolt reaching the player: the cast plus the flight
    must be at least the reaction allowance plus the time to walk out of the
    bolt's Radius -- the blast where a bolt that does not pierce stops, which is
    wider than its 40 cm body in flight -- with the player's own radius. The
    bolt stops at the point it was aimed, which is where the player stood.
    Rearranged, a target at least this far away -- caster's centre to player's
    centre -- can step clear.

    CLOSER THAN THIS IT CANNOT, AND THAT IS ACCEPTED. It is under 2.5 metres for
    both designed quick casts, which is inside the reach a melee build stands
    at, and a caster monster in Path of Exile is no different at that range.
    Issue #2808.
    """
    radius = float(ability.params.get("Radius", 0.0))
    speed = float(ability.params["Speed"]) / 100.0
    needed = REACTION_ALLOWANCE + (radius + PLAYER_BODY_RADIUS) / WALK_OUT_SPEED
    return max(0.0, speed * (needed - QUICK_CAST_SECONDS))


def telegraph_cap_metres(kind: Archetype | str) -> float:
    """The largest marker this creature may draw, in metres.

    DERIVED, NOT CHOSEN. It is the radius at which the slowest class still has
    exactly the reaction allowance and not a moment more. During a wind-up of
    `MAXIMUM_WIND_UP_SECONDS` that class covers `WALK_OUT_SPEED` times it; a
    player standing at contact has to cross the radius less the contact
    distance; and requiring the difference to leave `REACTION_ALLOWANCE`
    seconds of walking spare rearranges to this.

    SO "EVERY CLASS CAN CLEAR EVERY TELEGRAPH WITH THE STATED REACTION
    ALLOWANCE" IS A PROPERTY OF THE RULES rather than something checked ability
    by ability. Above this radius the slowest class cannot both react and walk
    clear, which is the line the design document draws when it says an area that
    cannot be escaped "is a damage event rather than a telegraph".

    PER CREATURE, BECAUSE CONTACT IS PER CREATURE. A player stands at their own
    radius plus the creature's, so a wider creature holds its target further out
    and that target has less ground to cross. Every enemy that can telegraph
    today has the same 0.48 m body, so this is 6.50 m for all of them.
    """
    kind = archetype(kind) if isinstance(kind, str) else kind
    contact = PLAYER_BODY_RADIUS + kind.body_radius
    return (WALK_OUT_SPEED * (MAXIMUM_WIND_UP_SECONDS - REACTION_ALLOWANCE)
            + contact)


def fits_its_cycle(ability: Ability, kind: Archetype | str) -> bool:
    """Whether an ability's radius is legal.

    TWO CONDITIONS, AND THEY ARE ASKED OF DIFFERENT SETS OF ABILITIES. The
    radius must be within `telegraph_cap_metres`, which is asked of almost
    everything; and the wind-up for that radius must fit inside half the cycle,
    which is asked only of an ability that draws a marker.

    THE CAP DOES NOT DEPEND ON A MARKER BEING DRAWN, since issue #500. The two
    conditions answer different questions. The half-cycle test asks "can the
    player clear this during the wind-up", which means nothing without a wind-up.
    The cap asks "can the player cross this at all", which does not care whether
    anything was drawn -- an untelegraphed nine metre ring is strictly worse than
    a telegraphed one, because it is unavoidable AND unannounced. Until #500 the
    cap sat after the telegraph test and so was skipped by every untelegraphed
    ability, which is exactly the dangerous set: an ability escapes telegraphing
    by being FAST, and a fast, huge, unannounced area is the thing the cap exists
    to forbid. No designed ability exploited it -- the six untelegraphed ones run
    0.90 to 2.00 metres against a 6.50 metre cap -- so this was a guard that did
    not guard rather than a live defect.

    AN ABILITY HELD ON FOR AS LONG AS THE CREATURE LIVES IS EXEMPT, BY DECISION.
    That is the Aura slot, and the Succubus's Dominion is the only one designed:
    an 8.00 metre field granting Commander to allies, which is over the cap. The
    cap is about a moment. It asks whether the player can be clear by the time an
    attack lands, and a field that is simply on has no moment it lands -- the
    player may walk out of it at any point, and the design's stated counter is
    killing the caster, which ends it instantly. Dominion's radius is also not a
    free number: the design document derives it from the Succubus's own 8 metre
    attack range, because a smaller field would buff nothing at the moment it
    matters.

    An Aura on a COOLDOWN is not exempt, and the distinction is deliberate. It
    fires at a moment like anything else, so it has a wind-up, draws a marker,
    and is capped. Nothing designed does this today.

    WHAT WENT AND WHY. Until 2026-08-09 there was a second tier for markers
    escaped with a Movement skill rather than by walking, with its own wind-up
    formula and a 5 second minimum cooldown. Issue #487 recorded that the tier
    was unreachable: the walk-out limit grows at 1.75 metres per second of
    cooldown while its 8 metre cap did not grow at all, so above a 5.36 second
    cooldown every legal radius was a walk-out radius, and no designed ability
    was ever in it. Measuring it also showed it would not have done its job: its
    escape margin was 13.7 metres at every radius against the walk-out tier's
    2.3, so it was between identical and twice as forgiving, never harder.
    """
    kind = archetype(kind) if isinstance(kind, str) else kind
    radius = float(ability.params.get("Radius", 0.0))

    if not ability.is_held_on and radius > telegraph_cap_metres(kind):
        return False

    if not is_telegraphed(ability, kind):
        return True

    return (warning_seconds(ability)
            <= ability.cycle_seconds(kind) / 2.0)


def is_lobbed(ability: Ability) -> bool:
    """Whether this ability follows a real trajectory onto a marked circle.

    A Projectile states `Speed` or `Arc` and not both, so carrying `Arc` is
    what makes it a lob. See `SHAPE_PARAMS` above for why the two are
    exclusive.
    """
    return ability.shape == "Projectile" and "Arc" in ability.params


def lob_minimum_range(ability: Ability, kind: Archetype | str) -> float:
    """The nearest a lobbed attack may be aimed, in metres.

    THE RULE, from `docs/DECISIONS.md` under the 2026-08-09 heading "A lobbed
    attack will not be thrown at something standing against the creature": an
    attack that marks a circle must not mark the ground its own caster is
    standing on. Below `marked radius + caster body radius` the creature is
    inside the area it is about to hit, which makes the attack a melee attack
    wearing a thrown attack's telegraph.

    IT APPLIES TO A LOB AND NOT TO A FLAT SHOT. A flat Projectile's marker is a
    LANE running from the caster out to its range, so the caster stands at the
    lane's origin rather than inside a circle. That is why the Corrupted
    Sentinel's bolt has no minimum range and its mortar does.

    THE BRUTE'S 2.58 METRES IS THIS FUNCTION'S ANSWER FOR RIP AND TOSS, and the
    C++ carries it as `RockThrowMinimumRangeCm = 258.0f` in
    `game/Source/Cataclysm/Character/CataclysmBruteCharacter.h` with a
    `static_assert` beside its use. `tools/tests/test_the_rock_throw_minimum_range.py`
    holds that constant to this function, so the rule has one definition rather
    than a C++ copy and a Python copy that can drift apart.

    Raises for an ability that is not lobbed, because a number returned for a
    flat shot would be a limit somebody could apply by mistake.
    """
    kind = archetype(kind) if isinstance(kind, str) else kind
    if not is_lobbed(ability):
        raise ValueError(
            f"{ability.name} is a {ability.shape} with no Arc, so it is not "
            "lobbed and has no minimum range. Only an attack that marks a "
            "circle can mark the ground its own caster stands on.")
    return float(ability.params["Radius"]) + kind.body_radius


# --------------------------------------------------------------------------
# How many of a swarm can reach one player at once
# --------------------------------------------------------------------------
#
# This is the Imp's design and it is pure geometry. Bodies cannot overlap, so
# they queue in rings around the player. The count that fits in a ring is set by
# how much of the circle each body covers, and the number of rings that can
# reach is set by the enemy's attack reach.

def ring_distance(kind: Archetype | str, ring: int) -> float:
    """Centre-to-centre distance from the player to the ring-th rank, in metres.

    Ring 0 is in contact with the player, so it sits one player radius plus one
    body radius out. Each ring beyond that is one body diameter further.
    """
    kind = archetype(kind) if isinstance(kind, str) else kind
    if ring < 0:
        raise ValueError(f"ring must be 0 or more, not {ring}")
    return PLAYER_BODY_RADIUS + kind.body_radius * (1 + 2 * ring)


def ring_capacity(kind: Archetype | str, ring: int) -> int:
    """How many of this creature fit shoulder to shoulder in that ring.

    A body of radius r standing at distance D from the centre covers an angle of
    2 * arcsin(r / D), so the whole circle holds pi / arcsin(r / D) of them.
    """
    kind = archetype(kind) if isinstance(kind, str) else kind
    distance = ring_distance(kind, ring)
    return math.floor(math.pi / math.asin(min(1.0, kind.body_radius / distance)))


def attackers_within_reach(kind: Archetype | str, reach: float) -> int:
    """How many can hit one player at once, given the enemy's attack reach.

    Reach is measured centre to centre, which is how the engine measures it:
    `ACataclysmEnemyController::Think` compares `FVector::Dist2D` between the
    two actors' locations against `AttackReachCm`.

    ON THE FLOOR PLANE, WHICH IS NOT A DETAIL. Capsule centres do not sit at the
    same height: a player's capsule half-height is 96 cm and a Brute's is 110.
    A 3D distance would charge a creature for a height difference nobody chose,
    and at contact that is 91.08 cm against a 90 cm reach. Issue #373.

    This is the cap on a swarm. There is no attack-token rule anywhere in this
    project and there is deliberately none: the design document states that ten
    Imps kill a geared character in 5.4 seconds and twenty in 2.7, and a token
    rule that let only two or three swing at a time would make both figures
    false.
    """
    kind = archetype(kind) if isinstance(kind, str) else kind
    total = 0
    ring = 0
    while ring_distance(kind, ring) <= reach:
        total += ring_capacity(kind, ring)
        ring += 1
    return total


def reach_for_rings(kind: Archetype | str, rings: int) -> float:
    """The attack reach that lets exactly that many ranks hit, in metres."""
    return ring_distance(kind, rings - 1)


# --------------------------------------------------------------------------
# The designed enemies
# --------------------------------------------------------------------------

#: How far each enemy can hit from, centre to centre, in metres. Only enemies
#: with a designed ability list appear. The engine holds this as `MeleeReachCm`
#: on `ACataclysmEnemyCharacter`, in centimetres.
ATTACK_REACH: dict[str, float] = {
    # 1.32 metres is exactly the second rank's distance: 0.42 for the player's
    # own body, plus three Imp radii. Set there and not by eye, because it is
    # what makes the design document's pack figures true. One rank of Imps is 7
    # creatures, and 7 of them take 7.7 seconds to kill a geared character; the
    # document says ten take 5.4 and twenty take 2.7, so a reach that let only
    # the front rank swing would contradict its own numbers. Issue #348.
    "Imp": 1.32,

    # 8 metres, which is the shortest Movement-shape skill range in
    # game/Data/WeaponSkills.csv -- the Sword's charge and the Axe's leap. The
    # Attack Telegraphs subsection already uses that figure as the furthest a
    # player can be made to travel, and a ranged enemy standing beyond it could
    # not be closed on by every build. It is also the distance the Succubus
    # holds at, because it neither advances nor retreats. Issue #349.
    "Succubus": 8.0,

    # The Lich holds at 8 metres, as the Succubus does and for the same reason:
    # the shortest player gap-closer. 2026-11-26.
    "Lich": 8.0,

    # Contact and no further: 0.42 for the player's body plus its own 0.48. A
    # Hellhound is more than half again as wide as an Imp, so only five fit
    # around one player where twenty Imps do. Its threat is the charge rather
    # than the mass. Issue #350.
    "Hellhound": 0.90,

    # The same contact reach, and for the same reason. The Brute's threat is
    # the stomp and its weakness is that it can be got behind, neither of which
    # is about reach. Issue #351.
    "Brute": 0.90,

    # 14 metres, WHICH IS THE LONGEST RANGE ANY PLAYER ATTACK REACHES.
    # Emberbolt on the wand and Hellbrand on the greatsword both state Range=14
    # in game/Data/WeaponSkills.csv, and nothing states more. Two Debuff and
    # Summon rows reach 15, and neither is an attack.
    #
    # IT GETS ALL OF IT BECAUSE REACH IS THE ONLY TOOL IT HAS. Its move_speed
    # is 0.0 at every rarity, so it cannot close a gap and cannot retreat from
    # one. At the Succubus's 8 metres any ranged build could stand at 9 and
    # kill it for nothing, which is the free kill issue #352 asks this design
    # to prevent. This is also the Brute's own rule generalised: there is no
    # distance at which an enemy is aware of the player and can do nothing.
    #
    # ITS NOTICE RADIUS MUST BE AT LEAST THIS, and no enemy has a designed
    # notice radius yet -- the Brute's 1000 cm was set by playing. Issue #383.
    # A notice radius below 14 metres would make this reach unreachable.
    # Issue #352.
    "Corrupted Sentinel": 14.0,

    # Contact and no further: 0.42 for the player's body plus its own 0.48. The
    # same figure the Brute and the Hellhound use, and for the same reason --
    # this creature's threat is the ring at its feet and its weakness is that it
    # cannot catch anybody, neither of which is about reach. Issue #353.
    "Abyssal Warden": 0.90,

    # 2.0 metres, which is Dread Cleave's own radius: this creature's ordinary
    # attack is a telegraphed cone rather than a contact swing, so its reach IS
    # the cone's reach. The engine comparison is centre to centre, and the cone
    # is measured from the creature's centre too, so the two agree by
    # construction. Issue #354.
    "Gatekeeper": 2.0,

    # 1.6 metres, which is Reap's own radius: a scythe reaches further than a
    # bite. Death's Wraith, 2026-11-26.
    "Wraith": 1.6,

    # WAR'S FIRST THREE, slice 1a, 2026-12-10. Each figure a judgement.
    #
    # Contact, as the Brute: the shield line's threat is its wide swing, not
    # its reach.
    "Shieldbearer": 0.90,

    # 10 metres: further than the casters' 8, because a bow outranges a
    # spell, and under the Corrupted Sentinel's 14, the longest any player
    # attack reaches. It holds there as the Succubus holds at 8.
    "Archer": 10.0,

    # 1.2 metres, a sword's reach: further than contact and shorter than the
    # Wraith's scythe.
    "Legionary": 1.2,

    # WAR'S NEXT THREE, slice 1b, 2026-12-10. Each figure a judgement.
    #
    # 6 metres, its spread shot's range: a shotgun is for a player who comes
    # close to the line, so it holds nearer than the Archer's 10.
    "Gunner": 6.0,

    # A blade's reach, as the Legionary's sword.
    "Diver": 1.2,

    # CONTACT, 0.9 metres, as the Shieldbearer, AND NOT A GREATSWORD'S LONGER
    # REACH, because of the telegraph rules: its 1.6 second interval allows a
    # 1.4 metre marker, so a swing of a metre or more would have to be marked
    # every time it swings. Under the one metre floor it is unmarked.
    "Centurion": 0.9,

    # A sword's reach, as the Legionary's. The Void's first creature,
    # 2026-12-21. A judgement.
    "Rift Duelist": 1.2,

    # The Imp's reach, as every figure of a voidling is. The Void's second
    # creature, 2026-12-21. It clings to the player from 1.5 metres, further
    # than it bites, so the player is bitten while five cling already or in a
    # light, and the player's minions always. The owner, 2026-12-25.
    "Voidling": 1.32,

    # The Succubus's and the Lich's 8 metres. It pulls from 10. 2026-12-23.
    "Angler": 8.0,

    # An arm's reach, and how far the Splinterer sees the player it shoots at. 2026-12-24.
    # THE GORGE'S IS FROM MIDDLE TO MIDDLE: 1.3 metres of arm from the edge of a body 0.7 metres to either side.
    "Gorge": 2.0,
    "Splinterer": 14.0,
    "Unburied": 1.2,
    "Pallbearer": 1.3,
    "Nailer": 14.0,
    "Walking Grave": 5.0,
}

#: The pack an enemy arrives in. Only swarming enemies have one.
PACK_SIZE: dict[str, int] = {
    # Ten. The design document already names ten as the pack that kills a geared
    # character in 5.4 seconds, so this is its number rather than a new one. It
    # is three more than one full rank, which is what makes the second rank --
    # and therefore the reach above -- do something in an ordinary encounter.
    "Imp": 10,
}


#: A War dungeon's squad by its rarity rung (0 Common to 3 Herald): how many of each member, not counting its leader,
#: a Centurion one rung up, held to Herald. The owner's sizes of 2026-12-06 (9, 6, 5 and 4 members) and the split in
#: `docs/Proposal_War_Creatures.md` ("squads of five roles, led by a sixth"), ruled Q1 by the coordinating session on
#: 2026-12-12 for War creature squads slice S1. NOT PRICED: nothing in the model reads it yet, and the leader's factor
#: waits for the slice that gives the leader orders. `FCataclysmFloorPopulator::WarSquadShapeFor` holds the same table,
#: and `tools/tests/test_war_squads_match_the_model.py` holds the two equal.
WAR_SQUADS: dict[int, dict[str, int]] = {
    0: {"Shieldbearer": 3, "Archer": 2, "Gunner": 1, "Legionary": 2, "Diver": 1},
    1: {"Shieldbearer": 2, "Archer": 2, "Gunner": 1, "Legionary": 1, "Diver": 0},
    2: {"Shieldbearer": 2, "Archer": 1, "Gunner": 1, "Legionary": 1, "Diver": 0},
    3: {"Shieldbearer": 1, "Archer": 1, "Gunner": 1, "Legionary": 1, "Diver": 0},
}

ABILITIES: dict[str, tuple[Ability, ...]] = {
    "Imp": (
        Ability(
            name="Rend",
            shape="Strike",
            slot="Basic",
            params={"Radius": 1.32, "Angle": 90, "MaxTargets": 1},
            note="A claw swipe at whatever it is standing next to. Its radius "
                 "is its attack reach, so the front two ranks of a pack both "
                 "connect.",
        ),
    ),
    "Succubus": (
        Ability(
            name="Soulfire",
            shape="Projectile",
            slot="Basic",
            # A QUICK CAST SINCE ISSUE #2808: fired half a second after the
            # decision with no lane, and the bolt in flight is the warning. The
            # owner's playtest of 2026-11-21: "sometimes enemies should be able
            # to just shoot a fireball at you as long as you can see it".
            #
            # RADIUS 0.5, DOWN FROM 3.15, BECAUSE IT IS THE BLAST WHERE THE BOLT
            # STOPS. The bolt does not pierce, so it flies with the projectile's
            # standard 40 cm body and goes off where it stops -- against what it
            # touches, or at the point it was aimed, which is where the player
            # stood -- hitting everything within Radius. 3.15 was the lane the
            # player stepped out of during a 1.3 second wind-up, and the blast at
            # the aimed point was that size; with no wind-up nobody could leave
            # 3.15 metres in the bolt's flight. At 0.5 the slowest class can
            # step clear from 1.95 metres out (`quick_cast_dodge_distance`).
            #
            # Speed 1200 is the slowest player projectile in
            # game/Data/WeaponSkills.csv, Magma Quake's; a slow bolt is a
            # readable one, which matters more now that the bolt is the warning.
            #
            # ITS DAMAGE WAS SET FOR THE SLOW, WIDE BOLT. The Succubus's damage
            # share of 1.60 in enemy_stats.py was justified by "slow but
            # powerful", and the coordinating session left it unchanged on
            # 2026-11-21 to be tuned in play. It is the first figure to look at
            # if the quick bolt hits too hard.
            params={"Range": 8, "Radius": 0.5, "Speed": 1200},
            quick_cast=True,
            note="A bolt of demonic fire, fired half a second after it decides "
                 "to with no marker on the ground. The slowest projectile in "
                 "the game, so it is stepped around once it is seen.",
        ),
        Ability(
            name="Wither the Living",
            shape="Debuff",
            slot="Support",
            # Withered Touch is chosen from game/Data/StatusEffects.csv rather
            # than invented, and it is one of the debuffs the enemy modifier
            # pool has NOT already claimed. 5 seconds is the duration both of
            # the enemy-applied debuffs in that table that state one use.
            params={"Range": 8, "MaxTargets": 1, "Duration": 5,
                    "Effect": "Withered Touch"},
            # Twice the duration, so the player has as long without it as with
            # it. 10 seconds is also the top of the Support slot's cooldown band
            # in game/Data/SkillSlots.csv, which is the slot curses live in.
            cooldown=10.0,
            note="Reduces the player's damage and energy shield for 5 seconds. "
                 "No ground marker: the telegraph table draws four shapes and "
                 "Debuff is not one, so this is read off the caster and "
                 "answered by interrupting it.",
        ),
        Ability(
            name="Dominion",
            shape="Aura",
            slot="Aura",
            # No Duration, so it is a toggle held on while the creature lives --
            # the design document's own rule for the Aura shape. Radius is the
            # Succubus's own attack range, because that is how far from the
            # fight it stands, so a smaller one would buff nothing at the moment
            # it matters and a larger one would buff a fight it is not in.
            params={"Radius": 8, "Effect": "Commander"},
            note="Every allied enemy within 8 metres gains 20% increased "
                 "stats, for as long as the Succubus is alive. Killing it "
                 "first is the correct play, and this is what makes that true.",
        ),
    ),
    "Lich": (
        # ORDER IS PRIORITY, AS THE GAME'S `EnemyAbilities` READS IT: the raise
        # first, the burst second, the bolt, which has no cooldown, last.
        Ability(
            name="Raise the Fallen",
            shape="Summon",
            slot="Special",
            # Up to 3 of the most recent deaths within 10 metres of the Lich come
            # back as Commons of their own kind at half health, worth nothing,
            # where they fell (the owner's ruling 3, 2026-11-26). It is chosen
            # only when one such death is near. The 10 second cooldown is PoE 2's
            # Desiccated Lich's revive.
            params={"Range": 10, "Count": 3},
            cooldown=10.0,
            note="It raises up to three of the creatures the player has just "
                 "killed near it, at half health and worth nothing. No marker: "
                 "it is read from the cast, and interrupting it cancels it.",
        ),
        Ability(
            name="Grave Burst",
            shape="Strike",
            slot="Heavy",
            # Radius 3.0 gives a wind-up of 0.4 + 3.0 / 3.5 = 1.26 seconds, the
            # design's. At 250% of its hit (the game's `GraveBurstDamagePercent`;
            # a Strike's parameters carry no damage figure), on an 8 second
            # cooldown, the Brute's Stomp's: its answer to being reached, as the mortar is the
            # Sentinel's.
            params={"Radius": 3.0, "Angle": 360},
            cooldown=8.0,
            note="A ring of grave-cold bursts around it when the player comes "
                 "within 3 metres, after a circle on the ground.",
        ),
        Ability(
            name="Grave Bolt",
            shape="Projectile",
            slot="Basic",
            # A quick cast, as Soulfire is: half a second, no lane, the bolt in
            # flight is the warning.
            params={"Range": 8, "Radius": 0.5, "Speed": 1200},
            quick_cast=True,
            note="A bolt of grave-cold, fired half a second after it decides "
                 "to with no marker on the ground.",
        ),
    ),
    "Hellhound": (
        Ability(
            name="Maul",
            shape="Strike",
            slot="Basic",
            # Contact reach, so exactly one rank of five can bite at once.
            params={"Radius": 0.9, "Angle": 90, "MaxTargets": 1, "Burn": 1},
            note="A bite at whatever it is standing against. Not telegraphed: "
                 "a 1.1 second attack interval allows a 0.5 metre marker, "
                 "which is smaller than the animal standing in it.",
        ),
        Ability(
            name="Hellrush",
            shape="Movement",
            slot="Movement",
            # Radius 1.5 is the narrowest corridor any player Charge-mode skill
            # uses, Flamedart's, so the marker is a lane to step out of rather
            # than a wall. Range 10 is what three of the four player charges
            # use, and it is more than the 6.2 metres the Hellhound could cover
            # by simply walking during the 0.83 second wind-up -- which is the
            # test a charge has to pass to be worth having at all.
            #
            # ITS ANIMATION TAKES 1.1333 SECONDS AND IS PLAYED FASTER TO FIT. It
            # is the one exception to "a wind-up is at least as long as the
            # animation that shows it", so it names no `animation_seconds`: the
            # owner answered "Keep them as they are" on 2026-11-21 when asked
            # about the area attacks, both charges included (issue #2808).
            #
            # The trail is the same three riders Flamedart carries.
            #
            # **IT NO LONGER BURNS THE HELLHOUND OR ITS ALLIES**, and it did
            # until 2026-08-20. The project owner set a general rule that
            # day: a creature does not burn itself or its own side. So the
            # `GroundHitsAllies` rider is gone from here and from the
            # Gatekeeper's Soulfall, and no designed ability carries it. See
            # `docs/DECISIONS.md` for what the reversal costs and why it was
            # accepted.
            params={"Mode": "Charge", "Range": 10, "Radius": 1.5, "Burn": 1,
                    "GroundRadius": 1.5, "GroundDuration": 4,
                    # 25% per second for 4 seconds, so standing in the trail
                    # for its whole life costs one bite. That was already the
                    # design's number and it was prose only; issue #361 made it
                    # a rider, and the general rule is 100 / GroundDuration.
                    "GroundPercent": 25,
                    # 4 METRES BECAUSE IT IS A CHARGE THAT DOES NOT STUN, the
                    # same figure and the same reason as the Abyssal Warden's
                    # Stampede. Issue #625 chose the three distances; the design
                    # names the band as the player's own 3 and 4 metres, with
                    # Path of Exile's default of 4 units beside them.
                    #
                    # NOT IMPLEMENTED, AND IT IS THE ONLY ONE OF THE THREE THAT
                    # IS NOT. The Hellhound has no C++ class -- only the Brute
                    # and the Abyssal Warden are built -- so there is nothing to
                    # attach a shove to. The number is decided and recorded here
                    # so that building the creature does not have to decide it
                    # again. Issue #39 builds the seven slice enemies.
                    "Knockback": 4},
            # The Movement slot's typical cooldown in game/Data/SkillSlots.csv.
            cooldown=5.0,
            note="Charges in a straight line fixed when the wind-up starts, "
                 "burning everything it passes and leaving that lane on fire "
                 "for 4 seconds. The fire burns the player and nobody on the "
                 "Hellhound's own side, including the Hellhound.",
        ),
    ),
    "Brute": (
        Ability(
            name="Slam",
            shape="Strike",
            slot="Basic",
            # NO TELEGRAPH, FOR TWO INDEPENDENT REASONS SINCE 2026-08-09. Its
            # 0.9 metre reach is below the one metre floor for a marker, and the
            # Brute's 1.2 second attack interval now allows only 0.70 metres,
            # which is below that floor as well. Either one alone would settle
            # it. Until the interval moved from 1.6 to 1.2 only the first did:
            # 1.6 allowed 1.40 metres, so the cycle would have permitted a
            # marker and the slam's own radius was what refused it.
            params={"Radius": 0.9, "Angle": 90, "MaxTargets": 1},
            note="A swing at whatever is in front of it. It does not stun: an "
                 "ordinary Brute hit lands at exactly 10% of the reference "
                 "build's effective health, which is exactly the stun damage "
                 "threshold, so a stun on it would be a coin flip.",
        ),
        Ability(
            name="Stomp",
            shape="Strike",
            slot="Heavy",
            # Radius 3.5 gives a wind-up of 0.4 + 3.5 / 3.5 = 1.4 seconds.
            #
            # IT IS SIZED AGAINST ITS OWN COOLDOWN, NOT THE ATTACK INTERVAL,
            # which is the general rule for any ability that has a cooldown:
            # see the telegraph section of docs/Cataclysm_GDD_v2.md. The 5
            # second cooldown allows 7.35 metres and this deliberately takes
            # half of it, because the Brute gets the walk-out kind of telegraph
            # and a marker that large on a creature this slow is unmissable
            # rather than dodgeable.
            #
            # THIS COMMENT USED TO SAY THE RADIUS WAS THE LARGEST THE ATTACK
            # INTERVAL ALLOWED, and that the 1.4 second wind-up was exactly half
            # of the then 2.8 second interval. Both were true and neither was
            # the reason: the stomp never ran on the attack interval. When the
            # interval moved to 1.6 on 2026-08-07, because 2.8 played as too
            # slow to be a threat, nothing here needed to change.
            #
            # Angle 360 because a stomp is a ring at its feet, and that is what
            # stops the answer to a Brute being "stand behind it and ignore the
            # marker" once its turn rate is halved.
            #
            # 1.5 seconds of stun is the longest any designed player skill
            # grants -- Shield Bash's. An enemy's hold should not be longer than
            # the best one the player has.
            #
            # 3 METRES OF SHOVE, THE LOW END OF THE BAND, BECAUSE THIS ALSO
            # STUNS. Issue #625 chose the three distances the design left open.
            # The band is the player's own two numeric knockbacks -- Molten
            # Crush's 3 metres and Searing Hook's 4 -- with Path of Exile's
            # default of 4 units beside them. Of the three enemy abilities that
            # displace, this is the only one that also holds the player still,
            # and being moved while unable to act is already the harshest thing
            # in the slice. The other two are charges and take the 4.
            #
            # Molten Crush is the right comparison rather than Searing Hook: it
            # is the player's own slam that shoves outward from a point, which
            # is what this is, where Searing Hook pulls along a line.
            params={"Radius": 3.5, "Angle": 360, "StunSeconds": 1.5,
                    "Knockback": 3},
            # 8 SECONDS, SET BY PLAYING IT on 2026-08-09, up from the 5 second
            # stun immunity window it used to sit exactly on.
            #
            # THE FLOOR IS STILL THE STUN IMMUNITY WINDOW, and it is a floor
            # rather than the figure. The whole Heavy band in
            # game/Data/SkillSlots.csv is 1 to 4 seconds, which is inside the 5
            # second window, so a Brute stomping on the Heavy cadence would
            # spend most of its stomps on a target that cannot be stunned. 8
            # clears that by 3.
            #
            # WHAT IT IS REALLY SETTING is how many ordinary swings fall between
            # abilities, which is roughly the cooldown divided by the attack
            # interval. At 8 seconds against the 1.2 second interval that is
            # about six swings between one stomp and the next.
            cooldown=8.0,
            note="A ring at its feet, marked for 1.4 seconds, stunning for 1.5. "
                 "At the Heavy slot's 250% it lands at 25% of the reference "
                 "build's effective health, which clears the 10% stun damage "
                 "threshold two and a half times over.",
        ),
        Ability(
            name="Rip and Toss",
            shape="Projectile",
            slot="Special",
            # WHAT IT IS FOR. The Brute has nothing to do about a player who
            # stands off, and the design principle is that abilities should mean
            # different things rather than all mean "damage". This one means
            # "standing outside my reach is not free". It is the only reason the
            # creature is not answered by walking backwards.
            #
            # RANGE 10 IS ITS NOTICE RADIUS. The rule is that there is no
            # distance at which the Brute is aware of you and can do nothing.
            # The notice radius is 1000 cm in
            # game/Source/Cataclysm/Character/CataclysmBruteCharacter.h and was
            # set by playing; if it moves, this should move with it.
            #
            # RADIUS 2.1 IS WELL UNDER THE STOMP'S 3.5 m, so the two markers read
            # as different sizes, and well under the 7.35 m its own cooldown
            # would allow. It was chosen so that the wind-up its radius gives,
            # 1.0 second, covered the 0.87 second toss clip. The rip before the
            # toss was not counted, so the whole movement was played at 1.67
            # times its speed until issue #416.
            #
            # THE WIND-UP IS THE ANIMATION'S OWN LENGTH SINCE THEN, 1.67 seconds:
            # `animation_seconds` below, the rip's 1.1333 and the 0.539 into the
            # toss at which the rock leaves the hand.
            #
            # ARC 0.25, AND NOT A SPEED AT ALL. A lob follows real projectile
            # motion, so it has no one speed to state: it is slowest at the top
            # of its arc and fastest as it lands. What is stated is how high it
            # rises above the straight line to where it lands, as a fraction of
            # the distance thrown, and gravity supplies the rest.
            #
            # A REAL TRAJECTORY RATHER THAN A CHOSEN NUMBER. A projectile
            # launched at 45 degrees, the angle that throws an object furthest,
            # reaches an apex of one quarter of its range.
            #
            # THIS ROW HAS CARRIED THREE DIFFERENT ANSWERS IN ONE DAY, and the
            # middle one is the instructive failure. Speed=600 until issue #465,
            # which showed that holding a speed constant along the path is not
            # projectile motion at all. Flight=1.4 seconds from #465, on the
            # argument that a telegraphed attack should take the same readable
            # moment at every range. Arc=0.25 from issue #474, because gravity
            # and a fixed time together fix the whole VERTICAL part of the
            # trajectory independently of the distance: the rock left the hand
            # at 570 cm/s straight up and rose 166 cm above it whether it was
            # travelling two metres or ten, and every short throw was a
            # near-vertical mortar.
            #
            # WHAT WAS GIVEN UP WITH THE FIXED TIME. The player's window to move
            # is the wind-up plus the flight, and it is not constant: about 2.4
            # seconds at the shortest throw against 3.1 at maximum range.
            #
            # THE FLIGHT TIME IS DERIVED FROM IT. A parabola sags g*t*t/8 below
            # its own chord, so an arc of 0.25 * range is in the air for
            # sqrt(8 * 0.25 * range / 980) seconds: 1.43 at ten metres, 0.78 at
            # three. The ten metre figure is within rounding of the 1.4 this row
            # stated between #465 and #474, so the longest throw is unchanged
            # and only the short ones moved.
            #
            # THE SPEED CEILING STILL HOLDS. The rock must not outrun the
            # Succubus's Soulfire at 1200 cm/s, the slowest projectile any
            # player skill uses. It is fastest as it lands, and at the full ten
            # metre throw it arrives at 1073.
            #
            # AND IT IS BOUNDED ABOVE BY THE SPEED CEILING. The rock must not
            # outrun the Succubus's Soulfire at 1200, the slowest projectile any
            # player skill uses in game/Data/WeaponSkills.csv. It lands fastest,
            # having fallen longest: at 1.4 seconds a ten metre throw arrives at
            # 1121 cm/s, under the ceiling. At 1.0 it would arrive at 1244 and
            # break it, so the flight cannot be shortened much below 1.4.
            #
            # PIERCE 0 BECAUSE IT IS ONE ROCK. It stops at what it hits.
            #
            # AND IT IS LOBBED, WHICH IS WHY PIERCE 0 IS NOT ONLY A DETAIL. From
            # 2026-08-09 the rock rises in an arc and comes down on the marked
            # circle rather than travelling flat down a marked lane. A telegraph
            # that marks a place has to deliver to that place; the two were
            # different promises before. See docs/DECISIONS.md, which records why
            # the genre settles this rather than taste, and issue #459.
            #
            # THE MARKED AREA IS THE SAME 2.1 m RADIUS, so this row is unchanged
            # in what it says the attack covers. Only its shape moved: a circle
            # where it lands rather than a lane along the way.
            params={"Range": 10, "Radius": 2.1, "Pierce": 0, "Arc": 0.25},
            animation_seconds=1.67,
            # 12 SECONDS, SET BY PLAYING IT on 2026-08-09, up from 5.
            #
            # THE FLOOR IS THE APPROACH TIME, and it is a floor rather than the
            # figure. The Brute crosses its own 10 m throwing range in 3 seconds
            # at its 3.3 m/s chase speed, so a cooldown under that would let it
            # throw twice per approach and it would read as a ranged enemy
            # rather than a bruiser with a rock. 12 clears that by a wide
            # margin: the throw is now something that happens once as it comes
            # in, not a rhythm.
            #
            # LONGER THAN THE STOMP'S 8, WHICH IS THE POINT OF HAVING TWO. The
            # stomp is what a Brute does to somebody standing next to it and the
            # throw is what it does to somebody who will not come close, so the
            # one that answers the common case comes round more often.
            cooldown=12.0,
            note="It tears a rock out of the ground and lobs it, marked as a "
                 "circle 2.1 metres in radius where it will land, for 1.67 "
                 "seconds first, as long as the animation. At the Special "
                 "slot's 150% it is worth half a Stomp. "
                 "Added 2026-08-07 when the project owner settled the Brute at "
                 "three abilities -- this, the Slam and the Stomp -- on the "
                 "grounds that it is a basic mob and that rarities and "
                 "modifiers are where extra abilities belong. Became an arc "
                 "onto a landing circle on 2026-08-09, from a flat throw down "
                 "a marked lane, and on the same day became real projectile "
                 "motion measured by a fixed 1.4 second flight rather than a "
                 "speed.",
        ),
    ),
    "Corrupted Sentinel": (
        Ability(
            name="Siege Bolt",
            shape="Projectile",
            slot="Basic",
            # A QUICK CAST SINCE ISSUE #2808, as the Succubus's Soulfire is:
            # fired half a second after the decision, no lane, and the bolt in
            # flight is the warning.
            #
            # RADIUS 0.5, DOWN FROM 2.1, BECAUSE IT IS THE BLAST WHERE THE BOLT
            # STOPS, as Soulfire's is: it does not pierce, so it flies with a
            # 40 cm body and goes off where it stops, hitting everything within
            # Radius. 2.1 was the largest lane a 2.0 second interval allowed,
            # and the blast at the aimed point was that size. At 0.5 the slowest
            # class can step clear from 2.28 metres out
            # (`quick_cast_dodge_distance`).
            #
            # RANGE 14 IS ITS ATTACK REACH. See ATTACK_REACH above: the longest
            # range any player attack reaches, taken because reach is the only
            # tool a creature that cannot move has.
            #
            # SPEED 1400 WAS DERIVED FROM THE OLD WIND-UP AND IS KEPT. Until
            # issue #2808 the 1.0 second wind-up took half the 2.0 second
            # interval and the flight had the other half: fourteen metres in
            # one second is 1400 cm/s, one of the ten speeds
            # game/Data/WeaponSkills.csv uses -- Blood Pyre's. The condition
            # that derivation served -- the bolt lands before the next is
            # fired -- NO LONGER HOLDS: since the same issue a bolt is fired
            # every second, so at long range the next is cast while the last is
            # still in flight (0.5 + 1.0 against 1.0). The owner asked for the
            # bolt every second; the speed was not re-derived and was not moved.
            #
            # IT IS FASTER THAN THE SUCCUBUS'S 1200 AND THAT IS DELIBERATE. The
            # 1200 ceiling in Rip and Toss's comment above is reasoning about a
            # LOB, which is fastest as it lands; this is a flat bolt and is not
            # bound by it. 1400 is still the second slowest of the ten speeds
            # in the player skill table.
            #
            # PIERCE 0 BECAUSE IT IS ONE BOLT. It stops at what it hits.
            #
            # NO MINIMUM RANGE, AND IT NEEDS NONE. The Brute's rule -- an
            # attack must not mark the ground its own caster stands on -- was
            # written for a LOB marking a circle, where the caster ends up
            # inside the area it is about to hit. A Projectile's marker is a
            # LANE running from the caster out to Range, so the caster is at
            # the lane's origin, which is where a shooter stands. A melee
            # player standing against this creature is standing in that lane
            # and has to step out of it every two seconds like everybody else.
            # That is its answer to being stood on, and it needs no new
            # mechanic. Issue #352.
            params={"Range": 14, "Radius": 0.5, "Pierce": 0, "Speed": 1400},
            quick_cast=True,
            note="A bolt fired half a second after it decides to, with no "
                 "marker on the ground. It does not lead the player: it is "
                 "aimed where the player stood when the cast began. Geometry "
                 "blocks it, so cover works.",
        ),
        Ability(
            name="Brimstone Mortar",
            shape="Projectile",
            slot="Special",
            # WHAT IT IS FOR, AND IT IS THE ONLY THING THAT CAN DO IT. A
            # creature that shoots only in straight lines and cannot walk is
            # answered by one pillar. Issue #352 asks what it does about a
            # player behind cover, and a lobbed shell that comes down from
            # above is the answer. This is the second reason the Sentinel is
            # not simply a Succubus that stands still.
            #
            # ARC 0.25 AND NOT A SPEED, exactly as Rip and Toss above: a
            # projectile launched at 45 degrees, the angle that throws an
            # object furthest, reaches an apex of one quarter of its range. The
            # flight time is derived from it, sqrt(8 * Arc * range / g), which
            # is 1.69 seconds at the full fourteen metres.
            #
            # IT RESPECTS THE SPEED CEILING RIP AND TOSS IS BOUND BY. A lob is
            # fastest as it lands, and at fourteen metres this one arrives at
            # 1171 cm/s, under the Succubus's Soulfire at 1200.
            #
            # RADIUS 3.0 IS A JUDGEMENT, and it is bounded rather than free. It
            # has to be larger than the bolt's 2.1 so the two markers read as
            # different sizes, which is the mistake the Brute's two markers
            # were sized to avoid. It has to be under the 8 metre cap that
            # would make it cost a Movement skill, and under the 12.6 metres
            # its own cooldown allows. Inside that window 3.0 is chosen because
            # it is the second largest Radius any player Projectile uses, Blood
            # Pyre's, so an enemy shell the size of the player's own heavy shot
            # reads as heavy without exceeding anything they have seen.
            #
            # ITS WIND-UP IS 0.4 + 3.0 / 3.5 = 1.26 SECONDS, well inside the
            # half of its cooldown the rule allows.
            #
            # THE BRUTE'S MINIMUM RANGE RULE DOES APPLY TO THIS ONE, because it
            # is lobbed and marks a circle: below marked radius plus body
            # radius the creature is inside the area it is about to hit. That
            # is 3.0 + 0.70 = 3.70 metres (3.48 until its body of 2026-12-23). The bolt has no such limit; see the
            # note on it above.
            #
            # RANGE 14, THE SAME AS THE BOLT. A shorter-ranged answer to cover
            # would answer only the cover nearby, and the cover a stationary
            # creature most needs to answer is the cover a player retreats to.
            params={"Range": 14, "Radius": 3.0, "Pierce": 0, "Arc": 0.25},
            # 8 SECONDS. Inside the Special slot's 3 to 10 second band in
            # game/Data/SkillSlots.csv, which is the slot for traps,
            # deployables and grenades.
            #
            # WHAT IT IS REALLY SETTING is how many ordinary shots fall between
            # shells, which is the cooldown divided by the attack interval.
            # Eight against 1.0 is eight bolts between one shell and the next
            # -- the same measure the Brute's two cooldowns were settled by
            # playing against. It was four against 2.0 until issue #2808 made the
            # bolt a second's; the cooldown was kept, so a shell comes as often.
            cooldown=8.0,
            note="A shell lobbed over cover onto a marked circle 3 metres "
                 "across, on the ground for 1.26 seconds first. It is what a "
                 "creature that cannot walk does about a player who has "
                 "stopped moving behind something.",
        ),
    ),
    "Abyssal Warden": (
        Ability(
            name="Sunder",
            shape="Strike",
            slot="Basic",
            # NOT TELEGRAPHED, and unlike the Brute it is the attack's OWN reach
            # that refuses the marker rather than the cycle. A 2.4 second attack
            # interval allows 2.80 metres, which is comfortably over the one
            # metre floor; the 0.9 metre swing is under it. So this creature can
            # telegraph and simply does not need to for its ordinary swing.
            params={"Radius": 0.9, "Angle": 90, "MaxTargets": 1},
            note="A swing at whatever it is standing against. Its interval is "
                 "long enough for two authored swings: PrimaryAttack_LA and "
                 "PrimaryAttack_RA are 1.1333 seconds each and 2.2667 fits "
                 "inside 2.4 with a tenth of a second to spare, measured "
                 "2026-08-09. It is the only one of the seven that can do "
                 "that, and it is presentation rather than a second ability.",
        ),
        Ability(
            name="Stampede",
            shape="Movement",
            slot="Movement",
            # WHY IT NEEDS ONE AT ALL. This is a MELEE enemy that cannot catch
            # anybody -- the Succubus cannot either and does not need to,
            # because it reaches 8 metres, and being unable to close only
            # matters for a creature that has to. The Gatekeeper shares the
            # problem and answers it differently, with a mortar; two enemies
            # with the same answer would be the same enemy at two sizes.
            #
            # It moves at 2.8 metres per second and its
            # chase speed is 0.0, against player classes at 3.5, 4.0 and 4.6.
            # Without this a player walks backwards and it never fights, which
            # is the rule the Brute's rock throw already states from the other
            # side: there must be no distance at which an enemy is aware of the
            # player and can do nothing.
            #
            # MODE Charge, WHICH REPEATS THE HELLHOUND'S, AND THAT WAS DECIDED
            # AGAINST THE ART RATHER THAN ASSUMED. A Leap was proposed first,
            # because the Imp's section notes that a leap clears a ring of
            # bodies where a charge meets it, and this is the slowest melee
            # creature in the slice. Measuring the pack on 2026-08-09 settled it
            # the other way: `Stampede` is a single 0.700 second clip that fits
            # inside this ability's 0.83 second wind-up at its authored speed,
            # while a leap has to be stitched from five -- Jump_Start 0.333,
            # Jump_Up 0.333, Jump_Loop 1.333, Jump_Fall 1.333, Jump_Land 0.900 --
            # which the shipped one-clip-at-a-time playback path cannot do
            # without the animation Blueprint work in issue #387. `Bound` looked
            # like the leap from its name and is 0.0333 seconds, a single pose.
            #
            # RANGE 8 METRES, the shortest Movement-shape skill range in
            # game/Data/WeaponSkills.csv. The design document already uses that
            # figure as the furthest a player can be made to travel. The
            # shortest is right for the slowest creature, and it still passes
            # the test the Hellhound's charge sets for whether a gap-closer is
            # worth having: during the 0.83 second wind-up this creature could
            # walk 2.32 metres at its own speed, and 8 is more than three times
            # that.
            #
            # RADIUS 1.5, the narrowest corridor any player Charge-mode skill
            # uses, so the marker is a lane to step out of rather than a wall.
            # The same rule the Hellhound's charge is sized by, producing the
            # same answer. It also keeps this ability clearly secondary to the
            # 5.6 metre ring below, which is what the creature is really about.
            #
            # 4 METRES OF SHOVE, THE TOP OF THE BAND, BECAUSE IT DOES NOT STUN.
            # Issue #625 chose the three distances. The band is the player's own
            # two numeric knockbacks -- Molten Crush's 3 metres and Searing
            # Hook's 4 -- with Path of Exile's default of 4 units beside them.
            # The Brute's Stomp takes the 3 because it also holds the player
            # still; nothing about this charge denies the player anything once
            # it has passed, so it takes the 4.
            #
            # IT LEAVES THE LANE, AND DIAGONALLY RATHER THAN STRAIGHT OUT.
            # The shove is away from the creature and a charge meets its target
            # at the LEADING edge of a 1.5 metre lane, so contact happens about
            # 1.3 metres short of somebody standing 0.75 metres off the centre
            # line and the push carries them forward as well as out. Measured in
            # the engine on 2026-08-16: 334 cm along against 219 cm across. They
            # still finish outside the lane, which is the requirement.
            params={"Mode": "Charge", "Range": 8, "Radius": 1.5,
                    "Knockback": 4},
            # The Movement slot's cooldown in game/Data/SkillSlots.csv.
            cooldown=5.0,
            note="A charge in a straight line fixed when the wind-up starts, "
                 "marked as a lane 1.5 metres to either side for 0.83 seconds. "
                 "It leaves nothing behind: the burning lane is the "
                 "Hellhound's, and this creature's job is to arrive.",
        ),
        Ability(
            name="Molten Roar",
            shape="Strike",
            slot="Ultimate",
            # THE LARGEST MARKER IN THE GAME. The Brute's stomp is 3.5 metres
            # and the Succubus's bolt 3.15.
            #
            # RADIUS 6.5 IS THE CAP, AND SITTING AT IT IS THE POINT. It is
            # `telegraph_cap_metres` for a 0.48 m body: the largest marker at
            # which the slowest class still has exactly the 0.4 second reaction
            # allowance and not a moment more. Nothing in the game may be
            # larger, so this is the hardest ring the rules permit.
            #
            # IT WAS 5.6 UNTIL 2026-08-09, and it was raised because the project
            # owner played it and said it was too easy to escape. Raising it
            # only means something because the wind-up is now capped at 2.0
            # seconds. Before that cap the wind-up grew with the radius and
            # handed back exactly as much ground as the bigger ring took away,
            # so the escape margin was 2.3 metres at EVERY radius and a bigger
            # marker was not a harder one. Issues #487 and #496.
            #
            # WHAT THE CHANGE BOUGHT, for the slowest class: the margin falls
            # from 2.30 m to 1.40 m and the spare time from 0.657 s to 0.400 s,
            # a 39% cut in both. The warning stays 2.0 seconds, so the 1.4
            # second `Ultimate_Roar` clip still fits inside it unchanged.
            #
            # THE GEOMETRY IS NOW EXHAUSTED. If this still reads as too easy,
            # the answer is not more radius -- 6.5 is the ceiling -- but what
            # the attack leaves behind. It currently leaves nothing.
            #
            # ANGLE 360 because it is a ring at its feet, and because a cone on
            # a creature that turns at the ordinary 480 degrees per second would
            # simply be aimed.
            #
            # NO STUN. The Brute's stomp is the thing in this slice that stuns,
            # and a second creature holding the player still would spend most of
            # its uses inside the 5 second immunity window anyway.
            params={"Radius": 6.5, "Angle": 360},
            # 12 SECONDS, AND IT IS DERIVED RATHER THAN CHOSEN. docs/DECISIONS.md
            # records that a Herald Abyssal Warden kills the reference geared
            # character in 5 hits and 12.0 seconds. A cooldown longer than that
            # could come round zero times in a fight the player is losing. It is
            # also the bottom of the Ultimate slot's 12 to 40 second band in
            # game/Data/SkillSlots.csv, and exactly five basic attacks apart.
            #
            # THE ULTIMATE SLOT IS THE ONLY ONE OF THE SEVEN NO ENEMY HAS USED.
            # At its 400% this lands at about four of this creature's ordinary
            # hits, which is four fifths of what the reference geared character
            # survives. That is the right weight for something that warns for
            # two seconds and is avoided completely by walking out.
            cooldown=12.0,
            note="It roars and the ground erupts in a ring 6.5 metres in radius, "
                 "marked for 2 seconds first. The largest telegraph in the "
                 "game and the first thing in it to use the Ultimate slot. "
                 "Ultimate_Roar is 1.4000 seconds, measured 2026-08-09, so the "
                 "wind-up holds the whole clip at its authored speed.",
        ),
    ),
    "Gatekeeper": (
        Ability(
            name="Dread Cleave",
            shape="Strike",
            slot="Basic",
            # THE ONLY TELEGRAPHED BASIC ATTACK THAT IS A MELEE SWING, and the
            # whole fight rests on it being telegraphed at all. This creature
            # kills the reference geared character in 2 hits and 6.0 seconds
            # -- the table in docs/Cataclysm_GDD_v2.md -- so its ordinary
            # swing cannot be an untelegraphed contact hit the way the Abyssal
            # Warden's, the Brute's, the Hellhound's and the Imp's are. A 2.0
            # metre cone warns for 0.97 seconds, which its 3.0 second interval
            # holds with half a cycle to spare (1.5 allowed).
            #
            # IT IS THE ONLY TELEGRAPHED BASIC ATTACK, AGAIN. From issue #763
            # (2026-08-21) until issue #2808 (2026-11-21) there were three:
            # the Corrupted Sentinel's Siege Bolt and the Succubus's Soulfire
            # were telegraphed too, and both became quick casts with no marker.
            # `is_telegraphed` computes it from the numbers rather than from
            # this comment, and `tools/tests/test_enemy_telegraphs.py` holds
            # the design document's prose to what it computes.
            #
            # RADIUS 2.0 IS A JUDGEMENT, bounded twice. Above the 1 metre
            # marker floor, or nothing is drawn and a 2-hit kill arrives
            # unannounced. Under the 3.85 metres its own interval allows, so
            # the basic swing stays visibly smaller than everything on a
            # cooldown. NO MaxTargets, WHICH IT SHARES WITH THE TWO QUICK
            # CASTS AND WITH NOTHING ELSE: this is the one ordinary attack that
            # marks an area, and an area attack hits what is standing in it.
            # The four contact swings state MaxTargets=1. This comment said
            # "unlike the other six" until 2026-08-21; issue #763.
            params={"Radius": 2.0, "Angle": 120},
            note="A hammer sweep across a 120 degree arc, 2 metres out, marked "
                 "for 0.97 seconds first. The only telegraphed basic attack; "
                 "the Corrupted Sentinel's Siege Bolt and the Succubus's "
                 "Soulfire are quick casts with no marker. It is telegraphed because "
                 "two of these kill the reference geared character. Sevarog's "
                 "three swing chains at their slow speeds (1.70 s) fit inside "
                 "the 3.0 second interval.",
        ),
        Ability(
            name="Soulfall",
            shape="Projectile",
            slot="Special",
            # WHY IT NEEDS ONE. It moves at 3.0 metres per second with no
            # chase speed, against classes at 3.5, 4.0 and 4.6: like the
            # Abyssal Warden it can never catch anybody. The Warden's answer
            # is a charge; giving the boss the same answer would make it a
            # bigger Warden. Its answer is the Corrupted Sentinel's instead --
            # a lobbed mortar that makes standing off more dangerous than
            # closing -- plus what the mortar leaves behind.
            #
            # THE GROUND IS THE ARENA CHANGING, which is what the research
            # (recorded with #354 in docs/DECISIONS.md) found real bosses do:
            # persistence, not replacement. GroundDuration equals the cooldown,
            # so in steady state one patch of burning ground is always down and
            # the arena shrinks by exactly one patch per cycle until the old
            # one expires.
            #
            # **IT BURNS THE PLAYER AND NOBODY ELSE.** It carried
            # `GroundHitsAllies=1` until 2026-08-20, so the summoned Imps of
            # phase 2 burned in it and kiting them through the fire was
            # counterplay. The project owner then set a general rule that a
            # creature does not burn itself or its own side, which removes
            # that. **PHASE 2 IS CHEAPER FOR THE BOSS THAN IT WAS**, because
            # the summons no longer have a cost attached; `docs/DECISIONS.md`
            # records that as the price of the rule and says what would be
            # tuned first if phase 2 turns out too strong.
            #
            # RANGE 14 AND ARC 0.25 ARE THE SENTINEL'S MORTAR FIGURES, reused
            # rather than invented: both abilities exist to answer a player who
            # stands off, and the Sentinel's were settled first. Radius 3.0 the
            # same. Wind-up 0.4 + 3.0 / 3.5 = 1.26 s inside a 4.0 s half-cycle.
            # THE FIVE RIDERS BELOW WERE MISSING UNTIL 2026-08-20, and the
            # paragraph above described them as though they were here. The
            # Gatekeeper's row in docs/Cataclysm_GDD_v2.md stated all five
            # the whole time, and that document is authoritative, so this
            # was data lost from the model rather than a design question.
            # Nothing here is invented: GroundDuration is the cooldown,
            # GroundRadius is the burst radius, GroundPercent is the
            # project's rule of 100 / GroundDuration. Issue #774, and the
            # guard that could not see it is fixed in the same change.
            # `GroundHitsAllies` was among the five restored and was removed
            # again the same day by the rule above.
            params={"Range": 14, "Radius": 3.0, "Pierce": 0, "Arc": 0.25,
                    "Burn": 1,
                    "GroundRadius": 3.0, "GroundDuration": 10,
                    # 10% a second for 10 seconds, so standing in a patch
                    # for its whole life costs one full hit. The general
                    # rule is 100 / GroundDuration, the same arithmetic the
                    # Hellhound's 25 over 4 seconds comes from.
                    "GroundPercent": 10},
            # The top of the Special slot's 3-to-10 band in
            # game/Data/SkillSlots.csv, because the burning ground it leaves
            # must not accumulate faster than one patch per expiry.
            cooldown=10.0,
            note="A lobbed gout of soulfire that bursts 3 metres in radius where it "
                 "lands and leaves burning ground the same size for 10 "
                 "seconds, which burns the player and nobody on the "
                 "Gatekeeper's own side. "
                 "Marked at the landing circle for 1.26 seconds. It is what a "
                 "boss that cannot walk anybody down does about a player who "
                 "stands off, and it shrinks the arena one patch at a time.",
        ),
        Ability(
            name="Call the Damned",
            shape="Summon",
            slot="Special",
            # PHASE 2. The first use of the Summon shape by any enemy, and the
            # genre-standard second-phase addition: the fight stops being a
            # duel and the burning ground starts mattering twice over, because
            # the Imps chase the player through it and burn in it.
            #
            # IMPS, NOT A NEW CREATURE. A boss is built from the vocabulary
            # the other six establish, and the Imp is the swarm. Count 3 per
            # use against MaxActive 6: two uses of headroom, and killing adds
            # is worthwhile because the cap means dead Imps are replaced only
            # on the next cast.
            phase=2,
            params={"Range": 4, "Radius": 2, "Count": 3, "MaxActive": 6},
            cooldown=10.0,
            note="It drives its hammer down and 3 Imps claw out of the ground "
                 "within 4 metres of it, to a cap of 6 alive at once. Not "
                 "telegraphed -- a Summon draws no marker -- and answered by "
                 "killing the Imps, who burn in Soulfall's ground like "
                 "anything else.",
        ),
        Ability(
            name="Soul Harvest",
            shape="Strike",
            slot="Ultimate",
            # PHASE 3, AND THE PROMISE THE DESIGN DOCUMENT MAKES -- "phases can
            # stack area attacks" -- KEPT: in the last third of the fight the
            # floor holds burning patches, the Imps are loose, the cleave keeps
            # coming, and this ring lands on top.
            #
            # RADIUS 6.5 IS THE CAP, the same ring as the Abyssal Warden's
            # Molten Roar and for the same reason: the largest marker the
            # rules permit, at which the slowest class has exactly the 0.4
            # second reaction allowance. A boss finale should be the hardest
            # legal telegraph, and 6.5 is what "hardest legal" is.
            #
            # AT THE ULTIMATE SLOT'S 400% IT KILLS FROM FULL HEALTH. Four of
            # this creature's ordinary hits, and the reference geared character
            # survives two. That is stated as designed rather than discovered:
            # the genre's rule for a long-telegraph boss ultimate is that
            # standing in it is death, and the answer is the 2.0 second
            # warning, not surviving the hit.
            phase=3,
            params={"Radius": 6.5, "Angle": 360},
            # Inside the Ultimate slot's 12-to-40 band. 20 rather than the
            # Warden's 12 because this creature's kill time is 6.0 seconds:
            # a shorter cooldown would put a second ring inside almost every
            # fight the player is already losing.
            cooldown=20.0,
            note="It plants the hammer and the ground erupts in a ring 6.5 "
                 "metres in radius, marked for 2 seconds first. The same largest-"
                 "legal ring as the Abyssal Warden's, at 400%: standing in it "
                 "is death from full health, and the warning is the answer. "
                 "Sevarog's ultimate is authored as targeting (0.87 s), a hold "
                 "loop (2.23 s) and the swing (2.63 s), which is exactly the "
                 "start-hold-release a 2 second wind-up needs.",
        ),
    ),
    # DEATH'S WRAITH, 2026-11-26, the design the project owner approved that day. It phases through the player and
    # reaps from the other side. Three abilities, the most a basic creature may have (ruled 2026-08-07).
    "Wraith": (
        Ability(
            name="Reap",
            shape="Strike",
            slot="Basic",
            # A scythe's arc in front, reaching 1.6 metres. PoE's Summon Reaper swings the same kind of arc.
            params={"Radius": 1.6, "Angle": 120, "MaxTargets": 3},
            note="A scythe swing in a 120 degree arc. Not telegraphed: its 1.25 second interval allows a marker "
                 "of 0.79 metres, under the one metre floor.",
        ),
        Ability(
            name="Phase Dash",
            shape="Movement",
            slot="Movement",
            # A CHARGE THROUGH THE PLAYER AND NOT A LEAP ONTO THEM: it runs 8 metres along a fixed line, so from 4
            # to 8 metres away it ends behind the player, and it passes through creatures but not walls.
            #
            # RADIUS 1.0, NOT THE DESIGN TABLE'S 0.5, so the lane is marked. The design says the dash is
            # telegraphed, and a marker under a metre is not a telegraph by the Attack Telegraphs rules: it is
            # smaller than the creature standing in it. 1.0 is the smallest marker those rules allow. A judgement.
            #
            # ONE HIT AT 100%, THE MOVEMENT SLOT'S, on what it crosses, and no shove: it goes through the player
            # rather than knocking them aside.
            params={"Mode": "Charge", "Range": 8, "Radius": 1.0},
            # The Movement slot's typical cooldown in game/Data/SkillSlots.csv, and the Hellhound's.
            cooldown=5.0,
            note="Dashes 8 metres straight through the player along a marked lane and comes out behind them, "
                 "hitting what it passes. Used when the player is 4 to 8 metres away.",
        ),
        Ability(
            name="Soul Grab",
            shape="Strike",
            slot="Special",
            # A JUDGEMENT, as the owner asked ("Design its effect yourself"): a ring of grasping hands 4 metres
            # round the Wraith, marked for 1.54 seconds, that hits for the Special slot's 150% and pulls whoever
            # it caught to the Wraith. It covers the ground between Reap's 1.6 metres and the dash's 4: the
            # Wraith answers a player at any distance, and a marked ring can always be walked out of.
            params={"Radius": 4.0, "Angle": 360, "ForcedMovement": "Pull"},
            # Ten seconds, at the top of the Special slot's band (3 to 10 in game/Data/SkillSlots.csv), so it is
            # an event in a fight rather than its rhythm.
            cooldown=10.0,
            note="Grasping hands in a marked 4 metre ring around the Wraith. Whoever is still inside when it "
                 "lands takes a hit and is pulled to the Wraith's side.",
        ),
    ),
    # WAR'S FIRST THREE, slice 1a of the War creatures plan, 2026-12-10. The attacks are the clip table of
    # docs/Proposal_War_Creatures.md without the leader's orders, which are a later slice: the Archers' volley and the
    # Shieldbearers' closed helmets are orders, not abilities. Every radius, cooldown and range is a judgement held to
    # the Attack Telegraphs rules above.
    "Shieldbearer": (
        Ability(
            name="Axe Swing",
            shape="Strike",
            slot="Basic",
            # Contact reach, one target, as the Brute's slam. Its 1.4 second interval allows a 1.05 metre marker, and
            # a 0.9 metre swing is under the one metre floor, so it is unmarked.
            params={"Radius": 0.9, "Angle": 90, "MaxTargets": 1},
            note="A slow axe swing at whatever it stands against. Not telegraphed.",
        ),
        Ability(
            name="Wide Swing",
            shape="Strike",
            slot="Heavy",
            # A HALF CIRCLE IN FRONT OF IT, 2.5 METRES, MARKED: 0.4 + 2.5 / 3.5 = 1.11 seconds of warning. The
            # proposal's "a wide swing, marked before it lands" (Terra's `Q_swing_B`). Every enemy in the cone is
            # hit. Eight seconds, the Lich's Grave Burst and the Brute's Stomp: its answer to being reached.
            params={"Radius": 2.5, "Angle": 180},
            cooldown=8.0,
            note="A wide axe swing across a marked half circle in front of it, 2.5 metres deep.",
        ),
    ),
    "Archer": (
        Ability(
            name="Arrow",
            shape="Projectile",
            slot="Basic",
            # A QUICK CAST, as Soulfire and Grave Bolt: half a second, no lane, the arrow in flight is the warning.
            # Radius 0.4, the projectile's standard body, because an arrow does not burst where it stops. Speed 1500,
            # faster than the casters' 1200 because it is an arrow; at 1500 the slowest class can still step clear
            # from 2.0 metres out (`quick_cast_dodge_distance`).
            params={"Range": 10, "Radius": 0.4, "Speed": 1500},
            quick_cast=True,
            note="An arrow, loosed half a second after it decides to, with no marker on the ground.",
        ),
    ),
    "Legionary": (
        Ability(
            name="Sword Cut",
            shape="Strike",
            slot="Basic",
            # A sword's reach, one target. Its 1.0 second interval allows no marker at all.
            params={"Radius": 1.2, "Angle": 90, "MaxTargets": 1},
            note="A quick sword cut at whatever it stands against. Not telegraphed.",
        ),
        Ability(
            name="Lunge",
            shape="Movement",
            slot="Movement",
            # A CHARGE ONTO THE PLAYER, 6 METRES ALONG A MARKED LANE, 1 METRE WIDE: the smallest lane the telegraph
            # rules allow, as the Wraith's dash. One hit at the Movement slot's 100% on what it crosses, and no shove.
            # In slice 1a it is an ordinary gap-closer; the proposal's trigger, a player standing still in front of
            # the line, needs squads and comes with them.
            params={"Mode": "Charge", "Range": 6, "Radius": 1.0},
            # The Movement slot's typical cooldown in game/Data/SkillSlots.csv is 5; six, so the lunge is a little
            # rarer than the Hellhound's rush from a creature that also cuts every second.
            cooldown=6.0,
            note="Lunges 6 metres along a marked lane onto the player, hitting what it passes.",
        ),
    ),
    # WAR'S NEXT THREE, slice 1b of the War creatures plan, 2026-12-10. The clip table of
    # docs/Proposal_War_Creatures.md without the Gunner's barrier, which the coordinating session gave a slice of its
    # own on 2026-12-10 (it needs a new actor that has health, stops shots and is walked round), and without the
    # leader's orders. Every radius, cooldown and range is a judgement held to the Attack Telegraphs rules above.
    #
    # ORDER IS PRIORITY, AS THE GAME'S `EnemyAbilities` READS IT, for the entries the game lists there.
    "Gunner": (
        Ability(
            name="The Eleven",
            shape="Projectile",
            slot="Heavy",
            # A LONG SHOT DOWN A LANE MARKED FOR THE WHOLE WIND-UP (the proposal; Murdock's `TheEleven`). Radius 1.0,
            # the smallest marker the telegraph rules allow, so the lane is 2 metres wide. 14 metres, the Corrupted
            # Sentinel's, the longest any player attack reaches. 3000 cm/s, twice the Archer's arrow: a rifle shot,
            # whose warning is the lane, not the flight. Eight seconds, the Heavy slot's answer, as the Shieldbearer's
            # wide swing.
            #
            # MARKED FOR AS LONG AS ITS ANIMATION TAKES TO THE SHOT, 0.80 seconds, measured on 2026-12-21. The lane's
            # width asks for 0.4 + 1.0 / 3.5 = 0.69, which it was until then, with the clip at 2.5 times its speed.
            params={"Range": 14, "Radius": 1.0, "Speed": 3000},
            animation_seconds=0.8,
            cooldown=8.0,
            note="A long shot down a straight lane 14 metres long, marked for 0.80 seconds before it fires.",
        ),
        Ability(
            name="Spread Shot",
            shape="Projectile",
            slot="Basic",
            # THREE PELLETS IN A FAN, A QUICK CAST, as the Archer's arrow: half a second, no lane, the pellets in
            # flight are the warning. Each pellet is the projectile's standard 0.4 metre body at the arrow's 1500 cm/s,
            # so each can be stepped round from 2.0 metres out (`quick_cast_dodge_distance`), and the fan is wider than
            # a player only beyond about 2 metres. Murdock's `SpreadShot`.
            params={"Range": 6, "Radius": 0.4, "Speed": 1500, "Count": 3},
            quick_cast=True,
            note="Three pellets fired in a fan, half a second after it decides to, with no marker on the ground.",
        ),
    ),
    "Diver": (
        Ability(
            name="Dive",
            shape="Movement",
            slot="Movement",
            # RISES, HOVERS OVER A MARKED CIRCLE WHERE THE PLAYER STOOD, AND DIVES ONTO IT (the proposal; Serath's
            # `RMB_Rise` to `RMB_Land`). The circle is 2.5 metres in radius, so it is marked for
            # 0.4 + 2.5 / 3.5 = 1.11 seconds, and everything in it is hit once at the Movement slot's 100% when the
            # Diver lands. While it is in the air it cannot be hit (ruled 2026-12-06: "No, only after it lands").
            # 8 metres; eight seconds, rarer than the Legionary's lunge because it cannot be answered in the air.
            params={"Mode": "Leap", "Range": 8, "Radius": 2.5},
            cooldown=8.0,
            note="Rises and dives onto a circle marked where the player stood, 2.5 metres in radius. It cannot be hit "
                 "in the air.",
        ),
        Ability(
            name="Wing Flap",
            shape="Strike",
            slot="Special",
            # A FLAP OF THE WINGS THAT PUSHES THE PLAYER AWAY (the proposal, ruled 2026-12-06: "Yes, both push";
            # Serath's `E_Ability_Wing_Flap`). A circle 2.0 metres round it, marked for 0.97 seconds, and a shove of
            # 4 metres, the Abyssal Warden's. The player's immunity to being knocked back refuses the shove, as it
            # refuses every other.
            params={"Radius": 2.0, "Knockback": 4},
            cooldown=8.0,
            note="A wing flap round it, 2.0 metres, marked, that pushes what it hits 4 metres away.",
        ),
        Ability(
            name="Blade Cut",
            shape="Strike",
            slot="Basic",
            # A blade's reach, one target. Its 1.1 second interval allows a 0.5 metre marker, so it is unmarked.
            params={"Radius": 1.2, "Angle": 90, "MaxTargets": 1},
            note="A blade cut at whatever it stands against. Not telegraphed.",
        ),
    ),
    "Centurion": (
        Ability(
            name="Return to the Sword",
            shape="Movement",
            slot="Movement",
            # IT APPEARS AT ITS THROWN SWORD AND STRIKES ROUND IT (the proposal; Kwang's `Ability_Q_Catch`). Offered
            # only while a sword it threw stands in the ground. The circle round the sword is 2.0 metres, marked for
            # 0.97 seconds, and everything in it is hit once at the Movement slot's 100%. Five seconds, the Movement
            # slot's typical cooldown in game/Data/SkillSlots.csv; the sword is what paces it.
            params={"Mode": "Recall", "Range": 10, "Radius": 2.0},
            cooldown=5.0,
            note="Appears at the sword it threw and strikes a marked circle 2.0 metres round it.",
        ),
        Ability(
            name="Sword Throw",
            shape="Projectile",
            slot="Special",
            # A SWORD LOBBED ONTO A MARKED CIRCLE WHERE THE PLAYER STOOD, which stays in the ground where it lands (the
            # proposal; Kwang's `Ability_Q_Throw`). Arc 0.25, the Brimstone Mortar's; radius 2.0, marked for 0.97
            # seconds. Ten seconds: it is the Centurion's way to a player who walks away from it.
            params={"Range": 10, "Radius": 2.0, "Arc": 0.25},
            cooldown=10.0,
            note="Throws its sword onto a circle marked where the player stood, 2.0 metres, where it stays.",
        ),
        Ability(
            name="Greatsword Swing",
            shape="Strike",
            slot="Basic",
            # Contact reach, one target, unmarked: see ATTACK_REACH for why a greatsword reaches no further.
            params={"Radius": 0.9, "Angle": 90, "MaxTargets": 1},
            note="A slow greatsword swing at whatever it stands against. Not telegraphed.",
        ),
    ),
    # THE VOID'S FIRST CREATURE, step 5a of the Void plan, 2026-12-21: "Circles to your side, rolls in and strikes
    # twice". The circling is how it walks before this attack, not an attack: `ACataclysmRiftDuelistCharacter::
    # CirclePlaceFor` holds its distance and its time limit. Every figure is a judgement held to the Attack Telegraphs
    # rules above; docs/DECISIONS.md names what was read about shipped games and what was not found.
    "Rift Duelist": (
        Ability(
            name="Twin Cut",
            shape="Movement",
            slot="Movement",
            # IT ROLLS INTO A CIRCLE MARKED WHERE THE PLAYER STOOD AND CUTS TWICE. The circle is 2.0 metres in radius,
            # the Wing Flap's, so it is marked for 0.4 + 2.0 / 3.5 = 0.97 seconds, and the first cut lands as that
            # ends. THE SECOND LANDS `Interval` LATER, IN THE SAME CIRCLE: with an interval and a duration the blow
            # repeats, and the blows are 1 + Duration / Interval, as `tools/skill_costs.py` counts a player's spin.
            # So the last of the two comes 1.47 seconds after the circle is drawn. Each is 60% of the creature's
            # attack, 120% for a player who stands in both, against the Movement slot's 100% for one blow. The roll
            # itself hurts nobody. 6 metres, the Legionary's lunge; six seconds, as that lunge's.
            params={"Mode": "Leap", "Range": 6, "Radius": 2.0, "Duration": 0.5, "Interval": 0.5},
            cooldown=6.0,
            note="Rolls into a circle marked where the player stood, 2.0 metres in radius, and cuts everything in it "
                 "twice, half a second apart.",
        ),
        Ability(
            name="Quick Cut",
            shape="Strike",
            slot="Basic",
            # A sword's reach, one target. Its 1.2 second interval allows a 0.7 metre marker, so it is unmarked.
            params={"Radius": 1.2, "Angle": 90, "MaxTargets": 1},
            note="A cut of one sword, then a low kick, in turn, at whatever it stands against. Not telegraphed.",
        ),
    ),
    # THE VOID'S SECOND CREATURE, step 5b of the Void plan, 2026-12-21: "a small voidling" that "runs at you and
    # attaches, as the Void Parasite floor modifier already does". CLINGING IS NOT AN ABILITY OF THIS LIST: it has no
    # blow, no cooldown and no marker, and the floor's own rule does it for every voidling, wherever it came from
    # (`ACataclysmDungeonGameMode::StepVoidParasite`).
    "Voidling": (
        Ability(
            name="Gnaw",
            shape="Strike",
            slot="Basic",
            # The Imp's Rend: the same reach, one target. Its 0.9 second interval allows a 0.2 metre marker, so it is
            # unmarked, as every bite of a swarm is.
            params={"Radius": 1.32, "Angle": 90, "MaxTargets": 1},
            note="A quick swipe at whatever it stands against. A voidling that comes within 1.5 metres of the player "
                 "clings instead, unless five cling already or the player stands in a light. Not telegraphed.",
        ),
    ),
    "Angler": (
        # IN THE ORDER THE GAME READS THEM: the pull first, the bolt whenever there is none.
        Ability(
            name="Pull",
            shape="Strike",
            slot="Special",
            # Used from up to 10 metres, which a strike has no parameter for. The circle's middle lies 4 metres from the player towards the nearest group, so they stand 1 metre inside
            # its edge. One pull at a time on a floor, and none a wall would stop; the game holds both rules.
            params={"Radius": 5.0, "Angle": 360},
            cooldown=10.0,
            way_out_metres=1.0,
            # NO CLIP IS MEASURED: 1.3 seconds is the warning that was agreed, more than the metre needs.
            animation_seconds=1.3,
            note="A circle between the player and the nearest group, for 1.3 seconds. Whoever still stands in it is "
                 "struck and dragged to its middle.",
        ),
        Ability(
            name="Bolt",
            shape="Projectile",
            slot="Basic",
            params={"Range": 8, "Radius": 0.5, "Speed": 1200},
            quick_cast=True,
            note="A bolt, fired half a second after it decides to, with no marker on the ground.",
        ),
    ),
    "Gorge": (
        Ability(
            name="Bite",
            shape="Movement",
            slot="Heavy",
            # A lane 1.6 metres wide, marked for 1.3 seconds. It is thrown down it in 0.35 seconds more, and strikes all of it as it arrives.
            params={"Mode": "Charge", "Range": 5, "Radius": 0.8},
            cooldown=5.0,
            narrow_lane=True,
            animation_seconds=1.3,
            note="Throws itself 5 metres forward and bites whatever stands in the lane. Its mouth then stays open for "
                 "1.5 seconds and shuts in 0.4; until it is shut it stands still and takes half as much damage again.",
        ),
        Ability(
            name="Slap",
            shape="Strike",
            slot="Basic",
            params={"Radius": 2.0, "Angle": 90, "MaxTargets": 1},
            unmarked_by_ruling=True,
            note="One arm comes down, then the other. Not telegraphed.",
        ),
    ),
    "Splinterer": (
        # IN THE ORDER THE GAME READS THEM: it leaves before it shoots.
        Ability(
            name="Step Through",
            shape="Movement",
            slot="Movement",
            # Used when somebody is within 4 metres, which no parameter says. It hurts nobody.
            params={"Mode": "Blink", "Range": 8},
            cooldown=10.0,
            note="When somebody is within 4 metres it folds into its tear in half a second, is gone for half a second and "
                 "unfolds in half a second out of a second tear 8 metres away, which opens as it goes. While it is gone "
                 "nothing strikes it.",
        ),
        Ability(
            name="Shard",
            shape="Projectile",
            slot="Basic",
            # THE RANGE IS THE LANE'S. It must see the player within 14 metres, its reach, and the lane begins at a tear 3 metres from them.
            params={"Range": 8, "Radius": 0.4, "Speed": 2400},
            narrow_lane=True,
            animation_seconds=1.0,
            note="A tear opens 3 metres from the player, on a side where the floor is free, and a shard flies out of it "
                 "through the place where they stood. The lane is marked for 1 second.",
        ),
    ),
    "Unburied": (
        Ability(
            name="Comes Up",
            shape="Strike",
            slot="Heavy",
            # Used by a heap from 5 metres away, which a strike has no parameter for. Its circle's middle lies 1.25 metres from the player, on a side of its own.
            params={"Radius": 1.5, "Angle": 360},
            cooldown=2.0,
            animation_seconds=1.0,
            note="The heap goes flat and it bursts out of the ground beside the player a second later. In that second "
                 "nothing new strikes it. At most three come up at once round one body.",
        ),
        Ability(
            name="Claw",
            shape="Strike",
            slot="Basic",
            params={"Radius": 1.2, "Angle": 90, "MaxTargets": 1},
            note="A quick swipe, once it is up. Not telegraphed.",
        ),
    ),
    "Pallbearer": (
        Ability(
            name="Coffin Blow",
            shape="Strike",
            slot="Heavy",
            # A lane 4 metres long, which a strike has no parameter for, and 1.4 metres wide.
            params={"Radius": 0.7},
            cooldown=6.0,
            narrow_lane=True,
            animation_seconds=1.2,
            note="Brings the coffin down on a lane 4 metres long before him. It then lies on the floor for 2 seconds and he "
                 "lifts it in 0.9; until it is on his back again he stands still and takes all of a blow instead of half.",
        ),
        Ability(
            name="Fist",
            shape="Strike",
            slot="Basic",
            params={"Radius": 1.3, "Angle": 90, "MaxTargets": 1},
            unmarked_by_ruling=True,
            note="A heavy push with the forearm. Not telegraphed.",
        ),
    ),
    "Nailer": (
        Ability(
            name="Coffin Nails",
            shape="Strike",
            slot="Basic",
            # Thrown from up to 14 metres, which a strike has no parameter for. The circle of each of the three.
            params={"Radius": 1.0, "Angle": 360},
            animation_seconds=0.8,
            note="Three nails in one movement, standing 0.8, 1.4 and 2.0 seconds after it begins: the first where the player "
                 "stands, the other two 3.5 metres from it and from each other, on the side they walk to.",
        ),
        Ability(
            name="Chains",
            shape="Strike",
            slot="Special",
            # A triangle with sides of 3.5 metres. A nail stands 2 metres from its middle, and its sides 1 metre.
            params={"Radius": 2.0, "Angle": 360},
            # NO COOLDOWN OF THEIR OWN: they follow the third nail, once in each movement.
            cooldown=6.5,
            way_out_metres=1.0,
            animation_seconds=1.3,
            note="Chains jump from nail to nail 1.3 seconds after the third stands. Whoever is still between them is struck and "
                 "dragged to the middle. One triangle at a time on a floor, and none where there is no room for it.",
        ),
    ),
    "Walking Grave": (
        Ability(
            name="Falls Forward",
            shape="Strike",
            slot="Heavy",
            # Its middle lies 1 metre ahead of its own, so it reaches 5 metres before it.
            params={"Radius": 4.0, "Angle": 360},
            cooldown=7.0,
            animation_seconds=1.6,
            note="Throws its whole weight on the ground before it, and needs 1.2 seconds to get up. Its ordinary attack: a "
                 "silenced one still falls.",
        ),
        Ability(
            name="Open Grave",
            shape="Strike",
            slot="Special",
            # A lane 8 metres long, which a strike has no parameter for, and 1.4 metres wide.
            params={"Radius": 0.7},
            cooldown=10.0,
            narrow_lane=True,
            animation_seconds=1.3,
            note="The earth tears open in a lane 8 metres long towards the player, and bone hands strike out of it.",
        ),
    ),
}

#: Where each multi-phase enemy's phases begin, as fractions of maximum health,
#: highest first. An enemy absent from this table has one phase.
#:
#: HEALTH THRESHOLDS AND NOTHING ELSE. The research recorded with issue #354 in
#: docs/DECISIONS.md found no shipped ARPG boss whose phases are triggered by a
#: timer, and mechanic completion only ever EXITS a transition. Path of Exile
#: uses quarters; Last Epoch's Aberroth runs uneven bands with a long opening.
#:
#: 0.60 AND 0.30 ARE A JUDGEMENT, bounded by the shape the research settled: a
#: long first band (40%) to teach the base kit, then two shorter ones (30% each)
#: that each add exactly one thing. The genre figures they sit between are
#: community-derived, not developer-published, so there is nothing published to
#: copy exactly.
PHASE_TRANSITIONS: dict[str, tuple[float, ...]] = {
    "Gatekeeper": (0.60, 0.30),
}


def abilities(name: str) -> tuple[Ability, ...]:
    """Everything the named enemy can do.

    Raises for an enemy whose design issue is still open, rather than returning
    an empty tuple, so an undesigned enemy cannot be mistaken for one that
    deliberately does nothing.
    """
    if name not in ARCHETYPES:
        raise ValueError(
            f"unknown archetype {name!r}; expected one of {sorted(ARCHETYPES)}")
    if name not in ABILITIES:
        raise ValueError(
            f"{name} has no designed abilities yet. The enemy design epic #29 "
            "is split one enemy at a time, and the ones that are done are "
            f"{sorted(ABILITIES)}. The Gatekeeper is #354.")
    return ABILITIES[name]


def _check_every_ability_uses_a_real_shape() -> None:
    """A shape name outside the eight is a shape nothing will execute."""
    for name, entries in ABILITIES.items():
        for ability in entries:
            assert ability.shape in SHAPES, (
                f"{name}'s {ability.name} has shape {ability.shape!r}, which is "
                f"not one of the eight: {list(SHAPES)}")


def _check_every_parameter_belongs_to_its_shape() -> None:
    """A key the shape does not read is silently ignored by whatever runs it."""
    for name, entries in ABILITIES.items():
        for ability in entries:
            allowed = set(SHAPE_PARAMS[ability.shape]) | set(RIDERS)
            unknown = sorted(set(ability.params) - allowed)
            assert not unknown, (
                f"{name}'s {ability.name} is a {ability.shape} carrying "
                f"{unknown}, which that shape does not read. It reads "
                f"{list(SHAPE_PARAMS[ability.shape])}, plus the riders "
                f"{list(RIDERS)}.")


def _check_every_ability_declares_a_real_slot() -> None:
    """A slot outside the seven has no cooldown band and no meaning."""
    for name, entries in ABILITIES.items():
        for ability in entries:
            assert ability.slot in SLOTS, (
                f"{name}'s {ability.name} is in slot {ability.slot!r}, which is "
                f"not one of the seven: {list(SLOTS)}")


# WHO HAS NO BASIC ATTACK, because every attack it has is on a cooldown of its own. Its attack interval is then the least time
# between two of its attacks, and between their cooldowns it only walks.
EVERY_ATTACK_ON_A_COOLDOWN = ("Walking Grave",)


def _check_every_designed_enemy_has_exactly_one_basic_attack() -> None:
    """Two basic attacks means nothing decides which one runs on the interval,
    and none means the creature stands there, but for those named above."""
    for name, entries in ABILITIES.items():
        basics = [a for a in entries if a.is_basic_attack]
        if name in EVERY_ATTACK_ON_A_COOLDOWN:
            assert not basics and all(a.cooldown > 0.0 for a in entries), (
                f"{name} is named as having every attack on a cooldown and has not.")
            continue
        assert len(basics) == 1, (
            f"{name} has {len(basics)} abilities in the Basic slot. Exactly one "
            "is its basic attack, which runs on its attack interval.")


def _check_only_the_held_on_and_basic_abilities_lack_a_cooldown() -> None:
    """Everything else would fire every time the brain looked at it.

    A Basic attack is paced by the archetype's attack interval and an Aura is
    held on, so those two are the only ones a zero means something for.
    """
    for name, entries in ABILITIES.items():
        for ability in entries:
            paced = ability.is_basic_attack or ability.is_held_on
            assert paced or ability.cooldown > 0.0, (
                f"{name}'s {ability.name} is in the {ability.slot} slot with no "
                "cooldown, so nothing paces it. Only Basic and Aura may leave "
                "it at zero.")
            assert not paced or ability.cooldown == 0.0, (
                f"{name}'s {ability.name} is in the {ability.slot} slot and "
                f"also carries a cooldown of {ability.cooldown}. A Basic attack "
                "is paced by the attack interval and an Aura is held on, so "
                "neither reads a cooldown.")


def _check_every_movement_ability_names_a_real_mode() -> None:
    """Mode is the one Movement parameter whose value is a name. A typo would be
    read as no mode at all."""
    for name, entries in ABILITIES.items():
        for ability in entries:
            if ability.shape != "Movement":
                continue
            mode = ability.params.get("Mode")
            assert mode in MOVEMENT_MODES, (
                f"{name}'s {ability.name} is a Movement in mode {mode!r}, "
                f"which is not one of {list(MOVEMENT_MODES)}")


def _check_every_ability_radius_is_legal() -> None:
    """An area too big to cross cannot be escaped, which by the design
    document's own words makes it a damage event rather than a telegraph.

    THIS COVERS EVERY ABILITY, not only the ones that draw a marker, since issue
    #500. `fits_its_cycle` says which of its two conditions each ability is
    subject to."""
    for name, entries in ABILITIES.items():
        kind = archetype(name)
        for ability in entries:
            radius = float(ability.params.get("Radius", 0.0))
            assert fits_its_cycle(ability, kind), (
                f"{name}'s {ability.name} states a {radius} m radius. The cap "
                f"is {telegraph_cap_metres(kind):.2f} m, above which the "
                "slowest class cannot both react and walk clear, which the "
                "design document calls a damage event rather than a telegraph. "
                f"Its wind-up would be {warning_seconds(ability):.2f} s, on a "
                f"{ability.cycle_seconds(kind)} s cycle which allows a wind-up "
                f"of {ability.cycle_seconds(kind) / 2.0:.2f} s.")


def _check_every_phase_is_reachable_and_starts_at_one() -> None:
    """A phase nothing transitions into is dead design.

    Three rules. Every ability's phase is at least 1. An enemy whose abilities
    name a phase above 1 must have transitions in PHASE_TRANSITIONS, and the
    highest phase named must be exactly one more than the number of transitions
    -- N transitions make N+1 phases, and a phase beyond that can never begin.
    And phase 1 must not be empty, because the fight has to open with something.
    """
    for name, entries in ABILITIES.items():
        phases = [ability.phase for ability in entries]
        transitions = PHASE_TRANSITIONS.get(name, ())

        assert min(phases) == 1, (
            f"{name}'s first phase has no abilities: the lowest phase named is "
            f"{min(phases)}. The fight has to open with something.")

        assert max(phases) == len(transitions) + 1, (
            f"{name} names phase {max(phases)} and has {len(transitions)} "
            f"transitions in PHASE_TRANSITIONS, which make "
            f"{len(transitions) + 1} phases. A phase beyond that can never "
            "begin, and a transition into a phase that adds nothing is dead "
            "design.")

    for name, thresholds in PHASE_TRANSITIONS.items():
        assert name in ABILITIES, (
            f"PHASE_TRANSITIONS names {name}, which has no designed abilities.")
        assert all(0.0 < t < 1.0 for t in thresholds) and all(
            a > b for a, b in zip(thresholds, thresholds[1:],
                                  strict=False)), (
            f"{name}'s phase transitions {thresholds} must fall strictly "
            "between 1 and 0 and strictly descend: each is the health fraction "
            "a later phase begins at.")


def _check_every_stun_is_spaced_by_the_immunity_window() -> None:
    """An ability that stuns more often than every 5 seconds wastes its uses.

    The anti-stun-lock rule makes a target immune for 5 seconds after a stun,
    so a second stun inside that window lands on something that cannot be
    stunned. This is a slot-independent constraint: the Heavy slot's whole
    cooldown band sits inside the window.
    """
    for name, entries in ABILITIES.items():
        for ability in entries:
            if "StunSeconds" not in ability.params:
                continue
            assert ability.cooldown >= STUN_IMMUNITY_WINDOW, (
                f"{name}'s {ability.name} stuns and comes round every "
                f"{ability.cooldown} s, inside the {STUN_IMMUNITY_WINDOW} s "
                "stun immunity window, so most of its uses would stun nothing.")


def _check_no_stun_outlasts_the_longest_the_player_has() -> None:
    """1.5 seconds is Shield Bash's, the longest any designed skill grants. An
    enemy holding the player still for longer than the player's own best hold
    is the failure the anti-stun-lock section is written against."""
    for name, entries in ABILITIES.items():
        for ability in entries:
            seconds = float(ability.params.get("StunSeconds", 0.0))
            assert seconds <= LONGEST_DESIGNED_STUN, (
                f"{name}'s {ability.name} stuns for {seconds} s, longer than "
                f"the {LONGEST_DESIGNED_STUN} s of the longest stun any "
                "designed player skill grants.")


def _check_every_projectile_states_a_speed_or_an_arc_but_not_both() -> None:
    """The two describe different motion and only one can be true at a time.

    `Speed` is centimetres per second along a flat path. `Arc` is a lob
    following real projectile motion, whose speed changes throughout the
    flight. An ability carrying both states two trajectories, and whichever the
    engine reads first silently wins. An ability carrying neither is a
    projectile with no way to work out when it arrives.

    The docstring on `SHAPE_PARAMS` has said the two are exclusive since issue
    #474 and nothing checked it. The Corrupted Sentinel is the first enemy with
    one of each, which is what made the gap worth closing.
    """
    for name, entries in ABILITIES.items():
        for ability in entries:
            if ability.shape != "Projectile":
                continue
            stated = [key for key in ("Speed", "Arc") if key in ability.params]
            assert len(stated) == 1, (
                f"{name}'s {ability.name} is a Projectile stating {stated}. It "
                "must state exactly one of Speed and Arc: Speed is a flat path "
                "at a constant rate, Arc is a lob under gravity whose speed "
                "changes throughout, and they describe different motion.")


def _check_every_quick_cast_can_be_stepped_around_in_flight() -> None:
    """A quick cast is fair only because the bolt in flight can be dodged.

    THREE CONDITIONS, from the second kind of attack in the Attack Telegraphs
    subsection of `docs/Cataclysm_GDD_v2.md`. Issue #2808.

    It is a FLAT Projectile stating a Speed. A lob lands on an area, and an area
    is the kind of attack the design keeps a marker for.

    Its Radius is under the smallest useful marker. A bolt that does not pierce
    goes off where it stops and hits everything within Radius, so a Radius of a
    metre or more is an area arriving at the player's feet, which is what a
    marker is for; 3.15 and 2.1 metres are what the two quick casts carried
    before issue #2808.

    It can be stepped around from no further out than the creature's own reach
    allows it to fire from, or it is unavoidable at every range it is used at.
    """
    for name, entries in ABILITIES.items():
        for ability in entries:
            if not ability.quick_cast:
                continue
            assert ability.shape == "Projectile" and "Speed" in ability.params \
                and "Arc" not in ability.params, (
                    f"{name}'s {ability.name} is a quick cast and not a flat "
                    "Projectile stating a Speed. Only a bolt seen in flight "
                    "can be its own warning.")
            radius = float(ability.params.get("Radius", 0.0))
            assert radius < SMALLEST_USEFUL_MARKER_METRES, (
                f"{name}'s {ability.name} is a quick cast with a {radius} m "
                f"Radius. At {SMALLEST_USEFUL_MARKER_METRES} m or more the blast "
                "where it stops is an area, which needs a marker.")
            reach = float(ability.params.get("Range", 0.0))
            assert quick_cast_dodge_distance(ability) < reach, (
                f"{name}'s {ability.name} cannot be stepped around anywhere "
                f"inside its {reach} m range.")


def _check_no_lobbed_attack_marks_the_ground_its_caster_stands_on() -> None:
    """Its minimum range must be further than the creature's own body.

    The rule is from `docs/DECISIONS.md` under the 2026-08-09 heading "A lobbed
    attack will not be thrown at something standing against the creature", and
    `lob_minimum_range` computes it. What this asserts is the thing that made
    the Brute's original minimum useless: a minimum at or below the distance at
    which the two bodies touch can never refuse anything.
    """
    for name, entries in ABILITIES.items():
        kind = archetype(name)
        contact = PLAYER_BODY_RADIUS + kind.body_radius
        for ability in entries:
            if not is_lobbed(ability):
                continue
            minimum = lob_minimum_range(ability, kind)
            assert minimum > contact, (
                f"{name}'s {ability.name} is lobbed with a minimum range of "
                f"{minimum:.2f} m, and the player's body touches this "
                f"creature's at {contact:.2f} m. A minimum at or inside "
                "contact distance refuses nothing, which is the state issue "
                "#475 was filed about on the Brute.")


def _check_reach_and_pack_are_only_set_for_designed_enemies() -> None:
    """A reach or a pack size for an enemy with no abilities is a half-design
    that would read as finished."""
    for table, label in ((ATTACK_REACH, "ATTACK_REACH"),
                         (PACK_SIZE, "PACK_SIZE")):
        extra = sorted(set(table) - set(ABILITIES))
        assert not extra, (
            f"{label} has entries for {extra}, which have no designed "
            "abilities. Design the enemy in ABILITIES or remove the entry.")


_check_every_ability_uses_a_real_shape()
_check_every_parameter_belongs_to_its_shape()
_check_every_ability_declares_a_real_slot()
_check_every_designed_enemy_has_exactly_one_basic_attack()
_check_only_the_held_on_and_basic_abilities_lack_a_cooldown()
_check_every_movement_ability_names_a_real_mode()
_check_every_ability_radius_is_legal()
_check_every_phase_is_reachable_and_starts_at_one()
_check_every_stun_is_spaced_by_the_immunity_window()
_check_no_stun_outlasts_the_longest_the_player_has()
_check_every_projectile_states_a_speed_or_an_arc_but_not_both()
_check_every_quick_cast_can_be_stepped_around_in_flight()
_check_no_lobbed_attack_marks_the_ground_its_caster_stands_on()
_check_reach_and_pack_are_only_set_for_designed_enemies()


if __name__ == "__main__":
    import sys

    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

    print("Designed enemy abilities. Issue #29, split per enemy.")
    print()
    for name, entries in ABILITIES.items():
        kind = archetype(name)
        print(f"{name} -- {kind.role}")
        for ability in entries:
            cycle = ability.cycle_seconds(kind)
            if ability.is_basic_attack:
                gate = "attack interval"
            elif ability.is_held_on:
                gate = "held on while it lives"
            else:
                gate = "own cooldown"
            print(f"    {ability.name:<18} {ability.slot:<8} "
                  f"{ability.shape:<11} {ability.params}")
            print(f"    {'':18} every {cycle:.1f}s ({gate}), largest marker it "
                  f"could telegraph {largest_telegraphed_radius(cycle):.2f} m, "
                  f"telegraphed: {is_telegraphed(ability, kind)}")
        print()

    print("How many can reach one player at once:")
    print()
    print(f"    {'enemy':<10} {'body':>6} {'reach':>7} {'rank':>5} "
          f"{'distance':>9} {'fits':>5} {'total':>6}")
    print("    " + "-" * 54)
    for name in PACK_SIZE:
        kind = archetype(name)
        reach = ATTACK_REACH[name]
        total = 0
        ring = 0
        while ring_distance(kind, ring) <= reach:
            total += ring_capacity(kind, ring)
            print(f"    {name if ring == 0 else '':<10} "
                  f"{kind.body_radius if ring == 0 else '':>6} "
                  f"{reach if ring == 0 else '':>7} {ring:>5} "
                  f"{ring_distance(kind, ring):>8.2f}m "
                  f"{ring_capacity(kind, ring):>5} {total:>6}")
            ring += 1
        print(f"    {'':10} {'':6} {'':7} pack of {PACK_SIZE[name]}, "
              f"cap of {total}")
