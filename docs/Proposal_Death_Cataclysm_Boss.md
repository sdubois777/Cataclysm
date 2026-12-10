# Proposal: the Gatekeeper as the Death Cataclysm's boss fight

**Status: a proposal for the project owner, written 2026-12-09, rewritten the same day after the owner's answer
that boss rooms should not all be built round pillars, and revised again that day after the owner asked for hordes
of undead out of the open graves. Nothing is built, and `docs/Cataclysm_GDD_v2.md` is not
changed by this file.** The owner's answers of 2026-12-09 are recorded below. One question is open, with a
recommendation and what the build would do if the answer is no. **Every number in this file is a judgement to tune
in play, unless it says "measured" (read from the art pack) or "built" (already in the game).** The War Cataclysm's
boss is proposed beside it in `docs/Proposal_War_Cataclysm_Boss.md`.

**What is not known, said first:**

- **How the room generator makes the round room was not read in code for this proposal**, so what it takes to make
  a graveyard is described as a need, not as a plan. See "What the room generator needs".
- **The Risen have no body of their own.** No undead foot soldier is in the game. This proposal uses the Lich's
  body for them, and none of the Lich's clips has been seen playing. It is the open question.
- **No source was read for the Risen.** The project's rule is to read how shipped games do a mechanic before
  proposing it. The owner asked for hordes from the graves, and this session was told to do no side research, so
  that reading has not been done and the Risen's numbers rest on judgement alone.
- **How far the game's pull goes is not known.** The game has one: the Wraith's Soul Grab is `ForcedMovement=Pull`
  in the design document, and that name is in `CataclysmSkillShape.cpp`. Whether it can pull for 3 seconds without
  stopping, and pull many creatures at once, was not read.
- **No clip in the pack other than the four attack clips the Gatekeeper plays today has been seen playing, and the
  moment each new clip's blow lands has not been measured.** Clip lengths were read from the files' bytes. Every clip
  named beside an attack is provisional until one editor run measures it, as was done for the Psyker.
- **The fight's length is not measured.** The arithmetic under "Why it is not a damage sponge" uses one character's
  measured damage against the Psyker.

## What the owner asked for

The project owner, 2026-12-09, verbatim:

> "Are you able to see the paragon assets we chose for the war enemies? If so, the dude with the bear mask is going
> to be the cataclysm boss I think. The current boss we use for elite dungeons and the death cataclysm should move to
> just being the death cataclysm boss. I would like for a session to start planning/designing the cataclysm boss
> fights for those two. The current death boss is sub par as a cataclysm boss."

"The current boss" is the Gatekeeper, the Paragon hero Sevarog (`ACataclysmGatekeeperCharacter`).

The owner's rules for every Cataclysm boss are quoted in `docs/Proposal_War_Cataclysm_Boss.md`, "What the owner asked
for", with where each sentence is recorded. Two of them are **relayed by the coordinator; not yet in DECISIONS**:
"utilize some arena wide attacks that emanate from the center and put more emphasis on using the pillars for cover",
and "huge aoe attacks for bosses that show their windup either through an animation or telegraph and you have a
second or two to get out of it".

## What the owner answered on 2026-12-09

All relayed by the coordinating session on 2026-12-09. None is in `docs/DECISIONS.md` yet.

| Question | Answer |
|---|---|
| What holds the places the Gatekeeper leaves? | Each Cataclysm's own creature at the Boss rung: the Abyssal Warden, the Lich, and for War the Champion (Kwang). The Gatekeeper stands in those places until each one is built |
| May a room-wide attack come from somewhere other than the room's centre? (asked for War) | The owner, verbatim: "It's fine, but make sure these boss fights don't all feel the same. They should be thematic" |
| May a boss's attack pull the player across the floor? | The owner, verbatim: "That's fine, but we really gotta stop basing all of these mechanics around pillars. Not every boss room needs pillars. For instance, I thought the war room would be like a colleseum or gladiator arena and the death room to be a graveyard or something like that" |
| Does the Gatekeeper keep its name? | Yes. This one is the coordinating session's ruling, not the owner's |
| Is the graveyard what the owner had in mind? (asked with three other questions) | The owner, verbatim: "The arena idea is great, I love it. The Warlord is a solid name for the boss. for 4, yes I agree. The death boss fight needs those open graves to spawn ads I think... like some hordes of undead or something out of the graves." |
| Which creature holds the boss floor of a dungeon that mixes Cataclysms? (the "4" of that answer) | The creature of the Cataclysm the dungeon belongs to |

**What the third answer changed.** The first version of this proposal used the Psyker's round room: a pillar stopped
the Harvest's pull and its blow, the Siphon and the Grasp, and the outer floor died in rings. **This version has no
pillar and no cover.** The room is a graveyard, and every mechanic below is designed from what a graveyard has:
headstones, graves that open, a bier and a mausoleum. The Psyker keeps the round pillar room.

**What the last answer changed.** The graveyard stands. **The open graves now raise undead, called the Risen here,
through the whole fight, and they are a core mechanic:** the Harvest reaps them as well as the player, and every
four it reaps give the Gatekeeper a Soul. See row 10 of the attacks and "The Risen in more detail".

## The fight in one paragraph

