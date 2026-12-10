# Proposal: the Warlord, the War Cataclysm's boss fight

**Status: a proposal for the project owner, written 2026-12-09. Nothing is built, and `docs/Cataclysm_GDD_v2.md` is
not changed by this file.** The owner ruled four questions on 2026-12-09 and they are recorded below as ruled. Two
questions are open, each with a recommendation and what the build would do if the answer is no. **Every number in
this file is a judgement to tune in play, unless it says "measured" (read from the art pack) or "built" (already in
the game).** The Death Cataclysm's boss is proposed beside it in `docs/Proposal_Death_Cataclysm_Boss.md`.

**What is not known, said first:**

- **No clip in the pack has been seen playing, and the moment each blow lands has not been measured.** Clip lengths
  were read from the files' bytes. Every clip named beside an attack is provisional until one editor run measures it,
  as was done for the Psyker.
- **Where the helm attaches is not known.** The owner confirmed the helm. It is a separate mesh, and no body mesh
  wears it. The skeleton has a name `mask_geo`; that it is the attach point is a guess from the name.
- **Greystone's height, triangle count and bone count are not measured.**
- **The fight's length is not measured.** The arithmetic under "Why it is not a damage sponge" uses one character's
  measured damage against the Psyker, and assumes the Warlord takes the same stat row.
- **This proposal was written without running the test suites**, on the coordinating session's instruction. A check
  of the two files' bytes was made (no control characters, plain ASCII).

## What the owner asked for

The project owner, 2026-12-09, verbatim:

> "Are you able to see the paragon assets we chose for the war enemies? If so, the dude with the bear mask is going
> to be the cataclysm boss I think. The current boss we use for elite dungeons and the death cataclysm should move to
> just being the death cataclysm boss. I would like for a session to start planning/designing the cataclysm boss
> fights for those two. The current death boss is sub par as a cataclysm boss."

"The dude with the bear mask" is Greystone: on 2026-12-04 the owner listed "Greystone - bear helm skin" among the
seven Paragon heroes chosen for War (`docs/Proposal_War_Creatures.md`, "What the owner asked for").

The owner's rules for every Cataclysm boss, each given while the Psyker was being built and played. All but two of
the sentences below are recorded in `docs/Proposal_Psyker_Boss_Fight.md` or `docs/DECISIONS.md` (2026-12-04 to
2026-12-06). **The two about room-wide attacks from the centre and about huge area attacks were not found in `docs/`;
they are given here as the coordinating session's brief of 2026-12-09 gave them.**

- "I want it to feel like a real boss fight. Not just a damage sponge where you just go dps it down and it dies. It
  should be challenging, have phases/abilities/etc, mechanics you have to play around".
- "Don't just copy poe2 by the way. Inspiration is fine, copying is not".
- Every source of damage can be seen and avoided: "the beams from the pillars are instant, undodgeable, an have no
  projectile you can even see" was the fault found in the Psyker's first pillars.
- "utilize some arena wide attacks that emanate from the center and put more emphasis on using the pillars for
  cover", and "huge aoe attacks for bosses that show their windup either through an animation or telegraph and you
  have a second or two to get out of it" (the two from the brief).
- "I think we can assume a player at the end of t1 will have a higher movespeed like I do": 592 cm a second.
- "The easiest way to do the cover part is by making those big attacks behave like projectiles I think", "when
  telegraphing those big attacks they need to not cover places where they can't hit", and "The bosses soul anchors
  and conduits shouldn't be blocking its own attacks by the way".
- "the smaller attacks should probably do more damage", and "it's ok if they get hit by stuff. This is a gear check
  as well as a boss fight". The fight's length: the owner chose "About 3 minutes (Recommended)".
- A Cataclysm boss attacks the player: "it should target you unless a minion/gadget/trap has a taunt effect", "Just
  the cataclysm bosses", and "yeah leave them immune to taunts".
- "Things that die in 1 hit are basically irrelevant, especially in a boss fight."
- The room: "I just don't want it to be too big and wonky so it's better to make it kinda intentionally of there's
  room mechanics", "If you can actually make the room circular that would be cool too", and "We have circle shapes in
  unreal".

## What the owner ruled on 2026-12-09

Relayed by the coordinating session on 2026-12-09, after it put this proposal's first questions to the owner.

