# Proposal: the Gatekeeper as the Death Cataclysm's boss fight

**SINCE 2027-01-01 THE CURSED ABOMINATION FIGHTS THIS FIGHT**, in its full form, a quarter larger than in its lairs (the owner,
2026-12-24: "the abomination should replace the gatekeeper in that fight. You can change the fight itself to make more sense if
needed"). Rows 1, 2, 3, 6, 7, 8 and 9 of the attack table, its phases, its steps and the figures under "Why it is not a damage
sponge" say what is built now; where the rest of this page says "the Gatekeeper" of this fight, read the Abomination. What it does
now that the Gatekeeper did not:

- It creeps on all its arms until 70% of its health, then rises and stays on its feet. **It throws only on its feet**, so the
  three circles come from 70% on.
- **It runs to the bier and to the steps** at 9 m a second, never in less than 1.2 s, and half a second more to go down from its
  feet. The marks on the ground stand from its first step.
- **After a Fall it lies, and that is the player's time**: 2.5 s after a Harvest that missed, 0.6 s after one that did not, and then
  1.0 s to get up, 0.8 s more once it stands upright.
- After a Grasp its arm stays in the ground until it has pulled it out, 1.1 s creeping and 1.3 s upright.
- A rise or a roar that falls due during an attack comes right after it, and its 90% less and its headstones with it.
- **One bell hangs on it for each fallen city**, ten at most, and one face at its front is lit for each Soul it holds.
- Before the player acts it is a still heap of corpses on the bier, and gets up out of it in 2 s.

**Status: a proposal for the project owner, written 2026-12-09, rewritten the same day after the owner's answer that
boss rooms should not all be built round pillars, and revised several more times that day as the owner ruled on the
undead, the headstones, the random order they become active in, and the fog. Nothing is built, and
`docs/Cataclysm_GDD_v2.md` is not changed by this file.** The owner's answers of 2026-12-09 are recorded below. No
question is open. **Every number in this file is a judgement to tune in play, unless it says "measured" (read from the
art pack) or "built" (already in the game).** The War Cataclysm's boss is proposed beside it in
`docs/Proposal_War_Cataclysm_Boss.md`.

**What is not known, said first:**

- **The room generator's code has been read, and nothing was built or run.** What the yard is in the generator's terms
  is under "What the room generator needs". Read there: an arena carries no dungeon modifier today, so Necrotic Ground
  in this arena is an exception to a ruling of 2026-12-04. Not known there: what stands on the bier while the stairs
  are sealed.
- **The Risen wear the Lich's body for now, and none of the Lich's clips has been seen playing.** The owner ruled the
  Lich's body on 2026-12-09 and is looking for skeleton or zombie packs. A new model replaces the Lich's body when one
  is chosen, and the Risen's clips are chosen again then.
- **The three sources read for the headstones give no time in seconds.** None says how often a spawner makes a
  creature or how long one takes to break. One gives a ratio of health. So a headstone's health, its timer and the
  schedule are judgements. See "What the research settles, and what it does not".
- **A red warning is drawn over Necrotic Ground's fog**, since 2026-12-30. Ground that hurts lies under the fog, which thins
  out over it. Until then the fog hid up to 70% of what lay under it. The rule that every attack can be seen comes first.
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
for", with where each sentence is recorded. Two of them were relayed by the coordinator and are recorded in
`docs/DECISIONS.md` since 2026-12-11, in full and verbatim, in the entry "War's Cataclysm boss is the Warlord ...":
"utilize some arena wide attacks that emanate from the center and put more emphasis on using the pillars for cover",
and "huge aoe attacks for bosses that show their windup either through an animation or telegraph and you have a
second or two to get out of it".

## What the owner answered on 2026-12-09

All relayed by the coordinating session on 2026-12-09. **Where each is recorded in `docs/DECISIONS.md`, searched on
2026-12-11:** the answers shared with War (the places the Gatekeeper leaves, the room-wide attack, the pillars, the
graveyard question's answer and the mixed dungeon's boss floor) are in the 2026-12-11 entry "War's Cataclysm boss is
the Warlord ...". The fog answer that stands and "All but boss regen" are in the 2026-12-10 entry "The Death
Cataclysm's arena is a walled graveyard ...". The undead, the headstones, the Risen's body, the first two fog answers
and the burn are quoted in full in the 2026-12-11 entry "The Death Cataclysm boss: the owner's answers of 2026-12-09
...", each pointing to the entry that built it, and the two replaced fog answers marked as replaced. The Gatekeeper's
name is a ruling, not a quote, and was not searched for.

| Question | Answer |
|---|---|
| What holds the places the Gatekeeper leaves? | Each Cataclysm's own creature at the Boss rung: the Abyssal Warden, the Lich, and for War the Champion (Kwang). The Gatekeeper stands in those places until each one is built |
| May a room-wide attack come from somewhere other than the room's centre? (asked for War) | The owner, verbatim: "It's fine, but make sure these boss fights don't all feel the same. They should be thematic" |
| May a boss's attack pull the player across the floor? | The owner, verbatim: "That's fine, but we really gotta stop basing all of these mechanics around pillars. Not every boss room needs pillars. For instance, I thought the war room would be like a colleseum or gladiator arena and the death room to be a graveyard or something like that" |
| Does the Gatekeeper keep its name? | Yes. This one is the coordinating session's ruling, not the owner's |
| Is the graveyard what the owner had in mind? (asked with three other questions) | The owner, verbatim: "The arena idea is great, I love it. The Warlord is a solid name for the boss. for 4, yes I agree. The death boss fight needs those open graves to spawn ads I think... like some hordes of undead or something out of the graves." |
| Which creature holds the boss floor of a dungeon that mixes Cataclysms? (the "4" of that answer) | The creature of the Cataclysm the dungeon belongs to |
| How do the undead rise? | The owner, verbatim: "Maybe the gravestones spawn undead regularly until you destroy them? Something along those lines might be interesting." |
| How many headstones, and when are they active? | The owner, verbatim, **ruled**: "Make it so only one or two headstones are active at the start, and more and more become active the lower the bosses health gets? Maybe something like 20-30 headstones with a decent amount of health. Can't be destroyed until they activate." |
| What body do the Risen wear? | The owner, verbatim, **ruled**: "lich body for now, I still need to find some skeleton/zombie packs" |
| Do 16 of the 24 headstones become active, or every one? | The owner, verbatim, **ruled**: "16 is great actually, but make which ones become active and in what order random so players can't memorize the order" |
| How does the yard look? | The owner, verbatim, **ruled**: "I want the death arena to have a creepy rolling fog. Doesn't have to be implemented now, i'm not sure we've done anything like that yet." |
| What does the fog do? | The owner, verbatim: "actually, make that rolling fog in the death boss arena do something interesting. Like cut all of the players' healing in half." **Replaced by the next answer** |
| What does the fog do? (the answer that stands) | The owner, verbatim, **ruled**: "just make it so it always has necrotic ground then. And we'll fix the fog for that modifier. It should cut all healing in half, including potions" |
| Which of Necrotic Ground's parts apply in the arena? | The owner chose, verbatim: "All but boss regen" |
| Is the burn too much for a fight of about three minutes? | The owner, verbatim, **ruled**: "the necrotic ground damage over time is fine. The player has a bunch of potions, and we haven't even implemented actual potions as items yet which will allow for increased/different healing effects and there's health regen and life leech they can build for sustain. It's a fight of attrition, it's meant to be hard." **Replaced 2026-12-12 by the next answer** |
| Should the fog still burn in this fight? (the answer that stands) | The owner, verbatim, **ruled** 2026-12-12: "Ok, the death boss might be too hard. Have a session compare it to the psyker fight and see if there's any major differences. I like the heralds spawning from the graves though. Maybe we need to remove the health drain part of the necrotic fog for that fight, it's pretty agressive especially with the heal cut". The coordinating session took it as the go: the arena's fog burns nothing; the healing cut and the Risen's regeneration stay |

**What the third answer changed.** The first version of this proposal used the Psyker's round room: a pillar stopped
the Harvest's pull and its blow, the Siphon and the Grasp, and the outer floor died in rings. **This version has no
pillar and no cover.** The room is a graveyard, and every mechanic below is designed from what a graveyard has:
headstones, graves that open, a bier and a mausoleum. The Psyker keeps the round pillar room.

**What the last three answers changed.** The graveyard stands. **Headstones raise undead, called the Risen here, and
they are a core mechanic.** The yard holds 24 headstones. Two are active when the fight begins and more become active
as the Gatekeeper's health falls, 16 in all. An active headstone raises a Risen every 8 seconds until the player
breaks it, and an inactive one cannot be damaged. The Harvest reaps the Risen as well as the player, and every four it
reaps give the Gatekeeper a Soul. **Dropped, because the headstones now do its work:** the ground that opened in bands
along the walls at 70% and at 35% health. The ground the player loses is now the open grave at each active headstone,
and breaking the headstone gives it back. **Changed with it:** the Gatekeeper starts with two Souls and not three,
because the Risen now feed it. See rows 10 and 11 of the attacks.

**What the answers after those settled.** The Risen wear the Lich's body until the owner chooses a skeleton or zombie
model. Sixteen of the 24 headstones become active. **Which ones, and in what order, is drawn at random in every
fight**, the two at the start and those at the phase changes included. Two limits are kept for fairness and are this
proposal's judgement; they are under "Which headstone is chosen".

**The fog.** The owner ruled a creepy rolling fog for the yard, then that it cuts the player's healing by half, and
then replaced that: **the Death arena always has the Death dungeon modifier Necrotic Ground, with every part of it
except the boss's regeneration.** The arena has no fog and no healing cut of its own. See "The fog is Necrotic
Ground's" in the room's section and row 12 of the attacks.

## The fight in one paragraph

The Gatekeeper is a reaper fought in a walled graveyard of 24 headstones. **The yard always has the Death dungeon
modifier Necrotic Ground: its fog covers the yard, the health the player restores is halved, and the undead regain 3%
of their health a second. Since 2026-12-12 the fog does not burn the player here (the owner: "remove the health drain
part of the necrotic fog for that fight"); on any other floor that rolled the row it still does.** The Gatekeeper holds Souls, and each Soul it holds protects it. When one of its heavy attacks hits the
player, a shard of the player's soul is knocked out and lies on the ground; unless the player takes it back in 3
seconds, it flies to the Gatekeeper and becomes a Soul. **Two headstones are active when the fight begins, and more
become active as its health falls: 16 in all, and which ones is drawn at random in every fight. The grave at an active
headstone is open, and a Risen, an undead, climbs out of it every 8 seconds and comes for the player, until the player
breaks the headstone.** Every 22 seconds the Gatekeeper goes to the bier at the yard's centre for the Harvest: it
pulls the player towards it and draws every Risen to it, then strikes everything within 10 m. Nothing shelters from
that blow; the answer is to be far enough away, walking against the pull or braced behind a headstone. For every four
Risen the blow kills, the Gatekeeper gains a Soul, and a Harvest that strikes no player and reaps fewer than four
costs it one. So the player divides their time between the Gatekeeper, the headstones and the Risen. Its finale is
cast from the mausoleum: one blow for each Soul it still holds.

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
| 2 | A Rift, the Quest dungeon Demonic sends. It was an Elite dungeon when this was written, so every floor had one; since 2026-12-23 it is Sacrificial (issue #3028) and only the last floor has one, the boss the Rift's seal waits for | `IsARift()`, `NoteTheRiftBoss` |
| 3 | A lair, the Quest dungeon Death sends. The Gatekeeper of the last floor's last wave is made the Cursed Abomination. Since 2027-01-01 it is a creature of its own, `ACataclysmAbominationCharacter` | `IsALair()`, `ClassAtRungHere`, `MakeTheCursedAbomination` |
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
| Diablo II, the Mummy Sarcophagus (a creature of the Act II tombs, not a boss fight). `classic.battle.net/diablo2exp/monsters/act2-mummysarcophagus.shtml`, the Arreat Summit; the page carries no date, only a 2019 copyright line | A coffin that makes mummies. The page's advice is to kill it early so that it makes no more. Its table gives it 497 hit points on Normal, against 29 to 154 for the five kinds of mummy on the neighbouring page. It gives no rate and no limit | A spawner that is broken to stop what it makes, with several times the health of one of its creatures: between 3 and 17 times here |
| Hades, the Bone Hydra. `hades.wiki.fextralife.com/Bone+Hydra`, last edited 2026-11-23. The page is thin and has unfilled fields | More heads appear round the arena as the boss's health falls, and more of them in the second part of the fight. The player removes them and then attacks the boss again. The page gives no count and no health | Things the player destroys that grow in number as the boss's health falls |
| Path of Exile 2, the King in the Mists. `maxroll.gg/poe2/bosses/king-in-the-mists-boss-guide`, updated 2025-04-07 for an Early Access version, so it may not describe the game as it is now | Three fetishes stand round the arena. The boss goes to one and makes it active. Active fetishes produce creatures, the fight is more dangerous the more of them are active, and the guide names destroying a fetish as the answer. It gives no health and no timer for them | Spawners that stand in the room, are made active by the boss during the fight, and are broken by the player |

**What the research settles:** a reaper's largest attack cast from the middle of a round room has shipped (Diablo
III); a boss that gains from the player's mistakes has shipped (World of Warcraft, Path of Exile 1); a spawner that is
broken to stop its creatures has shipped (Diablo II); things to destroy that grow in number as the boss's health falls
have shipped (Hades); and spawners that stand in the room and are made active by the boss have shipped (Path of Exile
2). A room that loses its outer floor by steps has shipped twice (World of Warcraft, Lost Ark); this version no longer
uses that, and the two rows stay because they were read.

**The one figure taken from the research:** a headstone holds 3 to 17 times the health of a Risen, the range Diablo
II's sarcophagus holds against its mummies. It was 8 times when written (4% against 0.5%); since 2026-12-11 it is 3.2
times (10% against a Herald Risen's 3.17%), still inside that range.

**What it does not settle, and is this proposal's judgement:** every mechanic's form and every other number; how many
headstones become active, at what shares of the boss's health, and how often one raises a Risen, because no page read
gives a time in seconds; that the lost ground is ground that hurts and not a drop the player falls off; Souls as the
one count that the player's play moves in both directions; the shards; the pull; and the thresholds.

## The rules this fight must keep

- **An area the player walks out of follows the walk-out rule** (built for the Psyker on 2026-12-05): radius =
  5.92 m/s x (warning - 0.3 s), so 4.7 m at a 1.1 second warning.
- **Every source of damage can be seen and avoided, and a marker covers only floor the attack can reach.**
- **Big attacks, shown before they land, with a second or two to get out** (the owner's words, relayed).
- **Never fully immune; a boss cannot be stunned at all; a phase adds and never takes away and the stat block does
  not change; reductions multiply; five times the rung's health from tier 2 and 1.75 times at tier 1, with 0.053 times the damage at tier 1 (built; `docs/DECISIONS.md`, 2026-12-18) and about 3 minutes; it targets the player
  and is immune to taunts; nothing dies in one hit.** The War proposal's section of this name gives each one's
  source.
- **The fights must not feel the same, and must be thematic** (the owner, 2026-12-09).
- **"Things that die in 1 hit are basically irrelevant, especially in a boss fight" (the owner, on the Psyker), and
  "hordes of undead" (the owner, 2026-12-09). The two pull against each other, and the design resolves it in two
  ways.** First, a Risen does not die in one hit: its health is set by the rule that the reference character's
  ordinary skill needs at least three hits to kill one, and 0.5% of the Gatekeeper's health was the first figure for
  that rule. Since 2026-12-11 the Herald rung makes it 3.17%. Second, a Risen matters whether or not it ever reaches the player, because each one left standing is a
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
- **The arena has one of Death's modifiers itself, by the owner's ruling.** Necrotic Ground is always on in this room.
  That is not an innate ability repeating a modifier: it is the modifier. See "The fog is Necrotic Ground's".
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
| The gate | In the south wall, 20 m from the bier. It is closed. The player arrives 4 m inside it | 16 m from the bier: the furthest cell centre a yard 40 m long has. In the built room the player arrives 20 m from the boss. Accepted by the coordinating session, 2026-12-09 |
| The bier | A flat round stone 4 m across at the yard's centre. The Gatekeeper starts on it | The place the Harvest is cast from, drawn on the ground for the whole fight |
| The mausoleum | Against the north wall, 8 m wide, standing 2 m into the yard, with steps 3 m deep in front of it. **It stood 4 m into the yard until the generator's code was read on 2026-12-09**: at 2 m it stands wholly between the last walkable cells and the wall. Accepted by the coordinating session, 2026-12-09. The steps' front edge is 5 m from the north wall, as before | The place the Reaping is cast from. Its lit doorway is the warning that the Reaping is coming |
| The headstones | **24**, each 1 m wide and 1.5 m tall, in four columns running north to south: 6 m and 12 m east of the centre line and the same to the west. Six to a column, 6 m apart: 3 m, 9 m and 15 m north of the bier and the same to the south. The middle of the yard, 12 m wide from the gate to the mausoleum, has none | **A headstone stops walking and stops no attack.** A player on the far side of one from whatever is pulling them is not moved. **Each one can become active and raise the Risen until the player breaks it**; see row 11 of the attacks |
| The graves | One at each headstone, on the side of it that faces the bier. Closed while the headstone is inactive | A grave opens when its headstone becomes active and closes when the headstone breaks. An **open grave** is a round patch of ground 3 m in radius, its centre 2.5 m from the headstone towards the bier. It deals 40% of a hit each second to a player standing in it, with no on-hit effects, and may be crossed. The Risen climb out of it. The far side of the headstone is never open, so the player strikes the headstone and braces against a pull from there |
| The fog | Necrotic Ground's fog, over the whole yard. **Ruled 2026-12-09: the arena always has that modifier** | The health the player restores is halved and the Risen regain 3% of their health a second. The player does not burn here (ruled 2026-12-12). The Gatekeeper does not regenerate. See "The fog is Necrotic Ground's" below |

**The fog is Necrotic Ground's (ruled 2026-12-09).** Three answers by the owner, each replacing part of the one
before. First: "I want the death arena to have a creepy rolling fog. Doesn't have to be implemented now, i'm not sure
we've done anything like that yet." Then: "actually, make that rolling fog in the death boss arena do something
interesting. Like cut all of the players' healing in half." Then, replacing that: "just make it so it always has
necrotic ground then. And we'll fix the fog for that modifier. It should cut all healing in half, including potions".
Asked which of Necrotic Ground's parts apply in the arena, the owner chose: "All but boss regen". **So the Death arena
always has the Death dungeon modifier Necrotic Ground, whatever the run rolled, with every part of it except the
boss's regeneration. The arena has no fog and no healing cut of its own.**

What the modifier does, read in `CataclysmDungeonModifierEffects.h`, `CataclysmDungeonGameMode.cpp` and
`CataclysmRegeneration.cpp` on `origin/development` at `ebb9ed587`. All of it is built; none of it has been seen in
play by this proposal.

| Part | Figure, and where it is | In the arena |
|---|---|---|
| The player's healing is cut | 50, added to the stat `HealingReceivedReduction` (`NecroticGroundHealingLessPercent`). The stat is read where a player's health arrives, `UCataclysmRegeneration::TopUp`, whose comment names "regeneration, leech, potions, a creature's or a floor's heal and a healing skill alike" and says "mana and the energy shield are not healing and are untouched" | Yes. Potions included, as the owner said. Energy shield recharge and mana are not cut |
| The player burns | 1% of maximum health a second, once a second, as damage over time of the row's damage type (`NecroticGroundPercentPerSecond`) | **No, since 2026-12-12** (the owner: "remove the health drain part of the necrotic fog for that fight"). `StepNecroticGround` burns only where `bBurnsThePlayer`, which is false in the arena whose room carries the row |
| Creatures regenerate | 3% of their own maximum health a second (`NecroticGroundCreatureRegenPercentPerSecond`). Not a creature that cannot move, and not the player's minions | Yes: the Risen |
| A boss regenerates | 0.5% of its maximum health a second (`NecroticGroundBossRegenPercentPerSecond`) | **No. The Gatekeeper does not regenerate** (the owner: "All but boss regen") |
| The fog is drawn | One height fog over the whole floor (`NecroticGroundFog`) | Yes, once its fault is fixed (issue #3251) |

- **Other cuts to healing add as the game does today.** Death's Embrace, Lingering Decay and an ailment add on the
  same stat, and the sum is held at 100. There is one fog and one cut of 50, so nothing stacks with itself. **Declined
  on 2026-12-09 by the coordinating session:** this proposal had suggested holding the total at 75 in the arena. It
  changes a game-wide rule the owner did not ask about.
- **The Risen regenerate, and what that does to the arithmetic.** Since 2026-12-11 a Risen is Herald and holds 3.17% of
  the Gatekeeper's health, about 7,830, so it regains about 235 a second. Against the measured 2,400 damage a second
  it takes about 3.6 seconds to kill instead of 3.3. What it changes: a Risen that is wounded and left regains up to
  57% of its health in the 19 seconds between two Harvests. So a Risen is killed outright or it is whole again, and
  damage spread thinly over many does not carry to the next Harvest. The fog's regeneration of the Risen was kept on
  2026-12-12, when the owner chose to halve their hit instead. (Written when a Risen held 0.5%, about 1,235, regaining
  about 37 a second.)
- **A headstone does not regenerate (a judgement).** It is an object and not a creature. If it regenerated at 3%, an
  active headstone would regain about 296 a second, 12% of the measured character's damage. **Read in code: if a
  headstone is built as a floor source, the modifier already leaves it out**, because it regenerates no creature
  that cannot move, and a floor source is one (`ACataclysmDungeonGameMode::CreatureCannotMove`, issue #2334).
- **Why leaving out the Gatekeeper's regeneration matters, as arithmetic.** Half a percent of about 247,000 is about
  1,235 a second, half of the measured character's 2,400 damage a second. With it, the fight's damage would take about
  twice as long, and longer with Souls on it.
- **REPLACED 2026-12-12: the arena's fog no longer burns.** The owner, verbatim: "Ok, the death boss might be too hard. Have a session compare it to the psyker fight and see if there's any major differences. I like the heralds spawning from the graves though. Maybe we need to remove the health drain part of the necrotic fog for that fight, it's pretty agressive especially with the heal cut". The two
  paragraphs below are the 2026-12-09 ruling and its arithmetic, kept as the record of what stood until then.
- **The burn stands, and the fight is one of attrition by design (ruled 2026-12-09).** The owner, verbatim, relayed by
  the coordinating session: "the necrotic ground damage over time is fine. The player has a bunch of potions, and we
  haven't even implemented actual potions as items yet which will allow for increased/different healing effects and
  there's health regen and life leech they can build for sustain. It's a fight of attrition, it's meant to be hard."
  So nothing here softens the burn or the cut to healing, and the fight is meant to wear the player down for as long
  as it lasts.
- **What the burn asks of the player, as arithmetic.** The fight is about 190 seconds by arithmetic, so the burn alone
  takes 190% of the player's maximum health over it, before any resistance to its damage type. A character that
  restores nothing dies to the burn alone in 100 seconds. To hold level against the burn alone, a character needs
  healing worth 2% of its maximum health a second before the cut, 1% after it, from potions, health regeneration and
  life leech together. Every hit taken is on top of that. The burn changes no number of the Gatekeeper's and does not
  move the fight's length; it makes a slow fight cost more than a fast one. Not read: what healing the one measured
  character has, and whether the burn falls on an energy shield first. Potions as items are not built yet, by the
  owner's own words.
- **How the player is told.** As on any floor that has the modifier. What that display is was not read.
- **The rule the fog must keep. It comes before the look.** The fog never hides a ground marker, an attack's wind-up,
  an open grave or a headstone's flame. This proposal adds the soul shard, the Risen and the edge of the Harvest's
  circle to that list.
- **What is not known about that rule.** The modifier's fog is set to hide up to 70% of what lies under it
  (`NecroticGroundFogMostOpacity` 0.7, with a density of 2.0 and a height falloff of 2.0); the header's comment calls
  it "thick at a creature's feet and thin by its head". Nobody has seen it, so whether a ground marker shows through
  it is not known. It is the first thing to look at in this room once the fog can be seen. If markers do not show,
  they are drawn over the fog, or the fog is made thinner in the arena.
- **The fog has never been seen in play.** The owner, 2026-12-09, relayed by the coordinating session: "the necrotic
  fog might be a thing, but it has definitely never been viewable in game." The likely cause and an uncompiled fix are
  recorded in issue #3251, on the backlog by the owner's choice (the coordinating session's words). The issue's title:
  the fog is created but never drawn, because the dungeon game mode that owns it is hidden in game. This proposal read
  the issue's title and not the fix.
- **The rolling motion is later work**, on top of the modifier's fog once that fog shows. No moving or volumetric fog
  was found in the game's source by a search of `game/Source` for those names.
- **What the arena needs that is new. Read in code on 2026-12-09:** an arena carries no dungeon modifier today. The
  rule that makes a floor's brief empties an arena's modifiers, the dungeon's own included, by the coordinating
  session's ruling of 2026-12-04. So the owner's ruling is an exception to that one: this one modifier, in the Death
  arena, without the boss's regeneration. See "What the room generator needs".

**Where the 24 headstones stand (arithmetic).**

| Headstones | Place | Distance from the bier |
|---|---|---|
| 4 | 6 m east or west of the centre line, 3 m north or south of the bier | 6.7 m: inside the Harvest's reach |
| 4 | 6 m east or west, 9 m north or south | 10.8 m |
| 4 | 12 m east or west, 3 m north or south | 12.4 m |
| 4 | 12 m east or west, 9 m north or south | 15.0 m |
| 4 | 6 m east or west, 15 m north or south | 16.2 m |
| 4 | 12 m east or west, 15 m north or south | 19.2 m |

**Distances that the fight follows from (arithmetic).**

- The Harvest reaches 10 m from the bier. The yard's corners are 25 m from it. Twenty of the 24 headstones stand
  outside its reach, so the seconds each Harvest sends the player away from the bier can be spent at a headstone.
- One open grave covers about 28 square metres. Sixteen cover up to about 450, which is 38% of the yard, and less
  where two overlap.
- Which two headstones are active when the fight begins is drawn at random from the 20 outside the Harvest's reach. No
  draw closes the way in from the gate: the open graves of the headstones nearest the centre line leave at least 3 m
  clear on it, from the gate to within 5 m of the bier.
- The Reaping reaches 23 m from the mausoleum's steps. The ground further than that is the south end of the yard: 12 m
  deep on the centre line and 17.6 m deep at the side walls. Eight headstones stand in it.

## What the room generator needs

**Read in the generator's code on 2026-12-09, on `origin/development` at `ebb9ed587`. Read only: nothing was built or
run, and no room has been seen.** The files read: `CataclysmFloorPlan.h`, `CataclysmFloorGenerator.h` and `.cpp`,
`CataclysmDungeonFloor.h` and `.cpp`, `CataclysmRoundMesh.h`, `CataclysmFloorBrief.h` and `.cpp`,
`CataclysmBreakablePillar.h`, `CataclysmFloorSourceCharacter.h`, and parts of `CataclysmDungeonGameMode.h` and `.cpp`,
`CataclysmPsykerCharacter.cpp`, `CataclysmPlayerCharacter.cpp` and three test files. This replaces the list this
section held before, which was written without reading the code. It says what the yard is in the generator's own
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

**The yard as a floor plan.** Every figure follows from the yard's size above and the built room's rules.

| Field of the plan | The yard |
|---|---|
| Layout | A new layout beside `CataclysmBossRoom`. The same on every seed, as the built room is. Which headstones become active is not in the plan: the Gatekeeper draws it in each fight |
| Axes | The long axis is X. **This proposal's south, the gate, is minus X: the bottom of the screen, which the generator's comments call west. Its north, the mausoleum, is plus X: the top of the screen.** Its east and west are the two ends of Y |
| The wall's inner faces | 20 m from the centre along X and 15 m along Y (2,000 cm and 1,500 cm). The wall is 2 m thick and 4 m tall, the constants every wall has |
| The grid | 11 cells by 9, which is 44 m by 36 m: the walkable cells and one ring of Solid cells. It covers the wall's outer faces, 44 m by 34 m. The centre cell is (5, 4) |
| Walkable cells | Every cell whose centre is at least 2 m inside the wall, the built room's rule: 9 cells along X by 7 along Y, **63 cells**. Their outer edges are 18 m from the centre along X and 14 m along Y, so 2 m of ground at each end and 1 m at each side lies between the last cells and the wall. It is walked on and belongs to no walkable cell, as ground does in the built room |
| Entrance | The centre cell less (4, 0): 16 m from the bier and 4 m inside the gate |
| Exit, and the boss | The centre cell, the bier |
| Pillar cells | None. No cell inside the wall is Solid |

**What stands in the yard, as distances from the bier in metres (X, Y).**

| Thing | Place | What it is to the game |
|---|---|---|
| The gate | At (-20, 0), on the wall | Scenery, closed. Not an opening: the player arrives on the entrance cell |
| The bier | A circle 2 m in radius at the centre | A mark on the floor |
| The mausoleum | Against the wall at plus X: from 18 to 20 along X and from -4 to +4 along Y | Solid scenery that the room builds: it stops walking and shots. It covers no walkable cell |
| The steps, and the Reaping's place | The steps from 15 to 18 along X; the Gatekeeper stands at (+15, 0) | On a walkable cell, the one centred at (+16, 0) |
| The 24 headstones | Every pairing of X at 3, 9 and 15, north and south, with Y at 6 and 12, east and west | Not part of the room. The Gatekeeper raises them, as the Psyker raises its anchors; each can be a floor source, which the game mode can make one that cannot be hurt while it is inactive. **They are placed by distance and not by cell**: the twelve at 6 m along Y stand on the line between two cells, and none stands on a cell's centre |
| The graves | 2.5 m from each headstone towards the bier, 3 m in radius | Ground the Gatekeeper opens and closes. The game has ground zones (`ACataclysmGroundZone`); what one can do was not read beyond Lingering Decay's cut to healing |

**What is new for this room. These are needs and not a plan.**

- **A rectangular floor and wall at exact sizes.** A block for each cell cannot give them: a cell is 4 m and the yard
  is 30 m wide. Three ways, and a recommendation (a judgement): a floor and a wall made at their exact sizes, as the
  round room's are, **recommended**, because every distance in the fight is measured in metres from the bier; or a
  yard of 28 m by 36 m built as a block for each cell, with the walls 1 m and 2 m closer; or one of 36 m by 44 m, a
  third larger.
- **A layout chosen by the arena's own Cataclysm.** The rule that chooses a layout cannot see it today; the game mode
  can.
- **The room's answers to its boss:** its centre, its two half-lengths, and the Reaping's place. Today only the round
  room answers, and only to the Psyker.
- **The mausoleum and the gate**, as solid scenery, and the bier as a mark on the floor.
- **Necrotic Ground in an arena.** An arena carries no modifier today, by the coordinating session's ruling of
  2026-12-04. The owner's ruling of 2026-12-09 is an exception for this one modifier in this one arena, without the
  boss's regeneration: the modifier regenerates a boss at half a percent a second today. **Ruled by the coordinating
  session, 2026-12-09: it adds nothing to the dungeon's modifier score**, which is nought in an arena. It belongs to
  the room, and the run did not roll it.
- **The fog's rolling motion** is later work, after the fog can be seen at all (issue #3251).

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
  and the bier is drawn there. If sealed stairs are drawn for the whole fight they are drawn on the bier.
- **Whether a floor source stops walking and turns paths aside**, which a headstone must. A stone pillar does both; a
  floor source was read only as far as its class comment.
- **What the camera hides (arithmetic from one constant read).** The camera looks 60 degrees down, so a headstone 1.5
  m tall hides about 0.9 m of the ground behind it, up the screen. The graves of the twelve headstones south of the
  bier lie on that side of them. The mausoleum is at the top of the screen and hides nothing of the yard; its doorway
  and steps face the camera.

## The phases

| Phase | Health | What is added | The question it asks |
|---|---|---|---|
| 1 | 100% to 70% | The Sweep, Grave Grasp, Souls and shards, Soul Siphon, the Harvest. Two headstones active from the start, one more at 90% and one at 80%, each drawn at random from the 20 outside the Harvest's reach | Can you take back your shards, leave fewer than four Risen for each Harvest, and be out of its reach when it lands? |
| 2 | 70% to 35% | The Throw. The Grave: two headstones become active at once, one of them drawn from the four inside the Harvest's reach. One more at 60%, 50% and 40% | The same, with an open grave and Risen beside the bier, and headstones becoming active faster than one player breaks them |
| 3 | 35% to 0% | The Grave again: three more headstones at once, one of them drawn from the four inside the Harvest's reach. One more at 28%, 21%, 14% and 7%. The Reaping from 15% | Which headstones do you break and which do you leave, when every Soul it gains is one more blow of the Reaping? |

**Through all three phases the yard has Necrotic Ground.** See row 12 of the attacks.

## The attacks and mechanics

Damage is given as a share of one of its ordinary hits. It walks at 2.5 m a second (3.0 until 2027-01-01, the Gatekeeper's). The
clips are its own, in `/Game/Creatures/Abomination/Clips`.

| # | Name | Phase | What it does | What the player sees | What the player must do | Clip (measured length) |
|---|---|---|---|---|---|---|
| 1 | **Sweep** (Dread Cleave until 2027-01-01) | 1, 2, 3 | Its ordinary attack, one blow every 3 s while the player is in reach: one arm across a half circle 4.7 m out, 300%, from the right and from the left in turn. A hit knocks out a shard | The half-circle marker, 1.5 s | Step out, behind it or beyond 4.7 m | Creep_Sweep_Right, Creep_Sweep_Left, Up_Sweep_Right, Up_Sweep_Left, 2.4 each, the blow at 1.5 |
| 2 | **Throw** (Soulfall until 2027-01-01) | 2, 3 | Every 10 s. It tears corpses out of its shoulder and throws them, and the ground bursts open where they land, in three places in a row, each 3 m in radius, their centres 6 m apart, the middle one under the player and the row at right angles to the line from it to the player; 300% each. Each stays open-grave ground for 10 s. These raise no Risen, and nobody thrown gets up: only a headstone raises one. A hit knocks out a shard | Three circles, 1.1 s | Step forward or back out of the row. The row then divides the ground for 10 s | Up_Throw 2.0, landing at 1.1 |
| 3 | **Grave Grasp** | 1, 2, 3 | Every 8 s when the player is further than 8 m. It drives an arm into the ground, and a ghost hand travels from it along a straight line to the wall at 15 m a second, over the headstones. If it reaches the player: 150%, the player is dragged to 3 m in front of the Gatekeeper, and a shard is knocked out where the player was caught | A line marker 3 m wide for 1.1 s; then the hand itself | Step off the line | Creep_ArmIn 2.2, Up_ArmIn 2.4, the hand starting at 1.1 |
| 4 | **Souls** | 1, 2, 3 | It starts with 2 and holds at most 4. One "less damage taken" multiplier of 15% for each Soul held: 30% with two, 60% with four, nothing with none | One face lit at its front for each Soul; the count over its health bar | Take back shards; make the Harvest miss, and leave it fewer than four Risen to reap | None |
| 5 | **Soul shards** | 1, 2, 3 | When the Sweep, the Throw, the Grasp, a Harvest blow or a Reaping blow hits the player, one shard leaves the player and lands 6 m away, towards the bier, on ground that is not an open grave and not on a headstone. It lies for 3 s. Then it flies to the Gatekeeper at 10 m a second and becomes a Soul. The player takes it back by coming within 1.5 m of it, lying or flying. One shard an attack | See "How a shard is drawn" below | Go back for the shard: 6 m is about 1 second of walking | The pack's soul effects |
| 6 | **Soul Siphon** | 1, 2, 3 | Every 18 s. A channel of 4 s: a cone 20 degrees wide and 14 m long that turns after the player at 45 degrees a second, 25% each half second. If it has held the player for 2 s in all when it ends, the Gatekeeper gains a Soul. **It was 80% until 2026-12-12**, when the owner ruled "I think we need to lower the damage on that attack ... it hits you so hard so fast that you can't get out of it anyways": one blow of 80%, a critical from the modifier Overpowered, took 2,554 of the owner's 3,067 health. 25% is the coordinating session's prototype figure. A blow strikes only a body that has stood in the cone for 0.3 s without leaving it (2026-12-12, a prototype figure: the owner was struck about 0.05 s after the cone's tip reached them) | The cone drawn on the ground for 1.1 s before it begins to hurt, its fill sweeping out to the tip over the warning, and taken away as the channel begins (the owner, 2026-12-13: "I want to remove the ground marker once he's actually firing the beam though. It looks goofy right now and the beam is pretty obvious on its own, we don't need the warning indicator"; from 2026-12-12 it was drawn whole for the channel, and before that it swept over the whole 5.35 s, so where the channel struck it still showed "not yet"); a tether from the player to it while the cone is on the player; and, for the whole channel, an effect from it along the cone, turning with the cone (the owner, 2026-12-12: "give it an actual visual effect if possible"): the _SplineVFX pack's lightning beam in the pack's own colour, since the owner saw the first choice as "a weird fog that he spreads"; the ground cone carries the damage colour. **It was 0.4 s until 2026-12-12**, when its first blow killed the owner from full health 0.9 s after the cone appeared; the coordinating session ruled the other attacks' 1.1 s, under the owner's "you have a second or two to get out of it" | Come within 7.5 m and circle it, which is faster than the cone turns; or get further than 14 m away | Its chest opens and shows the light in it: Chest_Opens 0.5, Chest_Held 2.0 repeated, Chest_Closes 0.6 |
| 7 | **The Harvest** | 1, 2, 3, every 22 s | It runs to the bier. For a wind-up of 3.1 s its chest stands open and it pulls the player towards the bier at 3.5 m a second, and draws every Risen in the yard to the bier at 8 m a second. No headstone raises a Risen during the wind-up. Then it falls and strikes everything within 10 m of the bier, 1200%, the Risen included. Nothing shelters from the blow. A hit on the player knocks out a shard. **For every four Risen the blow kills, it gains a Soul. If the blow strikes no player and kills fewer than four Risen, it loses one Soul, and it lies for 2.5 s without attacking** | The 10 m circle marked for the 3.1 s; streaks on the ground moving towards the bier; the Risen sliding to the bier; the count of Risen beside its Souls | Kill the Risen down to three or fewer before the blow, and be more than 10 m from the bier when it lands: walk outward against the pull, or stand on the far side of a headstone | Creep_Run 0.8 repeated, after Up_GoesDown 0.5 from its feet; Chest_Opens 0.5 and Chest_Held 2.0; Creep_Fall 2.6, the blow at 2.0; Lie 2.5; Lie_GetsUp 1.0, then Creep_GoesUp 0.8 |
| 8 | **The Grave** | starts 2 at 70% and 3 at 35% | The two phase changes. At 70% it rises to its full height, and at 35% it roars, for 2.9 s, taking 90% less. **At 70% two headstones become active at once, and at 35% three.** Each time, one is drawn at random from the four inside the Harvest's reach and the rest from those outside it | A soul ember flies from it to each of those headstones during the channel, and each grave is marked; the graves open as the channel ends | Leave the marked graves. Afterwards, decide whether to break the headstone that stands inside the Harvest's reach | Rises 2.0; Up_Roars 2.9 |
| 9 | **The Reaping** | 3, at 15% health and every 20 s after | Its finale. It runs to the mausoleum's steps, goes up on its feet, and the doorway lights. It beats the ground with its arms. One blow for each Soul it holds as it begins, and never fewer than one, 2.7 s apart, each striking everything within 23 m of the steps, 1200%. It pulls the player towards the mausoleum from the moment the doorway lights. Each blow that strikes no player costs it a Soul. A blow kills the Risen it reaches and gains no Soul from them; the Risen are not drawn anywhere during the Reaping and keep coming for the player. Then it runs back to the bier and stands for 2.5 s | The doorway lit for 3.1 s before the first blow; the 23 m reach marked before each blow; the blows to come shown by its Souls | Hold the south end of the yard through every blow, walking against the pull or braced behind a headstone. Eight headstones stand there, and any of them left active has its grave open where the player needs to stand. A Reaping dodged in full leaves it with no Souls | Creep_Run 0.8 repeated; Creep_GoesUp 0.8; Up_BeatsSteps 2.7 for each blow, the blow at 2.0 |
| 10 | **The Risen** | 1, 2, 3 | Undead that climb out of the open grave of an active headstone and walk at the player at 4.0 m a second. Each hits for 20% every 1.5 s and holds 0.5% of the Gatekeeper's maximum health. **Since 2026-12-11 each stands at the Herald rung, which multiplies those two figures: a hit of about 55% and 3.17% of its maximum health, at 1.728 times the size** (the owner: "they should spawn herald level enemies"; the coordinating session ruled the full rung). **The hit was 40%, 110% at Herald, until 2026-12-12** (the owner: "Halve the Risen's hit"). **Each active headstone raises one every 8 s, the first 4 s after it becomes active.** At most 12 stand at once; while 12 stand, no headstone raises one. They carry no modifiers and drop nothing. In the yard's fog each regains 3% of its health a second. Breaking a headstone does not kill the Risen it has raised. **When a Harvest begins, every Risen is drawn to the bier, and the blow kills those within its reach: for every four it kills, the Gatekeeper gains a Soul** | The open grave glows for 1.0 s before a Risen climbs out, which takes 1.5 s; it can be struck while it climbs and does not attack. A count of the Risen standing is shown beside its Souls, in fours | Kill them before each Harvest, so that fewer than four are left for it; or break the headstones they come from | The Lich's body: Anim_WalkingF_Lich 1.100 or Anim_Run_Lich 3.333 to walk, one of its attack clips to strike (which one is a swing is not known), Anim_Dead1_Lich 4.967. These change when a skeleton or zombie model replaces the Lich's body |
| 11 | **Headstones** | 1, 2, 3 | 24 stand in the yard. **An inactive headstone cannot be damaged or targeted.** Two are active when the fight begins, and the fight begins with the player's first action: **until the player moves 50 cm, attacks or uses a skill, or anything strikes the Gatekeeper, it does nothing and no headstone is active** (the owner, 2026-12-11: "make it so he takes no action until the player does"). One more becomes active at 90%, 80%, 60%, 50%, 40%, 28%, 21%, 14% and 7% of the Gatekeeper's health, two at 70% and three at 35%: **16 in all. Which headstones, and in what order, is drawn at random in every fight**, within the two limits under "Which headstone is chosen". **An active headstone holds 10% of the Gatekeeper's maximum health (4% until 2026-12-11): about 10.5 seconds of attacking for the one measured character.** While it is active its grave is open and it raises a Risen every 8 s. When it breaks, its grave closes, it raises no more, and it no longer blocks walking. A broken headstone is never made active again. A headstone is an object and does not regenerate in the fog | Inactive: a grey stone with no light and no health bar. Becoming active: a soul ember flies from the Gatekeeper to it over 1.5 s while its grave is marked. Active: a green flame 2 m tall above it, its face lit, its grave open, a health bar with the word "Headstone" under it, and an arrow at the edge of the screen when it is off screen. The number active is shown beside its Souls | Break the ones that will raise the most before the fight ends, and the ones whose graves are where you need to stand | No clip: a headstone is an object. The flame, the broken stone and the ember are new art, and no pack was searched for them |
| 12 | **Necrotic Ground** | The whole fight | The yard always has this Death dungeon modifier, whatever the run rolled (ruled 2026-12-09). Its fog covers the yard. **The health the player restores is cut by half, potions included. The player burns for 1% of maximum health a second. The Risen regain 3% of their health a second. The Gatekeeper does not regenerate.** Energy shield recharge and mana are not cut | The fog, once its fault is fixed, and the modifier shown as on any floor that has it | Nothing removes it. Kill a Risen outright and do not leave it wounded. Bring potions, health regeneration and life leech: the burn alone takes 190% of maximum health over the fight, and that is by design | None |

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
  outward at 2.4 m a second: about 7.5 m in the 3.1 second wind-up. So a player further than about 2.5 m from the bier
  when the wind-up begins can be past 10 m when the blow lands. The pull moves a player standing still 2 m in 0.6
  seconds, so the player keeps walking, or braces.
- **Headstones are not cover.** A headstone stops the pull because it stops walking: the player is held against it. It
  stops no blow, no cone and no hand, and bracing against it does not damage it. A broken headstone holds nobody, so
  each one the player breaks is one fewer to brace behind: 24 at the start, and 8 at the least.
- **Grave Grasp is its answer to a faster player.** It walks at 3.0 m a second against the player's 5.92. It does
  not chase; it brings the player to it.
- **Soul Siphon's turn rate.** A player moving at 5.92 m a second round the Gatekeeper at distance d turns about it
  at 5.92 / d radians a second. That equals the cone's 45 degrees a second at 7.5 m. So the Siphon asks a player who
  fights at range to come close.
- **The Reaping uses the yard's length.** The Harvest is answered by being anywhere far from the centre; the Reaping
  is answered only in the south end, and for up to four blows. Standing in an open grave for a second costs 40% of a
  hit against a blow's 1200%.
- **The headstones and the Risen in more detail. Every figure is a judgement.**
  - **The Harvest still reaps the Risen, and it still fits.** The headstones decide how many Risen there are; the
    Harvest is what makes leaving them cost something. Without it the Risen would be damage only, and a player at 5.92
    m a second walks away from creatures at 4.0. The other shape considered, that a Risen walking to the bier feeds it
    a Soul, was not chosen: a horde should come at the player.
  - **What the Risen are.** Death's roster has two creatures of its own, the Lich and the Wraith, and neither is a
    foot soldier. **Ruled 2026-12-09: the Risen wear the Lich's body for now**, with none of the Lich's three
    abilities: they walk and strike. The owner is looking for skeleton or zombie packs, and a new model replaces the
    Lich's body when one is chosen. The Wraith is not used, because it hunts in threes with a dash and a pull of its
    own.
  - **How many headstones.** 24 in the yard, inside the owner's 20 to 30. **Ruled 2026-12-09: 16 become active** ("16
    is great actually"). The other 8 stay inactive in the base fight, and Horde contributions add to the 16. If all 24
    became active, the headstones alone would hold 96% of the Gatekeeper's health, about 99 seconds of attacking.
    Sixteen hold 64%, about 66 seconds, and the player is not meant to break every one.
  - **The schedule.** One for each tenth of its health in phases 1 and 2, one for each 7% in phase 3, two at once at
    the first phase change and three at the second. So they come faster as its health falls, as the owner asked. With
    one Soul on it, a tenth of its health is about 12 seconds of attacking and 7% is about 8. The shares of health are
    fixed; which headstone answers each one is not.
  - **Which headstone is chosen. The owner ruled it random, "so players can't memorize the order". The two limits are
    this proposal's judgement, kept for fairness.** Every choice is a fresh draw, in every fight, from the headstones
    that are inactive and unbroken. That covers the two at the start and those at the phase changes.
    1. **The four headstones inside the Harvest's reach.** None is drawn in phase 1: not at the start, not at 90% and
       not at 80%. At each of the two phase changes, one of the headstones made active is one of these four, drawn at
       random, and no other draw may take one. So in a fight at most two of the four become active, one from 70% and
       one from 35%, and which two differs from fight to fight. The reason: the player learns the Harvest in phase 1
       with clear ground at the bier, and the bier never has four open graves round it.
    2. **Neighbours.** A draw leaves out any headstone that stands 6 m from an active one in its row or its column,
       for as long as another choice is left; when none is left, it draws from all. Headstones made active at the same
       moment are drawn one after another, so this keeps them apart from each other too. The reason: two open graves
       side by side join into one patch about 12 m long.
  - **What the limits leave.** With limit 1, the 16 are 14 of the 20 headstones outside the Harvest's reach and 2 of
    the 4 inside it. No limit is put on how near the player a headstone may be: its grave is marked for 1.5 seconds
    before it opens, and a player walks out of a 3 m patch in that time.
  - **A headstone's health.** 4% of the Gatekeeper's maximum health is about 9,900, against the 2,400 damage a second
    of the one measured character: about 4 seconds of attacking. "A decent amount of health" is the owner's phrase,
    and 4 seconds is this proposal's reading of it. It is 8 times a Risen's health. **Changed 2026-12-11 to 10%**:
    after playing, the owner asked for "some more" health and delegated the figure, and the coordinating session ruled
    10%, about 10.5 seconds. The Risen became Herald the same day, 3.17% each, so a headstone holds 3.2 times one, still
    inside the 3 to 17 times read from Diablo II. `docs/DECISIONS.md` has the reasoning.
  - **How many Risen.** One from each active headstone every 8 seconds. In the 19 seconds between two Harvests that is
    about 5 from two headstones and about 14 from six, held to 12 standing at once.
  - **Breaking a headstone, killing the Risen, or hitting the Gatekeeper.** The measured character kills a Risen in
    about half a second, one at a time. A headstone takes about 4 seconds and then saves half a second of killing
    every 8 seconds, so breaking one pays for itself after about 66 seconds. One that becomes active early is worth
    breaking. One that becomes active near the end is not, unless its grave is where the player needs to stand. A
    character with area damage kills the Risen in groups and can leave more headstones standing; a character that hits
    one target breaks more of them. Doing neither gives the Gatekeeper up to three Souls at each Harvest, and each
    Soul is 15% less damage taken and one more blow of the Reaping. A player who leaves three Risen or fewer loses
    nothing; the count shown in fours is how the player reads that.
  - **The Harvest and the headstones.** Twenty headstones stand outside the Harvest's reach, so the seconds the player
    spends away from the bier for each Harvest can be spent on one. The four nearest stand inside it, at 6.7 m. One of
    them becomes active at each phase change, drawn at random: its grave lies beside the bier, and it is broken
    between Harvests. The Harvest clears the yard of Risen each time: the horde builds for about 19 seconds, gathers
    for 3 and is gone.
  - **The ground the player loses, and wins back.** The earlier version opened the ground in bands along the walls at
    70% and at 35%, and it stayed open. That is dropped: the headstones do the same work. The ground now lost is the
    open grave at each active headstone, it grows as more become active, and breaking the headstone closes it.
- **Nothing here is escaped by standing behind something.** Every large attack is answered by where the player is
  and by moving.

**Changed from the first outline of 2026-12-09, because each repeated another fight in form:** a flat bolt at 60%
(the Psyker's Psychic Bolt) is cut; a dash along a line (the Psyker's Dive) became Grave Grasp; "takes 50% more
damage" after a missed Harvest (the Psyker's The Fall) became 2.5 seconds without attacking; the Sweep is one
sweep and not the Warlord's three swings; the Throw is a row of three and not the one circle of the Psyker's Hurled
Ruin.

## What makes this fight Death's

Death's theme here is souls, the harvest and the grave, in a graveyard.

| Mechanic | What it shows |
|---|---|
| The graveyard, its headstones and its mausoleum | The place the dead are kept, with the Gatekeeper as its keeper |
| Necrotic Ground's fog | Death's own ground: the living heal slowly and waste in it, and the dead mend |
| Souls | What it has reaped is what protects it |
| Soul shards | Being hit costs the player part of their own soul, and they can go back for it |
| Soul Siphon | It draws the soul out of a player it can keep in its sight |
| Grave Grasp | Death's hand: it does not chase the player, it brings the player to it |
| The Harvest | The reaping: the living are drawn in and cut down, and a harvest that gathers nothing weakens it |
| Soulfall and The Grave | The ground falling in under the player, and the keeper waking several of its dead at once |
| The Reaping | It calls every Soul it has kept, from the door of the tomb |
| The Risen | The dead of the yard, raised by its keeper, and reaped by it again when it harvests |
| A headstone | The dead rise where they were buried, and stop rising when the stone is broken. It is also something to hold on to |

## The three Cataclysm bosses compared

The Psyker's column is read from `docs/Proposal_Psyker_Boss_Fight.md` on `origin/development`. War's is from
`docs/Proposal_War_Cataclysm_Boss.md`, which holds the same table.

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

**Where this fight is like the Psyker's, said plainly.** The Harvest is cast from the room's centre, as the Psyker's
Nova is. It differs in that it reaches 10 m and not the whole room, nothing shelters from it, it pulls the player in
first, and missing costs the boss a Soul. An open grave deals 40% a second with no on-hit effects, the same figures
as the Psyker's Psychic Pressure, which is a ring round the Psyker and not a part of the ground. The Psyker's Psychic
Echo also leaves ground that burns, along the player's path for 5 seconds.

**All three fights now have objects the player breaks, said plainly.** The Psyker's protect it, the Warlord's add to
his army's fire, and the Gatekeeper's raise creatures. The headstones are the only ones that stand in the room from
the start, and the only ones that cannot be damaged until the boss makes them active. The owner ruled the headstones
on 2026-12-09, so this likeness is recorded here and not designed away.

## How each mechanic differs from what inspired it

| Mechanic | Inspired by | What differs |
|---|---|---|
| The Harvest, cast from the centre | Malthael's souls sent out from the room's middle (Diablo III) | It pulls inward and strikes within 10 m; distance answers it; a miss costs the boss |
| Ground that is lost as the fight goes on | The outer ring destroyed (World of Warcraft, Lost Ark) | It is lost at each active headstone and not from the walls inward; the ground stays and hurts; and the player wins it back by breaking the headstone |
| Souls that rise when the player is hit | An area that grows when it damages someone (World of Warcraft) | The player can undo it within 3 seconds by taking the shard back, and it falls again when the Harvest misses |
| The Reaping sized by Souls | Mechanics left alive that return later (Path of Exile 1) | One count the player moves both ways through the whole fight |
| Shards, Grave Grasp, Soul Siphon's turning cone, headstones that stop a pull | No source found; the Grasp and the Siphon follow the pack's own effects | This proposal's own |
| Headstones that become active as its health falls, and raise the Risen until they are broken | The owner's ruling of 2026-12-09; the Mummy Sarcophagus (Diablo II); the Bone Hydra's heads (Hades); the King in the Mists' fetishes (Path of Exile 2) | A headstone cannot be damaged until it is active; the boss's own Harvest reaps what the headstones raise, for Souls; and each one holds a grave open that closes when it breaks |

## Why it is not a damage sponge

- **Its protection moves with the player's play.** With two Souls it takes 30% less; with none, nothing less.
- **The Harvest cannot be out-damaged**: every 22 seconds the player must be out of its reach.
- **The Risen cannot be left alone**: every four left for a Harvest are a Soul.
- **The room changes with the player's play**: each active headstone holds a grave open, and each one broken gives
  that ground back.
- **Necrotic Ground makes it a fight of attrition, by design (the owner, ruled 2026-12-09), and puts no limit on the
  fight's length.** It changes no number of the Gatekeeper's, which does not regenerate. Its burn takes 190% of the
  player's maximum health over 190 seconds while healing is halved, so the player is worn down for as long as the
  fight lasts and a slow fight costs more than a fast one. The arithmetic below does not use the player's healing.
- **The length, as arithmetic and not a measurement.** `docs/DECISIONS.md` (2026-12-05) measured one character at
  about 2,400 damage a second and sized the Psyker at about 247,000 health so that about 103 seconds of damage kills
  it; the same entry says the Gatekeeper uses the same stat row. With no Souls the damage takes about 103 seconds;
  with two throughout, about 147; with four throughout, about 258; with an average of one, about 121. Add two phase
  changes of 2.9 seconds, about 37 seconds for nine headstones, about 15 seconds of killing Risen, and about 10
  seconds of walking to headstones beyond what the Harvests already send the player out for. That is about 190
  seconds: a little over 3 minutes for a fight played well, and past 4 for one in which the player is hit often or
  leaves the Risen to the Harvest. **The 15% a Soul, the 10% a headstone (4% until 2026-12-11) and the 16 that become active are the numbers
  that decide this, and they are to be tuned in play.**
- **The Abomination's turn changes neither, as arithmetic and not a measurement (2027-01-01).** Its health, its Souls' 15%, the two
  2.9 s of 90% less and the headstones are as they were, so the length stays about 190 seconds. What it offers a player who stays in
  its reach through that fight is 1.18 of its ordinary hits a second where the Gatekeeper offered 1.15 (every attack counted as
  landed, the ground that burns left out, averaged over fights of 170 to 230 seconds): more from the Sweep and less from the Throw,
  which starts at 70%.

## How the reductions combine

Each is a separate "less damage taken" multiplier, and they multiply.

| Source | Multiplier on damage taken |
|---|---|
| Souls | 1 - 0.15 x Souls: 0.7 with two, 0.4 with four |
| The Grave, for each 2.9 s channel | 0.1 |
| Armour | As for any creature |

Four Souls during a phase change is 0.4 x 0.1 = 0.04 of the damage: 96% less, and never all of it.

## What the game already has, and what is new

**The "has" column was not re-read in code for this proposal**, except the Gatekeeper's kit, which was read in the
design document. The session that builds this fight checks each.

| The fight needs | The game has | New |
|---|---|---|
| The room | One round room with four pillars, shared by every Cataclysm arena | A rectangular yard with a wall, headstones, a bier and a mausoleum; a room shape for each Cataclysm |
| Cone, circle and line markers on the walk-out rule | Built | A half-circle marker, if the cone marker does not reach 180 degrees |
| Ground that hurts | Soulfall's burning ground (`GroundRadius`, `GroundDuration`), for a set time | A patch at each active headstone that stays until the headstone breaks |
| A blow that strikes everything within a distance of a point | The Psyker's Nova, with tracing against pillars | No tracing is needed: nothing shelters from it |
| Moving the player | The Wraith's Soul Grab (`ForcedMovement=Pull` in the design document; the name is in `CataclysmSkillShape.cpp`) | A pull that lasts 3.1 s and acts on the player and on every Risen; the Grasp's drag |
| An object that blocks walking, stops no attack, and is broken by the player once it is active | Objects with health that the player breaks: the Psyker's Soul Anchors and Psychic Conduits, and the round room's pillars (`CataclysmBreakablePillar.cpp`, named in `docs/DECISIONS.md`). None was read for this proposal | Headstones: 24 at fixed places, not damageable until active, made active at set shares of the boss's health by a random draw within two limits, with a health bar and a word under it, as the design document gives a Rift's altar |
| An arrow at the screen's edge for something off screen | Not looked for | For active headstones |
| A fog over the floor | Necrotic Ground's low fog, `ACataclysmLowFog`: banks that drift over the whole floor below the knee, since 2026-12-30 | Nothing |
| Necrotic Ground: halved healing, the player's burn, creatures' regeneration | Built, as a dungeon modifier a run may roll | The modifier on this floor always, whatever the run rolled, and without the boss's regeneration |
| A count of "less damage taken" on the boss | The Psyker's anchors give a share for each one standing | Souls, held on the boss and moved by hits and misses |
| An object the player picks up by touching it | Not looked for | Shards, their flight and their line |
| A channelled cone that turns | Not looked for | Soul Siphon |
| A phase change at 90% less | Built, on the Soul_Siphon clip | On the Subjugation clip, making two and then three headstones active |
| Creatures called during the fight | The Summon shape: Call the Damned calls Imps, and the Lich's Raise the Fallen raises the dead | The Risen: the Lich's body with only a walk and a strike; raising one from each active headstone's grave on a timer, to a cap; drawing them to the bier; counting those the Harvest kills |
| Five times health, contributions, taunt immunity, targeting the player | Built for every arena boss; at tier 1, 1.75 times health and 0.053 times damage since 2026-12-18 | None |

## What contributions raise

The framework is the Psyker's (`docs/Proposal_Cataclysm_Boss_Room.md`): each kind of ordinary dungeon defeated
raises one thing, and every five contributions give an ability level, to four.

| Level | What changes |
|---|---|
| 1 | Soul Siphon lasts 5 seconds |
| 2 | It holds at most five Souls: 75% less with five |
| 3 | An active headstone raises a Risen every 6 seconds |
| 4 | The Harvest comes every 18 seconds |

Horde dungeons give "one more of what it calls" for every four: here, one more headstone active when the fight begins,
drawn as the others are, and one more Risen in the cap.

## Tests that will need the mesh

The Abomination stands in the Gatekeeper's body until its own is made, and the tests name what is missing. They ask which movement
plays and when, with or without the clips: each attack's blow lands with its clip's; the lit faces follow the count of Souls; the
run begins and ends with the Harvest and the Reaping. The Risen
need the Lich pack, which is also gitignored: a Risen walks, strikes and dies on the Lich's clips.

## Open questions for the owner

**None is open.** Answered on 2026-12-09 and kept for the record:

- **What body do the Risen wear?** The Lich's body for now; a new model replaces it when the owner has chosen a
  skeleton or zombie pack (the owner, ruled).
- **Do 16 of the 24 headstones become active, or every one?** Sixteen, and which ones and in what order is random (the
  owner, ruled). This proposal had recommended 16.
- The graveyard stands as laid out (the owner). Undead rise in it, and headstones raise them: 20 to 30 headstones, one
  or two active at the start, more as its health falls, each with "a decent amount of health", and none damageable
  until active (the owner, ruled).
- The boss floor of a dungeon that mixes Cataclysms is held by the creature of the Cataclysm the dungeon belongs to
  (the owner, "for 4, yes I agree").
- The yard has a creepy rolling fog (the owner). It is Necrotic Ground's: the arena always has that modifier, with all
  of its parts but the boss's regeneration, and it cuts all healing in half, potions included (the owner, ruled,
  replacing an earlier answer that gave the arena a healing cut of its own). The fog's fault is recorded in issue
  #3251 with an uncompiled fix, on the backlog by the owner's choice; no fix is merged as this is written.
- Declined: this proposal's suggestion to hold the total cut to healing at 75 in the arena (the coordinating session:
  it changes a game-wide rule the owner did not ask about).
- Necrotic Ground's burn stands as it is. The fight is one of attrition and is meant to be hard (the owner, ruled).
- The arena's Necrotic Ground is an exception to the rule of 2026-12-04 that an arena carries no modifier, and it adds
  nothing to the dungeon's modifier score (the coordinating session, ruled).
- The mausoleum stands 2 m into the yard, and the player arrives 16 m from the Gatekeeper (the coordinating session,
  accepted).
- The Gatekeeper keeps its name (the coordinating session).

## What happens next

1. The coordinating session opens the pull request for this file and brings the owner's comments back to this
   session, which revises the design when they come.
2. One editor run, in a window the coordinating session schedules, measures the striking frame and any root movement
   of each clip the Gatekeeper does not play today and looks at each, as `tools/measure_psyker_clips.py` did for the
   Psyker. It reads and writes nothing in the project.
3. When the owner accepts the fight, the answers above and the fight are recorded in `docs/DECISIONS.md` and the
   design document.