The Gatekeeper is a reaper fought in a walled graveyard. It holds Souls, and each Soul it holds protects it. When one
of its heavy attacks hits the player, a shard of the player's soul is knocked out and lies on the ground; unless the
player takes it back in 3 seconds, it flies to the Gatekeeper and becomes a Soul. Every 22 seconds it goes to the
bier at the yard's centre for the Harvest: it pulls the player towards it, then strikes everything within 10 m.
Nothing shelters from that blow; the answer is to be far enough away, walking against the pull or braced behind a
headstone. **Undead, the Risen, climb out of every open grave and come for the player. When the Harvest begins they
are drawn to the bier with everything else, and for every four of them the blow kills, the Gatekeeper gains a Soul.**
So before each Harvest the player thins the horde. A Harvest that strikes no player and reaps fewer than four costs
it a Soul. At each phase the graves nearest the walls open: that ground is lost, and more Risen rise from it. Its
finale is cast from the mausoleum: one blow for each Soul it still holds.

## Why the Gatekeeper is "sub par" as a Cataclysm boss today

Read from the design document's section "The Gatekeeper" on `origin/development` at `9b308a1d5` (built):

| Ability | From | What it is | Warning |
|---|---|---|---|
| Dread Cleave | phase 1 | A 120 degree cone, 2 m out, on its 3.0 s attack interval | 0.97 s |
| Soulfall | phase 1 | A lobbed shot, 14 m range, bursting 3 m in radius and leaving burning ground 3 m in radius for 10 s; a 10 s cooldown | 1.26 s |
| Call the Damned | phase 2, at 60% health | 3 Imps within 4 m, at most 6 alive; a 10 s cooldown | none |
| Soul Harvest | phase 3, at 30% health | A ring 6.5 m in radius at its feet, 400% of a hit; a 20 s cooldown | 2.0 s |

It moves at 3.0 m a second and attacks every 3.0 seconds.

What this proposal finds wrong with it as a Cataclysm boss, each point against a rule the owner gave for the Psyker:

- **It uses nothing of the room.** No attack of its is escaped by cover, so the four stone pillars do nothing in its
  fight. The entry that gave every arena boss five times its health says so: about 105 seconds "with no pillars and
  no phases to break it up: a damage sponge until Death and War have their own bosses" (`docs/DECISIONS.md`,
  2026-12-05, "The Psyker after the owner's play", part 1).
- **Its largest attack reaches 6.5 m in a room 20 m in radius.** A player at 592 cm a second leaves a 6.5 m ring in
  1.1 seconds of a 2.0 second warning.
- **It walks at 3.0 m a second against a player at 5.92.** Its one answer at range is Soulfall, every 10 seconds.
- **Its phase 2 addition is three Imps.** The owner: "Things that die in 1 hit are basically irrelevant, especially
  in a boss fight."
- **Its areas do not follow the walk-out rule** the Psyker's were moved to on 2026-12-05 (radius = 5.92 m/s x
  (warning - 0.3 s)).

## Where the Gatekeeper stands today, and what holds those places next (ruled 2026-12-09)

**The owner's sentence names two places: "elite dungeons and the death cataclysm". The code places it in five.** Read
in `game/Source/Cataclysm/Dungeon/CataclysmDungeonGameMode.cpp` on `origin/development` at `9b308a1d5`:

| # | Where | How the code says it |
|---|---|---|
| 1 | The exit of every boss floor of an ordinary dungeon: every floor of an Elite dungeon and the last floor of the others, at the Boss rung. One class serves every Cataclysm's dungeons | `ClassFor(ECataclysmDungeonCreature::Gatekeeper)` returns `ACataclysmGatekeeperCharacter`; `PopulationRungFor` places it at the Boss rung (issue #3047); in a Horde dungeon it comes in a wave and is noted as the floor's boss in `ContinueTheWaveArriving` |
| 2 | A Rift, the Quest dungeon Demonic sends. It is an Elite dungeon, so every floor has one, and the last floor's is the boss the Rift's seal waits for | `IsARift()`, `NoteTheRiftBoss` |
| 3 | A lair, the Quest dungeon Death sends. The Gatekeeper of the last floor's last wave is made the Cursed Abomination | `IsALair()`, `MakeTheCursedAbomination` |
| 4 | Death's and War's Cataclysm arenas | `CataclysmBossClassFor` returns the Psyker for Demonic and the Gatekeeper for the rest |
| 5 | The sandbox level's `SpawnGatekeepers` | `ACataclysmGameMode` |

**The ruling, relayed by the coordinating session on 2026-12-09:** places 1, 2 and 3 go to each Cataclysm's own
creature at the Boss rung: the Abyssal Warden for Demonic, the Lich for Death, the Champion (Kwang) for War. **The
Gatekeeper stands in those places until each one is built.** Place 4 is this fight for Death and the Warlord for War.
Place 5 is a test level.

**What follows from the ruling, for the session that builds it:**

- **For a time there are two Gatekeepers**: today's kit on boss floors, and this fight in Death's arena. The code
  must tell them apart. `ACataclysmPsykerCharacter` is a class of its own; the same could be done here.
- **Not checked for this proposal:** whether the simulation reads the boss floor's figures by the Gatekeeper's name.
  If it does, each replacement should take the stat row the Gatekeeper has today, so that no simulated figure moves.
- **Not checked:** whether the Lich's kit makes a fight when it stands alone at the Boss rung. It raises the dead and
  is answered by interrupting it.
- **Ruled 2026-12-09:** the boss floor of a dungeon that mixes Cataclysms is held by the creature of the Cataclysm
  the dungeon belongs to.

## What the Sevarog pack has (measured)

Read on 2026-12-09 from the `.uasset` files' bytes in the main checkout (`game/Content/ParagonSevarog/`, gitignored;
nothing in it was changed or copied): a script reads each clip's `SequenceLength` property. **The reading gives the
Gatekeeper's recorded clip lengths exactly**, against `game/docs/enemy-source-assets.md`: 1.1333 s, 1.8333 s,
2.8667 s, 2.6333 s and 0.9667 s for `Swing1_Medium`, `Soul_Siphon`, `Subjugation`, `Ultimate_Swing_120fps` and
`Death_front`.