| # | Question | Ruling |
|---|---|---|
| 1 | Which Greystone skin is the bear helm? | The owner, verbatim: "Yes, that helm". War's boss is the White Tiger body (`Skins/WhiteTiger`) with `SM_Greystone_TigerHelm` attached |
| 2 | What holds the places the Gatekeeper leaves? | Each Cataclysm's own creature at the Boss rung: the Abyssal Warden, the Lich, and for War the Champion (Kwang). The Gatekeeper stands in those places until each one is built. `docs/Proposal_Death_Cataclysm_Boss.md` has the places |
| 3 | Is Greystone the Cataclysm boss only? | Yes. A War dungeon's boss floor gets a Champion at the Boss rung |
| 4 | May War's room-wide attack come from a side of the room and not its centre? | The owner, verbatim: "It's fine, but make sure these boss fights don't all feel the same. They should be thematic" |

**What ruling 3 changes in `docs/Proposal_War_Creatures.md`, which this proposal does not edit:** the roster table's
Warlord row, the paragraph "The Warlord's guard", and the Warlord rows of "Each hero's attacks, mapped to its clips".
That proposal made Greystone a War dungeon's floor boss leading the last squad. The roster is now six heroes, and the
Champion at the Boss rung leads the guard squad on a boss floor. Kwang's `Ability_R` clip is unused there, so a
Boss-rung Champion can have one attack more.

**What ruling 4 changed in this proposal** is set out under "What makes this fight War's" and "The three Cataclysm
bosses compared".

## The fight in one paragraph

The Warlord is the commander of an army that stands outside the room's wall. He fights with sword and shield and has
three lives. He is protected by Guard, and the one thing that strips Guard is his own shield charge meeting a stone
pillar, which the player arranges by standing behind one. Each pillar can take two such crashes. His army fires over
the wall when he points: the room-wide attacks come from outside the room, and shelter is the side of a pillar away
from the archers. When a life ends he turns to stone at the room's middle, comes back with his Guard whole, and
plants Siege Standards that add to every Volley for as long as they stand. In his third life he calls the whole army
to fire at once on everything except the ground beside him, then strikes that ground.

## What it replaces

**The Gatekeeper.** `ACataclysmDungeonGameMode::CataclysmBossClassFor` returns the Psyker for Demonic and
`ACataclysmGatekeeperCharacter` for every other Cataclysm (read on `origin/development` at `9b308a1d5`). With the
five times health every arena boss holds, the Gatekeeper's fight was estimated at about 105 seconds, in the entry's
words "with no pillars and no phases to break it up: a damage sponge until Death and War have their own bosses"
(`docs/DECISIONS.md`, 2026-12-05, "The Psyker after the owner's play", part 1, "Every arena boss holds five times
the health its rung gives"). The Warlord replaces it in War's arena only.

## The skin, and what the Greystone pack has (measured)

The pack is `game/Content/ParagonGreystone/`. It is gitignored, so it exists only in the main checkout at
`C:\Projects\Cataclysm`; it was read there on 2026-12-09 and nothing in it was changed or copied.

**The skin (ruled).** Each skin's mesh file holds the small picture the editor draws for it. Those pictures were read
out of the files' bytes, without the editor, and looked at. They are 256 pixels square.

| Asset | What it is | What its picture shows |
|---|---|---|
| `Skins/WhiteTiger` body mesh | The body the boss wears. The skin has `T_GreystoneTigerPeltFurMask` and `MIC_GreystoneFur_WhiteTiger` | Gold and black armour, a curved sword, a long shield, a bare head |
| `Skins/WhiteTiger/Meshes/SM_Greystone_TigerHelm` | The helm. The only helm mesh in the pack: a static mesh of its own, with its own material (`M_Greystone_Helm`) and textures (`T_GreystoneHelmMask_Mask`, `_RGB`, `_normals`) | A silver helm in the shape of an animal's head, with round ears and a snout |
| `Skins/Dragonlord`, `Skins/Tough`, `Skins/Novaborn`, the base `Meshes/Greystone` | The other four bodies | Each a bare head; none has a helm asset |

All five body meshes show a bare head, so the helm is worn only when something attaches it. The pack's
`GreystonePlayerCharacter` blueprint names no helm asset.

**The clips.** Read from the `.uasset` files' bytes: a script reads each clip's `SequenceLength` property. **The same
reading gives the Gatekeeper's recorded clip lengths exactly** (1.1333 s, 1.8333 s, 2.8667 s, 2.6333 s and 0.9667 s
for `Swing1_Medium`, `Soul_Siphon`, `Subjugation`, `Ultimate_Swing_120fps` and `Death_front`, against
`game/docs/enemy-source-assets.md`).

