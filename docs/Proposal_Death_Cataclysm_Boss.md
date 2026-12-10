# Proposal: the Gatekeeper as the Death Cataclysm's boss fight

**Status: a draft for the project owner, begun 2026-12-09. Nothing is built, and `docs/Cataclysm_GDD_v2.md` is not
changed by this file.** The sections up to "The rules this fight must keep" are written from what was read and
measured. **The fight itself is an outline: it was sent to the coordinating session on 2026-12-09 and has not been
answered, so every mechanic, name and number in "The fight, in outline" may change.** Every number is a proposal
unless it says it was measured. The War Cataclysm's boss is proposed beside it in
`docs/Proposal_War_Cataclysm_Boss.md`.

**What is not known, said first:**

- **What holds the places the Gatekeeper leaves is not decided.** The owner said it should be only Death's Cataclysm
  boss. It stands in more places than the owner's sentence names (section "Where the Gatekeeper stands today, and what
  holds those places next"). That is a question for the owner, with options and a recommendation, and this proposal
  does not decide it.
- **No clip in the pack other than the four the Gatekeeper plays today has been seen playing, and the moment each new
  clip's blow lands has not been measured.** Clip lengths were read from the files' bytes. Every clip named beside an
  attack is provisional until one editor run measures it, as was done for the Psyker.
- **Whether the game can pull the player across the floor is not known.** The Harvest below needs it. No such
  mechanism was looked for in the code.

## What the owner asked for

The project owner, 2026-12-09, verbatim:

> "Are you able to see the paragon assets we chose for the war enemies? If so, the dude with the bear mask is going
> to be the cataclysm boss I think. The current boss we use for elite dungeons and the death cataclysm should move to
> just being the death cataclysm boss. I would like for a session to start planning/designing the cataclysm boss
> fights for those two. The current death boss is sub par as a cataclysm boss."

"The current boss" is the Gatekeeper, the Paragon hero Sevarog (`ACataclysmGatekeeperCharacter`).

The owner's rules for every Cataclysm boss are quoted in `docs/Proposal_War_Cataclysm_Boss.md`, "What the owner asked
for", with where each sentence is recorded. They are not repeated here. The section "The rules this fight must keep"
below lists what follows from them.

## Why the Gatekeeper is "sub par" as a Cataclysm boss today

Read from the design document's section "The Gatekeeper" on `origin/development` at `9b308a1d5`:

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

## Where the Gatekeeper stands today, and what holds those places next

**The owner's sentence names two places: "elite dungeons and the death cataclysm". The code places it in five.** Read
in `game/Source/Cataclysm/Dungeon/CataclysmDungeonGameMode.cpp` on `origin/development` at `9b308a1d5`:

| # | Where | How the code says it |
|---|---|---|
| 1 | The exit of every boss floor of an ordinary dungeon: every floor of an Elite dungeon and the last floor of the others, at the Boss rung. One class serves every Cataclysm's dungeons | `ClassFor(ECataclysmDungeonCreature::Gatekeeper)` returns `ACataclysmGatekeeperCharacter`; `PopulationRungFor` places it at the Boss rung (issue #3047); in a Horde dungeon it comes in a wave and is noted as the floor's boss in `ContinueTheWaveArriving` |
| 2 | A Rift, the Quest dungeon Demonic sends. It is an Elite dungeon, so every floor has one, and the last floor's is the boss the Rift's seal waits for | `IsARift()`, `NoteTheRiftBoss` |
| 3 | A lair, the Quest dungeon Death sends. The Gatekeeper of the last floor's last wave is made the Cursed Abomination | `IsALair()`, `MakeTheCursedAbomination` |
| 4 | Death's and War's Cataclysm arenas | `CataclysmBossClassFor` returns the Psyker for Demonic and the Gatekeeper for the rest |
| 5 | The sandbox level's `SpawnGatekeepers` | `ACataclysmGameMode` |

Place 4 is what the two proposals answer: this fight for Death, the Warlord for War. Place 5 is a test level and
needs no ruling. **Places 1, 2 and 3 are the question.**