`Characters/Heroes/Sevarog/Animations` holds 127 assets. The body the Gatekeeper wears today is the base mesh,
`Sevarog`, 311.1 cm tall (`game/docs/enemy-source-assets.md`). **This proposal keeps that body.** The table leaves
out locomotion, turns, hit reactions, aim offsets and blend spaces.

| Clip | Seconds | Clip | Seconds |
|---|---|---|---|
| Swing1_Medium, Swing2, Swing3 | 1.133 each | Soul_Siphon | 1.833 |
| Swing1_Slow, Swing2, Swing3 | 1.700 each | Soul_Siphon_Targeting / Soul_Siphon_Loop | 0.367 / 1.533 |
| Swing1_FAST_v2, Swing2, Swing3 | 0.533 each | Subjugation | 2.867 |
| Swing1_120fps, Swing2, Swing3 | 1.000 each | Ultimate_Targeting / Ultimate_Loop | 0.867 / 2.233 |
| Swing1_Return2Idle / Swing2 / Swing3 | 2.000 / 2.533 / 1.233 | Ultimate_Swing_120fps | 2.633 |
| Swing_In_Air | 1.600 | Speedburst | 1.267 |
| Cast | 1.300 | Travel_Mode_Start / Travel_Mode_Start_InPlace / Travel_Mode_Idle | 1.200 / 1.500 / 8.900 |
| Stun_Start / Stun_Loop / Stun_End | 1.700 / 2.033 / 0.733 | Knock_back | 2.667 |
| Jump_Start / Jump_Apex / Jump_Fall_Loop / Jump_Recovery | 0.233 / 0.300 / 1.000 / 0.767 | Stage_1, 2, 3, 4 | 0.033 each, single poses |
| LevelStart | 5.000 | Death_front | 0.967 |

- **Used today** (`game/docs/enemy-source-assets.md`, "What the creature actually plays"): `Swing1_Medium`,
  `Soul_Siphon`, `Subjugation`, `Ultimate_Swing_120fps`, `Death_front`, `Idle`, `Jog_Fwd` and the four hit reactions.
  **Everything else in the table is unused.**
- **What the unused clips are, read from the pack's effect folders** (`FX/Particles/Abilities`) and the clips' names,
  not from watching: `Relentless` holds `P_SevarogTrailsDash`, a dash, and `Speedburst` is the likely clip;
  `SoulSiphon` holds `P_GhostHand` and `P_SiphonTargeting`; `SoulStackPassive` holds `P_SoulStageEmbers`, and the four
  `Stage` poses are likely the hero growing as it gathers souls; `Primary` holds `P_SevarogComet`; `Travel_Mode` is a
  hover. **Each of these is inferred** and is settled by the editor run.
- **No sequence clip carries an animation notify.**

## What the research settles, and what it does not

**Read for principles, not for parts** (the owner's "Inspiration is fine, copying is not"). Every page below was
fetched on 2026-12-09. **The sources are paraphrased here, not quoted**; the page and its date are given so each can
be read again. None of them gives a warning time in seconds, so every warning time in this proposal comes from this
game's own rules.

| Source, and how it was read | What the page says, paraphrased | Principle taken |
|---|---|---|
| Diablo III: Reaper of Souls, Malthael. `gamepressure.com/diabloiiireaperofsouls/malthael/z162a8` (a 2016 guide) and a 2021 guide on `gfinityesports.com` | A reaper fought alone in a round room. From time to time he stands in the room's middle and sends souls out in every direction, and the guide names one safe place. His clouds of death fog grow in number in the third phase. Skulls circle the room's edge and are then sent to the middle | A death boss whose biggest attack is cast from the middle of a round room, and whose room fills up as the fight goes on |
| World of Warcraft, the Lich King (a raid for many players, not an ARPG fight). `warcraft.wiki.gg/wiki/Lich_King_(tactics)`; the page's last edit date was not confirmed | An area he lays grows larger each time it damages someone. One attack destroys the platform's outer ring. Near the end, players who survive an attack are drawn into his sword | Ground that is lost from the outside in, and a punishment that grows when the player is hit |
| Lost Ark, Valtan, gate 2 (a raid). `maxroll.gg/lost-ark/legion-raids/valtan-phase-2`, updated 2024-08-04 | He destroys the arena's outer rings in two steps, and one attack deals high damage to everyone not behind a pillar | The same loss of the outer floor, in a room with pillars |
| Path of Exile (1), Izaro. `maxroll.gg/poe/getting-started/labyrinth-guide`, updated 2025-10-14 | A mechanic the player does not deal with in one fight returns in the later fights of the same run | What the player lets the boss keep makes the end of the fight harder |

**What the research settles:** a reaper's largest attack cast from the middle of a round room has shipped (Diablo
III); a room that loses its outer floor by steps has shipped twice (World of Warcraft, Lost Ark); and a boss that
gains from the player's mistakes has shipped (World of Warcraft, Path of Exile 1).

**What it does not settle, and is this proposal's judgement:** every mechanic's form and every number; that the lost
floor is ground that hurts and not a drop the player falls off; Souls as the one count that the player's play moves
in both directions; the shards; the pull; and the thresholds.

## The rules this fight must keep

- **An area the player walks out of follows the walk-out rule** (built for the Psyker on 2026-12-05): radius =
  5.92 m/s x (warning - 0.3 s), so 4.7 m at a 1.1 second warning.