`Characters/Heroes/Greystone/Animations` holds 143 assets. The table leaves out locomotion (`Jog_*`, `TravelMode_*`),
turns, spins, aim offsets, blend spaces and the `_MSA` copies, whose lengths match their clips except `CardCast_MSA`
(0.833 s).

| Clip | Seconds | Clip | Seconds |
|---|---|---|---|
| Attack_A_Fast, B, C, D | 0.600 each | Attack_PrimaryA / B / C | 1.667 / 1.400 / 1.867 |
| Attack_A_Med / B / C / D | 0.800 / 1.333 / 1.867 / 0.800 | Attack_RMB | 3.033 |
| Attack_A_Slow, B, C, D | 0.800 each | RMB_Targeting | 0.033, a single pose |
| Attack_A_Slow_Recovery / B / C / D | 0.833 / 0.500 / 0.633 / 0.500 | Jump_Start / Jump_Apex / Jump_Fall / Jump_Recovery | 0.367 / 0.233 / 1.200 / 0.733 |
| Ability_Q | 0.933 | Jump_Melee | 1.067 |
| Ability_E | 1.267 | Jump_pad / Jump_Land | 2.000 / 0.033 |
| Ability_R | 1.867 | Deflect_InPlace | 1.133 |
| Ability_Ultimate | 4.367 | Cast / CardCast | 1.133 / 0.600 |
| Ability_Ultimate_FrozenPose | 0.033, a single pose | Stun_Start / Stun_Idle | 2.533 / 12.300 |
| Ultimate_Entry / Ultimate_Part1 / Ultimate_Part2 | 0.967 / 1.667 / 2.267 | HitReact_Front, Back, Left, Right | 0.800 each |
| LevelStart | 5.000 | Death / Respawn | 1.200 / 0.933 |
| Emote_Taunt_SwordPoint_T1 / Emote_Taunt_BringItOn_T1 | 3.800 / 6.267 | Idle | 29.967 |
| Emote_Master_SwordPlay_T3 | 8.333 | Recall | 13.433 |

- **No sequence clip carries an animation notify.** Four montage assets do (`Attack_PrimaryA_Montage`, `B`, `C` and
  `LevelStart_Montage`); the game plays sequences, not the pack's montages.
- **No clip's file sets the root motion property.** Whether any clip moves the root bone has not been measured.
- **What each ability is, read from the pack's effect folders** (`FX/Particles/Greystone/Abilities`), not from
  watching: `ClearAPath` holds `P_Greystone_SwordSpinning_Start`, `_01` and `_End`, a sword spin; `LeapAOE` holds
  `P_Greystone_LeapAOE_Start`, `_GroundSmash` and `P_LeapSmash_Location`, a leap onto a marked place; `Deflect` holds
  a looping effect and its removal; `Ultimate` holds `P_HToKill_TurnToStone`, `P_Greystone_Ultimate_Stone`,
  `P_Greystone_HToKill_WarmUp`, `_Resurrect`, `_Impact` and `P_Greystone_Statue_Destroy`: he turns to stone and comes
  back with a blast. **Which clip belongs to which effect is inferred from the names** and is settled by the editor
  run.

## What the research settles, and what it does not