| Option | What it means | For | Against |
|---|---|---|---|
| **A. Each Cataclysm's own creature, at the Boss rung (recommended)** | The floor's boss is a creature the player already knows from that Cataclysm, larger and at the Boss rung: the Abyssal Warden for Demonic (and so for a Rift), the Lich for Death (and so the Cursed Abomination), the Champion for War once War's creatures are built | No new model, clips or kit. A dungeon's last fight belongs to its Cataclysm. The Cataclysm's boss is met once, in its arena | Three creatures gain a Boss-rung form, which is work, and each needs a look at whether its kit holds up alone at a boss's health. War's has no creature built yet |
| B. The Gatekeeper's body in another skin | The pack has three other skins (`SevarogChronos`, `SevarogBloodred`, `MaskedReaper`). The floor boss keeps today's kit in one of them | The least work | The player still fights Death's Cataclysm boss's body and clips on every boss floor, which is what the owner asked to end |
| C. A new creature made for boss floors | Another Paragon hero as "the floor boss" of all three | One creature to build | A new pack, a new kit, and it belongs to no Cataclysm |
| **D. Until A is built, the Gatekeeper stays where it is (recommended with A)** | Places 1 to 3 keep today's Gatekeeper, with today's kit, until each replacement lands | Nothing is left without a boss. The new fight is built first | For a time there are two Gatekeepers: the old kit on boss floors and the new fight in the arena. They would need to be told apart in code |

**The recommendation is A, reached through D.** It is this proposal's judgement, not the owner's words.

**Three things this proposal did not check, each of which the work would have to:**

- Whether the simulation reads the boss floor's figures by the Gatekeeper's name. If it does, option A should give
  each replacement the stat row the Gatekeeper has today, so that no simulated figure moves.
- Which Cataclysm's creature holds the boss floor of a dungeon that mixes Cataclysms (`docs/DECISIONS.md`,
  2026-12-06, "Dungeons mix the creatures of every active Cataclysm").
- Whether the Lich's kit (it raises the dead and is answered by interrupting it) makes a fight when it stands alone
  at the Boss rung.

**The name.** "Gatekeeper" was the name of a creature that guards a floor's stairs. As Death's Cataclysm boss it
guards nothing of the kind. This proposal keeps the name, a judgement: it is the name the player and every document
already use. The owner may want another.

## What the Sevarog pack has (measured)

Read on 2026-12-09 from the `.uasset` files' bytes in the main checkout (`game/Content/ParagonSevarog/`, gitignored;
nothing in it was changed or copied): a script reads each clip's `SequenceLength` property. **The reading gives the
Gatekeeper's recorded clip lengths exactly**, against `game/docs/enemy-source-assets.md`: 1.1333 s, 1.8333 s,
2.8667 s, 2.6333 s and 0.9667 s for `Swing1_Medium`, `Soul_Siphon`, `Subjugation`, `Ultimate_Swing_120fps` and
`Death_front`.

`Characters/Heroes/Sevarog/Animations` holds 127 assets. The body the Gatekeeper wears today is the base mesh,
`Sevarog`, 311.1 cm tall (`game/docs/enemy-source-assets.md`). The table leaves out locomotion, turns, hit reactions,
aim offsets and blend spaces.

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
| Diablo III: Reaper of Souls, Malthael. `gamepressure.com/diabloiiireaperofsouls/malthael/z162a8` (a 2016 guide) and a 2021 guide on `gfinityesports.com` | A reaper fought alone in a round room. From time to time he stands in the room's middle and sends souls out in every direction, and the guide names one safe place. His clouds of death fog grow in number in the third phase. Skulls circle the room's edge and are then sent to the middle | A death boss whose biggest attack comes from the middle of a round room, and whose room fills up as the fight goes on |
| World of Warcraft, the Lich King (a raid for many players, not an ARPG fight). `warcraft.wiki.gg/wiki/Lich_King_(tactics)`; the page's last edit date was not confirmed | An area he lays grows larger each time it damages someone. One attack destroys the platform's outer ring. Near the end, players who survive an attack are drawn into his sword | Ground that is lost from the outside in, and a punishment that grows when the player is hit |
| Lost Ark, Valtan, gate 2 (a raid). `maxroll.gg/lost-ark/legion-raids/valtan-phase-2`, updated 2024-08-04 | He destroys the arena's outer rings in two steps, and one attack deals high damage to everyone not behind a pillar | The same loss of the outer floor, in a room with pillars |
| Path of Exile (1), Izaro. `maxroll.gg/poe/getting-started/labyrinth-guide`, updated 2025-10-14 | A mechanic the player does not deal with in one fight returns in the later fights of the same run | What the player lets the boss keep makes the end of the fight harder |

