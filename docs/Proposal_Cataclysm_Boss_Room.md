# Proposal: the Cataclysm dungeon as a boss room per active Cataclysm

**Status: the owner has ruled on the shape (2026-12-02, below); nothing is built
yet, and `docs/Cataclysm_GDD_v2.md` is not changed by this file.** **Every number
in this document is a proposal or a measurement, and says which.** The
measurements of the final fight come from `sim/analyse_boss_room.py`, a model of
this proposal laid over the shipped simulation. Issue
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

## The owner's rulings, 2026-12-02

Relayed by the coordinating session; the owner's answers verbatim, the
coordinating session's rulings marked as its own.

| Question | Ruling |
|---|---|
| Keep today's campaign win rate, or keep the 16% to 21% death at a tier's ceiling? | Owner: **"Keep today's win rate"**. The "Final Fight Is Never Safe" band of 16% to 21% is replaced: a player at the tier's ceiling now dies in about a third of attempts at tier 1, and more at higher tiers (the tuned figures below) |
| How many arenas? | Owner: **"One per active Cataclysm (Rec.)"**. Eight at tier 8 |
| When to build the lost-run path (#3034)? | Owner: **"With the boss room (Rec.)"**. Not before |
| Loot, once the floors are gone | Owner: **"Bosses drop more (Rec.)"**. Measured and proposed in "What the 100 to 150 floors drop today" below |
| Cow Level | Coordinating session: **makes the boss richer, not harder**, as proposed |
| Leaving between arenas | Coordinating session: **the door seals at the first arena**, as proposed |
| The ceiling death at high tiers (about 32% at tier 1, 50% at tier 4, 71% at tier 8) | Owner: **"Yes, acceptable"** |
| The first hoard proposal (75 Masterful items at tier 1, and so on) | Owner: **"Fewer, better items"**: cut the count, and raise rarity or add guaranteed upgrades instead. Coordinating session: about 5 to 8 items of the tier's best rarity at tier 1, at least one a guaranteed upgrade over what the player wears, scaled so the value is comparable. Revised below |
| The final arena's constant | Coordinating session: **M = 27**, as chosen here, labelled a judgement: it holds the fully invested Explorer's tier 1 win rate |
| Gold in the hoard | Coordinating session: **none**, because the run ends at the fight |

**What "keep today's win rate" gives up, stated plainly.** Today a player at the
very top of their tier dies in one Cataclysm dungeon attempt in five or six. With
the tuned constants below, that player dies in 32% of attempts at tier 1 and in
71% at tier 8 against the earned boss, because every extra arena adds risk and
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

## How hard the fight is: the tuned constants

### The model

`sim/analyse_boss_room.py` replaces, for Cataclysm-type dungeons only, the
simulation's death chance and walk; everything else is the shipped engine. Each
arena's death chance is `min(0.95, 0.01 x M x (D - 1))`, where `D` is today's
Overwhelm damage multiplier against the last-floor boss of a 125-floor Cataclysm
dungeon times 1.02 per contribution (the contributions spread evenly over the
arenas), and `M` is the arena's risk constant. The walk is one day per arena.
**The model cannot tell health from damage from armour; it sees only the size of
each contribution.** Its figures are for the size of the fight, not for the
sub-type table.

### Why the constants had to change: what was measured before the ruling

About seven tenths of today's run-ending risk at a tier's ceiling is the walk, not
the boss (the table under "The simulation" above). So one constant cannot keep
both today's campaign win rate and the 16% to 21% ceiling band. Measured before
the ruling, tier 1, no tree, `triage`, 1,000 campaigns: **today 40.0% won; boss
room with M = 16, 67.4% (ceiling death 19%); with M = 30, 41.6% (ceiling death
36%)**. The owner chose today's win rate.

The first translation of the Last Stand (limits of the old floor limit less 100
at every tier, earlier arenas at M = 1.5) made the high tiers far easier:
Explorer, 500 campaigns, tier 4 from 17.6% won to 35.4% at M = 30, tier 8 from
1.8% to 10.4%. That broke the ladder the owner ruled on 2026-10-30.

### The tuned constants (proposal, measured)

| Constant | Value |
|---|---|
| Final arena risk M | **27** at every tier |
| Earlier arenas' risk | **25 at tier 2** (one earlier arena), **15 at tiers 3 to 8** |
| Danger per contribution | +2% |
| Last Stand contribution limit | 10, 20, 25, 28, 44, 60, 75 at tiers 2 to 8; none at tier 1 |
| Walk | 1 day per arena |

**Measured 2026-12-02**, the 2026-10-30 ladder's world (`analyse_surge_cadence.py`'s
settings at the shipped cadence: 12 opening dungeons then 8 every 90 days,
escalation 0.10, crafts of 12 days for 0.04), the Explorer as designed, the
`chase_quests` policy, the bottom of each tier (`power_start_frac` 0.0), seeds
0 to 999 for both columns:

| Tier | Today: won | Boss rooms: won | Of which through the Last Stand (today / rooms) |
|---|---|---|---|
| 1 | 47.8% | 46.3% | 0.1% / 0.1% |
| 2 | 34.6% | 37.6% | 6.4% / 1.8% |
| 3 | 30.6% | 28.5% | 18.9% / 13.6% |
| 4 | 21.3% | 17.6% | 18.3% / 14.7% |
| 5 | 10.2% | 10.4% | 10.2% / 10.4% |
| 6 | 5.6% | 5.9% | 5.6% / 5.9% |
| 7 | 3.8% | 4.4% | 3.8% / 4.4% |
| 8 | 1.7% | 1.8% | 1.7% / 1.8% |

**What the table says.** With the boss rooms, wins fall at every step from tier 1
to tier 8, and tier 8 is won 1.8% of the time: both parts of the 2026-10-30
ruling hold, as they do today. With 1,000 campaigns a figure near
40% is known to about plus or minus 3 points and one near 5% to about 1.4, so the
steps from tier 6 to tier 8 are inside the noise, as they were on 2026-10-30.

**The no-tree player under `triage` at tier 1** (the setting the owner's
"keep today's win rate" was shown on): today 40.0%, boss rooms with these
constants 46.6% (1,000 campaigns). M = 30 kept it at 41.6% but left the
Explorer's tier 1 at about 40% against today's 47.8%, and tier 2 above tier 1.
**Judgement:** 27 holds the Explorer's ladder, which is the one the owner ruled
on, at the cost of 6.6 points at tier 1 for the no-tree player.

**What a player at the tier's ceiling meets** (the earned boss, 9 contributions
at tier 1 and 4 above): death 32.4%, 40.6%, 42.4%, 50.2%, 56.0%, 61.4%, 67.0%,
70.7% at tiers 1 to 8. This is the cost of "keep today's win rate" with one
arena per active Cataclysm. At tiers 5 to 8 the earned boss is rarely the
ending: the Last Stand is reached in 99.9% to 100% of these campaigns.

**Why the campaigns change length.** Today the earned dungeon costs about 134
days to walk with no tree, and the empire falls apart during it: 29.9% of those
no-tree tier 1 campaigns reach the Last Stand. With boss rooms a no-tree tier 1
campaign ends about 130 days sooner and loses 11 fewer cities (measured before
the ruling at M = 16; the walk does not depend on M).

**How to repeat it:** `CATACLYSM_BOSS_ROOM_TRIALS=1000 python sim/analyse_boss_room.py`
prints both columns of the table and the ceiling figures.

## What the 100 to 150 floors drop today, and what the bosses should drop

**The owner ruled on 2026-12-02: "Bosses drop more (Rec.)".**

**Measured** (scratch script over `sim/cataclysm_sim/loot.py`, not committed): a
floor holds about 236 creatures (0.24 per walkable cell,
`CataclysmFloorPopulation.h` line 226, times a mean of 985 walkable cells over 200
floors from the Python re-implementation of the floor generator described in
`docs/Proposal_Playtest_2026-12-02.md`, section 4; the design document's drop
section quotes "a tier 1 floor of about 258 creatures"). Their rarities follow
the spawn weights (Common 0.6, Elite 0.2, Legendary 0.15, Herald 0.04, Boss
0.01); each kill drops its rarity's expected gear count (`ENEMY_GEAR_DROPS`) at
its rarity's magic find (`ENEMY_MAGIC_FIND`), with the tier's rarity distribution
(`loot.rarity_distribution`). Loot quantity 100, no player magic find, 125 floors.
**The owner's logs show about 45% of a floor's creatures killed** (68 to 139
deaths a floor in ordinary dungeons).