**Read for principles, not for parts** (the owner's "Inspiration is fine, copying is not"). Every page below was
fetched on 2026-12-09. **The sources are paraphrased here, not quoted**; the page and its date are given so each can
be read again. None of them gives a warning time in seconds, so every warning time in this proposal comes from this
game's own rules.

| Source, and how it was read | What the page says, paraphrased | Principle taken |
|---|---|---|
| Hades, Asterius and Theseus. `hades.wiki.fextralife.com/Asterius+and+Theseus`, last edited 2026-11-23 | Asterius's charge stuns him briefly when it misses and meets a wall, and he takes damage when he meets a pillar. The page advises hiding behind the pillars from Theseus's thrown spear. At low health a crash sends out a wave. The page does not say how many pillars there are or that they break | A charging boss that the player steers into the room's own cover, in a room where the same cover is the answer to a ranged attack |
| Lost Ark, Valtan, gate 2 (a raid for several players, not a single-player ARPG fight). `maxroll.gg/lost-ark/legion-raids/valtan-phase-2`, updated 2024-08-04 | His armour is in layers and in stacks. The players remove them by making him charge into a wall and by answering his clones at the right moment, not by damage alone. One attack deals high damage to everyone who is not behind a pillar. He destroys the arena's outer rings in two steps. The page does not give the size of a stack's reduction | Protection held in stacks that the player's play removes |
| Path of Exile 2, Olroth, Origin of the Fall. `maxroll.gg/poe2/bosses/olroth-origin-of-the-fall-boss-guide`, updated 2026-12-09 | A knight with a great sword. After he is killed once he comes back with about seven tenths of his health. One attack is announced by a sound. The page does not say whether his attacks change in the second life | A warrior boss whose fight is counted in lives |
| Path of Exile (1), Izaro. `maxroll.gg/poe/getting-started/labyrinth-guide`, updated 2025-10-14 | He is fought three times in one run, each fight ending at a third of his health. Each fight adds a mechanic; a mechanic the player does not deal with carries over into the later fights, and leaving mechanics active earns more keys at the end. The page states the key rule two ways that do not agree | What the player leaves standing follows them into the next phase |

**What the research settles:** a boss that crashes into cover and is opened by it has shipped twice (Hades, Lost
Ark); protection in stacks removed by play has shipped (Lost Ark); a fight counted in lives or thirds has shipped
twice (Path of Exile 1 and 2); and mechanics carried from one third into the next have shipped (Path of Exile 1).

**What it does not settle, and is this proposal's judgement:** every mechanic's form, every number, the thresholds,
how many Guard stacks and standards there are, that a crash costs the pillar a block, and the whole of the Volley and
of Kingsfall, for which no source was found.

## The rules this fight must keep

From the design document and the rulings made on the Psyker, all kept:

- **An area the player walks out of follows the walk-out rule**: radius = 5.92 m/s x (warning - 0.3 s), so 4.7 m at a
  1.1 second warning.
- **A room-wide attack is escaped by cover and behaves as a projectile does**: it is traced from its source against
  the room's own static geometry; only walls and stone pillars give cover; the boss's own objects never do; and only
  the floor it can reach is marked.
- **Never fully immune.** The owner kept the rule on 2026-12-04. Every window here is of reduced damage.
- **A boss cannot be stunned at all** (the design document, "A boss cannot be stunned at all."; its table gives the
  reason as "The player holding a boss still for the whole fight"). **The Shield Charge stops the Warlord for about
  2.5 seconds when it meets a pillar. No skill of the player's applies that stop, but it is a boss held still, so it
  is open question 1 and is not assumed to be allowed.**
- **A phase adds and never takes away; the stat block does not change per phase.** A boss changing phase takes 90%
  less for the change.
- **Reductions multiply and never add**, each "less damage taken" a separate multiplier.
- **Every arena boss holds five times the health its rung gives** (built), and the fight aims at about 3 minutes.
- **It takes the player as its target** below a taunt, and is immune to taunts.
- **Nothing in the fight dies in one hit.**
- **An innate ability must not duplicate a modifier its own Cataclysm can roll.** War's are Commander, Battle Cry,
  Armored Juggernaut, Drums of War, Shield Wall, Artillery Barrage, Battle Scarred, 1 On 1 and Phalanx
  (`game/Data/EnemyModifiers.csv`). The three nearest, and how the fight differs: Armored Juggernaut is "Gain 50%
  armor", always on, and Guard is a count the player removes. Shield Wall is "Take 75% less damage from projectiles",
  always on, and Deflect is a stance of 1.1 seconds that sends shots back. Artillery Barrage is "Call down explosive
  projectiles in random areas near the player", and the Volley covers the whole room from one direction, at a time
  he announces by pointing.
- **Enemies have no positional weak points** (the owner, 2026-08-09, as `docs/Proposal_War_Creatures.md` records
  it). So his shield gives nothing by the side it faces.

## The room

**Proposed: the built round room, unchanged.** It is the room every Cataclysm arena uses (`docs/DECISIONS.md`,
2026-12-04, "A Cataclysm dungeon's arenas are one round room", and 2026-12-06, "The boss room's stone pillars are
halved"). Nothing new is built for this fight's room except one rule about its pillars.

| Part of the room | Figure | What it does in this fight |
|---|---|---|
| Floor and wall | Built: walkable to 20 m from the centre; the wall's inner face at 22 m | The army stands outside the wall. A Shield Charge's marked line runs to the wall, 44 m at most |
| Where the two start | Built: the boss at the centre, the player at the west edge | He starts 20 m from the player, so his first attack is a Shield Charge or a Volley |
| Stone pillars | Built: four, round, 2 m across, 8 m out on the two axes, three blocks each | Guard is stripped against them. They shelter from the Volley and from Kingsfall's fire |
| **The pillar rule for this fight (new)** | A crash takes one block. **A pillar on its last block is not crashed into: he stops short of it, loses no Guard, and the pillar takes nothing** | Each pillar stops two crashes, eight in all, against nine Guard in three lives. **No pillar breaks in this fight**, so shelter from the Volley always exists |
| Shelter from the Volley | Arithmetic: a strip 2 m wide from each pillar's far side, as the arrows fly, to the wall | Worked out for three directions of fire (along an axis, 22.5 degrees off it and 45 degrees off it): the worst-placed player is 15.3 m, 15.7 m and 15.9 m from a strip, in a straight line. The walk-out rule gives 16.0 m in the Volley's 3.0 second warning. **That is why the warning is 3.0 seconds.** Walking round a pillar adds to the straight line, so the worst places may take a Movement skill, as the owner allowed for the Psyker on 2026-12-06 |
| Shelter from Kingsfall's fire | Arithmetic: the wedge 14.4 degrees wide on each pillar's inner side, about 1.8 m across at the pillar's inner edge 7 m out and about 1.2 m across at 4.7 m out | A place safe from both of Kingsfall's blows. The ground within 4.7 m of the middle is the other answer to the first blow, and needs no pillar |
| Siege Standards | 14 m out, spaced evenly from each other, never on a pillar's axis | They are his objects and give no cover |

## The phases

His three lives are the fight's three phases. A life ends at a share of the one health bar; health is never refilled.

| Life | Health | What is added | The question it asks |
|---|---|---|---|
| 1 | 100% to 66% | Sword chain, Shield Charge, Guard, Deflect, the Volley | Can you put a pillar between you and his charge, and find the strip the arrows cannot reach? |
| 2 | 66% to 33% | Siege Standards, Make Way. Guard returns whole | Break the standards or dodge more salvos, with fewer crashes left in each pillar |
| 3 | 33% to 0% | Three more standards, Kingsfall. Guard returns whole | Eight crashes cannot strip nine Guard: where do you leave one standing? |

## The attacks and mechanics

Damage is given as a share of one of his ordinary hits. Clips are provisional.

| # | Name | Lives | What it does | What the player sees | What the player must do | Clip (measured length) |
|---|---|---|---|---|---|---|
| 1 | **Sword chain** | 1, 2, 3 | His ordinary attack, every 1.5 s when the player is in reach: three cone swings in a row, 120 degrees and 3 m, the third 180 degrees; 150% each | Each swing's cone marker | Step out of each cone | Attack_A_Med 0.800, Attack_B_Med 1.333, Attack_C_Med 1.867 |
| 2 | **Shield Charge** | 1, 2, 3 | Every 8 s when the player is further than 8 m. He runs a straight line at 20 m a second through where the player stands to the wall; 450% to what he meets. **If a stone pillar with more than one block stands on the line, the line ends at the pillar**: he crashes, is stopped for about 2.5 s, loses one Guard, and the pillar takes one block. He charges whether or not a pillar is on the line | A line marker 3 m wide for 1.1 s, drawn only as far as he will run. A pillar on its last block shows cracks | Stand so that a pillar is between him and you; otherwise step off the line | TravelMode_Fwd_Start and TravelMode_Fwd (lengths not recorded here); the crash on Stun_Start 2.533 |
| 3 | **Guard** | 1, 2, 3 | Three stacks at the start of each life. One "less damage taken" multiplier of 20% for each stack: 60% with three, 40% with two, 20% with one, nothing with none. Only a crash removes a stack. All three return at each Reforged | The pack's Deflect effect held on him, and three marks over his health bar | Bait charges into pillars. Each pillar holds two | The effect `P_Greystone_Deflect_Looping` |
| 4 | **Deflect** | 1, 2, 3 | Every 12 s when the player is further than 8 m. A stance of 1.1 s: he takes 90% less, and each projectile that strikes him is sent back along its own line at its own speed as a shot that can be seen, 100% each, at most five a stance | He raises the shield and it glows; each returned shot is a projectile | Hold fire, or step off your own line of fire | Deflect_InPlace 1.133 |
| 5 | **The Volley** | 1, 2, 3 | Every 20 s. He points his sword at the player. 3.0 s later the army's arrows cross the whole room in the direction he pointed, 1200%. They are traced as parallel lines from outside the wall, so each stone pillar leaves a strip 2 m wide on its far side. It takes no block | He points for 3.0 s. The whole floor is marked except the strips, with the direction of fire drawn on the marker | Get into a strip | Emote_Taunt_SwordPoint_T1 3.800, its first 3.0 s; or Cast 1.133 held |
| 6 | **Siege Standards** | 2, 3 | Three are planted at each Reforged. **Each holds 10% of his maximum health.** Each one standing adds one more salvo to every Volley, from its own bearing, 2.0 s after the salvo before it, marked for those 2.0 s. A standard left standing stays into the next life, so life 3 can have six | A banner 4 m tall with a line drawn from it across the room while its salvo is marked | Break them, or move round the pillar between salvos | None: they rise from the floor while he is stone |
| 7 | **Make Way** | 2, 3 | Every 15 s when the player is within 8 m. He spins for 3 s and walks at the player at 4.5 m a second. What is within 4 m of him takes 60% every half second | A ring on the floor at 4 m that follows him, drawn 0.6 s before the first tick | Stay outside the ring; he is slower than you | Ability_Q 0.933, repeated; the effects `P_Greystone_SwordSpinning_*` |
| 8 | **Reforged** | ends life 1 at 66% and life 2 at 33% | The phase change. He leaps to the room's middle and turns to stone for 4.4 s, taking 90% less. The standards rise. He breaks out: a circle 8 m in radius at the middle, 450%. His Guard is whole again | The leap; the stone; the circle marked for the last 1.7 s | Walk out of the circle. Use the 4.4 s on the standards | Ability_E 1.267 for the leap; Ability_Ultimate 4.367 |
| 9 | **Kingsfall** | 3, every 25 s | His finale. He goes to the middle and raises his sword. 3.0 s later the whole army fires at once, traced inward from the wall on every side: 1200% to everything further than 4.7 m from the middle that no pillar stands between it and the wall. 2.3 s after that he strikes the ground within 4.7 m of the middle, 450%. Neither blow takes a block | The whole floor marked except the circle round him and the four wedges inside the pillars, for 3.0 s; then the circle round him marked for 2.3 s | Stand beside him and then walk out; or stand in a pillar's inner wedge further than 4.7 m out, which is safe from both | Ultimate_Entry 0.967 and Ultimate_Part1 1.667 for the 3.0 s; Ultimate_Part2 2.267 for his blow |

**Cut from the outline sent on 2026-12-09, because each repeated the Psyker's fight in form:**

- **Assault the Gates**, a leap onto a 4.7 m circle where the player stands. The Psyker's Hurled Ruin and Mind Rain
  are 4.7 m circles placed on the player. The leap clip is kept for Reforged.
- **Reforged's room-wide burst and Kingsfall's first blow, both traced outward from the room's middle.** Each was the
  Psyker's Nova again. Reforged's burst is now a circle the player walks out of, and Kingsfall's fire now comes inward
  from the wall.

**Each mechanic in more detail.**

- **Shield Charge and Guard.** The crash is the fight's main mechanic. A player who never uses a pillar fights him at
  60% less damage taken for the whole fight. The line marker ends at the pillar because a marker must not cover floor
  the attack cannot reach, so a player behind the pillar stands on unmarked floor. He does not avoid pillars: a boss
  that did would leave no way to strip Guard. The room's wall does not stop him as a pillar does; he runs to it,
  turns, and carries on.
- **Why a pillar holds two crashes and not three.** With three, a crash could break a pillar, and a room with no
  pillar has no shelter from the Volley: damage that cannot be avoided, which the owner's rules forbid. With two, the
  room always has four pillars, and the count comes out one short on purpose: eight crashes against nine Guard.
- **The Volley.** The direction is the line from him to the player at the moment he begins to point, and does not
  turn afterwards. The arrows enter over the wall behind him. A strip is the floor a pillar hides from that
  direction, from the pillar's far side to the wall.
- **Siege Standards at 10% each, and why not 30%.** The outline sent on 2026-12-09 gave each 30%, the figure the
  Psyker's conduits hold. Three at 30% are 90% of his health at each planting, and there are two plantings: 180% more
  health on top of five times. On the one character measured against the Psyker (2,400 damage a second against about
  247,000 health, `docs/DECISIONS.md`, 2026-12-05), one standard at 30% is about 31 seconds of damage and all six
  are about 185 seconds, more than the whole fight is meant to last. At 10% one is about 10 seconds and all six about
  62. The Psyker's conduits must be broken to hurt it; a standard need not be, because the player may dodge its salvo
  instead, so it should cost less. The owner can raise it.
- **Kingsfall.** The army does not fire on its commander, so the ground beside him is safe from the first blow, and
  his own blow then lands on that ground. A player with no pillar near walks to him and out again: the floor's edge
  is 15.3 m from the safe circle, inside the 16.0 m the walk-out rule gives in 3.0 seconds. A pillar's inner wedge
  between 4.7 m and 7 m out is safe from both blows and is small: 1.2 m to 1.8 m across.

## What makes this fight War's

The owner, 2026-12-09: "make sure these boss fights don't all feel the same. They should be thematic". War's theme
here is an army, a siege and a commander.

| Mechanic | What it shows |
|---|---|
| Guard, and the crash that strips it | A shielded soldier whose guard is broken by turning his own charge against stone. Nothing magical protects him |
| The Volley | The army. He has no room-wide attack of his own: he points, and others fire |
| Siege Standards | The siege. Each banner is a company that joins the next Volley from where it stands |
| Deflect | A shield used as a shield |
| Make Way | A soldier clearing ground round himself |
| Reforged | A commander who falls and stands again; the pack's own turn-to-stone ability |
| Kingsfall | The army firing on everything but its commander |
| The pillars | Siege cover. The player uses them against the archers and against his charge, and they wear down |

## The three Cataclysm bosses compared

The Psyker's column is read from `docs/Proposal_Psyker_Boss_Fight.md` on `origin/development`. Death's is from
`docs/Proposal_Death_Cataclysm_Boss.md`.

| | The Psyker (Demonic) | The Warlord (War) | The Gatekeeper (Death) |
|---|---|---|---|
| What protects the boss | Objects that stand in the room: three Soul Anchors, then three Psychic Conduits. The player breaks them | Guard, a count on the boss. The player strips it by making his charge meet a pillar | Souls, a count on the boss. It falls when his Harvest strikes nobody and rises when the player is hit |
| Where the room-wide attacks come from | The room's middle, outward: Psychic Nova and Psychic Collapse | Outside the wall, inward: the Volley from one side, the standards' salvos from theirs, Kingsfall from every side | The room's middle, and it pulls inward: the Harvest reaches half the room. The wall side of the floor dies |
| What cover does | Shelters from the Nova and the Collapse. A pillar breaks after three blocks | Stops his charge and strips Guard, two crashes a pillar. Shelters from the army. No pillar breaks | Stops the pull, the Siphon and the Harvest's blow, and takes a block for each Harvest it stops. Pillars can break |
| What the finale asks | Kill the three bodies to weaken the Collapse, then shelter from it | Stand beside the boss while his army fires, then leave before he strikes | Shelter from one blow for each Soul he still holds, on the little floor that is left |
| What the player's earlier play carries forward | Bodies killed weaken the Collapse | Standards left standing, and crashes already spent in each pillar | Souls he holds, and pillars already broken |

**Where the fights are alike, said plainly.** All three use the one built room and its four pillars. All three have an
ordinary cone attack. The Warlord's Make Way and the Psyker's Psychic Pressure both draw a ring that follows the
boss; the Psyker's is on for the whole fight and Make Way lasts 3 seconds while he walks at the player.

**One thing the owner should know.** None of the Warlord's room-wide attacks travels outward from the room's centre.
The owner's earlier words asked for attacks "that emanate from the center". Kingsfall is centred on the middle but
its fire comes inward. This follows from ruling 4 and from cutting what repeated the Psyker's Nova.

## How each mechanic differs from what inspired it

| Mechanic | Inspired by | What differs |
|---|---|---|
| Shield Charge into a pillar | Asterius meeting walls and pillars (Hades); Valtan charging into a wall (Lost Ark) | Only a stone pillar stops him, not the wall. The crash removes a stack of protection and costs the pillar a block, so each is a purchase. A pillar holds two |
| Guard in stacks | Valtan's armour stacks (Lost Ark) | One way to remove a stack, done by one player with the room's cover, and the stacks return twice |
| Three lives | Olroth's second life (Path of Exile 2); Izaro's three fights (Path of Exile 1) | One health bar that is never refilled; a life ends at a threshold and adds mechanics |
| Standards that stay | Izaro's mechanics that carry over (Path of Exile 1) | They add attacks and do not protect him, and breaking them is optional |
| The Volley, Kingsfall | No source found | This proposal's own |

## Why it is not a damage sponge

- **His protection is removed by play, not by damage.** With Guard whole he takes 60% less. Stripping it needs the
  player to stand behind a pillar while he charges.
- **Two attacks cannot be out-damaged or walked out of**: the Volley and Kingsfall each need the player to be in a
  particular place within 3.0 seconds.
- **The length, as arithmetic and not a measurement.** `docs/DECISIONS.md` (2026-12-05) measured one character at
  about 2,400 damage a second and sized the Psyker at about 247,000 health so that about 103 seconds of damage kills
  it. If the Warlord takes the same row: with Guard always stripped the damage takes about 103 seconds; with Guard
  always whole, about 258 seconds; with an average of one and a half stacks, about 147 seconds. Add two Reforged
  changes of 4.4 seconds, the time spent reaching strips, and any standards broken at about 10 seconds each. That
  puts a fight played as designed near 3 minutes and a fight that ignores the pillars well past 4. **The 20% a stack
  is the number that decides this, and it is to be tuned in play.**

## How the reductions combine

Each is a separate "less damage taken" multiplier, and they multiply.

| Source | Multiplier on damage taken |
|---|---|
| Guard | 1 - 0.20 x stacks: 0.4 with three |
| Deflect, for its 1.1 s | 0.1 |
| Reforged, while he is stone | 0.1 |
| Armour | As for any creature |

Guard whole during a Deflect is 0.4 x 0.1 = 0.04 of the damage: 96% less, and never all of it.

## What the game already has, and what is new

**The "has" column was not re-read in code for this proposal.** It lists what the Psyker's proposal and the design
document say is built. The session that builds this fight checks each.

| The fight needs | The game has | New |
|---|---|---|
| The round room, its four pillars and their blocks | Built for the Psyker | The rule that a pillar on its last block is not crashed into |
| Cone, circle and line markers on the walk-out rule | Built | None |
| A room-wide attack traced against the room's geometry | The Psyker's Nova, traced from the room's middle | Tracing as parallel lines from one direction (the Volley), and inward from the wall (Kingsfall) |
| A charge along a line | The Abyssal Warden's charge; the Psyker's Dive | Ending the line at a pillar, the crash, and the Guard it removes |
| A count of "less damage taken" on the boss | The Psyker's anchors give a share for each one standing | The count held on the boss itself |
| Objects the player breaks | The Psyker's anchors and conduits | Standards that add salvos and protect nothing |
| Sending projectiles back | Not looked for | Deflect |
| A phase change at 90% less | Built | The stone, and Guard's return |
| The helm on the body | Not looked for | Attaching a static mesh to the skeleton |
| Five times health, contributions, taunt immunity, targeting the player | Built for every arena boss | None |

## What contributions raise

The framework is the Psyker's (`docs/Proposal_Cataclysm_Boss_Room.md`): each kind of ordinary dungeon defeated
raises one thing, and every five contributions give an ability level, to four.

| Level | What changes |
|---|---|
| 1 | The standards' salvos come 1.5 s apart, not 2.0 |
| 2 | Shield Charge turns at the wall and runs a second line, marked as the first ends |
| 3 | Guard is four stacks a life: 80% less with four, against the same eight crashes |
| 4 | Make Way lasts 5 seconds |

Horde dungeons give "one more of what it calls" for every four: here, one more Siege Standard at each Reforged.

## Tests that will need the mesh

The Greystone pack is gitignored, so these run only where the pack is and report a skipped half elsewhere, as the
Psyker's do: each attack plays its clip and its blow lands inside the clip; the helm is attached and moves with the
head; the stone and Deflect effects start and stop with their states.

## Open questions for the owner

1. **May the Warlord be stopped for about 2.5 seconds when his own charge meets a stone pillar, although a boss
   cannot be stunned at all?** Recommended: yes. His own attack causes it, its length is fixed and no stat of the
   player's changes it, and it can happen eight times a fight at most, about 20 seconds in all. **If the answer is
   no, the build uses this:** the crash still removes one Guard and takes a block, and he recovers in the 0.8 seconds
   of a hit reaction clip (`HitReact_Front`).
2. **Is "the Warlord" his name?** `docs/Proposal_War_Creatures.md` gave that name to the dungeon boss he no longer
   is. Recommended: keep it. **If the answer is no, the build uses** "the War Cataclysm's boss" in text until a name
   is given.

## What happens next

1. The coordinating session opens the pull request for this file and passes the owner's answers to the session that
   will fold them in. This session takes no further work.
2. One editor run, in a window the coordinating session schedules, measures each clip's striking frame and any root
   movement and looks at each clip, as `tools/measure_psyker_clips.py` did for the Psyker, and finds where the helm
   attaches. It reads and writes nothing in the project.
3. When the owner accepts the fight, it is recorded in `docs/DECISIONS.md` and the design document, and
   `docs/Proposal_War_Creatures.md` is changed as ruling 3 requires.
