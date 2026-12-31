# Proposal: the Warlord, the War Cataclysm's boss fight

**Status: a proposal for the project owner, written 2026-12-09 and rewritten the same day after the owner's answer
that boss rooms should not all be built round pillars. Nothing is built, and `docs/Cataclysm_GDD_v2.md` is not
changed by this file.** The owner's answers of 2026-12-09 are recorded below, and no question about this fight is
open: the owner accepted the arena and the name. **Every number in this file is a judgement to tune
in play, unless it says "measured" (read from the art pack) or "built" (already in the game).** The Death
Cataclysm's boss is proposed beside it in `docs/Proposal_Death_Cataclysm_Boss.md`. **Amended 2026-12-11:** the
owner's answers below are now recorded in `docs/DECISIONS.md` (2026-12-11, "War's Cataclysm boss is the Warlord ..."),
and the owner ruled that the army in the stands uses the War creature models (section "The room: the arena").

**What is not known, said first:**

- **The room generator's code has been read, and nothing was built or run.** What the arena is in the generator's
  terms is under "What the room generator needs". Not known there: what stands on the centre cell while the stairs are
  sealed. Ruled there: no stands at the arena's west end, the camera's side.
- **No clip in the pack has been seen playing, and the moment each blow lands has not been measured.** Clip lengths
  were read from the files' bytes. Every clip named beside an attack is provisional until one editor run measures it,
  as was done for the Psyker.
- **Where the helm attaches is not known.** The owner confirmed the helm. It is a separate mesh, and no body mesh
  wears it. The skeleton has a name `mask_geo`; that it is the attach point is a guess from the name.
- **Greystone's height, triangle count and bone count are not measured.**
- **The fight's length is not measured.** The arithmetic under "Why it is not a damage sponge" uses one character's
  measured damage against the Psyker, and assumes the Warlord takes the same stat row.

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
2026-12-06). **The two about room-wide attacks from the centre and about huge area attacks** were relayed by the
coordinator and were not in `docs/` when this file was written. They are recorded in `docs/DECISIONS.md` since
2026-12-11, in full and verbatim, as the owner's words of 2026-12-05 after the third Psyker fight, in the entry "War's
Cataclysm boss is the Warlord ...", as a rule for every Cataclysm boss.

- "I want it to feel like a real boss fight. Not just a damage sponge where you just go dps it down and it dies. It
  should be challenging, have phases/abilities/etc, mechanics you have to play around".
- "Don't just copy poe2 by the way. Inspiration is fine, copying is not".
- Every source of damage can be seen and avoided: "the beams from the pillars are instant, undodgeable, an have no
  projectile you can even see" was the fault found in the Psyker's first pillars.
- "utilize some arena wide attacks that emanate from the center and put more emphasis on using the pillars for
  cover", and "huge aoe attacks for bosses that show their windup either through an animation or telegraph and you
  have a second or two to get out of it" (the two relayed by the coordinator; in DECISIONS since 2026-12-11).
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

## What the owner answered on 2026-12-09

All relayed by the coordinating session on 2026-12-09. Recorded in `docs/DECISIONS.md` on 2026-12-11, in the entry
"War's Cataclysm boss is the Warlord ...", with each answer marked as quoted or as the coordinating session's record.

| # | Question | Answer |
|---|---|---|
| 1 | Which Greystone skin is the bear helm? | The owner, verbatim: "Yes, that helm". War's boss is the White Tiger body (`Skins/WhiteTiger`) with `SM_Greystone_TigerHelm` attached |
| 2 | What holds the places the Gatekeeper leaves? | Each Cataclysm's own creature at the Boss rung: the Abyssal Warden, the Lich, and for War the Champion (Kwang). The Gatekeeper stands in those places until each one is built. `docs/Proposal_Death_Cataclysm_Boss.md` has the places |
| 3 | Is Greystone the Cataclysm boss only? | Yes. A War dungeon's boss floor gets a Champion at the Boss rung |
| 4 | May War's room-wide attack come from a side of the room and not its centre? | The owner, verbatim: "It's fine, but make sure these boss fights don't all feel the same. They should be thematic" |
| 5 | May the Warlord be stopped for about 2.5 seconds when his own charge crashes, although a boss cannot be stunned at all? | The owner, verbatim: "Allow it" |
| 7 | Is the oval arena what the owner had in mind, is "the Warlord" his name, and which creature holds the boss floor of a dungeon that mixes Cataclysms? | The owner, verbatim: "The arena idea is great, I love it. The Warlord is a solid name for the boss. for 4, yes I agree. The death boss fight needs those open graves to spawn ads I think... like some hordes of undead or something out of the graves." The "4" is the fourth question put to the owner, the mixed dungeon's boss floor: the creature of the Cataclysm the dungeon belongs to |
| 6 | May a boss's attack pull the player across the floor? (asked for Death) | The owner, verbatim: "That's fine, but we really gotta stop basing all of these mechanics around pillars. Not every boss room needs pillars. For instance, I thought the war room would be like a colleseum or gladiator arena and the death room to be a graveyard or something like that" |