| Tier | Gear from 125 floors, every creature killed | Of which the tier's highest droppable rarity | That rarity at 45% killed | The Cataclysm Boss's own 6 drops, that rarity | The boss's next-tier piece |
|---|---|---|---|---|---|
| 1 | 7,036 | Masterful 165.5 | 74.5 | 0.32 | Legendary |
| 2 | 7,036 | Legendary 25.4 | 11.4 | 0.06 | Mythical |
| 3 | 7,036 | Mythical 6.4 | 2.9 | 0.02 | Ascendant |
| 4 | 7,036 | Ascendant 1.7 | 0.8 | 0.01 | Cataclysmic |
| 5 | 7,036 | Cataclysmic 0.5 | 0.2 | 0.00 | Cataclysmic |
| 6 | 7,036 | Cataclysmic 0.9 | 0.4 | 0.00 | Cataclysmic |
| 7 | 7,036 | Cataclysmic 1.7 | 0.7 | 0.01 | Cataclysmic |
| 8 | 7,036 | Cataclysmic 1.5 | 0.7 | 0.01 | Cataclysmic |

Crafting materials: 3,516 from 125 floors with every creature killed, 1,582 at
45% (`ENEMY_MATERIAL_DROPS`, the same mix). Gold was not measured: the
coordinating session ruled that the hoard holds none.

**What the table says.** The floors drop about a thousand times the boss's
items, almost all at the bottom rarities. Matching the count is not workable
(thousands of items from one kill). What the floors give that a player keeps is
their top rarity: about 75 Masterful items at tier 1, 11 Legendary at tier 2, 3
Mythical at tier 3, and less than one item a run above that.

### The hoard, revised after "Fewer, better items" (proposal)

**The last arena's boss drops a hoard of a few items of the tier's best
droppable rarity, some of them guaranteed upgrades, on top of its ordinary drops
and its next-tier piece, and 1,580 crafting materials (the floors' at 45%; not
part of the "Fewer, better items" ruling, which was about items, so unchanged).
No gold:** the run ends at the fight.

**How value is compared.** By the merchant's price ladder (section VI, "The
merchant buys a carried piece of gear for gold"): Everyday 1/16 of a pile,
doubling with each rarity rung to Cataclysmic 8, so one item of a rung is worth
two of the rung below. The floors' items of the tier's two highest droppable
rarities, at the 45% kill share, are counted below in items of the tier's best
rarity by that ladder.

| Tier | Best droppable rarity | Floors' top two rarities at 45%, in best-rarity items | Hoard: items of the best rarity | Of which guaranteed upgrades | Hoard against the floors |
|---|---|---|---|---|---|
| 1 | Masterful | 207.5 | **8** | **3** | 4% |
| 2 | Legendary | 105.9 | **8** | **3** | 8% |
| 3 | Mythical | 12.9 | **8** | **2** | 62% |
| 4 | Ascendant | 3.5 | **4** | **1** | 114% |
| 5 | Cataclysmic | 0.9 | **1** | **1** | 111% |
| 6 | Cataclysmic | 1.7 | **2** | **1** | 118% |
| 7 | Cataclysmic | 2.0 | **2** | **1** | 100% |
| 8 | Cataclysmic | 1.9 | **2** | **1** | 105% |

**What the table says.** From tier 4 up the hoard pays about what the floors'
best items paid, in two to four items. At tiers 1 and 2 it cannot: the floors'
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

**Rarity stays at the tier's best droppable rung.** Only the boss's existing
next-tier piece goes above it (the owner's cap of 2026-11-24). Raising the
hoard's rarity instead was the other way to read "raise rarity"; it would need
a second exception to that cap, so it is not proposed.

**The +2% item quantity per contribution** applies to the hoard's count,
rounded down, so 50 contributions add one item to an eight-item hoard.

## What changes, if approved

### The design document

- Sections "Last Stand", "The Final Fight Is Never Safe" (the 16% to 21% band is
  replaced by the ceiling figures above), "Dungeon Basics" (the floor-growth
  bullets), the Dungeon Types table's Cataclysm row, "How many Cataclysms must
  be finished" (its last paragraph on depth), and the Cataclysm Boss drop
  paragraph: floors replaced by arenas, contributions and the hoard.
- A `docs/DECISIONS.md` entry with the sources above and the owner's rulings.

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
- The hoard drop beside the next-tier piece (`CataclysmDroppedItem.cpp` lines
  865-882).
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
  table above; the walk is one day per arena.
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
