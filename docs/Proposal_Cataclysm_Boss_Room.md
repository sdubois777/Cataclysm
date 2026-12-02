# Proposal: the Cataclysm dungeon as a boss room per active Cataclysm

**Status: a proposal for the project owner, not a decision.** Nothing here is
built, and nothing here changes `docs/Cataclysm_GDD_v2.md` until the owner rules.
**Every number in this document is a proposal or a measurement of a scratch
model, and says which.** Issue
[#3037](https://github.com/sdubois777/Cataclysm/issues/3037); it interacts with
[#3034](https://github.com/sdubois777/Cataclysm/issues/3034) (a death in the
Cataclysm dungeon does not end the run in the game).

Written 2026-12-02 against `origin/development` at `1e6cf2168`.

## The recommendation in one paragraph

Replace the 100 to 150 floor Cataclysm dungeon with **one boss arena for each
active Cataclysm, fought in sequence, with the newest Cataclysm's boss last**.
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

The owner's lean in #3037 was "1 boss room with an intense boss fight. Or in the
case of multiple cataclysms, 1 floor per boss", with dungeons beaten or consumed
giving "the boss health/damage/etc. Maybe a different stat based on what type of
dungeon contributed." This proposal is that lean with the details filled in.

**The one decision this needs from the owner before anything else:** a single
fight is a flatter function of the player's power than 130 floors are, so the
boss room cannot keep both today's campaign win rate and today's "16% to 21%
death at the tier's ceiling" rule with one setting. See "The trade-off the owner
has to rule on" below.

## What exists today

### The design (`docs/Cataclysm_GDD_v2.md`)

- **The earned Cataclysm dungeon** opens when the quest objectives of half the
  active Cataclysms are met, rounded up (section "How many Cataclysms must be
  finished to unlock the Cataclysm dungeon"). It stands on no city, never
  resolves, is 100 to 150 floors deep, and grows by one floor for every
  ordinary dungeon defeated, before it opens and after (Dungeon Basics bullet
  beginning "Every **ordinary** dungeon defeated adds one floor"; the Dungeon
  Types table's Cataclysm row).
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
| **A lost run** | `CataclysmEmpireRun.cpp` lines 352-355 (`IsLost()` = Pillar exposed) | **Nothing ends a run as lost in the game.** `IsLost()` is read only by a map label. There is a path for a won run (`UCataclysmGameInstance::BeginTheRunAfterAWin`, `CataclysmGameInstance.cpp` line 132) and none for a lost one |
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
2. **The order: oldest Cataclysm first, the newest last.** The newest is the
   one that sends the Cataclysm dungeon today (`OpenCataclysmDungeonIfEarned`
   stamps it; the simulation's `active_types[-1]`). Its boss is at the
   Cataclysm Boss rung, as the Gatekeeper is today; the bosses before it are at
   the Boss rung. **Judgement.**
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
   Cataclysm.
5. **Every boss has at least one phase change, at half its health**, after which
   it adds an attack, as Path of Exile 2's Xesht does at 50%. The Gatekeeper
   already fights in phases. **Judgement, from that source.**
6. **Time.** The whole Cataclysm dungeon costs **one day per arena**
   (proposal), not one per floor. Upgrades that shorten walks do not apply,
   since there is nothing to walk.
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
| Depth limit 110 to 250 floors from tier 2 | **A contribution limit: the old floor limit less 100** (10 at tier 2, 20, 25, 56, 88, 119, 150 at tier 8). A direct translation. **Measured below: it makes tiers 4 to 8 far easier and must be re-tuned** |
| Takes none of the earned growth | Unchanged |

The game has no Last Stand yet (issue #43), so this is the shape it would be
built in, not a change to built code.

## The run-failure rule (#3034)

**Recommendation: keep the written rule. A death in any arena of the Cataclysm
dungeon, or of the Last Stand, ends the run as failed.** It is the design today
("It is one run in five, not one attempt in five ... There is no retry") and
the simulation already does it (`engine.py` lines 1934-1938). The boss room
makes it fairer than it is today: the run is decided by one fight the player can
see coming, not by a death on floor 117 of 130.

**What the game is missing is larger than one line.** No code ends a run as
lost: there is no counterpart of `BeginTheRunAfterAWin` for a loss, and the
capital falling does not end a run either. So #3034 needs three things:

1. A lost-run path: the run's empire is discarded and the next run begins at the
   same tier against the same Cataclysms (section "Ending a Run").
2. `EndTheDungeonForADeath` (`CataclysmDungeonGameMode.cpp` lines 26772-26780)
   calls it for a Cataclysm-type dungeon instead of returning early, and the
   test `Cataclysm.Travel.ADeathInTheCataclysmsOwnDungeonStandsThePlayerBackUpInside`
   is replaced by one that finds the run ended.
3. The capital falling (the Last Stand's trigger) is #43's.

**Recommended order:** build the lost-run path (item 1) now, because the run's
other ending needs it anyway; wire the Cataclysm-dungeon death to it (item 2)
in the same change as the boss room. Wiring it now, against today's 130-floor
dungeon, would end the owner's play-test runs after two hours of walking, for a
dungeon this proposal replaces. **Open question 1** asks the owner to choose.

## The trade-off the owner has to rule on

A scratch version of the simulation (`Simulation.death_chance` replaced for
Cataclysm dungeons only; not committed) models each arena's death chance as
0.010 x M x (D - 1), where D is today's Overwhelm damage multiplier against a
125-floor Cataclysm boss times 1.02 per contribution, and M is the new constant.
Earlier arenas use M = 1.5 (they are the Boss rung and mostly a warm-up in this
model). One day per arena. Everything else is the simulation's default.

**At the tier's ceiling**, with each tier's average contribution count (9 at
tier 1, 4 to 4.5 above it, from the runs above):

| M | T1 | T2 | T3 | T4 | T5 | T6 | T7 | T8 |
|---|---|---|---|---|---|---|---|---|
| 16 | 19.2% | 16.4% | 17.3% | 18.7% | 19.6% | 20.6% | 22.0% | 22.8% |
| 16, no contributions | 13.4% | 15.1% | 16.4% | 18.0% | 19.0% | 20.1% | 21.5% | 22.3% |
| 30 | 36.0% | 29.7% | 30.4% | 32.0% | 32.6% | 33.5% | 34.9% | 35.5% |

With M = 16, tiers 7 and 8 sit 1 to 2 points above the 21% band because seven
lesser arenas each add a little risk; a lesser-arena constant of 1.0 rather than
1.5 would bring them in. That is a tuning detail, not a design question.

**Over campaigns** (tier 1, `triage` policy, 1,000 campaigns each for no tree,
500 for Explorer):

| Tree | Today: won | Boss room, M = 16: won | Boss room, M = 30: won |
|---|---|---|---|
| None | 40.0% (Last Stand in 29.9%, 12.9 cities lost, 293 days) | 67.4% (no Last Stand, 1.6 cities lost, 160 days) | 41.6% |
| Explorer, as designed | 48.4% (387 days, 2.8 cities lost) | 72.4% (356 days, 2.0 cities lost) | 44.0% |

**At tiers 4 and 8 the Last Stand is the usual ending, and the boss-room model
makes it far easier.** Explorer tree, as designed, 500 campaigns each:

| Tier | Today: won | Boss room, M = 16 | Boss room, M = 30 | Last Stand reached (today / room) |
|---|---|---|---|---|
| 4 | 17.6% | 63.0% | 35.4% | 79.0% / 71.6% |
| 8 | 1.8% | 37.8% | 10.4% | 100% / 100% |

Today a tier 8 Last Stand is 250 floors to walk. The model replaces it with
eight arenas and at most 150 contributions (the translation in the Last Stand
table above), and the run is won about twenty times as often at M = 16. **The
owner ruled the tier ladder on 2026-10-30** ("Falling wins", "Wins fall every
tier": a few percent at tier 8). **The straight translation of the Last Stand's
floors into contributions does not keep that ruling**, at either M. The Last
Stand's contribution constants (the flat 25, 5 per absorbed dungeon, 4 per
fallen city, the limits by tier) and its share of the lesser arenas' risk must
be measured again against the ladder before anything is built. That is
simulation work this proposal has not done.

**What the table says.** With M = 16 the ceiling death chance stays in the
design's 16% to 21% band, and the tier 1 win rate rises from 40% to 67% with no
tree. With M = 30 the tier 1 win rate stays where it is, and a player at the
ceiling dies in about a third of attempts. They differ because 130 floors of
per-floor risk punish a player below the ceiling far more than one fight does.

**Why the campaigns shorten with no tree.** Today the earned dungeon costs about
134 days to walk with no tree, and the empire falls apart during it: 29.9% of
those campaigns reach the Last Stand. With the boss room the run ends about 130
days sooner and loses 11 fewer cities. That is the owner's complaint showing up
in the numbers.

**The model's limit, stated first when these figures are quoted:** the
simulation cannot tell health from damage from armour; it sees only the size of
each contribution. These are figures for the size, not for the sub-type table.

**Recommendation, a judgement:** M = 16 and keep the ceiling band, accepting a
higher tier 1 win rate, because the band is a written design rule ("The Final
Fight Is Never Safe") and the tier 1 win rate was a measurement the owner
accepted, not a target. **Then, before building, re-tune the Last Stand's
contribution constants in the simulation until the tier ladder the owner ruled
on 2026-10-30 holds again**, because the measurement above shows the straight
translation breaks it.

## What changes, if approved

### The design document

- Sections "Last Stand", "The Final Fight Is Never Safe", "Dungeon Basics"
  (the floor-growth bullets), the Dungeon Types table's Cataclysm row, "How many
  Cataclysms must be finished" (its last paragraph on depth), and the Cataclysm
  Boss drop paragraph: floors replaced by arenas and contributions.
- A `docs/DECISIONS.md` entry with the sources above and the owner's ruling.

### The game (C++)

- `CataclysmSurge.cpp` `MakeCataclysmDungeon`: no floor roll; arenas from the
  active Cataclysm count; walk of one day per arena. `FCataclysmDungeon` gains a
  per-arena record (sender, contributions by sub-type) in place of `Floors`
  growth; the save records follow (`CataclysmSaveRecords.h` lines 2384-2390 and
  the gather and apply files).
- `CataclysmEmpireRun.cpp` `DeepenCataclysmDungeon` becomes "record a
  contribution": sender and sub-type of the dungeon cleared.
- `CataclysmDungeonGameMode.cpp`: the boss-floor path (lines 5605-5620, 16574-16582,
  16627, 16723) builds a sealed arena with the boss and applies the
  contributions to its health, damage, speed, armour, calls and modifiers.
  `CataclysmFloorBrief.cpp` and `CataclysmFloorPopulation.cpp` get an arena
  floor kind.
- The lost-run path and the death wiring from the #3034 section.
- The empire map marker (`CataclysmEmpireMapLayout.cpp` lines 323-328 and
  656-791) lists each arena's boss and its contributions.
- Unreal test groups that pin today's behaviour and would be rewritten:
  `Cataclysm.BossFloor.`, `Cataclysm.BossOnTheMap.`, `Cataclysm.EarnedBoss.`,
  `Cataclysm.EarnedBossSave.`, `Cataclysm.BossClearedWins.`,
  `Cataclysm.WinningTheRun.`, and the one Travel test named above.

### The simulation

- `combat.py`: a boss-room death chance beside `death_chance`, with the new
  constant M (`TuningConfig.boss_room_risk_multiplier`, proposal 16) and the
  lesser arenas' constant (proposal 1.5).
- `engine.py`: `_deepen_cataclysm` counts contributions by sender and sub-type
  rather than floors; `_open_last_stand` produces contributions with the limit
  table above; the walk is one day per arena.
- `config.py`: `cataclysm_floors_per_dungeon_cleared` and the Last Stand floor
  constants replaced by contribution constants.
- Tests that pin floors and would be rewritten:
  `sim/tests/test_the_earned_boss_stands_on_no_city_and_grows.py`,
  `test_engine.py` (`TestTheBossGrowsWithOrdinaryDungeonsCleared`),
  `test_tiers_five_to_eight_are_winnable.py`, `test_wins_fall_at_every_tier.py`,
  `test_power_threshold.py`; in `tools/tests`, `test_surge_port.py`
  (`TestTheEarnedBossDungeon`) and `test_the_last_stand_figures_are_consistent.py`.

## Open questions for the owner

1. **#3034's order:** wire "a death ends the run" now, against today's 130-floor
   dungeon, or together with the boss room? (Recommended: together; build the
   lost-run path now.)
2. **The trade-off:** keep the 16% to 21% ceiling band (M = 16, tier 1 wins
   rise to about 67% with no tree) or keep today's win rate (M = 30, a ceiling
   player dies in about a third of attempts)? (Recommended: keep the band.)
3. **Cow Level:** should it make the boss richer instead of harder, as proposed,
   or raise a statistic like the others?
4. **Loot:** removing 100 to 150 floors removes their drops. Is the +2% item
   quantity per contribution, and the next-tier piece, enough, or should the
   bosses drop more?
5. **Tier 8's eight arenas:** is eight fights in a row right, or should the
   count stop lower (for example at the number of Cataclysms whose quests were
   finished, 1 to 4)?
6. **Leaving:** may the player leave between arenas, giving up the attempt
   without failing the run? (Proposed: no; the door seals at the first arena.)