**What answer 6 changed.** The first version of this proposal used the Psyker's round room and its four stone
pillars: Guard was stripped by a crash into a pillar, and a pillar sheltered from the army's fire. **This version has
no pillar and no cover.** The room is an arena of its own, and every mechanic below is designed from what that arena
has: its wall, its four gates, its stands and its sand. The Psyker keeps the round pillar room.

**What answer 3 changes in `docs/Proposal_War_Creatures.md`, which this proposal does not edit (that file was amended
for it on 2026-12-11):** the roster table's
Warlord row, the paragraph "The Warlord's guard", and the Warlord rows of "Each hero's attacks, mapped to its clips".
The roster is now six heroes, and the Champion at the Boss rung leads the guard squad on a boss floor. Kwang's
`Ability_R` clip is unused there, so a Boss-rung Champion can have one attack more.

## The fight in one paragraph

The Warlord fights in an oval arena of sand with his army in the stands above its wall. He has sword and shield and
three lives. He is protected by Guard, and the one thing that strips Guard is his own shield charge crashing into one
of the arena's four iron gates, which the player arranges by standing in front of a gate and stepping aside. Each
gate holds two crashes. When he points his sword, two of the four sections of the stands fire on the quarters of
sand below them, and the player crosses into a quarter that is not fired on. When a life ends he turns to stone on
the arena's centre stone, comes back with his Guard whole, and plants Siege Standards that make the stands fire
again. In his third life every section fires at once on everything except the centre stone where he stands, and then
he strikes the centre stone.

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
how many Guard stacks and standards there are, that a crash uses up one of a gate's two, and the whole of the Volley
and of Kingsfall, for which no source was found.

## The rules this fight must keep

- **An area the player walks out of follows the walk-out rule** (built for the Psyker on 2026-12-05): radius =
  5.92 m/s x (warning - 0.3 s), so 4.7 m at a 1.1 second warning and 16.0 m at 3.0 seconds.