Also read and not used for this fight: Hades' Asterius and Theseus and Path of Exile 2's Olroth, both used in the War
proposal.

**What the research settles:** a reaper's room-wide attack from the middle of a round room has shipped (Diablo III);
a room that loses its outer floor by steps has shipped twice (World of Warcraft, Lost Ark); and a boss that gains
from the player's mistakes has shipped (World of Warcraft, Path of Exile 1).

**What it does not settle, and is this proposal's judgement:** every mechanic's form and every number; that the lost
floor is ground that hurts and not a drop the player falls off; Souls as the one count that the player's play moves
in both directions; the pull; and the thresholds.

## The rules this fight must keep

The same rules as the War proposal's section of this name, which gives each one's source. In short: the built round
room (wall at 22 m, floor to 20 m, four stone pillars 2 m across at 8 m out, three blocks each); the walk-out rule
(4.7 m at a 1.1 second warning); a room-wide attack is escaped by cover and is traced from its source against the
room's static geometry, only walls and stone pillars give cover, and only reachable floor is marked; never fully
immune; a boss cannot be stunned at all; a phase adds and never takes away and the stat block does not change;
reductions multiply; five times the rung's health and about 3 minutes; it targets the player and is immune to taunts;
nothing that dies in one hit.

Two that bear on this fight in particular:

