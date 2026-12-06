# Proposal: the Cataclysm dungeon as a boss room per active Cataclysm

**Status: the owner has ruled on the shape (2026-12-02, below); nothing is built
yet, and `docs/Cataclysm_GDD_v2.md` is not changed by this file.** **Every number
in this document is a proposal or a measurement, and says which.** The
measurements of the final fight come from `sim/analyse_boss_room.py`, a model of
this proposal laid over the shipped simulation. Issue
[#3037](https://github.com/sdubois777/Cataclysm/issues/3037); it interacts with
[#3034](https://github.com/sdubois777/Cataclysm/issues/3034) (a death in the
Cataclysm dungeon does not end the run in the game).

Written 2026-12-02 against `origin/development` at `1e6cf2168`. **Re-measured
2026-12-04 against `origin/development` at `ad2175131`**: the tuning tables, the
no-tree figure and the loot are from that day, with the final arena's constant
ruled at 30 (section "What moved between 2026-12-02 and 2026-12-04" below).
`30b7c648c` (#3153), which landed after, changes no file under `sim/`.

## The recommendation in one paragraph

Replace the 100 to 150 floor Cataclysm dungeon with **one boss arena for each
active Cataclysm, fought in sequence, with the newest Cataclysm's boss last (the sequence and the order were
replaced by the project owner on 2026-12-06: see the next paragraph)**.
The last arena holds a boss at the Cataclysm Boss rarity rung and decides the
run; the earlier arenas hold bosses at the Boss rung. **Every ordinary dungeon
the player defeats is one contribution to the boss of the Cataclysm that sent
it, and the dungeon's sub-type decides which of that boss's statistics the
contribution raises** (Elite raises health, Sacrificial raises damage, and so
on: table below). **Every contribution is sized to be worth the same amount of
danger, +2% (proposal), whatever statistic it lands on.** In the Last Stand an
absorbed dungeon counts as five contributions, as it counts as five floors
today. **A death in any arena ends the run as failed**, which is today's written
rule and which the game does not do yet (#3034).

**Replaced 2026-12-06 by the project owner, not yet built: the arenas are not fought in sequence.** Each
Cataclysm's quest objectives open only that Cataclysm's boss, each boss is fought in its own arena in any order
the player unlocks them, and the run is won when every active Cataclysm's boss is dead. `docs/Cataclysm_GDD_v2.md`,
"How many Cataclysms must be finished to unlock the Cataclysm dungeon", and `docs/DECISIONS.md`, 2026-12-06.

The owner's lean in #3037 was "1 boss room with an intense boss fight. Or in the
case of multiple cataclysms, 1 floor per boss", with dungeons beaten or consumed
giving "the boss health/damage/etc. Maybe a different stat based on what type of
dungeon contributed." This proposal is that lean with the details filled in.

## The owner's rulings, 2026-12-02

Relayed by the coordinating session. **The owner's answers below are the labels
of the options the owner chose, and the coordinating session wrote those labels;
they are not the owner's own words.** "(Rec.)" marks the option the coordinating
session recommended. The coordinating session's own rulings are marked as its
own.

| Question | Ruling |
|---|---|
| Keep today's campaign win rate, or keep the 16% to 21% death at a tier's ceiling? | Owner: **"Keep today's win rate"**. The "Final Fight Is Never Safe" band of 16% to 21% is replaced: a player at the tier's ceiling now dies in about a third of attempts at tier 1, and more at higher tiers (the tuned figures below) |
| How many arenas? | Owner: **"One per active Cataclysm (Rec.)"**. Eight at tier 8 |
| When to build the lost-run path (#3034)? | Owner: **"With the boss room (Rec.)"**. Not before |
| Loot, once the floors are gone | Owner: **"Bosses drop more (Rec.)"**. Measured and proposed in "What the 100 to 150 floors drop today" below |
| Cow Level | Coordinating session: **makes the boss richer, not harder**, as proposed |
| Leaving between arenas | Coordinating session: **the door seals at the first arena**, as proposed |
| The ceiling death at high tiers (about 32% at tier 1, 50% at tier 4, 71% at tier 8) | Owner: **"Yes, acceptable"**. Those were the figures at M = 27; at the M = 30 ruled on 2026-12-04 they are 36%, 52% and 72% |
| The first hoard proposal (75 Masterful items at tier 1, and so on) | Owner: **"Fewer, better items"**: cut the count, and raise rarity or add guaranteed upgrades instead. Coordinating session: about 5 to 8 items of the tier's best rarity at tier 1, at least one a guaranteed upgrade over what the player wears, scaled so the value is comparable. Revised below |
| The final arena's constant | Coordinating session, 2026-12-02: M = 27, labelled a judgement: it held the fully invested Explorer's tier 1 win rate. **Replaced 2026-12-04 by the coordinating session, under the owner's delegation of numbers: M = 30.** Both were measured on that day's development; 30 keeps the no-tree tier 1 win rate within the measurement's noise of today's and keeps wins falling at every tier, and 27 raises the no-tree rate 5.2 points. Figures in "How hard the fight is" below |
| The owner's save | Owner, 2026-12-04: **"alright, I wont start the cataclysm dungeon right now then. I'd rather wait for the new boss fight. Hopefully you can preserve my save with that change"**. Coordinating session: the build that carries the boss rooms must load the owner's current save, with no save version raised. Section "The owner's save" below |
| Who is the Demonic Cataclysm's boss | Owner, 2026-12-04: **"I have that "Psyker" enemy that I think we should use for the demonic cataclysm boss"**. The fight is proposed separately in `docs/Proposal_Psyker_Boss_Fight.md`, which waits on the owner's answers |
| Gold in the hoard | Coordinating session: **none**, because the run ends at the fight |

**What "keep today's win rate" gives up, stated plainly.** Today a player at the
very top of their tier dies in one Cataclysm dungeon attempt in five or six. With
the tuned constants below, that player dies in 36% of attempts at tier 1 and in
72% at tier 8 against the earned boss, because every extra arena adds risk and
the earlier arenas had to be made harder to keep the tier ladder falling. The
ceiling player is a measuring point, not a common player: most of the time a
player is below the ceiling, and for them the campaign win rates below are what
they meet.

## What exists today

### The design (`docs/Cataclysm_GDD_v2.md`)

- **The earned Cataclysm dungeon** opens when the quest objectives of half the
  active Cataclysms are met, rounded up (section "How many Cataclysms must be
  finished to unlock the Cataclysm dungeon"). It stands on no city, never
  resolves, is 100 to 150 floors deep, and grows by one floor for every
  ordinary dungeon defeated, before it opens and after (Dungeon Basics bullet
  beginning "Every **ordinary** dungeon defeated adds one floor"; the Dungeon
  Types table's Cataclysm row).
  **Replaced 2026-12-06, not yet built:** each Cataclysm's own objectives open only its own boss; see the note under
  "The recommendation in one paragraph".
- **The Last Stand** (section "Last Stand"): when a clear path opens to the
  capital, the Cataclysm boss dungeon moves there and every dungeon still on
  the map is absorbed into it as extra floors; it takes a flat bonus of floors,
  five more per absorbed dungeon, four more per city already lost, a power
  increase per city lost, and from tier 2 a depth limit (110 floors at tier 2
  rising to 250 at tier 8). It takes none of the earned growth.
- **The run-failure rule**: "Dying in the Cataclysm boss dungeon ends the run.
  There is no retry." (section "The Final Fight Is Never Safe, and That Is
  Deliberate"), and "Dying in the Last Stand dungeon ends the run." (section
  "Last Stand"). The same section states the design target: **a player at the
  ceiling of their tier loses between one Cataclysm dungeon run in six and one
  in five, 16% to 21%**, measured at 125 floors.

### The game (C++), as read on 2026-12-02

| What | Where | What it does now |
|---|---|---|
| Floor roll 100 to 150 | `game/Source/CataclysmEmpire/Empire/CataclysmSurge.cpp` lines 651-663 (`SpecFor`) and 1054-1103 (`MakeCataclysmDungeon`) | `Floors = RandRange(100, 150)`, `WalkDays = Floors x DaysPerFloor`, `CityId = INDEX_NONE`, `Bosses = 1` |
| +1 floor per ordinary dungeon | `CataclysmSurge.h` line 1579 `CataclysmFloorsPerOrdinaryDungeon = 1`; `CataclysmEmpireRun.cpp` lines 439-457 (`CataclysmDungeonFloorsNow`), 513-535 (`DeepenCataclysmDungeon`), called from `ClearDungeon` 1976-1983 | Recomputes depth and walk on every ordinary clear |
| Unlock at half | `CataclysmEmpireRun.cpp` lines 416-433 and 468-511 (`OpenCataclysmDungeonIfEarned`); `CataclysmRoster.cpp` line 192 | As designed |
| Boss on the last floor | `game/Source/Cataclysm/Dungeon/CataclysmFloorBrief.cpp` 96-137 (`BossAtTheExit`); `CataclysmFloorPopulation.cpp` 265-279; `CataclysmDungeonGameMode.cpp` 5605-5620 (`PopulationRungFor` gives the Gatekeeper `CataclysmBossRung = 5`) | The Gatekeeper at the Cataclysm Boss rung on the last floor |
| **A death in the Cataclysm dungeon** | `CataclysmDungeonGameMode.cpp` lines 26772-26780 (`EndTheDungeonForADeath` returns early for `ECataclysmDungeonType::Cataclysm`); `CataclysmPlayerCharacter.cpp` 2503-2511 (`PlaceAtEntrance`) | **Puts the player back at the start of the floor; the run continues.** Pinned on purpose by `Cataclysm.Travel.ADeathInTheCataclysmsOwnDungeonStandsThePlayerBackUpInside` (`CataclysmSaveLoadTests.cpp` line 11919); `CataclysmEmpireRun.h` lines 818-819 say "A DEATH IN THE CATACLYSM BOSS DUNGEON DOES NOT END IT" |
| **A lost run** | `CataclysmEmpireRun.cpp` lines 352-355 (`IsLost()` = Pillar exposed) | **Nothing ends a run as lost in the game** (true on 2026-12-02; slice S5 built the loss on 2026-12-04). `IsLost()` is read only by a map label. There is a path for a won run (`UCataclysmGameInstance::BeginTheRunAfterAWin`, `CataclysmGameInstance.cpp` line 132) and none for a lost one |
| **The Last Stand** | not found | **Not built in the game.** Only its trigger condition exists (`IsPillarExposed`, `CataclysmEmpireMap.h` lines 1067-1077) and comments naming issue #43 |

### The simulation (`sim/cataclysm_sim`)

- Depth: `config.py` line 1294 (`DungeonSpec((100, 150), ...)`), line 1214
  `cataclysm_floors_per_dungeon_cleared = 1`; `engine.py` `_maybe_open_cataclysm`
  and `_deepen_cataclysm` (lines 2253-2348).
- Last Stand: `config.py` lines 1162-1197 (`last_stand_floor_bonus = 25`,
  `last_stand_floors_per_absorbed = 5`, `last_stand_floors_per_fallen_city = 4`,
  `last_stand_power_per_fallen_city = 0.05`, the depth limits by tier);
  `engine.py` `_open_last_stand` (lines 2013-2236).
- **A death in the Cataclysm dungeon or the Last Stand ends the run** in the
  simulation: `engine.py` lines 1934-1938. The simulation already models the
  rule the game is missing.
- The fight's death chance: `combat.py` `death_chance` (lines 74-139). It is the
  chance of dying on seven sampled floors, each weighted by a seventh of the
  depth at a per-floor risk of 0.010 (`config.py` line 941), times the chance of
  dying to the last-floor boss at 0.010 x 6.0 (`boss_risk_multiplier`, line 942)
  x the extra damage Overwhelm causes.

**Measured 2026-12-02 with that function** (scratch script, not committed), a
player at their tier's maximum Power Score, a 125-floor dungeon:

| Tier | Death chance, whole dungeon | Death chance, the boss alone |
|---|---|---|
| 1 | 16.7% | 5.0% |
| 4 | 19.6% | 5.6% |
| 8 | 20.2% | 5.8% |

**So about seven tenths of today's run-ending risk at the ceiling is the walk,
not the boss.** A boss room that kept today's boss and today's constants would
cut the ceiling death chance to about 5%. Today's formula also cannot make a
single boss deadlier than 10%, whatever its score: Overwhelm stops at 50%, so the
boss term stops at 0.010 x 6.0 x 1.67 = 10%. The boss room needs its own
constant.

**How small the earned growth is today.** Over 1,000 simulated campaigns at tier
1 (no empire tree, the `triage` play policy, simulation defaults), the earned
dungeon was 133.9 floors on average, of which **9.0 came from ordinary dungeons
defeated** (median 8, 10th to 90th percentile 2 to 18). At tier 2 it was 4.5 of
130.0. On the last floor each extra floor adds 0.5 + 0.6 x tier points to the
boss's Enemy Score (the formula's procedural and depth-tension terms), which is
0.3% to 0.4% of a tier width. The growth a player earns is about one floor in
fifteen and is not visible in the fight.

## What shipped games do, and what each source settles

**Which sources the owner wants.** The owner, relayed by the coordinating
session on 2026-12-02, verbatim: "it should definitely research poe2 end game
bosses, they're incredible. I just meant don't use the ascendancy dungeons or d4
capstone dungeons as examples becauase they're bad. But the poe2 boss fights are
the best in the business". So Path of Exile 2's endgame (pinnacle) boss fights
are the primary source here, and Path of Exile 2's ascendancy trials and Diablo
IV's capstone dungeons are not used.

| Game | What it does | Source, and how it was read | What it settles here |
|---|---|---|---|
| **Path of Exile 2, the pinnacle bosses** | Each endgame mechanic ends in one boss fought in its own arena, reached by collecting that mechanic's fragments and placing them in a device: "Place them into the Realmgate to travel to a Breach Domain." The final pinnacle, the Arbiter of Ash, needs one fragment from each of three Citadel bosses: "Collect 1 of each and travel to the The Burning Monolith". **A boss is made harder by feeding it more of what the player collected**: "Atlas Mechanics Scale up to Difficulty Level 3 by using more of the mechanic respective Splinters in the Realmgate", and the higher levels bring "Enhanced Boss Abilities", "Increased Rarity of Items" and "Additional Unique Items". | maxroll.gg, `poe2/resources/pinnacle-bosses` (marked Early Access, updated 2025-09-11), read 2026-12-02 | **The primary precedent.** A run's end is one arena fight, not a long dungeon; the unlock is assembled from earlier fights (as this game's half-the-quests rule already is); and **what the player brings to the fight raises both the boss's difficulty and its reward**, which is the shape of the contributions below. It also says the extra difficulty arrives as stronger abilities, not only as bigger numbers, which is why Horde and Volatile contributions below add to what the boss does |
| Path of Exile 2, Xesht, We That Are One | Two phases: "After reaching about half HP, Xesht stops in place with a voice line ... indicating his transition to phase 2", and "From now on, Xesht can use his Arm Smashes". At higher difficulty the same attack comes in greater number: "scaling up to 4 portals at difficulty 4". | maxroll.gg, `poe2/bosses/xesht`, read 2026-12-02 | An intense single fight is built from a phase change at a health threshold, and difficulty can add more copies of an attack. Supports a phase change in every Cataclysm boss, and the count-based contributions (Horde, Volatile) |
| Path of Exile 2, what a death costs in a pinnacle fight | **Not established.** One guide site says a death ends the fight and the fragments are lost; it looked unreliable and was not read in full. maxroll's page does not say. A PC Gamer article's headline says the developers keep the endgame's severity because "the whole death actually mattering thing is actually important", but its body could not be retrieved. | Search results only | Not relied on for the run-failure rule. Listed so the next reader knows it was looked for |
| Path of Exile (1), the Maven's Invitations | The Maven "witnessed" bosses the player beat; an invitation then sets the player against those witnessed bosses together. The Atlas invitation holds "all of the 10 Map Bosses The Maven witnessed altogether"; endgame invitations face their bosses "simultaneously". | maxroll.gg, `poe/resources/mavens-invitations`, read 2026-12-02 | **The closest precedent for the owner's lean: the final fight is assembled from what the player did earlier.** It supports tying each contribution to the specific thing defeated |
| Slay the Spire (1), the keys and the Corrupt Heart | Three keys, each costing the player something (the Ruby key "instead of Smith or Rest"; the Sapphire key "instead of the Relic in the chest"), open a short last act ending in one boss. The Heart has 750 HP and Invincible 300: "Can only lose X more HP this turn." | slaythespire.wiki.gg, pages `Keys` and `Corrupt_Heart`, read 2026-12-02 | **A run's last act can be a short sequence of fights rather than a long walk**, and the unlock can be a set of choices made earlier. The damage cap shows an intense single fight is made by its rules, not only by its numbers |
| Risk of Rain 2, Mithrix | The final boss fight has four phases; in the fourth "he starts by stealing all players' and their allies' items", and "Damaging him will release the items." | riskofrain2.wiki.gg, page `Mithrix`, read 2026-12-02 (the first 40,000 characters, which hold the whole encounter section) | **A final boss can be built from phases**, and the run's own history can change the fight. Supports keeping the Gatekeeper's phases as the core of the fight |
| Last Epoch, Monolith corruption | Corruption rises as echoes are cleared and raises enemy health and damage. Community posts give about 0.5% more of each per point; no official formula was found. | forum.lastepoch.com threads found by search on 2026-12-02; **a community figure, not the developer's** | Accumulated clears raising boss health and damage by a small fixed step each is a shipped shape. It does not settle the size of the step |
| Hades, Extreme Measures; FTL, the Rebel Flagship | Search summaries say Extreme Measures changes each boss encounter (Megaera gains her sisters) rather than only its numbers, and that the Flagship fight has three phases. | **The wiki pages could not be read** (hades.fandom.com refused, hades.wiki.gg page missing, ftl.wiki.gg refused). Search summaries only | Not relied on. Listed so the next reader does not repeat the attempt |

Also tried and **not readable** on 2026-12-02: poe2wiki.net's Arbiter of Ash page
(bot protection), mobalytics.gg's uber Arbiter guide (refused), and PC Gamer's
Dawn of the Hunt endgame article (no article text returned).

**What the research settles:** that a run can end in one arena fight, or a short
sequence of them, instead of a long dungeon (Path of Exile 2's pinnacle bosses,
Slay the Spire); that the final fight can be built from what the player defeated
(the Arbiter of Ash's three fragments, the Maven); that what the player brings
to a boss can raise both its difficulty and its reward, partly as stronger
abilities (Path of Exile 2's difficulty levels); that small per-clear increases
to health and damage are a shipped shape (Last Epoch); and that the intensity of
a single fight comes from phases and rules as much as numbers (Xesht, Mithrix,
the Heart).

**What it does not settle, and is this game's own judgement:** which statistic
each sub-type raises, the size of a contribution, how many contributions make an
ability level, how many arenas a tier 8 run fights, and how the run's risk is
split between arenas. Those are labelled as judgements below.

## The fight

1. **One arena per active Cataclysm** (1 at tier 1, rising to 8 at tier 8).
   Each arena is one room, not a floor to walk: the player enters, the boss is
   there, and the door seals until one of them dies. **Judgement.**
2. **The order: oldest Cataclysm first, the newest last (replaced by the project owner on 2026-12-06: any
   order the player unlocks them).** The newest is the
   one that sends the Cataclysm dungeon today (`OpenCataclysmDungeonIfEarned`
   stamps it; the simulation's `active_types[-1]`). Its boss is at the
   Cataclysm Boss rung, as the Gatekeeper is today; the bosses before it are at
   the Boss rung. **Judgement.**
   **Replaced 2026-12-06 by the project owner, not yet built:** there is no order; each arena is opened by its
   Cataclysm's objectives and fought on its own. See the note under "The recommendation in one paragraph".
3. **Between arenas the player keeps their health and potion charges** and
   cannot leave to the capital. Potion slots already refill on kills (11 charges
   for a Boss kill), so no new potion rule is needed. Slay the Spire's last act
   puts a fight before the Heart with no rest between them; this is that shape.
   **Judgement.**
4. **Who the bosses are.** Only Demonic has a Cataclysm Boss today (the
   Gatekeeper, whose "real threat is its phases", Gatekeeper row of the
   creature table). Until Death and War have their own, the Gatekeeper stands
   in for them and belongs to the Cataclysm it stands in for (damage type and
   modifier column), as the seven Demonic creatures already do for Death and
   War (the paragraph beginning "An enemy draws its modifiers from its own
   Cataclysm's column"). Each Cataclysm's own boss is later work, one issue per
   Cataclysm. **Demonic's is decided: the owner chose the Psyker on 2026-12-04**,
   and it replaces the Gatekeeper in the Demonic arena only; the Gatekeeper stays
   the ordinary floor boss and the stand-in for Death and War. Its fight is
   proposed in `docs/Proposal_Psyker_Boss_Fight.md`.
5. **Every boss has at least one phase change, at half its health**, after which
   it adds an attack, as Path of Exile 2's Xesht does at 50%. The Gatekeeper
   already fights in phases. **Judgement, from that source.** **The transition
   between phases is not built:** the design gives the Gatekeeper a channel of
   about 2 seconds at 90% reduced damage taken when it changes phase, and the
   code's `RefreshPhase` (`CataclysmEnemyCharacter.h`) only writes a log line.
   It is built in slice S4 below, because the Psyker's phase changes need the
   same code.
6. **Time.** The walk is whatever `_walk_days` gives for the arena count, and
   no rule is built around it. The owner ruled on 2026-12-04, verbatim:
   "the day count for a cataclysm dungeon doesn't matter. Either you beat it and move to the next tier, or you lose and have to restart that tier". UNTIL 2026-12-04 THIS SAID one day per
   arena, and that upgrades that shorten walks do not apply.
7. **The reward stays.** The last boss still drops one piece of the next tier's
   best (the paragraph beginning "THE CATACLYSM BOSS ALWAYS DROPS ONE PIECE OF
   THE NEXT TIER'S BEST"). Removing 100 to 150 floors removes the loot those
   floors dropped; see open question 4.

## How each contribution changes the boss

**Every ordinary dungeon defeated is one contribution** (Quest dungeons and
retaken Fallen Cities still do not count, as today). **It goes to the boss of
the Cataclysm that sent the dungeon** (every dungeon records its sender: the
simulation's `Dungeon.source`, and the creature rule already makes a dungeon's
creatures belong to its sender). **Its sub-type decides the statistic it
raises.**

**Each contribution is sized to be worth +2% of danger (proposal)**, where
danger is read as the boss's health times its damage, the two things that set
how long a fight lasts and how much the player takes during it. A contribution
that raises only health therefore raises it by 2%. The size is a proposal; the
shape (the same size for every kind, a different form) is the point.

| Sub-type of the defeated dungeon | What one contribution does to its Cataclysm's boss (all proposals) | Why this statistic |
|---|---|---|
| Elite ("Every floor ends with a boss fight") | +2% maximum health | A dungeon of bosses makes a tougher boss |
| Sacrificial (double modifiers, materials sacrificed) | +2% damage | Power bought at a cost |
| Timed (a time limit; speed rewarded) | +2% attack and cast speed | Speed for speed |
| Siege (wears down a city's walls) | +4% armour (judged about equal to +2% health against a player with no armour penetration; to be measured) | Walls; the player's armour penetration is the answer, which gives a build a reason to carry it |
| Horde (floors are waves) | The boss calls one more creature per call for every 4 Horde contributions; a boss that calls nothing takes +2% health instead | A horde makes the boss's adds a horde |
| Volatile (modifiers change every floor) | One more enemy modifier for every 4 Volatile contributions, drawn from its Cataclysm's column and the Generic one | Volatility becomes a modifier |
| Cow Level (loot) | **No strength. +10% item quantity from that boss.** | The one contribution that makes the fight richer, not harder. **Judgement; open question 3** |

**Ability levels, from Path of Exile 2's difficulty levels (proposal).** Every
5 contributions to one boss, of any sub-type, raise it one ability level, up to
4. Each level strengthens one of that boss's attacks: more projectiles, a larger
area, or a shorter time between uses, chosen when the boss's attacks are
designed. This is on top of the statistic each contribution raises. At today's
average of 9 contributions at tier 1 (below), a tier 1 boss would usually meet
the player at level 1, and a player who cleared 20 dungeons would meet level 4.
The numbers 5 and 4 are proposals; the shape is the source's.

**Every contribution also adds +2% item quantity to its boss's drops
(proposal)**, so a boss made harder by the player's own clearing is also worth
more. The design keeps depth and reward on one axis ("Depth and reward are the
same axis", `CLAUDE.md`); with no floors, the contributions are that axis.

**The player can see it before entering.** The boss marker on the empire map
lists each arena's boss and what it has taken: for example "Gatekeeper (Death):
health +14% from 7 Elite dungeons, damage +6% from 3 Sacrificial dungeons".
Without that the contributions are invisible, which is today's problem.

## The Last Stand

When a clear path opens to the capital the Cataclysm dungeon moves to the Pillar,
as designed today, and becomes the same arena sequence. The Last Stand's
existing terms become contributions instead of floors, at the same counts:

| Today (floors) | Proposed (contributions) |
|---|---|
| +25 floors, flat | 25 contributions spread evenly over the arenas, raising health and damage equally (+1% each per contribution) |
| +5 floors per dungeon absorbed | 5 contributions of that dungeon's sub-type, to its sender's boss |
| +4 floors per city already lost | 4 contributions per city, spread as the flat 25 are |
| Power x (1 + 0.05 x cities lost) | Unchanged |
| Depth limit 110 to 250 floors from tier 2 | **A contribution limit by tier, measured** (below): 10, 20, 25 at tiers 2 to 4 (the old floor limit less 100), and 28, 44, 60, 75 at tiers 5 to 8 (half of that). None at tier 1, which had no floor limit |
| Takes none of the earned growth | Unchanged |

The game has no Last Stand yet (issue #43), so this is the shape it would be
built in, not a change to built code.

## The run-failure rule (#3034)

**A death in any arena of the Cataclysm dungeon, or of the Last Stand, ends the
run as failed.** It is the design today ("It is one run in five, not one attempt
in five ... There is no retry") and the simulation already does it (`engine.py`
lines 1934-1938). **The owner ruled on 2026-12-02 that it is built with the boss
room, not before** ("With the boss room (Rec.)").

**What the game is missing is larger than one line.** No code ends a run as
lost: there is no counterpart of `BeginTheRunAfterAWin` for a loss, and the
capital falling does not end a run either. So the boss-room build needs:

1. A lost-run path: the run's empire is discarded and the next run begins at the
   same tier against the same Cataclysms (section "Ending a Run").
2. `EndTheDungeonForADeath` (`CataclysmDungeonGameMode.cpp` lines 26772-26780)
   calls it for a Cataclysm-type dungeon instead of returning early, and the
   test `Cataclysm.Travel.ADeathInTheCataclysmsOwnDungeonStandsThePlayerBackUpInside`
   is replaced by one that finds the run ended.
3. The capital falling (the Last Stand's trigger) is #43's.

## The owner's save

**The owner, 2026-12-04, verbatim:** "alright, I wont start the cataclysm dungeon right now then. I'd rather wait for
the new boss fight. Hopefully you can preserve my save with that change". The owner's run already holds an earned
Cataclysm dungeon in today's shape, many floors deep, which they have not entered. The coordinating session ruled the
requirements below the same day.

1. **No save version is raised by the boss-room build.** Migrations between save versions were removed on
   2026-11-27 (#2928; `docs/DECISIONS.md`, "Saves: only the current version is read"), and a save of an older
   version is refused outright, so raising the version is the one change that
   certainly loses the owner's save. New fields are added the way the War Cataclysm's minions-on-load and
   auras-on-load work adds them: a field missing from a file keeps its default.
2. **An old-shape Cataclysm dungeon record becomes the new shape when it loads.** A record written by today's game
   (a floor count and a walk, no arenas) is turned into what the ruled design says exists: one arena per active
   Cataclysm, the newest last; the walk is whatever `_walk_days` gives for the arena count (the owner, 2026-12-04,
   verbatim: "the day count for a cataclysm dungeon doesn't matter. Either you beat it and move to the next tier, or you lose and have to restart that tier"). It is converted once, on load, and saved in the new
   shape after.
   **Open since 2026-12-06:** "the newest last" assumes the sequence the owner replaced that day, so how an
   old-shape record converts to separate arenas is not settled.
   **How its contributions are counted is a proposal:** the floors the record gained from ordinary dungeons defeated
   (its depth above the roll) are not recorded by sender or sub-type today, so they cannot be given back to the boss
   that earned them. Proposed: the run's own count of ordinary dungeons defeated, if the save holds one, spread evenly
   over the arenas; otherwise none.
3. **Tests in slice S2:** a record written the old way loads as the new shape; a record written the new way loads
   and saves again unchanged.
4. **Before the slice S1 and S2 pull request merges, the coordinating session loads a copy of the owner's real save
   in the new build**, never the original file. That step is part of that slice's build window. No session other than
   the coordinating session touches the owner's save files.

## How hard the fight is: the tuned constants

### The model

`sim/analyse_boss_room.py` replaces, for Cataclysm-type dungeons only, the
simulation's death chance and walk; everything else is the shipped engine. Each
arena's death chance is `min(0.95, 0.01 x M x (D - 1))`, where `D` is today's
Overwhelm damage multiplier against the last-floor boss of a 125-floor Cataclysm
dungeon times 1.02 per contribution (the contributions spread evenly over the
arenas), and `M` is the arena's risk constant. **In this measurement the walk
was one day per arena.** The shipped walk is whatever `_walk_days` gives for
the arena count, because the owner ruled on 2026-12-04, verbatim: "the day count for a cataclysm dungeon doesn't matter. Either you beat it and move to the next tier, or you lose and have to restart that tier".
**The model cannot tell health from damage from armour; it sees only the size of
each contribution.** Its figures are for the size of the fight, not for the
sub-type table.

### Why the constants had to change: what was measured before the ruling

About seven tenths of today's run-ending risk at a tier's ceiling is the walk, not
the boss (the table under "The simulation" above). So one constant cannot keep
both today's campaign win rate and the 16% to 21% ceiling band. Measured before
the ruling, on `1e6cf2168`, tier 1, no tree, `triage`, 1,000 campaigns: **today 40.0% won; boss
room with M = 16, 67.4% (ceiling death 19%); with M = 30, 41.6% (ceiling death
36%)**. The owner chose today's win rate.

The first translation of the Last Stand (limits of the old floor limit less 100
at every tier, earlier arenas at M = 1.5) made the high tiers far easier:
Explorer, 500 campaigns, tier 4 from 17.6% won to 35.4% at M = 30, tier 8 from
1.8% to 10.4%. That broke the ladder the owner ruled on 2026-10-30.

### The tuned constants (proposal, measured)

| Constant | Value |
|---|---|
| Final arena risk M | **30** at every tier (27 until 2026-12-04) |
| Earlier arenas' risk | **25 at tier 2** (one earlier arena), **15 at tiers 3 to 8** |
| Danger per contribution | +2% |
| Last Stand contribution limit | 10, 20, 25, 28, 44, 60, 75 at tiers 2 to 8; none at tier 1 |
| Walk | 1 day per arena in this measurement; shipped, whatever `_walk_days` gives for the arena count (the owner, 2026-12-04, verbatim: "the day count for a cataclysm dungeon doesn't matter. Either you beat it and move to the next tier, or you lose and have to restart that tier") |

**Measured 2026-12-04 on `ad2175131`**, the 2026-10-30 ladder's world
(`analyse_surge_cadence.py`'s settings at the shipped cadence: 12 opening
dungeons then 8 every 90 days, escalation 0.10, crafts of 12 days for 0.04), the
Explorer as designed, the `chase_quests` policy, the bottom of each tier
(`power_start_frac` 0.0), 1,000 campaigns for each column, both values of M run
on the same engine (the "today" column is identical in both runs):

| Tier | Today: won | Boss rooms, M = 30: won | Boss rooms, M = 27: won | Of which through the Last Stand (today / M = 30 / M = 27) |
|---|---|---|---|---|
| 1 | 50.3% | 40.3% | 46.3% | 1.6% / 1.0% / 1.0% |
| 2 | 40.7% | 36.5% | 40.5% | 5.8% / 3.4% / 3.8% |
| 3 | 25.9% | 20.7% | 22.9% | 18.8% / 12.3% / 14.0% |
| 4 | 24.0% | 18.3% | 20.8% | 19.8% / 13.5% / 15.6% |
| 5 | 11.2% | 9.9% | 11.1% | 11.2% / 9.8% / 11.0% |
| 6 | 6.2% | 5.7% | 6.6% | 6.2% / 5.7% / 6.6% |
| 7 | 3.5% | 3.1% | 3.8% | 3.5% / 3.1% / 3.8% |
| 8 | 2.2% | 2.1% | 2.5% | 2.2% / 2.1% / 2.5% |

**What the table says.** With the boss rooms at M = 30, wins fall at every step
from tier 1 to tier 8, and tier 8 is won 2.1% of the time: both parts of the
2026-10-30 ruling hold, as they do today. M = 27 also falls at every step. With
1,000 campaigns a figure near 40% is known to about plus or minus 3 points and
one near 5% to about 1.4, so the steps from tier 5 to tier 8 are inside the
noise, as they were on 2026-10-30.

**The no-tree player under `triage` at tier 1** (the setting the owner's
"keep today's win rate" was shown on), 1,000 campaigns: **today 29.8%, boss
rooms 31.5% at M = 30 and 35.0% at M = 27.** One standard error at these rates
is about 1.4 points, so M = 30 is within about 1.2 standard errors of today and
M = 27 is 5.2 points above it. **Today's figure is no longer the 40.0% this
document gave on 2026-12-02**, measured at `1e6cf2168`; four merges since then
moved it (section "What moved between 2026-12-02 and 2026-12-04" below).

**A change from the 2026-12-02 proposal, stated plainly: the fully invested
Explorer at the bottom of tier 1 now wins 40.3% with the boss rooms, against
50.3% today.** On 2026-12-02 M = 27 held that figure (46.3% against 47.8%). At
M = 30 it falls 10 points; tiers 5 to 8 move by about a point or less. That is
the price of keeping the no-tree player's rate, and the coordinating session is
telling the owner of it.

**What a player at the tier's ceiling meets** (the earned boss, 9 contributions
at tier 1 and 4 above), at M = 30: death 36.0%, 43.0%, 44.6%, 52.2%, 57.7%,
62.9%, 68.3%, 71.9% at tiers 1 to 8 (at M = 27: 32.4%, 40.6%, 42.4%, 50.2%,
56.0%, 61.4%, 67.0%, 70.7%, the figures the owner accepted). This is the cost of
"keep today's win rate" with one arena per active Cataclysm. At tiers 5 to 8
the earned boss is rarely the ending: at M = 30, 9.8 of tier 5's 9.9 points of
wins and all of tiers 6 to 8's go through the Last Stand.

**Why the campaigns change length.** Today the earned dungeon costs about 134
days to walk with no tree, and the empire falls apart during it: 29.9% of those
no-tree tier 1 campaigns reach the Last Stand. With boss rooms a no-tree tier 1
campaign ends about 130 days sooner and loses 11 fewer cities (measured before
the ruling at M = 16; the walk does not depend on M).

**How to repeat it:** from `sim/`,
`CATACLYSM_BOSS_ROOM_TRIALS=1000 python -u analyse_boss_room.py` prints the
M = 30 columns, the Last Stand shares, the ceiling figures, the no-tree figure
and whether wins fall at every tier; `CATACLYSM_BOSS_ROOM_FINAL_RISK=27` in
front of it gives the M = 27 columns.

## What the 100 to 150 floors drop today, and what the bosses should drop

**The owner ruled on 2026-12-02: "Bosses drop more (Rec.)".**

**Measured 2026-12-04 by `sim/analyse_boss_room_loot.py`** (committed, with
tests in `sim/tests/test_analysis_scripts.py`; run it from `sim/` with
`python analyse_boss_room_loot.py`). Every figure is an expected value from the
simulation's own tables, so the report is the same on every run. A floor holds
**258 creatures**, the design document's "a tier 1 floor of about 258 creatures"
(the paragraph beginning "The gear column was halved on 2026-11-24"). Their
rarities follow **today's spawn weights** (`enemy_stats.SPAWN_WEIGHTS`: Common
0.59, Elite 0.2, Legendary 0.15, Herald 0.06, Boss 0; no creature rolls the Boss
rung since issue #3047). Each kill drops its rarity's expected gear count
(`ENEMY_GEAR_DROPS`) at its rarity's magic find (`ENEMY_MAGIC_FIND`), with the
tier's rarity distribution (`loot.rarity_distribution`). Loot quantity 100, no
player magic find, 125 floors. **The owner's logs show about 45% of a floor's
creatures killed** (68 to 139 deaths a floor in ordinary dungeons).

| Tier | Gear from 125 floors, every creature killed | Of which the tier's highest droppable rarity | That rarity at 45% killed | The Cataclysm Boss's own 6 drops, that rarity | The boss's next-tier piece |
|---|---|---|---|---|---|
| 1 | 7,488 | Masterful 165.1 | 74.3 | 0.32 | Legendary |
| 2 | 7,488 | Legendary 24.7 | 11.1 | 0.06 | Mythical |
| 3 | 7,488 | Mythical 6.1 | 2.7 | 0.02 | Ascendant |
| 4 | 7,488 | Ascendant 1.6 | 0.7 | 0.01 | Cataclysmic |
| 5 | 7,488 | Cataclysmic 0.4 | 0.2 | 0.00 | Cataclysmic |
| 6 | 7,488 | Cataclysmic 0.8 | 0.4 | 0.00 | Cataclysmic |
| 7 | 7,488 | Cataclysmic 1.5 | 0.7 | 0.01 | Cataclysmic |
| 8 | 7,488 | Cataclysmic 1.4 | 0.6 | 0.01 | Cataclysmic |

Crafting materials: 3,744 from 125 floors with every creature killed, 1,685 at
45% (`ENEMY_MATERIAL_DROPS`, the same mix). Gold was not measured: the
coordinating session ruled that the hoard holds none.

**The guaranteed items a placed Boss pays since #3089 do not apply here.** The
Cataclysm Boss is a different rung from the Boss rung those items belong to, and
no floor of today's Cataclysm dungeon but the last holds a placed boss.

**What the table says.** The floors drop about a thousand times the boss's
items, almost all at the bottom rarities. Matching the count is not workable
(thousands of items from one kill). What the floors give that a player keeps is
their top rarity: about 74 Masterful items at tier 1, 11 Legendary at tier 2, 3
Mythical at tier 3, and less than one item a run above that.

### The hoard, revised after "Fewer, better items" (proposal)

**The last arena's boss drops a hoard of a few items of the tier's best
droppable rarity, some of them guaranteed upgrades, on top of its ordinary drops
and its next-tier piece, and 1,685 crafting materials (the floors' at 45%; not
part of the "Fewer, better items" ruling, which was about items, so unchanged in
rule; the figure was 1,580 on 2026-12-02, when the floor was taken as 236
creatures).
No gold:** the run ends at the fight.

**How value is compared.** By the merchant's price ladder (section VI, "The
merchant buys a carried piece of gear for gold"): Everyday 1/16 of a pile,
doubling with each rarity rung to Cataclysmic 8, so one item of a rung is worth
two of the rung below. The floors' items of the tier's two highest droppable
rarities, at the 45% kill share, are counted below in items of the tier's best
rarity by that ladder.

| Tier | Best droppable rarity | Floors' top two rarities at 45%, in best-rarity items | Hoard: items of the best rarity | Of which guaranteed upgrades | Hoard against the floors |
|---|---|---|---|---|---|
| 1 | Masterful | 211.6 | **8** | **3** | 4% |
| 2 | Legendary | 106.7 | **8** | **3** | 8% |
| 3 | Mythical | 12.6 | **8** | **2** | 64% |
| 4 | Ascendant | 3.3 | **3** (4 on 2026-12-02) | **1** | 92% |
| 5 | Cataclysmic | 0.9 | **1** | **1** | 117% |
| 6 | Cataclysmic | 1.6 | **2** | **1** | 125% |
| 7 | Cataclysmic | 1.8 | **2** | **1** | 110% |
| 8 | Cataclysmic | 1.7 | **2** | **1** | 117% |

The hoard count is the value column rounded, at least 1 and at most 8
(`hoard_size` in the script). **Tier 4's hoard falls from 4 to 3**: its value
was 3.5 on 2026-12-02 and is 3.3 now, because today's spawn mix has no Boss-rung
creatures (on the mix before #3047 the script gives 3.8). Every other tier's
count is unchanged. The script reproduces the 2026-12-02 values (207.5, 105.9,
12.9, 3.5) when given that day's 236 creatures and spawn mix, which is how the
method was checked against the scratch script it replaces.

**What the table says.** From tier 4 up the hoard pays about what the floors'
best items paid, in one to three items. At tiers 1 and 2 it cannot: the floors'
value there is about a hundred to two hundred of the tier's best items, nearly
all of them pieces a player sells, and eight items hold 4% to 8% of it. **That
is the owner's "Fewer, better items" taken as asked**, and the guaranteed
upgrades are what replace the rest: at tier 1, three of the eight are certain to
beat what the player wears. The coordinating session's "about 5 to 8 at tier 1"
is met at its top end for that reason. **Judgement:** value matched where it can
be, the count held at 8 where it cannot.

**A guaranteed upgrade (proposal):** an item rolled for one of the player's
slots whose worn piece is of a lower rarity than the hoard's; where every slot
already holds that rarity or better, for the slot whose worn piece has the
lowest Power Score, rolled until it beats that piece's Power Score (at most ten
rolls, then the best of them). The remaining hoard items are rolled as any drop
is, at the hoard's rarity.

**Corrected 2026-12-04 (slice S6): that rule cannot work.** What a piece rolled
does not enter its Power Score, and every drop arrives at its rarity's gate, so
every re-roll scores the same; and a lower rarity does not guarantee a win (a
worn Superb +10 has a gear term of 33, a Masterful +0 only 4). The coordinating
session ruled its replacement: the upgrade is for the weakest slot by gear term
and drops at the lowest upgrade level that strictly beats the worn piece.
`docs/DECISIONS.md` and `docs/Cataclysm_GDD_v2.md` have the rule.

**Rarity stays at the tier's best droppable rung.** Only the boss's existing
next-tier piece goes above it (the owner's cap of 2026-11-24). Raising the
hoard's rarity instead was the other way to read "raise rarity"; it would need
a second exception to that cap, so it is not proposed.

**The +2% item quantity per contribution** applies to the hoard's count,
rounded down, so 50 contributions add one item to an eight-item hoard.

**Corrected 2026-12-04 (slice S6): that sentence was wrong arithmetic.** 2% of
eight items is 0.16 items, so 50 contributions add eight items, not one: the
count becomes 8 x 2 = 16. The coordinating session ruled the rule as built: each
contribution adds 2% and each Cow Level one a further 10%, added, the count
rounded down once, the cap of 8 on the base only.

## What moved between 2026-12-02 and 2026-12-04

This document's measurements were first taken on `1e6cf2168`. Four merges into
`development` before `ad2175131` changed what they measure:

| Merge | What it changed | What it can move here |
|---|---|---|
| #3152 | Rapid Descent takes 2.5% of a dungeon's walk per point, so the Explorer preset walks faster | The tier ladder, both columns |
| #3138 | War counts as built, so a run draws Demonic, Death and War first | The tier ladder and the no-tree figure |
| #3084 | A city's fall brings a surge of 4 | The tier ladder and the no-tree figure |
| #3089 | Spawn weights became Common 0.59, Elite 0.2, Legendary 0.15, Herald 0.06, Boss 0 (issue #3047), and a placed Boss pays guaranteed items | The loot measurement |

**The result, measured 2026-12-04:** today's no-tree tier 1 win rate fell from
40.0% to 29.8%; the Explorer's today column rose at tier 1 (47.8% to 50.3%) and
tier 2 (34.6% to 40.7%); M = 27 then raised the no-tree rate 5.2 points above
today's, so the final arena's constant was ruled at 30; tier 4's hoard fell from
4 items to 3; the materials rose from 1,580 to 1,685 because the floor is now
taken as the design document's 258 creatures. The first three merges were not
separated from one another: the two runs measure their sum.

## The build, in slices (accepted as the shape 2026-12-04)

Each slice is one pull request and registers its tests before its window.

| Slice | What it builds | Tests |
|---|---|---|
| S0, design | `docs/Cataclysm_GDD_v2.md`: sections "Last Stand", "The Final Fight Is Never Safe", "Dungeon Basics", the Cataclysm row of the Dungeon Types table, "How many Cataclysms must be finished", and the Cataclysm Boss drop paragraph. The owner's choice of the Psyker as Demonic's boss. A `docs/DECISIONS.md` entry | The `tools/tests` checks that pin those numbers, updated |
| S1, simulation (lands with S2, below) | `room_death` and the constants move into `combat.py` and `TuningConfig`; `_deepen_cataclysm` counts contributions by sender and sub-type; `_open_last_stand` produces contributions under the limit table; the walk is whatever `_walk_days` gives for the arena count (the owner, 2026-12-04, verbatim: "the day count for a cataclysm dungeon doesn't matter. Either you beat it and move to the next tier, or you lose and have to restart that tier") | The simulation tests listed under "The simulation" below, rewritten; new tests that a contribution lands on its sender's boss and that the limit caps the Last Stand |
| S1 and S2 together, simulation and empire (C++), ruled 2026-12-04 | **Replaced 2026-12-06: the order this slice builds (the newest last) and the unlock rule it builds on were replaced by the project owner that day (`docs/DECISIONS.md`, 2026-12-06), and these slices are to be rewritten before they are built.** S1's simulation work, with one arena per active Cataclysm, the newest last; a per-arena record; `DeepenCataclysmDungeon` records a contribution. **The floor count is kept until S3**, ruled 2026-12-04: the dungeon's floors, and in the game its walk, keep today's rule, the rolled depth plus one per contribution, because a one-floor dungeon does not yet place its boss at the exit. The simulation's walk is worked out from the arena count from S1, so for this one slice the simulation's walk and the game's differ, and `TestTheEarnedBossDungeon` says so; the owner, 2026-12-04, verbatim: "the day count for a cataclysm dungeon doesn't matter. Either you beat it and move to the next tier, or you lose and have to restart that tier", so neither walk is a rule. **No save version raised; an old-shape record is converted on load** (section "The owner's save"). One pull request, because `test_surge_port.py` `TestTheEarnedBossDungeon` pins the simulation and the C++ to each other | `Cataclysm.EarnedBoss.` and `Cataclysm.EarnedBossSave.` rewritten; `test_surge_port.py` `TestTheEarnedBossDungeon`; an old-shape record loads as the new shape; a new-shape record round-trips unchanged. The window ends with the coordinating session loading a copy of the owner's save |
| S3, the arena (C++) | A floor kind that is one sealed room; the boss's rung by order; health and potion charges carried between arenas; `MakeCataclysmDungeon` given no floor roll, its walk worked out from the arena count (the day count does not matter, ruled by the owner 2026-12-04). **Not done, ruled by the coordinating session on 2026-12-04:** the empire's floors, walk days and deepening, the tree's floor counters and the model are left as they are, because the game walks one floor per arena and nothing in play reads the grown depth; the map shows the arena count. **Required before S3 ships, ruled 2026-12-04:** (a) a Cataclysm dungeon of one arena places its boss, so the boss-at-the-exit rule must hold at one floor (today a dungeon of one floor has no boss at the exit); (b) each arena's boss is scored as the last floor of a 125-floor Cataclysm dungeon (`arena_reference_floors`), as the constants were measured, because scored at 1 to 8 floors the bosses are 8% to 18% weaker than measured; (c) the empire tree's "gold per floor at clear" nodes at the boss clear: decide what they pay, after first checking whether gold paid on the clear that ends the run matters; (d) Blood Debt, Those in the Dark and the Rift altars on a Cataclysm dungeon: check whether it can roll each, and what each does at 1 to 8 floors; (e) a save made mid-walk inside the boss dungeon at a floor above the new count; (f) the Pillar case of the ring walk in test_the_starting_character_survives_a_pack.py is removed rather than restored, with the `pytest.skip` S1 put on it: every Pillar clear is a Cataclysm-type dungeon, whose arenas hold no pack, so there is nothing to walk; the fixture's count of more than 20 Pillar clears stays (the coordinating session, 2026-12-04) | `Cataclysm.BossFloor.` rewritten; the door seals at the first arena; the order follows age; each arena's rung |
| S3b, the round room (C++, issue #3037) | Every arena is one round room, the same on every seed: a floor and a wall built as round meshes, the wall's inner face 22 m from the centre; the walkable cells within 20 m of the centre cell; the boss and the stairs on the centre; the player at the west edge; four round pillars, 2 m across since the owner's seventh play of the Psyker's fight, 2026-12-06 (4 m, their cells' width, before), 8 m out on the axes, their cells solid and listed for the Psyker's slice P4; the round sections drawn with the ground and wall blocks' materials; the floor map still draws the room from its cells. A Horde dungeon keeps the Arena layout. See `docs/DECISIONS.md`, 2026-12-04, "A Cataclysm dungeon's arenas are one round room" | `Cataclysm.Dungeon.TheCataclysmBossRoom`, `Cataclysm.Dungeon.ThePsykersRingsInTheCataclysmBossRoomStandOnWalkableCells`, `Cataclysm.DungeonFloor.ABossRoom`; the S3 tests now expect the boss room |
| S4, the boss | Contributions on the boss (Elite health, Sacrificial damage, Timed speed, Siege armour, Horde calls, Volatile modifiers, Cow Level item quantity); an ability level every 5 contributions, up to 4; **the phase transition the design describes, a channel of about 2 seconds at 90% reduced damage taken, which `RefreshPhase` does not do today**; the Psyker's fight, once the owner has answered `docs/Proposal_Psyker_Boss_Fight.md`. May split | One per sub-type, built inside the test; the transition reduces damage taken for its length and ends; tests that need the Psyker's mesh report the art half skipped with `CataclysmTestSkip::ReportSkippedHalf` |
| S5, a lost run (#3034) | A death in an arena ends the run as failed and the next run begins at the same tier. **Built 2026-12-04**; the rulings R1 to R7 are in `docs/DECISIONS.md`, 2026-12-04, "A death in an arena of the Cataclysm boss dungeon loses the run" | `Cataclysm.Travel.ADeathInTheCataclysmsOwnDungeonStandsThePlayerBackUpInside` replaced; the next run keeps the tier |
| S6, the hoard | The counts above, the guaranteed-upgrade rule, the materials, +2% quantity per contribution | Count and rarity by tier; an upgrade beats the worn piece; Cow Level adds quantity |
| S7, the map marker | Each arena's boss and what it has taken, one sentence per arena in the brief shown when the marker is pressed (`UCataclysmEmpireMapLayout::ArenaBossLine`), with the figures the fight applies, compounded. **The last arena's sentence ends with what its hoard will hold, read from S6's functions, so S7 depends on S6** (the coordinating session, 2026-12-05), `UCataclysmEmpireMapLayout::HoardSentence`, with the upgrades given as a maximum. The wording rulings are in `docs/DECISIONS.md`, 2026-12-05 | `Cataclysm.BossOnTheMap.`: the marker test given its arena sentence, and five new tests (each arena's words, the fight's figures, a share shown as a fraction, the owner's save, the detail line wraps); `Cataclysm.BossOnTheMap.TheLastArenaSaysWhatItsHoardWillHold`; `tools/tests/test_the_boss_marker_example_compounds.py` |

**S0 is written with the ruled design labelled "not yet built (#3037)" beside the measured floor figures that
tests pin, which stay until S1 and S2 re-measure them** (ruled 2026-12-04: the design document's Last Stand figures
are checked against the simulation's record by `tools/tests/test_the_last_stand_figures_are_consistent.py`, so they
cannot change before the simulation does). S2 comes before S3; S5, S6 and S7 depend on S3. The Last Stand is not built in
the game (#43), so its contributions exist only in the simulation until then.

## What changes, if approved

### The design document

- Sections "Last Stand", "The Final Fight Is Never Safe" (the 16% to 21% band is
  replaced by the ceiling figures above), "Dungeon Basics" (the floor-growth
  bullets), the Dungeon Types table's Cataclysm row, "How many Cataclysms must
  be finished" (its last paragraph on depth), and the Cataclysm Boss drop
  paragraph: floors replaced by arenas, contributions and the hoard.
- A `docs/DECISIONS.md` entry with the sources above and the owner's rulings.

### The game (C++)

- `CataclysmSurge.cpp` `MakeCataclysmDungeon`: arenas from the active Cataclysm
  count; from S3, no floor roll and a walk worked out from the arena count (see the slice table). `FCataclysmDungeon` gains a
  per-arena record (sender, contributions by sub-type) in place of `Floors`
  growth; the save records follow (`TArray<FCataclysmDungeon> Dungeons` in the run record and
  the gather and apply files), with no save version raised and an old-shape
  record converted on load (section "The owner's save").
- `CataclysmEmpireRun.cpp` `DeepenCataclysmDungeon` becomes "record a
  contribution": sender and sub-type of the dungeon cleared.
- `CataclysmDungeonGameMode.cpp`: the boss-floor path (lines 5605-5620, 16574-16582,
  16627, 16723) builds a sealed arena with the boss and applies the
  contributions to its health, damage, speed, armour, calls and modifiers.
  `CataclysmFloorBrief.cpp` and `CataclysmFloorPopulation.cpp` get an arena
  floor kind.
- The lost-run path and the death wiring from the #3034 section.
- The hoard drop beside the next-tier piece (`CataclysmDroppedItem.cpp`,
  `SpawnTheCataclysmBossesPieceFor`; these were lines 865-882 when this was
  written, and had moved by slice S6).
- The empire map marker (`CataclysmEmpireMapLayout.cpp` lines 323-328 and
  656-791) lists each arena's boss and its contributions.
- Unreal test groups that pin today's behaviour and would be rewritten:
  `Cataclysm.BossFloor.`, `Cataclysm.BossOnTheMap.`, `Cataclysm.EarnedBoss.`,
  `Cataclysm.EarnedBossSave.`, `Cataclysm.BossClearedWins.`,
  `Cataclysm.WinningTheRun.`, and the one Travel test named above.

### The simulation

- `combat.py`: a boss-room death chance beside `death_chance`, from
  `sim/analyse_boss_room.py`'s `room_death`, with the constants in the table
  above moved into `TuningConfig`.
- `engine.py`: `_deepen_cataclysm` counts contributions by sender and sub-type
  rather than floors; `_open_last_stand` produces contributions with the limit
  table above; the walk is whatever `_walk_days` gives for the arena count.
  The owner ruled on 2026-12-04, verbatim: "the day count for a cataclysm dungeon doesn't matter. Either you beat it and move to the next tier, or you lose and have to restart that tier".
- `config.py`: `cataclysm_floors_per_dungeon_cleared` and the Last Stand floor
  constants replaced by contribution constants.
- Tests that pin floors and would be rewritten:
  `sim/tests/test_the_earned_boss_stands_on_no_city_and_grows.py`,
  `test_engine.py` (`TestTheBossGrowsWithOrdinaryDungeonsCleared`),
  `test_tiers_five_to_eight_are_winnable.py`, `test_wins_fall_at_every_tier.py`,
  `test_power_threshold.py`; in `tools/tests`, `test_surge_port.py`
  (`TestTheEarnedBossDungeon`) and `test_the_last_stand_figures_are_consistent.py`.

## Open questions

None of the owner's questions are open. The constants above are proposals for
tuning after play: the per-contribution danger (+2%), the ability level every 5
contributions, the arena constants, the Last Stand limits and the hoard counts.