- **Every source of damage can be seen and avoided, and a marker covers only floor the attack can reach.**
- **Big attacks, shown before they land, with a second or two to get out** (the owner's words, relayed).
- **Never fully immune.** The owner kept the rule on 2026-12-04. Every window here is of reduced damage.
- **A boss cannot be stunned at all** (the design document, "A boss cannot be stunned at all."). The crash that
  stops the Warlord is the one exception, allowed by the owner on 2026-12-09 (answer 5). No skill of the player's
  applies it.
- **A phase adds and never takes away; the stat block does not change per phase.** A boss changing phase takes 90%
  less for the change.
- **Reductions multiply and never add**, each "less damage taken" a separate multiplier.
- **Every arena boss holds five times the health its rung gives** from tier 2, and 1.75 times with 0.053 times its damage at tier 1 (built; `docs/DECISIONS.md`, 2026-12-18), and the fight aims at about 3 minutes.
- **It takes the player as its target** below a taunt, and is immune to taunts.
- **Nothing in the fight dies in one hit.**
- **The fights must not feel the same, and must be thematic** (answer 4).
- **An innate ability must not duplicate a modifier its own Cataclysm can roll.** War's are Commander, Battle Cry,
  Armored Juggernaut, Drums of War, Shield Wall, Artillery Barrage, Battle Scarred, 1 On 1 and Phalanx
  (`game/Data/EnemyModifiers.csv`). The three nearest, and how the fight differs: Armored Juggernaut is "Gain 50%
  armor", always on, and Guard is a count the player removes. Shield Wall is "Take 75% less damage from projectiles",
  always on, and Deflect is a stance of 1.1 seconds that sends shots back. Artillery Barrage is "Call down explosive
  projectiles in random areas near the player", and the Volley covers named quarters of the sand at a time he
  announces by pointing.
- **Enemies have no positional weak points** (the owner, 2026-08-09, as `docs/Proposal_War_Creatures.md` records
  it). So his shield gives nothing by the side it faces.

## The room: the arena

**A room of its own, designed first. Every figure is a judgement.** It is an oval gladiator arena. Nothing stands on
the sand that gives cover.

| What | Size and place | Why it is there |
|---|---|---|
| The sand | An oval floor 48 m long (east to west) and 36 m wide | About the area of the Psyker's round room (1,357 square metres against 1,257). The long axis gives his charge 48 m to run; the oval makes the two pairs of gates differ |
| The wall | 4 m tall, all round the sand | It closes the room. His charge stops at it and nothing happens |
| The stands | Above the wall, in four sections, one over each quarter of the sand. His army stands in them, **drawn with the War creature models** (the owner, 2026-12-11, verbatim: "Yeah have them use the war creature models"). **None at the west end, the camera's side: the wall alone stands there, 4 m tall** (the coordinating session, ruled 2026-12-09). So the two western sections are shorter than the two eastern | The army is the source of every room-wide attack. A section that is about to fire stands up and raises its bows, which is the warning the player reads |
| The four gates | Iron portcullises in the wall. Two great gates 6 m wide, at the east and west ends; two lesser gates 4 m wide, at the north and south sides. The player enters by the west great gate | The only things that stop his charge with a crash. Each holds two crashes. They also mark where the quarters meet |
| The two paths | Paved, 2 m wide, running gate to gate and crossing at the centre | They divide the sand into four quarters that the player can see at all times. The middle of a path is the line between two quarters |
| The centre stone | A round flat stone 9.4 m across, where the paths cross. The boss starts on it | It is the 4.7 m circle of Reforged and Kingsfall, drawn on the floor for the whole fight |
| Siege Standards | On the sand, 10 m from the centre, from his second life | The player can reach and break them |

**Distances that the warnings follow from (arithmetic).**

- The deepest a player can stand inside a quarter is 14.4 m from both paths. The walk-out rule gives 16.0 m in 3.0
  seconds. **That is why the Volley's warning is 3.0 seconds.**
- The sand furthest from the centre stone is 19.3 m from its edge. The rule gives 19.5 m in 3.6 seconds. **That is
  why Kingsfall's warning is 3.6 seconds.**
- A great gate is 24 m from the centre and a lesser gate 18 m.

## What the room generator needs

**Read in the generator's code on 2026-12-09, on `origin/development` at `ebb9ed587`. Read only: nothing was built or
run, and no room has been seen.** The files read: `CataclysmFloorPlan.h`, `CataclysmFloorGenerator.h` and `.cpp`,
`CataclysmDungeonFloor.h` and `.cpp`, `CataclysmRoundMesh.h`, `CataclysmFloorBrief.h` and `.cpp`,
`CataclysmBreakablePillar.h`, `CataclysmFloorSourceCharacter.h`, and parts of `CataclysmDungeonGameMode.h` and `.cpp`,
`CataclysmPsykerCharacter.cpp`, `CataclysmPlayerCharacter.cpp` and three test files. This replaces the list this
section held before, which was written without reading the code. It says what the arena is in the generator's own
terms. How to build it is the plan of the session that builds it.

**What the code does today.**

| What | What the code does today | Where |
|---|---|---|
| A floor's shape | A grid of cells, each 4 m square, each Floor or Solid, with an entrance cell and an exit cell. It is bookkeeping and not geometry | `FCataclysmFloorPlan`; `FCataclysmFloorGenerator::CellSizeCm` |
| Which layout a floor gets | Every arena of a Cataclysm dungeon gets the one layout `CataclysmBossRoom`. The rule is given the dungeon and the floor number. **It is not given the arena's own Cataclysm** | `FCataclysmDungeonFloorRules::LayoutFor` |
| Which Cataclysm an arena belongs to | Known to the game mode: the oldest active Cataclysm's in the first arena and the newest's in the last | `ACataclysmDungeonGameMode::CataclysmTheBossBelongsTo` |
| The built room's plan | The same on every seed; nothing is drawn at random. A grid 13 cells by 13. Walkable: every cell whose centre is within 5 cells, 20 m, of the centre cell. Four pillar cells, Solid, 2 cells from the centre on the axes. The stairs and the boss on the centre cell. The player on the cell 5 cells from the centre towards minus X | `FCataclysmFloorGenerator::CataclysmBossRoomPlan` |
| The built room's floor and wall | Not a block for each cell, as every other layout is. One round floor, one round wall and four pillars, each a mesh of 128 sides made in code. The wall's inner face is 22 m from the centre: 2 m beyond the furthest cell centre. The wall is 2 m thick and 4 m tall, as every wall is. The header says the grid is for what reads it and not for the wall | `ACataclysmDungeonFloor::Build`; `RoundRoomWallRadiusCm` |
| What makes a round mesh | Circles only: a cylinder of one radius, and a ring between two radii | `CataclysmRoundMesh.h` |
| Where a cell is in the world | The middle of the grid is the floor actor's location. On a grid with odd sides the centre cell's centre is that location | `ACataclysmDungeonFloor::WorldOfCell` |
| Navigation | Made from the built geometry, inside a box sized from the grid with one cell's margin. So the grid has to cover the wall | `ACataclysmDungeonFloor::Extent`, and the game mode's code that sizes the navigation bounds |
| Which way is up the screen | The camera looks along plus X and 60 degrees down, from an arm 8 m long, and does not turn with the character. So plus X is the top of the screen, and minus X, where the player arrives, is the bottom. The generator's comments call minus X west | `ACataclysmPlayerCharacter`'s constructor |
| How a boss finds its room | The Psyker asks for a floor that is the round room and takes the constant 22 m. Nothing answers for a room of another shape | `ACataclysmPsykerCharacter::FindItsRoom` |
| A thing with health that stands still | A floor source: a creature with no brain, which never moves. A portal, a coffin, and the Psyker's Soul Anchors and Psychic Conduits are each one. The Psyker raises its own; the room does not. The game mode can make one that cannot be hurt, as it does a portal | `ACataclysmFloorSourceCharacter`; `RaiseRing` in `CataclysmPsykerCharacter.cpp` |
| A thing that counts blows and shows the count | The stone pillar: it counts the blocks that stop on it, darkens a step at each, and breaks at the third | `ACataclysmBreakablePillar::TakeABlock` |
| An arena's modifiers | None. An arena's brief is given no modifier, the dungeon's own included, and its modifier score is nought: the coordinating session's ruling of 2026-12-04 | `FCataclysmDungeonFloorRules`, in `CataclysmFloorBrief.cpp` |

**The arena as a floor plan.** Every figure follows from the arena's size above and the built room's rules.

| Field of the plan | The arena |
|---|---|
| Layout | A new layout beside `CataclysmBossRoom`. The same on every seed, as the built room is |
| Axes | The long axis is X. The west great gate, where the player arrives, is at minus X, the bottom of the screen. This proposal's east and west are the generator's own words for plus X and minus X |
| The wall's inner face | An ellipse round the floor actor's location: 24 m along X and 18 m along Y (2,400 cm and 1,800 cm). The wall is 2 m thick and 4 m tall, the constants every wall has. The floor reaches under it, as the round floor does |
| The grid | 13 cells by 11, which is 52 m by 44 m: the walkable cells and one ring of Solid cells round them, as in the built room. It covers the wall's outer face, 52 m by 40 m. The centre cell is (6, 5) |
| Walkable cells | Every cell whose centre is inside the ellipse of 22 m by 16 m, which is the wall less 2 m on each axis: the built room's rule. **67 cells**, by row 1, 7, 9, 11, 11, 11, 9, 7, 1. Computed for this proposal: the centre of every one is at least 2.0 m from the wall |
| Entrance | The centre cell less (5, 0): 20 m from the centre, 4 m inside the west great gate. The same offset as in the built room |
| Exit, and the boss | The centre cell |
| Pillar cells | None. No cell inside the wall is Solid |

**What stands in the arena, as distances from its centre in metres (X, Y).**

| Thing | Place | What it is to the game |
|---|---|---|
| The two great gates | At (-24, 0) and (+24, 0), on the wall, each 6 m wide | Not openings: nothing goes through one, and the player arrives on the entrance cell as in the built room. Each is a portcullis on the wall's inner face that counts two crashes and shows them |
| The two lesser gates | At (0, -18) and (0, +18), each 4 m wide | The same |
| The two paths | Along the X axis, 48 m, and along the Y axis, 36 m. Each 2 m wide | Marks on the floor. They change nothing in play and must be seen |
| The four quarters | The sand each side of the two axes | No object. A point's quarter is the side of each axis it is on. The Volley and the standards' salvos fall by quarter |
| The centre stone | A circle 4.7 m in radius at the centre | A mark on the floor |
| Siege Standards | 10 m from the centre | Not part of the room. The Warlord plants them, as the Psyker raises its anchors; each can be a floor source |
| The stands | Outside the wall and above it, in four sections. None on the wall west of 12 m west of the centre: from (-12, -15.6) round by the west great gate to (-12, +15.6) | Scenery beyond the wall. The built floor ends at the wall's outer face |

**What is new for this room. These are needs and not a plan.**

**Built since (2026-12-11):** the oval floor and wall, the layout chosen by the arena's own Cataclysm and the centre stone (slices W1 and W2); the gates, the paths and the room's answers (slice W3). The stands and the army are not built. `docs/DECISIONS.md` has each slice's entry.

- **An oval floor and an oval wall.** The helper that makes the round room's meshes makes circles only.
- **A layout chosen by the arena's own Cataclysm.** The rule that chooses a layout cannot see it today; the game mode
  can.
- **The room's answers to its boss:** its centre, its two half-lengths, which gate a point on the wall is on, and
  which quarter a point is in. Today only the round room answers, and only to the Psyker.
- **Gates that count crashes and show the count.** The stone pillar is the nearest thing built.
- **Marks on the floor**: the two paths and the centre stone.
- **The stands and the army in them.** Nothing in them is targeted, walks or takes damage. The army is drawn with the
  War creature models (the owner, 2026-12-11). Which creatures stand in which section, how many, and their idle
  animation are chosen when the Volley and the stands are built, within the cost of drawing them: the five Paragon
  hero meshes the Demonic creatures wear measure 52,174 to 92,562 triangles each, and War's skins are not measured
  (`game/docs/enemy-source-assets.md`).

**Tests that will notice. Read by name; none was run.**

- `Cataclysm.Dungeon.TheSweepsLeaveOutOnlyTheCataclysmBossRoom` (`CataclysmFloorGeneratorTests.cpp`) holds that the
  sweeps over every layout leave out the round room and nothing else. Three test files build such a sweep, and each
  takes in a new layout without being told. The sweeps were written for floors carved from a seed or built as a block
  for each cell, and a room that is the same on every seed is neither. So a new room either passes them or that test
  is changed on purpose to leave it out as well.
- A sweep in `CataclysmFloorBriefTests.cpp` holds that every arena of a Cataclysm dungeon has the round room's layout
  and no modifier.
- The round room's own tests (its plan, its mesh, its navigation, its pillars) name the round room and are not touched
  by a new layout. Each new room needs tests of the same kinds.

**What was not read, and what follows from it.**

- **What stands on the centre cell while the stairs are sealed.** The stairs and the boss are both on the centre cell,
  and the centre stone is drawn there. If sealed stairs are drawn for the whole fight they are drawn on the centre
  stone.
- **No stands on the camera's side (ruled by the coordinating session, 2026-12-09, to keep the camera clear).** Its
  words: no tall stands on the camera's side, the bottom of the screen and the player's entry side, only the 4 m wall;
  the army stands in the other three sections. The arithmetic behind it, from two constants read: the camera is 6.9 m
  above the player and 4 m behind, towards minus X, so when the player stands within 4 m of the west wall the camera
  is over that wall or beyond it, and stands there that rise above 6.9 m would stand round the camera.
- **How this proposal applies that ruling (accepted by the coordinating session, 2026-12-09).** The ruling
  speaks of four sections by side. This proposal's four sections are one over each quarter of the sand, and the Volley
  is read by which section stands up, so the west end is not one section: it is where the two western sections meet.
  Applied: all four sections remain, and the two western ones stop 12 m west of the centre. West of that the wall has
  no stands. Computed: the camera cannot pass the wall's outer face where the wall is less than 14.6 m west of the
  centre, so 12 m leaves a margin.
- **How much of the arena the camera shows.** The arena is 48 m along the screen's height; the built room is 44 m.

## The phases

His three lives are the fight's three phases. A life ends at a share of the one health bar; health is never refilled.

| Life | Health | What is added | The question it asks |
|---|---|---|---|
| 1 | 100% to 66% | Sword chain, Shield Charge, Guard, Deflect, the Volley | Can you turn his charge into a gate, and read which quarters the stands will fire on? |
| 2 | 66% to 33% | Siege Standards, Make Way. Guard returns whole | Break the standards or cross the paths again and again, with fewer crashes left in each gate |
| 3 | 33% to 0% | Three more standards, Kingsfall. Guard returns whole | Eight crashes cannot strip nine Guard: where do you leave one standing? |

## The attacks and mechanics

Damage is given as a share of one of his ordinary hits. Clips are provisional.

| # | Name | Lives | What it does | What the player sees | What the player must do | Clip (measured length) |
|---|---|---|---|---|---|---|
| 1 | **Sword chain** | 1, 2, 3 | His ordinary attack, every 1.5 s when the player is in reach: three cone swings in a row, 120 degrees and 3 m, the third 180 degrees; 150% each | Each swing's cone marker | Step out of each cone | Attack_A_Med 0.800, Attack_B_Med 1.333, Attack_C_Med 1.867 |
| 2 | **Shield Charge** | 1, 2, 3 | Every 8 s when the player is further than 4 m (8 m until the owner's "Charge from 4 m" of 2026-12-12). He runs a straight line at 20 m a second through where the player stands to the wall; 450% to what he meets. **If the line ends on a gate that has taken fewer than two crashes, he crashes into it**: he is stopped for about 2.5 s, loses one Guard, and the gate takes one crash. At plain wall, or at a gate that has taken two, he stops, turns in 0.8 s and loses nothing | A line marker 9.4 m wide for 1.1 s, the walk-out rule's 4.7 m each side, as the Psyker's Dive (3 m wide until 2026-12-12). Where it ends on a gate that will stop him, the gate glows. A gate shows the crashes it has taken: bent after one, hanging broken after two | Stand between him and a gate, then step off the line | TravelMode_Fwd_Start and TravelMode_Fwd (lengths not recorded here); the crash on Stun_Start 2.533; the turn on HitReact_Front 0.800 |
| 3 | **Guard** | 1, 2, 3 | Three stacks at the start of each life. One "less damage taken" multiplier of 20% for each stack: 60% with three, 40% with two, 20% with one, nothing with none. Only a crash removes a stack. All three return at each Reforged | The pack's Deflect effect held on him, and three marks over his health bar | Turn his charges into gates. Each gate holds two | The effect `P_Greystone_Deflect_Looping` |
| 4 | **Deflect** | 1, 2, 3 | Every 12 s when the player is further than 8 m. A stance of 1.1 s: he takes 90% less, and each projectile that strikes him is sent back along its own line at its own speed as a shot that can be seen, 100% each, at most five a stance | He raises the shield and it glows; each returned shot is a projectile | Hold fire, or step off your own line of fire | Deflect_InPlace 1.133 |
| 5 | **The Volley** | 1, 2, 3 | Every 20 s. He points his sword at the player. The section of the stands over the player's quarter and the section opposite it stand up. 3.0 s later both fire on the whole of their quarters, 1200%. The other two quarters are not fired on | He points for 3.0 s; two sections stand and raise bows; their two quarters of sand are marked, and the arrows are seen falling | Cross a path into a quarter that is not marked | Emote_Taunt_SwordPoint_T1 3.800, its first 3.0 s; or Cast 1.133 held |
| 6 | **Siege Standards** | 2, 3 | Three are planted at each Reforged, 10 m from the centre, one in each quarter but the player's. **Each holds 10% of his maximum health.** Each one standing adds one more salvo to every Volley, 2.0 s after the salvo before it, on the quarter the player stands in and the one opposite, marked for those 2.0 s (the pair the last salvo spared until the owner's "Salvos aim at me" of 2026-12-12). A standard left standing stays into the next life, so life 3 can have six | A banner 4 m tall. While its salvo is marked, a line is drawn from it to the two sections that will fire | Break them, or cross a path every 2.0 s | None: they rise from the sand while he is stone |
| 7 | **Make Way** | 2, 3 | Every 15 s when the player is within 8 m. He spins for 3 s and walks at the player at 4.5 m a second. What is within 4 m of him takes 60% every half second | A red ring on the sand at 4 m that follows him, drawn 0.6 s before the first tick | Stay outside the ring; he is slower than you | Ability_Q 0.933, repeated; the effects `P_Greystone_SwordSpinning_*` |
| 8 | **Reforged** | ends life 1 at 66% and life 2 at 33% | The phase change. He leaps to the centre stone and turns to stone for 4.4 s, taking 90% less. The standards rise. He breaks out: a circle 8 m in radius round the centre, 450%. His Guard is whole again | The leap; the stone; the circle marked for the last 1.7 s | Walk out of the circle. Use the 4.4 s on the standards | Ability_E 1.267 for the leap; Ability_Ultimate 4.367, of which the stone plays the first 1.3 s, holds that crouch, and plays the last second as he rises. Its middle is Greystone's leap 39 m into the sky and is never played (2026-12-30) |
| 9 | **Kingsfall** | 3, every 25 s | His finale. He goes to the centre stone and raises his sword, and all four sections stand. 3.6 s later they fire on all the sand, 1200%; the centre stone is not fired on. 2.3 s after that he strikes the whole centre stone, 450% | All the sand marked for 3.6 s, the centre stone left clear; then the centre stone marked for 2.3 s | Run to the centre stone and stand beside him; then walk off it before he strikes | Ultimate_Entry 0.967 and Ultimate_Part1 1.667, slowed or held to fill 3.6 s; Ultimate_Part2 2.267 for his blow |

**Each mechanic in more detail.**

- **Shield Charge and Guard.** The crash is the fight's main mechanic. A player who never turns him into a gate
  fights him at 60% less damage taken for the whole fight. The gates are 6 m and 4 m wide in a wall about 133 m
  round, so a crash does not happen by chance: the player stands on the line from him to a gate, waits for the
  marker, and steps aside in the 1.1 seconds. He does not avoid gates; a boss that did would leave no way to strip
  Guard.
- **Why a gate holds two crashes.** Four gates and two crashes each are eight crashes, against nine Guard in three
  lives. The count comes out one short on purpose, so the player chooses where to leave a stack standing. The lesser
  gates are narrower and nearer the centre; the great gates are wider and further.
- **The Volley.** It needs no cover: the answer is which quarter the player stands in. The sections that fire are
  always the one over the player and the one opposite, so the player always has to move, and always has a safe
  quarter on either side. Arrows fall from above, so nothing on the sand blocks them and nothing needs to.
- **The standards' salvos.** Each salvo fires on the quarter the player stands in and the one opposite, as the Volley
  does, so the player crosses a path for each. (Until the owner's "Salvos aim at me" of 2026-12-12 each fired on the
  two quarters the last one spared.) The walk-out rule gives 10.1 m in 2.0 seconds, so a player deeper than that inside a quarter cannot make
  the next crossing: with standards up, the player fights near the paths, which is near the centre and near him.
- **Siege Standards at 10% each, and why not 30%.** The first outline gave each 30%, the figure the Psyker's
  conduits hold. Three at 30% are 90% of his health at each planting, and there are two plantings: 180% more health
  on top of five times. On the one character measured against the Psyker (2,400 damage a second against about
  247,000 health, `docs/DECISIONS.md`, 2026-12-05), one standard at 30% is about 31 seconds of damage and all six
  are about 185 seconds, more than the whole fight is meant to last. At 10% one is about 10 seconds and all six about
  62. The Psyker's conduits must be broken to hurt it; a standard need not be, because the player may dodge its salvo
  instead, so it should cost less. The owner can raise it.
- **Kingsfall.** The army does not fire on its commander, so the centre stone is the one safe place, and his own
  blow then lands on it. The player has 2.3 seconds to walk the 4.7 m off it.

## What makes this fight War's

War's theme here is an army, a siege and a commander, in a gladiator arena.

| Mechanic | What it shows |
|---|---|
| The arena, its stands and its gates | A fight held in front of his army, in a place built for fights |
| Guard, and the crash that strips it | A shielded soldier whose guard is broken by turning his own charge into iron. Nothing magical protects him |
| The Volley | The army. He has no room-wide attack of his own: he points, and the stands fire |
| Siege Standards | Each banner is an order to the stands to fire again |
| Deflect | A shield used as a shield |
| Make Way | A soldier clearing ground round himself |
| Reforged | A commander who falls and stands again; the pack's own turn-to-stone ability |
| Kingsfall | The whole army firing on everything but its commander |

## The three Cataclysm bosses compared

The Psyker's column is read from `docs/Proposal_Psyker_Boss_Fight.md` on `origin/development`. Death's is from
`docs/Proposal_Death_Cataclysm_Boss.md`, which holds the same table.

| | The Psyker (Demonic) | The Warlord (War) | The Gatekeeper (Death) |
|---|---|---|---|
| The room | Round, 40 m across, four stone pillars | An oval arena of sand, 48 m by 36 m, four gates, the army in the stands. No pillar | A walled graveyard, 40 m by 30 m, 24 headstones, a mausoleum at one end, and the Death modifier Necrotic Ground always on it. No pillar |
| What protects the boss | Objects that stand in the room: three Soul Anchors, then three Psychic Conduits. The player breaks them | Guard, a count on the boss. The player strips it by turning his charge into a gate | Souls, a count on the boss. It falls when its Harvest gathers nothing, and rises when the player is hit or when the Harvest reaps four of the Risen |
| Other enemies in the room | None. Its anchors and conduits fire shots, and at the end it splits into three bodies | None. His army is in the stands and cannot be fought | The Risen: undead raised by the active headstones, up to 12 at once, through the whole fight |
| Objects the player breaks | Soul Anchors and Psychic Conduits: while they stand the boss takes less damage | Siege Standards: each one standing adds a salvo to the Volley | Headstones: each active one raises the Risen and holds a grave open. They protect nothing, and an inactive one cannot be damaged |
| Where the room-wide attacks come from | The room's middle, outward: Psychic Nova and Psychic Collapse | The stands above the wall, down onto named quarters of the sand | The bier at the yard's centre, pulling inward; the mausoleum at one end for the finale |
| How the player answers them | Stand behind a pillar | Stand in the right quarter; for the finale, stand beside the boss | Be far enough away, walking against the pull |
| What the room gives the player | Cover that breaks after three blocks | Gates to turn his charge into, two crashes each. No cover | Headstones that stop the pull and stop no attack, fewer as the player breaks them. No cover |
| What the finale asks | Kill the three bodies to weaken the Collapse, then shelter from it | Run to the boss while his army fires, then leave before he strikes | Hold the far end of the yard through one blow for each Soul it still holds |
| What the player's earlier play carries forward | Bodies killed weaken the Collapse | Standards left standing, and crashes already spent in each gate | Souls it holds, and which headstones were left active |

**Where the fights are alike, said plainly.** All three have an ordinary cone attack. The Warlord's Make Way and the
Psyker's Psychic Pressure both draw a ring that follows the boss; the Psyker's is on for the whole fight and Make
Way lasts 3 seconds while he walks at the player. The Warlord's Shield Charge and the Psyker's Dive are both a run
along a marked line to the wall; the Dive is avoided, and the Charge is aimed by the player at a gate.

**One thing the owner should know.** None of the Warlord's room-wide attacks travels outward from the room's centre.
The owner's earlier words asked for attacks "that emanate from the center". Here the centre is the safe place in his
finale. This follows from answers 4 and 6.

## How each mechanic differs from what inspired it

| Mechanic | Inspired by | What differs |
|---|---|---|
| Shield Charge into a gate | Asterius meeting walls and pillars (Hades); Valtan charging into a wall (Lost Ark) | Only a gate stops him with a crash, not the wall and not a pillar. The crash removes a stack of protection and uses up one of the gate's two, so each is a purchase |
| Guard in stacks | Valtan's armour stacks (Lost Ark) | One way to remove a stack, done by one player with the arena's gates, and the stacks return twice |
| Three lives | Olroth's second life (Path of Exile 2); Izaro's three fights (Path of Exile 1) | One health bar that is never refilled; a life ends at a threshold and adds mechanics |
| Standards that stay | Izaro's mechanics that carry over (Path of Exile 1) | They add attacks and do not protect him, and breaking them is optional |
| The Volley on quarters, Kingsfall | No source found | This proposal's own |

## Why it is not a damage sponge

- **His protection is removed by play, not by damage.** With Guard whole he takes 60% less. Stripping it needs the
  player to line him up with a gate and step aside.
- **Two attacks cannot be out-damaged**: the Volley and Kingsfall each need the player to be in a particular part of
  the arena within a few seconds.
- **The length, as arithmetic and not a measurement.** `docs/DECISIONS.md` (2026-12-05) measured one character at
  about 2,400 damage a second and sized the Psyker at about 247,000 health so that about 103 seconds of damage kills
  it. If the Warlord takes the same row: with Guard always stripped the damage takes about 103 seconds; with Guard
  always whole, about 258 seconds; with an average of one and a half stacks, about 147 seconds. Add two Reforged
  changes of 4.4 seconds, the time spent crossing paths, and any standards broken at about 10 seconds each. That
  puts a fight played as designed near 3 minutes and a fight that ignores the gates well past 4. **The 20% a stack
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
| The room | One round room with four pillars, shared by every Cataclysm arena | An oval arena with a wall, four gates, two paths and a centre stone; a room shape for each Cataclysm |
| Cone, circle and line markers on the walk-out rule | Built | Markers in the shape of a quarter of the oval, and of the whole sand less the centre stone |
| A charge along a line | The Abyssal Warden's charge; the Psyker's Dive | The crash at a gate, the gate's count, and the Guard it removes |
| A count of "less damage taken" on the boss | The Psyker's anchors give a share for each one standing | The count held on the boss itself |
| Objects the player breaks | The Psyker's anchors and conduits | Standards that add salvos and protect nothing |
| Damage to everything in a marked region after a warning | The Psyker's Nova strikes the room | No tracing is needed: the arrows fall from above |
| Sending projectiles back | Not looked for | Deflect |
| A phase change at 90% less | Built | The stone, and Guard's return |
| The helm on the body | Not looked for | Attaching a static mesh to the skeleton |
| Scenery that animates on a cue | Not looked for | A section of the stands standing up before it fires |
| Five times health, contributions, taunt immunity, targeting the player | Built for every arena boss; at tier 1, 1.75 times health and 0.053 times damage since 2026-12-18 | None |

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

## Questions answered on 2026-12-09, kept for the record

**Both were answered by the owner on 2026-12-09 (answer 7): the arena is accepted as laid out, and the name is "the
Warlord". No question about this fight is open.**

1. **Is this the arena the owner had in mind?** An oval of sand 48 m by 36 m, a wall, the army in the stands, four
   gates, two paths, a centre stone, and nothing on the sand that gives cover. Recommended: yes. **If the answer is
   no, the build uses** the layout the owner describes; the mechanics need only a wall, something in it that his
   charge crashes into, and a floor divided into parts the player can see.
2. **Is "the Warlord" his name?** `docs/Proposal_War_Creatures.md` gave that name to the dungeon boss he no longer
   is. Recommended: keep it. **If the answer is no, the build uses** "the War Cataclysm's boss" in text until a name
   is given.

**Ruled by the coordinating session on 2026-12-09, after the room generator's code was read:** the stands have no
part at the arena's west end, the camera's side; only the wall stands there, to keep the camera clear. See "What the
room generator needs" for how this proposal applies it.

## What happens next

1. The coordinating session opens the pull request for this file and brings the owner's comments back to this
   session, which revises the design when they come.
2. One editor run, in a window the coordinating session schedules, measures each clip's striking frame and any root
   movement and looks at each clip, as `tools/measure_psyker_clips.py` did for the Psyker, and finds where the helm
   attaches. It reads and writes nothing in the project.
3. When the owner accepts the fight, the answers above and the fight are recorded in `docs/DECISIONS.md` and the
   design document, and `docs/Proposal_War_Creatures.md` is changed as answer 3 requires.