- **Every source of damage can be seen and avoided, and a marker covers only floor the attack can reach.**
- **Big attacks, shown before they land, with a second or two to get out** (the owner's words, relayed).
- **Never fully immune; a boss cannot be stunned at all; a phase adds and never takes away and the stat block does
  not change; reductions multiply; five times the rung's health (built) and about 3 minutes; it targets the player
  and is immune to taunts; nothing dies in one hit.** The War proposal's section of this name gives each one's
  source.
- **The fights must not feel the same, and must be thematic** (the owner, 2026-12-09).
- **"Things that die in 1 hit are basically irrelevant, especially in a boss fight" (the owner, on the Psyker), and
  "hordes of undead" (the owner, 2026-12-09). The two pull against each other, and the design resolves it in two
  ways.** First, a Risen does not die in one hit: its health is set by the rule that the reference character's
  ordinary skill needs at least three hits to kill one, and 0.5% of the Gatekeeper's health is a first figure for
  that rule. Second, a Risen matters whether or not it ever reaches the player, because each one left standing is a
  quarter of a Soul at the next Harvest. A horde the player can ignore would break the owner's first sentence; this
  one cannot be ignored without the boss gaining protection.
- **An innate ability must not duplicate a modifier its own Cataclysm can roll.** Death's are Haunting, Grave Touch,
  Undying Will, Soul Eater, Shadow Step, Spectral Shift, Lingering Decay, Final Curse, Funeral Pyre, Soul Tether and
  Mortal Reminder (`game/Data/EnemyModifiers.csv`). The nearest are Lingering Decay ("necrotic zones that reduce
  healing") and Soul Eater ("Completely ignores player energy shields"). An open grave here deals damage and does
  nothing to healing, and Souls here are the boss's own protection and do nothing to the player's energy shield. The
  word "Soul" in both names is a clash of names only. Haunting ("A spectral copy of this enemy is created on death")
  and Undying Will ("Enemies resurrect after death") bring back creatures that died; the Risen are new creatures
  from the graves, come back as nothing, and carry no modifiers.
- **This proposal removes the 6.5 m Soul Harvest ring from the Cataclysm boss's kit, and replaces Call the Damned's
  three Imps with the Risen.** That is a
  change between two designs, not something a phase takes away during a fight. The Gatekeeper on boss floors keeps
  them until it is replaced there.

## The room: the graveyard

**A room of its own, designed first. Every figure is a judgement.** It is a walled graveyard. Nothing in it gives
cover from an attack.

| What | Size and place | Why it is there |
|---|---|---|
| The yard | A rectangle 40 m long (north to south) and 30 m wide, inside a stone wall | About the area of the Psyker's round room (1,200 square metres against 1,257). Its length gives the finale a far end to run to |
| The gate | In the south wall. The player enters by it | 20 m from the centre, as in the built room |
| The bier | A flat round stone 4 m across at the yard's centre. The Gatekeeper starts on it | The place the Harvest is cast from, drawn on the ground for the whole fight |
| The mausoleum | Against the north wall, 8 m wide, standing 4 m into the yard, with steps in front of it | The place the Reaping is cast from. Its lit doorway is the warning that the Reaping is coming |
| The headstones | 1 m tall and 1 m wide, in rows 4 m apart running east to west, seven to a row and 4 m apart, none within 3 m of the bier | **A headstone stops walking and stops no attack.** A player on the far side of one from whatever is pulling them is not moved. They also turn the yard into lanes |
| The graves | One in front of each headstone, closed at the start | Ground that can be lost, and where the Risen come from. A grave that opens is an **open grave**: it deals 40% of a hit each second to a player standing in it, with no on-hit effects, and may be crossed. **Every open grave can raise a Risen** |

**Distances that the fight follows from (arithmetic).**

- The Harvest reaches 10 m from the bier. The yard's corners are 25 m from it.
- From 70% health the ground within 4 m of every wall is open graves: the ground left is 32 m by 22 m, 59% of the
  yard. From 35%, within 8 m: the ground left is 24 m by 14 m, 28% of the yard.
- Ground left that is out of the Harvest's reach: in phase 1, everything further than 10 m from the bier. In phase 2,
  the two ends (6 m deep on the centre line) and a strip along each side, 1 m wide at its narrowest. In phase 3, two pieces only, one
  north and one south of the bier: each 14 m wide, 2 m deep on the centre line and 4.9 m deep at its ends.
- The Reaping reaches 23 m from the mausoleum's steps. In phase 3 the ground left that is further than that is the
  south end: 4 m deep on the centre line and 5.1 m deep at the sides.

## What the room generator needs

**Not read in code for this proposal.** `docs/DECISIONS.md` (2026-12-04, "A Cataclysm dungeon's arenas are one round
room", and 2026-12-06, "The boss room's stone pillars are halved") names `CataclysmDungeonFloor.h`,
`CataclysmFloorPlan.h` and `CataclysmBreakablePillar.cpp` as where the round room and its pillars are made.

- **A room shape for each Cataclysm, in place of the one shared round room.** Demonic keeps the round room with four
  pillars. Death needs a rectangular walled yard with no pillars.
- **Headstones**: objects that block walking and are not struck or stopped by attacks. A headstone falls when the
  grave in front of it opens.
- **Ground that changes during the fight**: the bands within 4 m and within 8 m of the walls become open graves at
  the two phase changes and stay so.
- **Places a creature can rise from**: every open grave, those Soulfall opens for 10 seconds and those in the bands
  along the walls, with the game able to pick the ones nearest the player.
- **Two fixed places**: the bier at the centre and the mausoleum's steps at the north end. The boss and the stairs
  stay at the centre and the player's entry stays 20 m from it, as built.
- The mausoleum, the wall and the gate are scenery that blocks walking.

## The phases

| Phase | Health | What is added | The question it asks |
|---|---|---|---|
| 1 | 100% to 70% | Dread Cleave, Soulfall, Grave Grasp, Souls and shards, Soul Siphon, the Harvest. The Risen, three at a time from Soulfall's graves | Can you take back your shards, kill the Risen before the Harvest, and be out of its reach when it lands? |
| 2 | 70% to 35% | The Grave: the ground within 4 m of the walls opens, and two Risen rise from it every 6 s | The same, on six tenths of the yard, with a horde that no longer waits for Soulfall |
| 3 | 35% to 0% | The Grave again: the ground within 8 m of the walls opens, and three Risen rise every 6 s. The Reaping from 15% | Two small pieces of ground are out of the Harvest's reach, the horde is at its cap, and every Soul it gains is one more blow of the Reaping |

## The attacks and mechanics

Damage is given as a share of one of its ordinary hits. Clips are provisional. It walks at 3.0 m a second (built) and
this proposal does not change that.

| # | Name | Phase | What it does | What the player sees | What the player must do | Clip (measured length) |
|---|---|---|---|---|---|---|
| 1 | **Dread Cleave** | 1, 2, 3 | Its ordinary attack, every 2.5 s when the player is in reach: one sweep across a half circle 4.7 m out, 300%. A hit knocks out a shard | The half-circle marker, 1.1 s | Step out, behind it or beyond 4.7 m | Swing1_Slow 1.700 |
| 2 | **Soulfall** | 1, 2, 3 | Every 10 s. Three graves burst open in a row, each 3 m in radius, their centres 6 m apart, the middle one under the player and the row at right angles to the line from it to the player; 300% each. Each stays an open grave for 10 s, and one Risen climbs out of each. A hit knocks out a shard | Three circles, 1.1 s | Step forward or back out of the row. The row then divides the ground for 10 s | Swing_In_Air 1.600, or Soul_Siphon 1.833 as today |
| 3 | **Grave Grasp** | 1, 2, 3 | Every 8 s when the player is further than 8 m. A ghost hand travels from it along a straight line to the wall at 15 m a second, over the headstones. If it reaches the player: 150%, the player is dragged to 3 m in front of the Gatekeeper, and a shard is knocked out where the player was caught | A line marker 3 m wide for 1.1 s; then the hand itself | Step off the line | Cast 1.300; the effect `P_GhostHand` |
| 4 | **Souls** | 1, 2, 3 | It starts with 3 and holds at most 4. One "less damage taken" multiplier of 15% for each Soul held: 45% with three, 60% with four, nothing with none | The pack's soul embers round it and its Stage pose, one step for each Soul; the count over its health bar | Take back shards; make the Harvest miss | Stage_1 to Stage_4; the effect `P_SoulStageEmbers` |
| 5 | **Soul shards** | 1, 2, 3 | When Dread Cleave, Soulfall, the Grasp, a Harvest blow or a Reaping blow hits the player, one shard leaves the player and lands 6 m away, towards the bier, on ground that is not an open grave and not on a headstone. It lies for 3 s. Then it flies to the Gatekeeper at 10 m a second and becomes a Soul. The player takes it back by coming within 1.5 m of it, lying or flying. One shard an attack | See "How a shard is drawn" below | Go back for the shard: 6 m is about 1 second of walking | The pack's soul effects |
| 6 | **Soul Siphon** | 1, 2, 3 | Every 18 s. A channel of 4 s: a cone 20 degrees wide and 14 m long that turns after the player at 45 degrees a second, 80% each half second. If it has held the player for 2 s in all when it ends, the Gatekeeper gains a Soul | The cone drawn on the ground for 0.4 s before it begins to hurt, and for the whole channel; a tether from the player to it while the cone is on the player | Come within 7.5 m and circle it, which is faster than the cone turns; or get further than 14 m away | Soul_Siphon_Targeting 0.367, Soul_Siphon_Loop 1.533 repeated, Soul_Siphon 1.833 to end |
| 7 | **The Harvest** | 1, 2, 3, every 22 s | It hovers to the bier. For a wind-up of 3.1 s it pulls the player towards the bier at 3.5 m a second, and draws every Risen in the yard to the bier at 8 m a second. Then it strikes everything within 10 m of the bier, 1200%, the Risen included. Nothing shelters from the blow. A hit on the player knocks out a shard. **For every four Risen the blow kills, it gains a Soul. If the blow strikes no player and kills fewer than four Risen, it loses one Soul, and it stands for 2.5 s without attacking** | The 10 m circle marked for the 3.1 s; streaks on the ground moving towards the bier; the Risen sliding to the bier; the count of Risen beside its Souls | Kill the Risen down to three or fewer before the blow, and be more than 10 m from the bier when it lands: walk outward against the pull, or stand on the far side of a headstone | Travel_Mode_Start 1.200 to hover; Ultimate_Targeting 0.867 and Ultimate_Loop 2.233 for the wind-up; Ultimate_Swing_120fps 2.633; Swing2_Return2Idle 2.533 for the 2.5 s |
| 8 | **The Grave** | starts 2 at 70% and 3 at 35% | The two phase changes. It drives its hammer down and channels for 2.9 s, taking 90% less. The band of ground nearest the walls is marked for those 2.9 s; then every grave in it opens, its headstones fall, and it stays open graves for the rest of the fight. From then on the Risen rise from it | The band marked for 2.9 s, the headstones in it shaking; then drawn as open graves | Leave the band: it is 4 m deep. Open graves may be crossed | Subjugation 2.867 |
| 9 | **The Reaping** | 3, at 15% health and every 20 s after | Its finale. It hovers to the mausoleum's steps and the doorway lights. One blow for each Soul it holds as it begins, and never fewer than one, 2.7 s apart, each striking everything within 23 m of the steps, 1200%. It pulls the player towards the mausoleum from the moment the doorway lights. Each blow that strikes no player costs it a Soul. A blow kills the Risen it reaches and gains no Soul from them; the Risen are not drawn anywhere during the Reaping and keep coming for the player. Then it hovers back to the bier and stands for 2.5 s | The doorway lit for 3.1 s before the first blow; the 23 m reach marked before each blow; the blows to come shown by its Souls | Hold the south end of the yard through every blow, walking against the pull or braced behind a headstone. A Reaping dodged in full leaves it with no Souls | Travel_Mode_Start 1.200; Ultimate_Loop held; Ultimate_Swing_120fps 2.633 for each blow |

| 10 | **The Risen** | 1, 2, 3 | Undead that climb out of open graves and walk at the player at 4.0 m a second. Each hits for 40% every 1.5 s and holds 0.5% of the Gatekeeper's maximum health. **One rises from each grave Soulfall opens. From phase 2, two more rise every 6 s from the open graves along the walls nearest the player; from phase 3, three.** At most 12 stand at once. They carry no modifiers and drop nothing. **When a Harvest begins, every Risen is drawn to the bier, and the blow kills those within its reach: for every four it kills, the Gatekeeper gains a Soul** | A grave glows for 1.0 s before a Risen climbs out, which takes 1.5 s; it can be struck while it climbs and does not attack. A count of the Risen standing is shown beside its Souls, in fours | Kill them before each Harvest, so that fewer than four are left for it | The Lich's body: Anim_WalkingF_Lich 1.100 or Anim_Run_Lich 3.333 to walk, one of its attack clips to strike (which one is a swing is not known), Anim_Dead1_Lich 4.967 |

**How a shard is drawn, so that it can be seen.** A bright orb half a metre across, 1 m above the ground. Under it,
a ring 1.5 m in radius that empties over the 3 seconds it lies. From it, a thin line to the Gatekeeper, drawn for as
long as the shard exists. The orb leaves the player along an arc that takes 0.4 s to land, so the player sees where
it goes. When it flies, it follows the line at 10 m a second: the yard's longest line is 50 m, so that is at most 5
seconds of flight, and from 6 m in front of a Gatekeeper in melee it is under a second. **The distances: it lands
6 m from the player; the walk-out rule gives the player 16 m in its 3 seconds.**

**Each mechanic in more detail.**

- **Souls move both ways, and only by play.** Damage does not remove a Soul. A Harvest that strikes no player and
  reaps fewer than four Risen removes one, and so does a Reaping blow that strikes no player. A shard not taken back
  adds one, so does a Siphon that held the player for 2 seconds, and so does every four Risen a Harvest reaps.
- **The Harvest's arithmetic.** A player who walks outward at 5.92 m a second against the 3.5 m a second pull moves
  outward at 2.4 m a second: about 7.5 m in the 3.1 second wind-up. So a player further than about 2.5 m from the
  bier when the wind-up begins can be past 10 m when the blow lands. In phase 3 the ground past 10 m is two small
  pieces, and the pull moves a player standing still 2 m in 0.6 seconds, so the player keeps walking, or braces.
- **Headstones are not cover.** A headstone stops the pull because it stops walking: the player is held against it.
  It stops no blow, no cone and no hand, and it does not break when used. The headstones fall with the ground: phase
  2 leaves those further than 4 m from the walls and phase 3 those further than 8 m, about sixteen.
- **Grave Grasp is its answer to a faster player.** It walks at 3.0 m a second against the player's 5.92. It does
  not chase; it brings the player to it.
- **Soul Siphon's turn rate.** A player moving at 5.92 m a second round the Gatekeeper at distance d turns about it
  at 5.92 / d radians a second. That equals the cone's 45 degrees a second at 7.5 m. So the Siphon asks a player who
  fights at range to come close.
- **The Reaping uses the yard's length.** The Harvest is answered by being anywhere far from the centre; the Reaping
  is answered only at the south end, and for up to four blows. Stepping aside into an open grave for a second costs
  40% of a hit against a blow's 1200%.
- **The Risen in more detail. Which shape was chosen, and it is a judgement:** the Harvest reaps the Risen. The
  other shape considered was that a Risen walking to the bier feeds it a Soul; it was not chosen, because the Risen
  would then walk away from the player, and a horde should come at the player.
  - **What they are.** Death's roster has two creatures of its own, the Lich and the Wraith, and neither is a foot
    soldier. The Risen use the Lich's skeleton body with none of the Lich's three abilities: they walk and strike.
    The Wraith is not used, because it hunts in threes with a dash and a pull of its own.
  - **How many.** Three with each Soulfall, every 10 seconds, in every phase. From phase 2, two more every 6
    seconds from the open graves along the walls; from phase 3, three. Between two Harvests that is about 6 in phase
    1, about 13 in phase 2 and about 17 in phase 3, held to 12 standing at once. When 12 stand, no grave raises one.
  - **Where.** Only from open graves, and from the ones nearest the player, so that they arrive. The ground the
    fight takes away is the ground they come from: the more of the yard has fallen in, the more of them there are.
  - **Killing them or ignoring them.** Killing them takes time off the Gatekeeper: 12 of them hold 6% of its
    health, about 6 seconds of the one measured character's damage on single targets, less with area damage.
    Ignoring them gives it up to three Souls at each Harvest, and each Soul is 15% less damage taken and one more
    blow of the Reaping. A player who kills all but three loses nothing; that is the line the count shown in fours
    lets the player read.
  - **The Harvest clears the yard.** Every Risen standing is drawn to the bier and killed by the blow, so the horde
    builds for about 19 seconds, gathers for 3, and is gone. The player's last chance to thin it is while it
    gathers at the bier, which is where the player must not be when the blow lands.
- **Nothing here is escaped by standing behind something.** Every large attack is answered by where the player is
  and by moving.

**Changed from the first outline of 2026-12-09, because each repeated another fight in form:** a flat bolt at 60%
(the Psyker's Psychic Bolt) is cut; a dash along a line (the Psyker's Dive) became Grave Grasp; "takes 50% more
damage" after a missed Harvest (the Psyker's The Fall) became 2.5 seconds without attacking; Dread Cleave is one
sweep and not the Warlord's three swings; Soulfall is a row of three and not the one circle of the Psyker's Hurled
Ruin.

## What makes this fight Death's

Death's theme here is souls, the harvest and the grave, in a graveyard.

| Mechanic | What it shows |
|---|---|
| The graveyard, its headstones and its mausoleum | The place the dead are kept, with the Gatekeeper as its keeper |
| Souls | What it has reaped is what protects it |
| Soul shards | Being hit costs the player part of their own soul, and they can go back for it |
| Soul Siphon | It draws the soul out of a player it can keep in its sight |
| Grave Grasp | Death's hand: it does not chase the player, it brings the player to it |
| The Harvest | The reaping: the living are drawn in and cut down, and a harvest that gathers nothing weakens it |
| Soulfall and The Grave | Graves opening, first three at a time and then all along the walls |
| The Reaping | It calls every Soul it has kept, from the door of the tomb |
| The Risen | The dead of the yard, raised by its keeper, and reaped by it again when it harvests |
| A headstone | Something to hold on to |

## The three Cataclysm bosses compared

The Psyker's column is read from `docs/Proposal_Psyker_Boss_Fight.md` on `origin/development`. War's is from
`docs/Proposal_War_Cataclysm_Boss.md`, which holds the same table.

| | The Psyker (Demonic) | The Warlord (War) | The Gatekeeper (Death) |
|---|---|---|---|
| The room | Round, 40 m across, four stone pillars | An oval arena of sand, 48 m by 36 m, four gates, the army in the stands. No pillar | A walled graveyard, 40 m by 30 m, rows of headstones, a mausoleum at one end. No pillar |
| What protects the boss | Objects that stand in the room: three Soul Anchors, then three Psychic Conduits. The player breaks them | Guard, a count on the boss. The player strips it by turning his charge into a gate | Souls, a count on the boss. It falls when its Harvest gathers nothing, and rises when the player is hit or when the Harvest reaps four of the Risen |
| Other enemies in the room | None. Its anchors and conduits fire shots, and at the end it splits into three bodies | None. His army is in the stands and cannot be fought | The Risen: undead that climb out of the open graves, up to 12 at once, through the whole fight |
| Where the room-wide attacks come from | The room's middle, outward: Psychic Nova and Psychic Collapse | The stands above the wall, down onto named quarters of the sand | The bier at the yard's centre, pulling inward; the mausoleum at one end for the finale; the ground falling in from the walls |
| How the player answers them | Stand behind a pillar | Stand in the right quarter; for the finale, stand beside the boss | Be far enough away, walking against the pull |
| What the room gives the player | Cover that breaks after three blocks | Gates to turn his charge into, two crashes each. No cover | Headstones that stop the pull and stop no attack. No cover |
| What the finale asks | Kill the three bodies to weaken the Collapse, then shelter from it | Run to the boss while his army fires, then leave before he strikes | Hold the far end of the yard through one blow for each Soul it still holds |
| What the player's earlier play carries forward | Bodies killed weaken the Collapse | Standards left standing, and crashes already spent in each gate | Souls it holds, which depend on how many Risen the player left for each Harvest |

**Where this fight is like the Psyker's, said plainly.** The Harvest is cast from the room's centre, as the Psyker's
Nova is. It differs in that it reaches 10 m and not the whole room, nothing shelters from it, it pulls the player in
first, and missing costs the boss a Soul. An open grave deals 40% a second with no on-hit effects, the same figures
as the Psyker's Psychic Pressure, which is a ring round the Psyker and not a part of the ground. The Psyker's Psychic
Echo also leaves ground that burns, along the player's path for 5 seconds.

## How each mechanic differs from what inspired it

| Mechanic | Inspired by | What differs |
|---|---|---|
| The Harvest, cast from the centre | Malthael's souls sent out from the room's middle (Diablo III) | It pulls inward and strikes within 10 m; distance answers it; a miss costs the boss |
| The Grave | The outer ring destroyed (World of Warcraft, Lost Ark) | The ground stays and hurts; the player may cross it and is never dropped out of the fight |
| Souls that rise when the player is hit | An area that grows when it damages someone (World of Warcraft) | The player can undo it within 3 seconds by taking the shard back, and it falls again when the Harvest misses |
| The Reaping sized by Souls | Mechanics left alive that return later (Path of Exile 1) | One count the player moves both ways through the whole fight |
| Shards, Grave Grasp, Soul Siphon's turning cone, headstones that stop a pull | No source found; the Grasp and the Siphon follow the pack's own effects | This proposal's own |
| The Risen | The owner's request of 2026-12-09. **No source was read for it** | Not known, because nothing was read. The shape, that the boss's Harvest reaps its own undead for Souls, is this proposal's judgement |

## Why it is not a damage sponge

- **Its protection moves with the player's play.** With three Souls it takes 45% less; with none, nothing less.
- **The Harvest cannot be out-damaged**: every 22 seconds the player must be out of its reach.
- **The Risen cannot be left alone**: every four left for a Harvest are a Soul.
- **The room changes twice**, and each change takes away ground the player was using to answer the Harvest.
- **The length, as arithmetic and not a measurement.** `docs/DECISIONS.md` (2026-12-05) measured one character at
  about 2,400 damage a second and sized the Psyker at about 247,000 health so that about 103 seconds of damage kills
  it; the same entry says the Gatekeeper uses the same stat row. With no Souls the damage takes about 103 seconds;
  with three throughout, about 187; with four throughout, about 258; with an average of one and a half, about 133.
  Add two phase changes of 2.9 seconds, about seven Harvests in which the player is moving and not attacking, and the
  time spent killing the Risen, up to about 6 seconds before each Harvest. That puts a fight played well a little
  over 3 minutes, which is one reason the 15% and the Risen's health are first figures. A fight in which the player is hit often, or the Risen are ignored, runs past 4. **The 15% a Soul is
  the number that decides this, and it is to be tuned in play.**

## How the reductions combine

Each is a separate "less damage taken" multiplier, and they multiply.

| Source | Multiplier on damage taken |
|---|---|
| Souls | 1 - 0.15 x Souls: 0.55 with three, 0.4 with four |
| The Grave, for each 2.9 s channel | 0.1 |
| Armour | As for any creature |

Four Souls during a phase change is 0.4 x 0.1 = 0.04 of the damage: 96% less, and never all of it.

## What the game already has, and what is new

**The "has" column was not re-read in code for this proposal**, except the Gatekeeper's kit, which was read in the
design document. The session that builds this fight checks each.

| The fight needs | The game has | New |
|---|---|---|
| The room | One round room with four pillars, shared by every Cataclysm arena | A rectangular yard with a wall, headstones, a bier and a mausoleum; a room shape for each Cataclysm |
| Cone, circle and line markers on the walk-out rule | Built | A half-circle marker, if the cone marker does not reach 180 degrees; a marker for a band along the walls |
| Ground that hurts for a time | Soulfall's burning ground (`GroundRadius`, `GroundDuration`) | Ground in bands that stays for the rest of the fight |
| A blow that strikes everything within a distance of a point | The Psyker's Nova, with tracing against pillars | No tracing is needed: nothing shelters from it |
| Moving the player | The Wraith's Soul Grab (`ForcedMovement=Pull` in the design document; the name is in `CataclysmSkillShape.cpp`) | A pull that lasts 3.1 s and acts on the player and on every Risen; the Grasp's drag |
| An object that blocks walking and no attack | Not looked for | Headstones |
| A count of "less damage taken" on the boss | The Psyker's anchors give a share for each one standing | Souls, held on the boss and moved by hits and misses |
| An object the player picks up by touching it | Not looked for | Shards, their flight and their line |
| A channelled cone that turns | Not looked for | Soul Siphon |
| A phase change at 90% less | Built, on the Soul_Siphon clip | On the Subjugation clip, with the band of graves |
| Creatures called during the fight | The Summon shape: Call the Damned calls Imps, and the Lich's Raise the Fallen raises the dead | The Risen: the Lich's body with only a walk and a strike; raising them from open graves on a timer, nearest the player, to a cap; drawing them to the bier; counting those the Harvest kills |
| Five times health, contributions, taunt immunity, targeting the player | Built for every arena boss | None |

## What contributions raise

The framework is the Psyker's (`docs/Proposal_Cataclysm_Boss_Room.md`): each kind of ordinary dungeon defeated
raises one thing, and every five contributions give an ability level, to four.

| Level | What changes |
|---|---|
| 1 | Soul Siphon lasts 5 seconds |
| 2 | It holds at most five Souls: 75% less with five |
| 3 | The Grave opens the ground within 5 m and within 9 m of the walls |
| 4 | The Harvest comes every 18 seconds |

Horde dungeons give "one more of what it calls" for every four: here, one more Risen in each wave from the walls and
one more in the cap.

## Tests that will need the mesh

The Sevarog pack is gitignored, so these run only where the pack is and report a skipped half elsewhere, as the
Gatekeeper's and the Psyker's do: each attack plays its clip and its blow lands inside the clip; the Stage pose and
the soul embers follow the count of Souls; the hover begins and ends with the Harvest and the Reaping. The Risen
need the Lich pack, which is also gitignored: a Risen walks, strikes and dies on the Lich's clips.

## Open questions for the owner

1. **What body do the Risen wear?** No undead foot soldier is in the game. Recommended: the Lich's skeleton body
   (the `Lich/` pack the project already has), so that the fight can be built and played now, and a new undead
   model later if the owner wants the Risen to look unlike the Lich. No new model is named here because none was
   looked for. **If the answer is no, the build uses** the Lich's body until the owner names another.

**Answered on 2026-12-09 and kept for the record:** the graveyard stands as laid out, with the Risen added (the
owner); the boss floor of a dungeon that mixes Cataclysms is held by the creature of the Cataclysm the dungeon
belongs to (the owner, "for 4, yes I agree"); the Gatekeeper keeps its name (the coordinating session).

## What happens next

1. The coordinating session opens the pull request for this file and brings the owner's comments back to this
   session, which revises the design when they come.
2. One editor run, in a window the coordinating session schedules, measures the striking frame and any root movement
   of each clip the Gatekeeper does not play today and looks at each, as `tools/measure_psyker_clips.py` did for the
   Psyker. It reads and writes nothing in the project.
3. When the owner accepts the fight, the answers above and the fight are recorded in `docs/DECISIONS.md` and the
   design document.
