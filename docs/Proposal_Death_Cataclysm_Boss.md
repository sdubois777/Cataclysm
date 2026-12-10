# Proposal: the Gatekeeper as the Death Cataclysm's boss fight

**Status: a proposal for the project owner, written 2026-12-09. Nothing is built, and `docs/Cataclysm_GDD_v2.md` is
not changed by this file.** The owner ruled on 2026-12-09 what holds the places the Gatekeeper leaves, and that is
recorded below as ruled. Three questions are open, each with a recommendation and what the build would do if the
answer is no. **Every number in this file is a judgement to tune in play, unless it says "measured" (read from the
art pack) or "built" (already in the game).** The War Cataclysm's boss is proposed beside it in
`docs/Proposal_War_Cataclysm_Boss.md`.

**What is not known, said first:**

- **Whether the game can pull the player across the floor is not known.** Two attacks here do it. No such mechanism
  was looked for in the code. It is open question 1.
- **No clip in the pack other than the four attack clips the Gatekeeper plays today has been seen playing, and the
  moment each new clip's blow lands has not been measured.** Clip lengths were read from the files' bytes. Every clip
  named beside an attack is provisional until one editor run measures it, as was done for the Psyker.
- **The fight's length is not measured.** The arithmetic under "Why it is not a damage sponge" uses one character's
  measured damage against the Psyker.
- **This proposal was written without running the test suites**, on the coordinating session's instruction. A check
  of the two files' bytes was made (no control characters, plain ASCII).

## What the owner asked for

The project owner, 2026-12-09, verbatim:

> "Are you able to see the paragon assets we chose for the war enemies? If so, the dude with the bear mask is going
> to be the cataclysm boss I think. The current boss we use for elite dungeons and the death cataclysm should move to
> just being the death cataclysm boss. I would like for a session to start planning/designing the cataclysm boss
> fights for those two. The current death boss is sub par as a cataclysm boss."

"The current boss" is the Gatekeeper, the Paragon hero Sevarog (`ACataclysmGatekeeperCharacter`).

The owner's rules for every Cataclysm boss are quoted in `docs/Proposal_War_Cataclysm_Boss.md`, "What the owner asked
for", with where each sentence is recorded. They are not repeated here.

On 2026-12-09, asked whether War's room-wide attack may come from a side of the room, the owner said, verbatim:
"It's fine, but make sure these boss fights don't all feel the same. They should be thematic". That sentence governs
this fight too; see "What makes this fight Death's" and "The three Cataclysm bosses compared".

## The fight in one paragraph

The Gatekeeper is a reaper that holds Souls, and each Soul it holds protects it. When one of its heavy attacks hits
the player, a shard of the player's soul is knocked out and lies on the floor; unless the player takes it back in 3
seconds, it flies to the Gatekeeper and becomes a Soul. Every 22 seconds it goes to the room's middle for the
Harvest: it pulls everything it can see towards it, then strikes the inner half of the room. A stone pillar stops the
pull and the blow, and so does being far enough out. A Harvest that strikes nobody costs it a Soul. At each phase the
outer floor dies, so there is less room to be far enough out. Its finale is one Harvest blow for each Soul it still
holds.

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
- **Not ruled:** which Cataclysm's creature holds the boss floor of a dungeon that mixes Cataclysms. Open question 3.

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

The same rules as the War proposal's section of this name, which gives each one's source. In short: the walk-out
rule (4.7 m at a 1.1 second warning); a room-wide attack is escaped by cover and is traced from its source against
the room's static geometry, only walls and stone pillars give cover, and only reachable floor is marked; never fully
immune; a boss cannot be stunned at all; a phase adds and never takes away and the stat block does not change;
reductions multiply; five times the rung's health (built) and about 3 minutes; it targets the player and is immune to
taunts; every source of damage can be seen and avoided; nothing dies in one hit.

Two that bear on this fight in particular:

- **An innate ability must not duplicate a modifier its own Cataclysm can roll.** Death's are Haunting, Grave Touch,
  Undying Will, Soul Eater, Shadow Step, Spectral Shift, Lingering Decay, Final Curse, Funeral Pyre, Soul Tether and
  Mortal Reminder (`game/Data/EnemyModifiers.csv`). The nearest are Lingering Decay ("necrotic zones that reduce
  healing") and Soul Eater ("Completely ignores player energy shields"). The dead ground here deals damage and does
  nothing to healing, and Souls here are the boss's own protection and do nothing to the player's energy shield. The
  word "Soul" in both names is a clash of names only.
- **A phase adds and never takes away.** This proposal removes Call the Damned and the 6.5 m Soul Harvest ring from
  the Cataclysm boss's kit. That is a change between two designs, not something a phase takes away during a fight.

## The room

**Proposed: the built round room, unchanged.** It is the room every Cataclysm arena uses (`docs/DECISIONS.md`,
2026-12-04 and 2026-12-06). What this fight adds is that the outer floor dies in two steps.

| Part of the room | Figure | What it does in this fight |
|---|---|---|
| Floor and wall | Built: walkable to 20 m from the centre; the wall's inner face at 22 m | The live floor is 20 m in radius in phase 1 |
| Where the two start | Built: the boss at the centre, the player at the west edge | The player starts 20 m out, on live floor, outside the Harvest's reach |
| Stone pillars | Built: four, round, 2 m across, 8 m out on the two axes, their outer edges 9 m out, three blocks each | They stop the pull, the Siphon, the Grasp and the Harvest's blow. They stand inside both dead rings, so cover is never on dead ground |
| The Harvest's reach | 10 m from the centre | Half the room's radius, and 1 m past the pillars' outer edges |
| The dead rings (The Grave) | From 70% health the floor further than 16 m out is dead; from 35%, further than 12 m | The live floor is 64% of the room's area in phase 2 and 36% in phase 3 |
| Floor out of the Harvest's reach | Arithmetic: 10 m to 20 m in phase 1, 10 m to 16 m in phase 2, 10 m to 12 m in phase 3 | The band a player without a pillar must be in when the blow lands. In phase 3 it is 2 m wide |
| The wedge behind a pillar | Built, from the Psyker's Nova: 14.4 degrees wide as seen from the centre, 5.5 m across at the wall | Out of the pull along its whole length, and out of the blow |

## The phases

| Phase | Health | What is added | The question it asks |
|---|---|---|---|
| 1 | 100% to 70% | Dread Cleave, Soulfall, Grave Grasp, Souls and shards, Soul Siphon, the Harvest | Can you take back your shards, and be out of the Harvest's reach when it lands? |
| 2 | 70% to 35% | The Grave's first ring: the floor further than 16 m is dead | The same, on two thirds of the floor |
| 3 | 35% to 0% | The Grave's second ring: the floor further than 12 m is dead. The Reaping from 15% | The band out of the Harvest's reach is 2 m wide: use the pillars, and how many blocks are left? |

## The attacks and mechanics

Damage is given as a share of one of its ordinary hits. Clips are provisional. It walks at 3.0 m a second (built) and
this proposal does not change that.

| # | Name | Phase | What it does | What the player sees | What the player must do | Clip (measured length) |
|---|---|---|---|---|---|---|
| 1 | **Dread Cleave** | 1, 2, 3 | Its ordinary attack, every 2.5 s when the player is in reach: one sweep across a half circle 4.7 m out, 300%. A hit knocks out a shard | The half-circle marker, 1.1 s | Step out, behind it or beyond 4.7 m | Swing1_Slow 1.700 |
| 2 | **Soulfall** | 1, 2, 3 | Every 10 s. Three bursts in a row, each 3 m in radius, their centres 6 m apart, the middle one on the player and the row at right angles to the line from it to the player; 300% each. Each leaves dead ground for 10 s. A hit knocks out a shard | Three circles, 1.1 s | Step forward or back out of the row. The row then divides the floor for 10 s | Swing_In_Air 1.600, or Soul_Siphon 1.833 as today |
| 3 | **Grave Grasp** | 1, 2, 3 | Every 8 s when the player is further than 8 m. A ghost hand travels from it along a straight line to the wall at 15 m a second. A pillar stops it. If it reaches the player: 150%, the player is dragged to 3 m in front of the Gatekeeper, and a shard is knocked out where the player was caught | A line marker 3 m wide for 1.1 s, drawn only as far as the hand can go; then the hand itself | Step off the line, or keep a pillar between | Cast 1.300; the effect `P_GhostHand` |
| 4 | **Souls** | 1, 2, 3 | It starts with 3 and holds at most 4. One "less damage taken" multiplier of 15% for each Soul held: 45% with three, 60% with four, nothing with none | The pack's soul embers round it and its Stage pose, one step for each Soul; the count over its health bar | Take back shards; make the Harvest miss | Stage_1 to Stage_4; the effect `P_SoulStageEmbers` |
| 5 | **Soul shards** | 1, 2, 3 | When Dread Cleave, Soulfall, the Grasp or a Harvest blow hits the player, one shard leaves the player and lands 6 m away, towards the room's middle, on live floor and never inside a pillar. It lies for 3 s. Then it flies to the Gatekeeper at 10 m a second and becomes a Soul. The player takes it back by coming within 1.5 m of it, lying or flying. One shard an attack | See "How a shard is drawn" below | Go back for the shard: 6 m is about 1 second of walking | The pack's soul effects |
| 6 | **Soul Siphon** | 1, 2, 3 | Every 18 s. A channel of 4 s: a cone 20 degrees wide from it to the wall that turns after the player at 45 degrees a second, 80% each half second. A pillar stops it and takes no block. If it has held the player for 2 s in all when it ends, the Gatekeeper gains a Soul | The cone drawn on the floor for 0.4 s before it begins to hurt, and for the whole channel; a tether from the player to it while the cone is on the player | Break the line with a pillar. Within 7.5 m of it the player can circle faster than the cone turns; further out the player cannot | Soul_Siphon_Targeting 0.367, Soul_Siphon_Loop 1.533 repeated, Soul_Siphon 1.833 to end |
| 7 | **The Harvest** | 1, 2, 3, every 22 s | It hovers to the room's middle. For a wind-up of 3.1 s it pulls everything the middle can see towards it at 3.5 m a second. Then it strikes everything within 10 m of the middle that no pillar shelters, 1200%. A hit knocks out a shard. **If the blow strikes no player it loses one Soul, and it stands for 2.5 s without attacking.** A pillar takes one block from each Harvest whose pull or blow it stopped for the player | The 10 m circle marked, without the wedges behind the pillars, for the 3.1 s; streaks on the floor moving inward wherever the pull acts | Be behind a pillar, or be more than 10 m out when the blow lands | Travel_Mode_Start 1.200 to hover; Ultimate_Targeting 0.867 and Ultimate_Loop 2.233 for the wind-up; Ultimate_Swing_120fps 2.633; Swing2_Return2Idle 2.533 for the 2.5 s |
| 8 | **The Grave** | starts 2 at 70% and 3 at 35% | The two phase changes. It drives its hammer down and channels for 2.9 s, taking 90% less. The outer ring is marked for those 2.9 s and then dies for the rest of the fight. Dead ground deals 40% each second to a player standing on it and carries no on-hit effects. No shard lands on it | The ring marked for 2.9 s, then drawn as dead ground | Leave the ring. Dead ground may be crossed | Subjugation 2.867 |
| 9 | **The Reaping** | 3, at 15% health and every 20 s after | Its finale: one Harvest blow for each Soul it holds as it begins, and never fewer than one, 2.7 s apart, pulling between blows. Each blow that strikes no player costs it a Soul | As the Harvest, once for each blow; the number of blows to come is shown by its Souls | Shelter from each blow. A Reaping dodged in full leaves it with no Souls | Ultimate_Loop held; Ultimate_Swing_120fps 2.633 for each blow |

**How a shard is drawn, so that it can be seen.** A bright orb half a metre across, 1 m above the floor. Under it, a
ring 1.5 m in radius on the floor that empties over the 3 seconds it lies. From it, a thin line to the Gatekeeper,
drawn for as long as the shard exists. The orb leaves the player along an arc that takes 0.4 s to land, so the
player sees where it goes. When it flies, it follows the line at 10 m a second: across the room's 40 m that is at
most 4 seconds of flight, and from 6 m in front of a Gatekeeper in melee it is under a second. **The distances: it
lands 6 m from the player; the walk-out rule gives the player 16 m in its 3 seconds.**

**Cut or changed from the outline sent on 2026-12-09, because each repeated another fight in form:**

- **Soul Lash**, a flat bolt at 60%: the Psyker's Psychic Bolt. Cut. Grave Grasp is the ranged attack.
- **Phantom Rush**, a dash along a line that passes the pillars: the Psyker's Dive. Replaced by Grave Grasp, which
  brings the player to the Gatekeeper where the Dive brings the Psyker to the player.
- **"It takes 50% more damage for 4 seconds" after a Harvest that misses**: the Psyker's The Fall. Replaced by 2.5
  seconds in which it does not attack. The lost Soul is the lasting reward.
- **Dread Cleave as three swings in a row**: the Warlord's sword chain. It is one slow sweep.
- **Soulfall as one 4.7 m circle on the player**: the Psyker's Hurled Ruin. It is a row of three that divides the
  floor.

**Each mechanic in more detail.**

- **Souls move both ways, and only by play.** Damage does not remove a Soul. A Harvest or a Reaping blow that strikes
  no player removes one. A shard not taken back adds one, and so does a Siphon that held the player for 2 seconds.
- **The Harvest's arithmetic.** A player who walks outward at 5.92 m a second against the 3.5 m a second pull moves
  outward at 2.4 m a second: about 7.5 m in the 3.1 second wind-up. So in phase 1 a player further than about 2.5 m
  from the middle when the wind-up begins can be past 10 m when the blow lands, without a pillar. In phase 3 the band
  from 10 m to 12 m is 2 m wide, and the pull moves a player standing still out of it in 0.6 seconds, so the player
  walks outward against the pull to stay in it, or uses a pillar.
- **Why a pillar takes a block when it stops the pull, not only the blow.** A player standing in a pillar's wedge
  between 10 m and 12 m out is neither pulled nor reached. If only the blow took a block, that place would cost
  nothing. This was a fault in the outline sent on 2026-12-09 and this rule is its correction.
- **With every pillar broken the Harvest can still be avoided**, by the band beyond 10 m. Stepping onto dead ground
  for a second costs 40% of a hit, against the blow's 1200%.
- **Soul Siphon's turn rate.** A player moving at 5.92 m a second round the Gatekeeper at distance d turns about it
  at 5.92 / d radians a second. That equals the cone's 45 degrees a second at 7.5 m.
- **The Grave's warning.** The ring is marked for the 2.9 seconds of the channel. The deepest a player can stand in
  the second ring is 8 m from live floor, which the walk-out rule covers in 1.7 seconds.

## What makes this fight Death's

The owner, 2026-12-09: "make sure these boss fights don't all feel the same. They should be thematic". Death's theme
here is souls, the harvest and the grave.

| Mechanic | What it shows |
|---|---|
| Souls | What it has reaped is what protects it |
| Soul shards | Being hit costs the player part of their own soul, and they can go back for it |
| Soul Siphon | It draws the soul out of a player it can keep in sight |
| Grave Grasp | Death's hand: it does not chase the player, it brings the player to it |
| The Harvest | The reaping: everything is drawn in and cut down, and a harvest that gathers nothing weakens it |
| Soulfall and The Grave | The grave: ground where nothing lives, first in rows and then closing in from the wall |
| The Reaping | It spends every Soul it has kept |
| The pillars | Something to hold on to against the pull |

## The three Cataclysm bosses compared

The Psyker's column is read from `docs/Proposal_Psyker_Boss_Fight.md` on `origin/development`. War's is from
`docs/Proposal_War_Cataclysm_Boss.md`, which holds the same table.

| | The Psyker (Demonic) | The Warlord (War) | The Gatekeeper (Death) |
|---|---|---|---|
| What protects the boss | Objects that stand in the room: three Soul Anchors, then three Psychic Conduits. The player breaks them | Guard, a count on the boss. The player strips it by making his charge meet a pillar | Souls, a count on the boss. It falls when his Harvest strikes nobody and rises when the player is hit |
| Where the room-wide attacks come from | The room's middle, outward: Psychic Nova and Psychic Collapse | Outside the wall, inward: the Volley from one side, the standards' salvos from theirs, Kingsfall from every side | The room's middle, and it pulls inward: the Harvest reaches half the room. The wall side of the floor dies |
| What cover does | Shelters from the Nova and the Collapse. A pillar breaks after three blocks | Stops his charge and strips Guard, two crashes a pillar. Shelters from the army. No pillar breaks | Stops the pull, the Siphon and the Harvest's blow, and takes a block for each Harvest it stops. Pillars can break |
| What the finale asks | Kill the three bodies to weaken the Collapse, then shelter from it | Stand beside the boss while his army fires, then leave before he strikes | Shelter from one blow for each Soul he still holds, on the little floor that is left |
| What the player's earlier play carries forward | Bodies killed weaken the Collapse | Standards left standing, and crashes already spent in each pillar | Souls he holds, and pillars already broken |

**Where this fight is like the Psyker's, said plainly.** The Harvest's blow is cast from the room's middle and a
pillar shelters from it, as the Psyker's Nova is. It differs in three ways: it reaches 10 m and not the whole room,
so distance also answers it; it pulls the player in first; and missing costs the boss a Soul. Dead ground deals 40% a
second with no on-hit effects, the same figures as the Psyker's Psychic Pressure, which is a ring round the Psyker and
not a part of the floor. The Psyker's Psychic Echo also leaves ground that burns, along the player's path for 5
seconds.

## How each mechanic differs from what inspired it

| Mechanic | Inspired by | What differs |
|---|---|---|
| The Harvest, cast from the middle | Malthael's souls sent out from the room's middle (Diablo III) | It pulls inward and strikes the inner half of the room; pillars and distance both answer it; a miss costs the boss |
| The Grave | The outer ring destroyed (World of Warcraft, Lost Ark) | The floor stays and hurts; the player may cross it and is never dropped out of the fight |
| Souls that rise when the player is hit | An area that grows when it damages someone (World of Warcraft) | The player can undo it within 3 seconds by taking the shard back, and it falls again when the Harvest misses |
| The Reaping sized by Souls | Mechanics left alive that return later (Path of Exile 1) | One count the player moves both ways through the whole fight |
| Shards, Grave Grasp, Soul Siphon's turning cone | No source found; the Grasp and the Siphon follow the pack's own effects | This proposal's own |

## Why it is not a damage sponge

- **Its protection moves with the player's play.** With three Souls it takes 45% less; with none, nothing less.
- **The Harvest cannot be out-damaged**: every 22 seconds the player must be behind a pillar or out of its reach.
- **The room changes twice**, and in phase 3 the pillars' blocks are what the fight is counted in.
- **The length, as arithmetic and not a measurement.** `docs/DECISIONS.md` (2026-12-05) measured one character at
  about 2,400 damage a second and sized the Psyker at about 247,000 health so that about 103 seconds of damage kills
  it; the same entry says the Gatekeeper uses the same stat row. With no Souls the damage takes about 103 seconds;
  with three throughout, about 187; with four throughout, about 258; with an average of one and a half, about 133.
  Add two phase changes of 2.9 seconds and about seven Harvests in which the player is moving and not attacking. That
  puts a fight played well near 3 minutes and a fight in which the player is hit often past 4. **The 15% a Soul is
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
| The round room, its pillars and their blocks | Built for the Psyker | A pillar taking a block for a pull it stopped |
| Cone, circle and line markers on the walk-out rule | Built | A half-circle marker, if the cone marker does not reach 180 degrees |
| Ground that hurts for a time | Soulfall's burning ground (`GroundRadius`, `GroundDuration`) | Ground in a ring that stays for the rest of the fight |
| A blow from the room's middle traced against the pillars | The Psyker's Nova | A reach of 10 m; the pull |
| Moving the player | Not looked for | The Harvest's pull and the Grasp's drag (open question 1) |
| A count of "less damage taken" on the boss | The Psyker's anchors give a share for each one standing | Souls, held on the boss and moved by hits and misses |
| An object the player picks up by touching it | Not looked for | Shards, their flight and their line |
| A channelled cone that turns | Not looked for | Soul Siphon |
| A phase change at 90% less | Built, on the Soul_Siphon clip | On the Subjugation clip, with the ring |
| Summoning Imps | Built (Call the Damned) | Not used by this fight; kept by the Gatekeeper on boss floors |
| Five times health, contributions, taunt immunity, targeting the player | Built for every arena boss | None |

## What contributions raise

The framework is the Psyker's (`docs/Proposal_Cataclysm_Boss_Room.md`): each kind of ordinary dungeon defeated
raises one thing, and every five contributions give an ability level, to four.

| Level | What changes |
|---|---|
| 1 | Soul Siphon lasts 5 seconds |
| 2 | It holds at most five Souls: 75% less with five |
| 3 | The Grave's rings begin at 15 m and 11 m |
| 4 | The Harvest comes every 18 seconds |

This fight calls no creatures, so Horde dungeons give 2% health each, as the framework says for a boss that calls
nothing.

## Tests that will need the mesh

The Sevarog pack is gitignored, so these run only where the pack is and report a skipped half elsewhere, as the
Gatekeeper's and the Psyker's do: each attack plays its clip and its blow lands inside the clip; the Stage pose and
the soul embers follow the count of Souls; the hover begins and ends with the Harvest.

## Open questions for the owner

1. **May a boss's attack move the player across the floor?** The Harvest pulls at 3.5 m a second against the
   player's 5.92, and Grave Grasp drags a player it catches to the Gatekeeper. Both are drawn before they act, and a
   pillar stops both. Recommended: yes. **If the answer is no, the build uses this:** the Harvest keeps its blow and
   loses its pull; Grave Grasp deals 450% and does not drag; and the Harvest's reach is raised to 12 m, so that phase
   3 still leaves no floor out of its reach and the pillars remain the answer there.
2. **Does the Gatekeeper keep its name?** It was named as the creature that guards a floor's stairs, which it will no
   longer do. Recommended: yes, because every document and the player already use it. **If the answer is no, the
   build uses** "the Death Cataclysm's boss" in text until a name is given.
3. **Which creature holds the boss floor of a dungeon that mixes Cataclysms** (`docs/DECISIONS.md`, 2026-12-06,
   "Dungeons mix the creatures of every active Cataclysm")? Recommended: the creature of the Cataclysm the dungeon
   belongs to. That entry was not read in full for this proposal. **Until it is ruled, the build uses** the
   recommendation.

## What happens next

1. The coordinating session opens the pull request for this file and passes the owner's answers to the session that
   will fold them in. This session takes no further work.
2. One editor run, in a window the coordinating session schedules, measures the striking frame and any root movement
   of each clip the Gatekeeper does not play today and looks at each, as `tools/measure_psyker_clips.py` did for the
   Psyker. It reads and writes nothing in the project.
3. When the owner accepts the fight, it is recorded in `docs/DECISIONS.md` and the design document.
