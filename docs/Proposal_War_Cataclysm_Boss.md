# Proposal: the Warlord, the War Cataclysm's boss fight

**Status: a draft for the project owner, begun 2026-12-09. Nothing is built, and `docs/Cataclysm_GDD_v2.md` is not
changed by this file.** The sections up to "The rules this fight must keep" are written from what was read and
measured. **The fight itself is an outline: it was sent to the coordinating session on 2026-12-09 and has not been
answered, so every mechanic, name and number in "The fight, in outline" may change.** Every number is a proposal
unless it says it was measured. The Death Cataclysm's boss is proposed beside it in
`docs/Proposal_Death_Cataclysm_Boss.md`.

**What is not known, said first:**

- **Which Greystone skin the owner means by "bear helm" is not confirmed.** One candidate is strong (section "Which
  skin is the bear helm"). The owner confirms it by eye.
- **No clip in the pack has been seen playing, and the moment each blow lands has not been measured.** Clip lengths
  were read from the files' bytes. Every clip named beside an attack is provisional until one editor run measures it,
  as was done for the Psyker.
- **Greystone's height, triangle count and bone count are not measured.**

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

## What stands in War's arena today

**The Gatekeeper.** `ACataclysmDungeonGameMode::CataclysmBossClassFor` returns the Psyker for Demonic and
`ACataclysmGatekeeperCharacter` for every other Cataclysm (read on `origin/development` at `9b308a1d5`). The design
document says the same in "The arenas": until Death and War have their own, the Gatekeeper stands in for them. With
the five times health every arena boss holds, its fight was estimated at about 105 seconds, in the entry's words
"with no pillars and no phases to break it up: a damage sponge until Death and War have their own bosses"
(`docs/DECISIONS.md`, 2026-12-05, "The Psyker after the owner's play", part 1, "Every arena boss holds five times the
health its rung gives").

**Proposed: the Warlord replaces the Gatekeeper in War's arena only.** What then holds the other places the
Gatekeeper stands is a question for the owner, set out in `docs/Proposal_Death_Cataclysm_Boss.md`, "Where the
Gatekeeper stands today, and what holds those places next".

## The conflict with the War creatures proposal

`docs/Proposal_War_Creatures.md` (merged as #3194) gives Greystone a different part: the "Warlord", **a War dungeon's
floor boss, leading the last squad**. Its own text says War's Cataclysm boss was left for later: the owner chose
"Choose a creature later (Recommended)". The owner has now chosen, and chose the same hero.

| Option | What it means | For | Against |
|---|---|---|---|
| **A. Greystone is the Cataclysm boss only (recommended)** | A War dungeon's boss floor is held by a Champion (Kwang) placed at the Boss rung, leading the guard squad. The roster is six heroes | The Cataclysm's boss is met once, in its arena. No new creature is needed: the Champion already leads squads and calls orders, and Kwang's `Ability_R` clip is unused, so a Boss-rung Champion can have one attack more | The War creatures proposal loses its seventh creature, and its Warlord rows are removed |
| B. Greystone is both, in two skins | The dungeon Warlord wears one skin and the Cataclysm boss another | The War creatures proposal stays as merged | The player fights the Cataclysm boss's body and clips on every War dungeon's last floor before the arena. This is what the owner has just asked to end for the Gatekeeper |
| C. Greystone is both, in one skin | As B without the second skin | Least work | As B, and the two cannot be told apart |

**The reason given for A is this proposal's reading of the owner's sentence about the Gatekeeper, not the owner's
words.** If A is taken, `docs/Proposal_War_Creatures.md` changes in three places: the roster table's Warlord row, the
paragraph "The Warlord's guard", and the Warlord rows of "Each hero's attacks, mapped to its clips". The deflect
stance that proposal gave the dungeon Warlord moves to the Cataclysm boss, in the form set out below.

## Which skin is the bear helm

**Not confirmed. One candidate is strong.** The pack is `game/Content/ParagonGreystone/`. It is gitignored, so it
exists only in the main checkout at `C:\Projects\Cataclysm`; it was read there on 2026-12-09 and nothing in it was
changed or copied.

**How the skins were looked at.** Each skin's mesh file holds the small picture the editor draws for it. Those
pictures were read out of the files' bytes, without the editor, and looked at. They are 256 pixels square.

| Candidate | Asset evidence | What its picture shows | How sure |
|---|---|---|---|
| **`Skins/WhiteTiger`, with `Skins/WhiteTiger/Meshes/SM_Greystone_TigerHelm` attached** | The only helm mesh in the pack. It is a static mesh of its own, with its own material (`M_Greystone_Helm`) and textures (`T_GreystoneHelmMask_Mask`, `_RGB`, `_normals`). The skin also has `T_GreystoneTigerPeltFurMask` and `MIC_GreystoneFur_WhiteTiger`. The skeleton's names include `mask_geo` | The helm's picture is a silver helm in the shape of an animal's head, with round ears and a snout. At that size it can be read as a bear or as a big cat. The body's picture is gold and black armour, a curved sword and a long shield | Strong, not confirmed |
| `Skins/Dragonlord` | `MIC_Dragonlord_Fur`; no helm asset | Green armour, bare head | Weak |
| `Skins/Tough` | No helm asset, no fur or animal material | Silver and teal armour, a round shield, bare head | Weak |
| `Skins/Novaborn` | No helm asset | Dark armour, a glowing blue sword and shield edge, bare head | Weak |
| The base mesh, `Meshes/Greystone` | `MIC_GreystoneFur`; no helm asset | Bronze armour, bare head | Weak |

**All five body meshes show a bare head.** So the helm is not part of any body mesh, and it is worn only when
something attaches it. **Not known:** which bone or socket it attaches to (`mask_geo` is a guess from the name), and
whether the picture the owner remembers showed it attached. The pack's `GreystonePlayerCharacter` blueprint names no
helm asset.

## What the Greystone pack has (measured)

Read on 2026-12-09 from the `.uasset` files' bytes, without the editor: a script reads each clip's `SequenceLength`
property. **The same reading gives the Gatekeeper's recorded clip lengths exactly** (1.1333 s, 1.8333 s, 2.8667 s,
2.6333 s and 0.9667 s for `Swing1_Medium`, `Soul_Siphon`, `Subjugation`, `Ultimate_Swing_120fps` and `Death_front`,
against `game/docs/enemy-source-assets.md`).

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

Also searched for and not used: guides to Diablo III's Malthael, used in the Death proposal; and Path of Exile 2's
other pinnacle bosses, which `docs/Proposal_Psyker_Boss_Fight.md` already read.

**What the research settles:** a boss that crashes into cover and is opened by it has shipped twice (Hades, Lost
Ark); protection in stacks removed by play has shipped (Lost Ark); a fight counted in lives or thirds has shipped
twice (Path of Exile 1 and 2); and mechanics carried from one third into the next have shipped (Path of Exile 1).

**What it does not settle, and is this proposal's judgement:** every mechanic's form, every number, the thresholds,
how many Guard stacks and standards there are, that the cover is spent by the crash, and the whole of the Volley and
of Kingsfall, for which no source was found.

## The rules this fight must keep

From the design document and the rulings made on the Psyker, all kept:

- **The room is the built round room** (`docs/DECISIONS.md`, 2026-12-04, "A Cataclysm dungeon's arenas are one round
  room", and 2026-12-06, "The boss room's stone pillars are halved"): the wall's inner face 22 m from the centre, the
  walkable floor within 20 m, four round stone pillars 2 m across, 8 m out on the two axes, each breaking on its
  third block. The boss starts at the centre and the player at the west edge.
- **An area the player walks out of follows the walk-out rule**: radius = 5.92 m/s x (warning - 0.3 s), so 4.7 m at a
  1.1 second warning.
- **A room-wide attack is escaped by cover and behaves as a projectile does**: it is traced from its source against
  the room's own static geometry on the channel a projectile's flight stops on; only walls and stone pillars give
  cover; the boss's own objects never do; and only the floor it can reach is marked.
- **Never fully immune.** The owner kept the rule on 2026-12-04. Every window here is of reduced or increased damage.
- **A boss cannot be stunned at all** (the design document, "A boss cannot be stunned at all."; its table gives the
  reason as "The player holding a boss still for the whole fight"). **The Shield Charge below stops the Warlord for
  about 2.5 seconds when it meets a pillar. That is a stop his own attack causes and no skill of the player's applies
  it, but it is a boss held still, so it is put to the owner as question 4 and is not assumed to be allowed.**
- **A phase adds and never takes away; the stat block does not change per phase.** A boss changing phase takes 90%
  less for the change.
- **Reductions multiply and never add**, each "less damage taken" a separate multiplier.
- **Every arena boss holds five times the health its rung gives**, and the fight aims at about 3 minutes.
- **It takes the player as its target** below a taunt, and is immune to taunts.
- **An innate ability must not duplicate a modifier its own Cataclysm can roll.** War's are Commander, Battle Cry,
  Armored Juggernaut, Drums of War, Shield Wall, Artillery Barrage, Battle Scarred, 1 On 1 and Phalanx
  (`game/Data/EnemyModifiers.csv`). The section "The fight, in outline" says how Guard, Deflect and the Volley differ
  from Armored Juggernaut, Shield Wall and Artillery Barrage.
- **Enemies have no positional weak points** (the owner, 2026-08-09, as `docs/Proposal_War_Creatures.md` records
  it). So his shield gives nothing by the side it faces.

## The fight, in outline

**This section is the outline sent to the coordinating session on 2026-12-09. It is not answered and not final.**
Names are working names. Clips are provisional.

**In one paragraph.** The Warlord is a sword-and-shield commander with three lives. He is protected by Guard, and the
only thing that strips Guard is his own charge meeting a stone pillar, which the player arranges and which costs the
pillar one of its three blocks. His army fires over the wall from one side of the room, so shelter is the far side of
a pillar from that side, and it changes with every salvo. When a life ends he turns to stone at the room's middle and
comes back with a blast. **In the Psyker's fight cover is used up by what the Psyker throws; in this one the player
spends cover on purpose.**

| # | Name | Lives | What it does | What the player must do | Clip (provisional) |
|---|---|---|---|---|---|
| 1 | Sword chain | 1, 2, 3 | His ordinary attack: three cone swings in a row, the third wider; 150% of a hit each | Step out of each cone | Attack_A_Med, Attack_B_Med, Attack_C_Med |
| 2 | Shield Charge | 1, 2, 3 | A marked line to the wall, warned 1.1 s. If a stone pillar stands on the line, the marker ends at the pillar: he crashes into it, is stunned for about 2.5 s, loses one Guard, and the pillar takes one of its three blocks | Stand so that a pillar is between him and you | TravelMode_Fwd_Start, TravelMode_Fwd; Stun_Start, 2.533 s |
| 3 | Guard | 1, 2, 3 | Three stacks at the start of each life. One "less damage taken" multiplier of 20% for each stack, 60% with three. Only a crash removes a stack. All three return when he is reforged | Bait his charges into pillars. Each costs a block, so the player chooses how much cover to spend | The pack's Deflect effect, held on, as the sign |
| 4 | Assault the Gates | 1, 2, 3 | A leap onto where the player stands: a 4.7 m circle, warned 1.1 s, 450% of a hit | Walk out | Jump_Start, Jump_Apex, Jump_Melee; or Ability_E |
| 5 | Deflect | 1, 2, 3 | A stance of 1.1 s that can be seen: he takes 90% less, and each projectile that strikes him is sent back along its own line as a shot that can be seen, at most five a stance | Hold fire, or step off the line | Deflect_InPlace, 1.133 s |
| 6 | Volley | 1, 2, 3 | He points his sword at the player. 3.0 s later a sheet of arrows crosses the whole room the way he pointed, 1200% of a hit. It is traced as parallel lines, so each stone pillar leaves an unmarked strip 2 m wide on its far side | Get into a strip | Emote_Taunt_SwordPoint_T1, or Cast |
| 7 | Siege Standards | 2, 3 | War's things to break. Three are planted at each reforging, each holding 30% of his maximum health. Each one standing adds one more salvo to every Volley, from its own side of the room, 2.0 s after the last. A standard left standing stays into the next life | Break them, or move round the pillar between salvos | Cast, 1.133 s, to plant them |
| 8 | Make Way | 2, 3 | He spins for 3 s and walks at the player at 4.5 m a second. A ring drawn 4 m round him follows him, and what is inside takes 60% of a hit every half second | Stay outside the ring | Ability_Q, 0.933 s, repeated |
| 9 | Reforged | ends life 1 at 66% and life 2 at 33% | He leaps to the room's middle and turns to stone, taking 90% less while he is stone, then bursts: 1200% of a hit to everything no pillar shelters from the middle. This is the phase change | Get behind a pillar, as seen from the middle | Ability_Ultimate, 4.367 s |
| 10 | Kingsfall | 3, every 25 s | His finale, two blows from the room's middle. The first is traced outward from the middle, so shelter is a pillar's outer side. The second, 2.3 s later, is traced inward from the wall, so shelter is the pillar's inner side | Hide outside a pillar, then cross to its inside | Ultimate_Entry, Ultimate_Part1, Ultimate_Part2 |

**The cover, counted.** The room has 12 blocks, three on each of four pillars. Stripping every Guard in every life
costs 9. Each Reforged blast and each first blow of Kingsfall that a pillar shelters the player from takes one, as the
Psyker's Nova does. The Volley takes none. So cover runs short in the third life unless the player leaves some Guard
standing, and that choice is the player's.

**Two departures to flag.**

- The owner asked for room-wide attacks that come from the centre. The Volley, which is War's repeated room-wide
  attack, comes from a side of the room. Reforged and Kingsfall come from the centre. Question 3 below.
- The crash stops a boss for about 2.5 seconds, beside the rule that a boss cannot be stunned at all. The most it can
  happen is 12 times, once for each block the room holds, which is about 30 seconds of a fight of about 3 minutes, and
  each one costs the player a block of cover. Question 4 below.

## Questions for the owner

Each carries this proposal's recommendation. They are put to the owner by the coordinating session.

1. **Which Greystone skin is the bear helm?** Recommended: the WhiteTiger body with `SM_Greystone_TigerHelm`
   attached.
2. **Is Greystone the Cataclysm boss only, or also the War dungeons' floor boss?** Recommended: the Cataclysm boss
   only, and a Champion at the Boss rung holds the War dungeons' boss floors (option A above).
3. **May War's repeated room-wide attack come from a side of the room and not from its centre?** Recommended: yes.
   The pillars are still the answer to it, the centre attacks remain, and it keeps War from repeating the Psyker's
   Nova.
4. **May the Warlord be stopped for about 2.5 seconds when his own charge meets a stone pillar, although a boss
   cannot be stunned at all?** Recommended: yes, as a stop his own attack causes, of a fixed length that no stat of
   the player's changes, and at most 12 times a fight. If the answer is no, the crash still removes one Guard and he
   recovers in the 0.8 seconds of a hit reaction clip (`HitReact_Front`).

## What happens next

1. The coordinating session answers the outline. The sections that are still to be written follow from it: each
   mechanic in full, how the reductions combine, why it is not a damage sponge, how each mechanic differs from what
   inspired it, what the game already has and what is new, what contributions raise, and the tests that need the
   mesh.
2. The owner confirms the skin.
3. One editor run, in a window the coordinating session schedules, measures each clip's striking frame and any root
   movement and looks at each clip, as `tools/measure_psyker_clips.py` did for the Psyker. It reads and writes
   nothing in the project.