- **An innate ability must not duplicate a modifier its own Cataclysm can roll.** Death's are Haunting, Grave Touch,
  Undying Will, Soul Eater, Shadow Step, Spectral Shift, Lingering Decay, Final Curse, Funeral Pyre, Soul Tether and
  Mortal Reminder (`game/Data/EnemyModifiers.csv`). The nearest are Lingering Decay ("necrotic zones that reduce
  healing") and Soul Eater ("Completely ignores player energy shields"). The dead ground below deals damage and does
  nothing to healing, and Souls below are the boss's own protection and do nothing to the player's energy shield. The
  word "Soul" in both names is a clash of names only; another name can be chosen.
- **A phase adds and never takes away.** This proposal removes Call the Damned and the 6.5 m Soul Harvest ring from
  the Cataclysm boss's kit. That is a change to the kit between two designs, not something a phase takes away during
  a fight.

## The fight, in outline

**This section is the outline sent to the coordinating session on 2026-12-09. It is not answered and not final.**
Names are working names. Clips are provisional.

**In one paragraph.** The Gatekeeper is a reaper that holds Souls, and each Soul it holds protects it. It gains a Soul
when the player is caught by its heavy attacks and loses one when its Harvest strikes nobody. The Harvest comes from
the room's middle: it pulls everything it can see towards it and then strikes, and a stone pillar shelters from both
the pull and the blow. At each phase the room's outer floor dies, so the ground left to stand on gets smaller. Its
last attack is one Harvest blow for each Soul it still holds, so the player's play through the whole fight decides
how long the ending is. **In the Psyker's fight cover is used up by what the Psyker throws; in War's the player
spends cover on purpose; in this one the floor runs out.**

| # | Name | Phase | What it does | What the player must do | Clip (provisional) |
|---|---|---|---|---|---|
| 1 | Dread Cleave | 1, 2, 3 | Its ordinary attack, now three cone swings in a row, 150% of a hit each | Step out of each cone | Swing1_Medium, Swing2_Medium, Swing3_Medium, 1.133 s each |
| 2 | Soulfall | 1, 2, 3 | Kept, on the walk-out rule: a lobbed shot bursting 4.7 m in radius, warned 1.1 s, 450% of a hit, leaving dead ground there for 10 s | Walk out, and do not walk back in | Soul_Siphon, as today, or Cast |
| 3 | Soul Lash | 1, 2, 3 | A quick flat bolt, 60% of a hit, not marked: it is read from the cast and stopped by a pillar | Sidestep, or keep a pillar between | Cast, 1.300 s, or Swing_In_Air |
| 4 | Phantom Rush | 1, 2, 3 | Its answer to a faster player: a dash along a marked line through where the player stands, warned 1.1 s, 450% of a hit. It passes through pillars | Step off the line | Speedburst, 1.267 s |
| 5 | Souls | 1, 2, 3 | It starts with 3 and holds at most 4. One "less damage taken" multiplier of 15% for each Soul held: 45% with three, 60% with four, nothing with none | Dodge its heavy attacks, and make its Harvest miss | The four Stage poses and the pack's soul embers, as the count the player reads |
| 6 | Soul Siphon | 1, 2, 3 | A channel of 4 s: a narrow cone from it to the wall that turns after the player at 45 degrees a second, 80% of a hit each half second. A pillar stops it. If it holds the player for 2 s in all, it gains a Soul | Break the line with a pillar, or run round it faster than it turns | Soul_Siphon_Targeting, Soul_Siphon_Loop, Soul_Siphon |
| 7 | Soul shards | 1, 2, 3 | When Soulfall, Phantom Rush or a Harvest blow hits the player, a shard drops where the player stood. After 3 s it flies to the Gatekeeper and becomes a Soul, unless the player walks over it first | Go back for the shard | The pack's ghost-hand effect |
| 8 | The Harvest | 1, 2, 3, every 22 s | It hovers to the room's middle. For a 3 s wind-up it pulls everything that the middle can see towards it at 3.5 m a second. Then it strikes everything within 10 m of the middle that no pillar shelters, 1200% of a hit. If the blow hits no player it loses one Soul, and it takes 50% more damage for 4 s | Be behind a pillar, which stops the pull and the blow, or be more than 10 m out when it lands | Travel_Mode_Start, Ultimate_Targeting, Ultimate_Loop, Ultimate_Swing_120fps |
| 9 | The Grave | 2, then 3 | At 70% health the floor further than 16 m from the middle becomes dead ground for the rest of the fight; at 35%, the floor further than 12 m. Dead ground deals 40% of a hit each second to a player standing on it and carries no modifier's on-hit effects. These are the two phase changes | Fight on the floor that is left. Dead ground may be crossed | Subjugation, 2.867 s, as the channel |
| 10 | The Reaping | at 15% health, then every 20 s | Its finale: one Harvest blow for each Soul it holds, and never fewer than one, 2.0 s apart, each with the pull | Shelter from each blow. Fewer Souls is a shorter Reaping | Ultimate_Loop held, Ultimate_Swing_120fps for each blow |

**The floor, counted.** The floor is 20 m in radius. A Harvest blow reaches 10 m, and the pillars' outer edges are 9 m
out.

- In phase 1 the floor from 10 m to 20 m is out of the blow's reach. A player who walks outward at 5.92 m a second
  against a 3.5 m a second pull moves outward at 2.4 m a second, about 7.3 m in the 3 second wind-up. So a player
  further than about 3 m from the middle when the wind-up begins can reach 10 m without a pillar.
- In phase 2 the floor out of the blow's reach is the band from 10 m to 16 m.
- In phase 3 it is the band from 10 m to 12 m, 2 m wide, and the pull drags a player standing still out of it in
  under a second. So in phase 3 the pillars are the dependable answer, and each Harvest blow a pillar shelters the
  player from takes one of its three blocks, as the Psyker's Nova does.
- The room has 12 blocks. A Reaping at four Souls can take four of them.

**What is left open inside the outline:** whether the Siphon's cone takes a block from a pillar that stops it (drafted
as no); whether a broken pillar's place is dead ground; and what a player with no Movement skill does in phase 3.

## Questions for the owner

Each carries this proposal's recommendation. They are put to the owner by the coordinating session.

1. **What holds the boss floors of ordinary dungeons, the Rift's floors and the lair's Cursed Abomination once the
   Gatekeeper is only Death's Cataclysm boss?** Recommended: each Cataclysm's own creature at the Boss rung, and the
   Gatekeeper stays in those places until each is built (options A and D above).
2. **Does the Gatekeeper keep its name?** Recommended: yes.
3. **May a boss's attack pull the player across the floor?** The Harvest does, at 3.5 m a second against the player's
   5.92, where the player can see the wind-up and a pillar stops it. Recommended: yes. If the answer is no, the
   Harvest keeps its blow and loses its pull, and the phase 3 band is then safe to stand in.

## What happens next

1. The coordinating session answers the outline. The sections that are still to be written follow from it: each
   mechanic in full, how the reductions combine, why it is not a damage sponge, how each mechanic differs from what
   inspired it, what the game already has and what is new, what contributions raise, and the tests that need the
   mesh.
2. One editor run, in a window the coordinating session schedules, measures the striking frame and any root movement
   of each clip the Gatekeeper does not play today and looks at each, as `tools/measure_psyker_clips.py` did for the
   Psyker. It reads and writes nothing in the project.
