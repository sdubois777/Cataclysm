# Proposals from the play test of 2026-12-02

**Status: findings and proposals for the project owner, not decisions.** Nothing
here changes `docs/Cataclysm_GDD_v2.md` or the game until the owner rules.
**Every number marked "proposal" is a proposal; every other number is a
measurement and says how it was taken.** The scratch scripts that took the
measurements are not committed; each section says what they did so the
measurement can be repeated.

The play test: the owner's report of 2026-12-02 on the packaged build of
`development` `b829b420b`, a level 100 Berserker/Ravager at difficulty tier 1
(tier 2 where stated). Written against `origin/development` at `1e6cf2168`.

**Read first:** two of the four are not balance questions. **#3017 is a fault in
the game**: the Brand of the Aggressor fire nova, which a Demonic Quest dungeon
carries 62% of the time at tier 1, can be a critical strike against the player,
and every tier 1 death in the logs was that nova (section 3). **#3036 has one
code cause**: the exit is always placed at the far end of the floor's longest
walk, counted from the grid's top-left (section 4).

| Issue | Owner's words | Section |
|---|---|---|
| [#3018](https://github.com/sdubois777/Cataclysm/issues/3018) | "the amount of dungeons standing seems to have gotten out of hand" | 1 |
| [#3019](https://github.com/sdubois777/Cataclysm/issues/3019) | "The wand/death skills are extremely weak" | 2 |
| [#3017](https://github.com/sdubois777/Cataclysm/issues/3017) | "The demonic quest dungeons feel kinda crazy" | 3 |
| [#3036](https://github.com/sdubois777/Cataclysm/issues/3036) | "I can basically tell where the exit is going to be when I load in" | 4 |

The Cataclysm dungeon itself ([#3037](https://github.com/sdubois777/Cataclysm/issues/3037))
has its own document, `docs/Proposal_Cataclysm_Boss_Room.md`.

## 1. Too many dungeons standing at once (#3018)

### What the owner's games show

The packaged game writes one `PLAY LOOP: in the capital on day N, tier T: K
dungeons standing, F cities fallen` line on each return to the capital, followed
by one `PLAY LOOP: standing:` line per dungeon. Read from the eleven logs in
`C:\Projects\Cataclysm\Packaged\Windows\Cataclysm\Saved\Logs` (2026-11-28 to
2026-12-01):

| Game | Days seen | Dungeons standing | Of them: ordinary / Quest / Fallen City | Cities fallen |
|---|---|---|---|---|
| Tier 1, log of 2026-11-29 22:44 | 78 to 164 | 33, rising to **121** | 27 / 5 / 1 rising to 97 / 12 / 12 | 1 rising to 12 |
| Tier 1, log of 2026-11-30 06:02 | 77 to 180 | 10 to 18 | about 10 / 7 / 0 | 0 |
| Tier 2, the latest log (`Cataclysm.log`) | 105 to 259 | 7 to **28** | 21 / 4 / 3 at the peak (day 132) | 1 rising to 4 |

The 121 was a game in which twelve cities fell between days 78 and 164.

### What drives the count

Three sources of dungeons never stop, and one of them feeds itself:

1. **Every city that falls brings a full surge of 8 dungeons at once**, whatever
   the gap since the last one (owner, 2026-11-24, "surges from cities falling
   should happen regardless"; game: `CataclysmEmpireRun.cpp` lines 1767-1770,
   `FireSurge(..., /* bFromCityFall */ true, ...)`). Those 8 hit more cities,
   which fall and bring 8 more. **This is the driver of the high counts.**
2. **Scheduled surges of 8 every 90 days, an opening wave of 12, and 12 when the
   board empties** (`CataclysmSurge.h` lines 795, 812 and 898).
3. **Quest dungeons and Fallen City dungeons never leave.** A Quest dungeon
   moves rather than leaving (Dungeon Types table); a Fallen City dungeon has a
   999-day timer that never runs out in a run (`CataclysmSurge.h` line 1405).

### Measured in the simulation

A scratch script counted the dungeons standing at the end of every day of each
campaign, over 1,000 campaigns per row (300 for the Explorer rows), with the
simulation's defaults at commit `1e6cf2168`, the `triage` play policy, and **one
change to match the game**: `cataclysm_volume_exponent = 0`, because the game
does not multiply a surge's size by the active Cataclysms' `count_mult` (the
simulation does; `CataclysmEmpireRun.h` lines 2357-2365 say the game has no
patterns yet, issue #53). "Peak" is a campaign's highest count; the table gives
its median and its 90th percentile over the campaigns.

| Tier, tree | Rule | Standing, mean over the days (ordinary / Quest / Fallen City) | Peak: median, 90th percentile | Won | Cities lost |
|---|---|---|---|---|---|
| 1, none | today | 21.5 (14.9 / 4.4 / 2.2) | 56, 140 | 41.5% | 10.8 |
| 1, none | a fall brings no surge | 13.7 (8.6 / 3.6 / 1.6) (300 campaigns) | 28, 35 | 37.7% | 5.8 |
| 1, none | **a fall's surge is 4 dungeons** | 15.7 (10.3 / 3.5 / 1.9) | 31, 74 | 41.4% | 7.7 |
| 1, none | at most 24 ordinary dungeons standing | 18.2 (12.0 / 4.0 / 2.2) | 45, 74 | 43.1% | 9.2 |
| 1, none | a fall's surge is 4, and at most 24 ordinary | 15.2 (9.9 / 3.4 / 1.9) | 31, 58 | 41.7% | 7.4 |
| 1, none | every scheduled surge 6, not 8 | 14.8 (10.1 / 3.2 / 1.5) (300) | 31, 104 | 37.7% | 7.2 |
| 2, none | today | 23.7 (12.3 / 9.4 / 1.9) | 72, 134 | 46.4% | 9.2 |
| 2, none | **a fall's surge is 4 dungeons** | 17.6 (8.7 / 7.3 / 1.6) | 37, 69 | 47.2% | 6.2 |
| 1, Explorer | today | 13.9 (12.1 / 1.1 / 0.7) (300) | 28, 62 | 51.7% | 2.7 |
| 1, Explorer | a fall's surge is 4 dungeons | 11.0 (9.7 / 0.8 / 0.5) (300) | 20, 39 | 48.7% | 1.8 |

With 300 campaigns a win rate is known to about plus or minus 5.5 points (two
standard errors); with 1,000, about 3. None of the win-rate differences in the
table is larger than that.

**What the table says.** The ordinary dungeons are most of the count. A city's
fall bringing a whole surge is what turns a bad stretch into a board of 100 or
more: removing it cuts the 90th-percentile peak at tier 1 from 140 to 35.
Halving it to 4 keeps the owner's ruling that every fall brings a surge, cuts
the mean by about a quarter and the 90th-percentile peak by about half, and
does not move the win rate at tiers 1 or 2.

### Recommendation

**A city's fall brings a surge of 4 dungeons rather than 8 (proposal).** Every
fall still brings a surge, as the owner ruled on 2026-11-24; only its size
changes. It is the smallest change that removes most of the runaway, and it is a
number in an existing rule rather than a new rule.

**Not recommended now: a cap on the dungeons standing.** It adds a rule the
design does not have, and the game already has a city upgrade that caps the
dungeons on one city (`UCataclysmSurgeScheduler::RoomLeftOn`,
`CataclysmSurge.cpp` lines 800-820); a board-wide cap would take the value out
of that upgrade. Measured above for comparison only.

**Judgement, not researched:** no shipped game was looked up for this, because
it is a change to the size of this game's own rule, not a new mechanic.

### Open questions

1. Is 4 the size, or should a fall's surge be smaller still at tier 1?
2. Should a Fallen City dungeon count towards anything that limits the board,
   given that it never leaves?
3. The simulation multiplies a surge by the active Cataclysms' `count_mult`
   (Death 1.8) and the game does not; whichever is meant, the two should agree
   (issue #53 covers porting the patterns).

## 2. Wand and Death skills too weak (#3019)

**First, a correction to the premise.** The logs hold one Wand game, and it was
not the Berserker/Ravager: `Cataclysm-backup-2026.11.29-23.18.18.log` begins a
new character "idk" (Wand, Death), raised to level 100 a minute later, with all
147 passive points in Soul Collector and +0 Everyday gear, at tier 1. The next
log begins "idkk" (Greataxe, Demonic, Masochist) the same way, which gives a
like-for-like comparison. The Berserker/Ravager never equipped a wand; the only
Death skill it used was Nightshade.

### Measured from the logs

Median damage sent per hit, with each character's own basic attack beside it
(a read-only investigation's scratch parser over the hit lines):

| Character | Basic attack | Skills, median per hit |
|---|---|---|
| idk, Death Wand, +0 gear | 43 | Hungering Soul 117, Requiem 218, Grave Return 42, Restless Spirits 11 per spirit (six spirits) |
| idkk, Demonic Greataxe, +0 gear | 225 | Molten Cleave 953; Pyroclasm about 800 a swing, 7 swings and a final hit of 585 per cast |
| The Berserker, Superb and Masterful gear | 496 | Carom 1,183, Headlong Charge 1,003, Nightshade 592 |

The Death Wand character's strongest damage was its wisp minions: 318.5 a blow
(3.5 + 3.15 x level 100, `MinionTypes.csv`), 34% of all its damage.

### Why the Death Wand falls short, largest first

1. **Weapon damage, and it is not Death's fault.** Every skill is a percentage
   of weapon damage (`UCataclysmSkillTemplate::GetDamagePercent`,
   `CataclysmSkillTemplate.cpp` lines 256-306; slot figures in
   `game/Data/SkillSlots.csv`). One +0 Wand carries 15 attack damage and a +0
   Greataxe 29, doubled to 58 because it is two-handed (`ItemBases.csv` lines
   47 and 52; the doubling is the design's, section "It has to reach the
   implicits"). A lone one-handed weapon is half of a pair by design, so one
   Wand is about a quarter of a Greataxe. The log shows the "idk" character's
   basic attack at 18 to 85 against the Greataxe character's 68 to 172.
2. **Three spinning Ultimates deal six to eight times every other Ultimate.**
   Pyroclasm, Annihilator and Bladestorm state no per-swing figure, so each
   swing takes the Ultimate slot's 400% (`docs/DECISIONS.md` line 1121: "its
   ticks take the slot's figure, as Pyroclasm's do"). A Pyroclasm cast is 7 x
   400% plus a final hit, about 3,100% of weapon damage. Every Death Ultimate is
   one blow of 300% to 420% (Requiem 375% to 500%). In the logs a Pyroclasm cast
   did about 27 times the Greataxe character's basic attack on one target;
   Requiem did 3 to 5 times the Wand character's. **This is the clearest error
   found**: Living Pyre, the other repeating Ultimate, spreads "the Ultimate's
   400% ... over its six pulses" (66.67% a pulse, `WeaponSkills.csv` and the
   `GetDamagePercent` comment, issue #2875).
3. **Death keeps its damage in minions and in skills that deal none.** 4 of 10
   Death Specials and 3 of 10 Death Ultimates are summons; Death's aura, Pall of
   Ending, deals no damage by design (it weakens enemies and gives 10% more
   damage), while Demonic's Conflagration deals 10% of weapon damage a second
   and was 7.5% to 11.4% of all damage in the Demonic games. On a pack of five,
   Death's Special, Ultimate, Movement and Aura skills deal about 0.3 to 0.7
   times Demonic's of the same slot (computed from the rows, every skill used
   on cooldown).
4. **The Wand's implicit does nothing for most classes.** "18% increased spell
   damage" (`ItemBases.csv` line 47) multiplies flat spell damage, which only
   the Ritualist has (`ClassStats.csv` line 28, 10 + 1.5 a level). All six Wand
   skills are spells. For every other class the Wand's implicit is worth
   nothing, while every other one-handed weapon's implicit works.
5. **Necrosis is slow at tier 1.** It deals 10 a second for 10 s, Burn 25 a
   second for 4 s; both total 100 (`StatusEffects.csv`), but tier 1 Commons
   have about 52 to 64 health and die before Necrosis pays.

**Not a cause:** damage type. Creatures hold one resistance whatever the
Cataclysm (`CataclysmEnemyCharacter.cpp` line 123, `EnemyArchetypes.csv`), so
Death damage is not resisted more by Death creatures. **On paper, at equal
weapon damage, the Death Wand kit is about 0.9 times the Demonic Wand kit on one
target and 0.75 to 0.8 times on a pack of five, before its minions.** That is
weaker, not "extremely weak"; items 1 and 2 are what make it feel that way.

### Recommendation

1. **Give Pyroclasm, Annihilator and Bladestorm a per-swing figure that spreads
   the Ultimate's 400% over the cast**, as Living Pyre does (proposal: 400%
   divided by the number of swings, with Annihilator keeping its 300% final
   hit). It is the largest gap between skills of one slot and it is a data
   change to three rows. It takes power from the strongest Ultimates rather
   than adding it to Death, so the coordinating session's ruling of 2026-11-28
   on the ticks has to be reopened.
2. **Make the Wand's implicit work for every class (proposal: "18% increased
   damage with spells", applying to the whole hit of a spell).** In Path of
   Exile "increased Spell Damage" raises the whole spell hit; whether this
   game's narrower reading was intended should be checked against
   `docs/DECISIONS.md` first, and the genre reading confirmed from a source
   before it is written in.
3. **Do not raise the Death rows yet.** Re-measure after items 1 and 2, with a
   pair of Wands at the same gear as the comparison character, because the
   per-slot gap at equal weapon damage is 10% to 25%, not a factor.

### Open questions

1. Is a single one-handed weapon meant to deal half of a pair? (It is the
   design's rule; the owner's Wand game may have been played with one.)
2. Should Necrosis pay faster at low tiers, or is it meant for long fights?
3. Not measured: cast and animation times, Fervour gained, minion damage
   stats, and a Berserker/Ravager with a Wand (there is none in the logs).

## 3. Demonic Quest dungeons too hard at tier 1 (#3017)

**The main cause is a fault, not the dungeon's difficulty: the player's damage
in Demonic Quest dungeons (Rifts) comes almost entirely from the player's own
Brand of the Aggressor fire nova, and the nova can be a critical strike rolled
with the player's own critical multiplier.** All three tier 1 deaths in the logs
were that nova.

### Evidence

From the owner's tier 1 game at level 100,
`Cataclysm-backup-2026.11.29-22.44.19.log`, damage to health per walk (energy
shield absorbs the rest), read from the log's hit lines:

| Walk | Damage to health | From the player's own nova | From creatures |
|---|---|---|---|
| Four ordinary dungeons (Volatile 9 floors, Cow Level 8, Horde 8, Siege 21) | 0 | none | 0 |
| A Rift without Brand of the Aggressor among its modifiers | 0 | none | 0 |
| Rift 3 (has Brand) | 162,047 | 137,398 | 744 |
| Rift 105 (has Brand) | 87,372 | 87,196 | 30 |
| Rift 55, cleared on the third attempt | 113,589 | 112,948 | 90 |
| Rift 201, died on floor 2 | 32,495 | 29,615 | 60 |

The rest of the damage in Rift 3 is mostly Blood Altar (16,271), which deals 30%
of maximum health every 30 seconds once 60 creatures have died.

A death line, at line 92186 of that log: "died at 0 of 4122 health ... the
killing blow: 4136 from itself, attack: 4121 to health; critical."

**Why the nova can be a critical strike.** The row
(`game/Data/DungeonModifiers.csv` line 53) says the nova "deals 20% of your max
HP to you and nearby allies". The game delivers it with
`UCataclysmSkillEffects::ApplyDirectDamage(Player, Player, Damage, Delivery)`
and sets only `Delivery.bIsArea`
(`game/Source/Cataclysm/Dungeon/CataclysmDungeonGameMode.cpp` lines 24456-24464).
The overkill explosion in `game/Source/Cataclysm/AbilitySystem/CataclysmSkillEffects.cpp`
(lines 1868-1876) records why that is not enough: "NEVER A CRITICAL STRIKE, said
here because a direct blow in a player's name is rolled for one otherwise", and
sets `bCannotCriticallyStrike`, `bCannotBeRetaliatedAgainst`, `bCannotLeech` and
`bCarriesNoWeaponSubType`. The nova sets none of them. An ordinary nova lands
about 679 and the energy shield usually takes it; a critical one lands about
5,450, about 8 times as much.

### How a Rift differs from an ordinary tier 1 dungeon

| | Ordinary tier 1 | Demonic Quest dungeon (Rift), tier 1 | Source |
|---|---|---|---|
| Floors | 5 to 10 on an Outpost | always 4 | `CataclysmSurge.cpp` lines 547-585 |
| Modifiers | 1 (2 if Sacrificial) | 8, from 13 Demonic rows | `CataclysmDungeonModifier.h` lines 104-129; `CataclysmEmpireRun.cpp` lines 308-330 |
| Chance Brand of the Aggressor is among them | about 1 in 14 | 8 in 13 (62%); 11 of the 16 Rifts in the log | the even draw |
| Boss at a floor's exit | last floor only | every floor (Elite) | `CataclysmFloorBrief.cpp` line 107 |
| Creatures killed per floor (log) | 68 to 139 | 169 to 256 | the log |
| Common creature's Enemy Score, first / middle / last floor | 78 / 222 / 366 (Timed, 5 floors) | 251 / 342 / 524 | `sim/cataclysm_sim/scoring.py` |

At level 100 the player's Power Score is far above tier 1's maximum, so creatures
dealt 0 to 750 to health per Rift. Creature strength is not what the owner felt.

These figures come from a read-only investigation of the code and the log
(a scratch parser, not committed). **Not found:** the "extra shield pool" the
owner mentions; no Rift rule grants a shield, and it is probably the player's
energy shield. The rule that leaves the player at 1 health when a hit lands at
full health was seen in the log (73 of 78 critical novas at full health left the
player at 1) but not located in code.

### Recommendation

1. **Fix the fault: the Brand nova is never a critical strike, is not
   retaliated against, does not leech and carries no weapon sub-type**, the same
   four settings as the overkill explosion. A C++ change of four lines and a
   test; it needs the build machine. The log also shows the player's own
   retaliation firing back at the player 20 to 205 times per Rift, which the
   same change stops.
2. **Decide whether a burn tick counts as "hitting an enemy"** for the Brand's
   stacks. The counter (`CataclysmDungeonGameMode.cpp` lines 24382-24419) checks
   only that a blow from the player landed on an enemy; between two novas the
   log shows about 13 of the player's own blows where 20 are needed, so burns
   probably count. Recommended: only direct hits count, because the row says
   "Hitting an enemy" (judgement).
3. **Then play a tier 1 Rift again before changing anything else.** Blood Altar
   and the eight modifiers are as ruled; whether they are too much cannot be
   judged while the nova fault dominates.

### Open questions

1. Eight modifiers at tier 1 add about 65 to 105 to every creature's Enemy Score
   against a tier width of 385. The owner ruled eight; keep it at tier 1?
2. Blood Altar's pulse is 30% of maximum health whatever the tier. Intended?

## 4. Floors look alike and the exit can be guessed (#3036)

### Why the exit can be guessed

**The entrance and the exit are always the two ends of the longest walk on the
floor, found from the floor's top-left corner.** `GenPlaceEndsFarApart`
(`game/Source/Cataclysm/Dungeon/CataclysmFloorGenerator.cpp` lines 217-263)
takes the first walkable cell in row order (the top-left of the grid), puts the
entrance at the cell furthest from it, and puts the exit at the cell furthest
from the entrance. So the entrance is usually near one corner of the grid and
the exit near the opposite one, on every floor of every dungeon.

**Every ordinary floor uses the same layout family.** `ACataclysmDungeonGameMode::Layout`
defaults to Halls (`CataclysmDungeonGameMode.h` line 330), and
`FCataclysmDungeonFloorRules::LayoutFor` (`CataclysmFloorBrief.cpp` lines 78-93)
changes it only for a Horde dungeon, which gets an Arena. The Caverns family is
built (`GenCarveCaverns`, line 636) but nothing selects it except a console
variable (`Cataclysm.DungeonLayout`); no asset under `game/Content` names it.

### Measured

A Python re-implementation of the Halls generator, written from the C++ for this
issue (`RollShape`, `GenCarveHalls`, `GenKeepLargestRegion`, `GenPruneDeadEnds`,
`GenPlaceEndsFarApart` and `Generate`, with Unreal's random stream as
`sim/analyse_placement_seeds.py` already writes it). **It follows the C++ draw
for draw but has not been compared with the game's floors cell by cell**, so its
figures are for the algorithm, not proven for the shipped floors. 400 floors,
dungeon seeds 1000 + 7919k, floors 1 to 40. "North-west" is the quarter of the
grid with the lowest X and Y; how that maps to the screen depends on the camera,
but it is the same quarter every time.

| Measure | Today |
|---|---|
| Entrance in the south-east quarter of the grid | **73%** (292 of 400) |
| Exit in the north-west quarter | **71%** (283 of 400) |
| Exit in the quarter diagonally opposite the entrance | 74% |
| Exit within the outer fifth of the floor on some side | 97.5% |
| Walk from entrance to exit | median 284 m (10th to 90th percentile 236 to 368 m); 71 s at the Default class's 4 m/s with nothing in the way |
| That walk as a share of the longest walk from the entrance | 100% (by construction) |
| Rooms per floor | median 6 (10th to 90th percentile 4 to 15) |

### Two alternatives, measured the same way

| Measure | A: entrance in a random room; exit a random cell 50% to 80% of the longest walk away | B: entrance in a random room; exit in a random other room at least 50% of the longest walk away |
|---|---|---|
| Entrance by quarter (SE / SW / NE / NW) | 102 / 93 / 115 / 90 of 400 | 96 / 89 / 114 / 101 |
| Exit by quarter | 91 / 119 / 89 / 101 | 115 / 110 / 90 / 85 |
| Exit within the outer fifth | 62.7% | 43.5% |
| Walk entrance to exit | median 136 m (104 to 188) | median 152 m (116 to 208) |

### Recommendation

1. **Place the exit by rule A (proposal: 50% to 80% of the longest walk from the
   entrance), and the entrance in a random room.** The exit's quarter becomes
   close to even, and the walk to it is about half of today's. Both are what the
   owner asked for: "the exit's place cannot be guessed" and "walking from one
   corner to the opposite one isn't fun". The floor stays one connected piece,
   so the exit stays reachable, which is the guarantee the two-sweep rule was
   chosen for.
2. **Use the Caverns family for a share of floors (proposal: one dungeon in
   three, chosen per dungeon from its seed).** It is already built and tested;
   only the choice is missing.
3. The floor's size (32 to 48 cells a side, 4 m a cell) does not need to change
   for this.

**What changes in code:** `GenPlaceEndsFarApart` and its comment in
`CataclysmFloorGenerator.cpp`; the layout choice in
`FCataclysmDungeonFloorRules::LayoutFor`. The automation tests in
`game/Source/Cataclysm/Tests/CataclysmFloorGeneratorTests.cpp` that assert the
ends are the longest walk would change. The floor's stated two-to-five-minute
pace (`tools/tests/test_a_dungeon_floor_is_a_walk_not_a_room.py`) is about the
floor's size and is not affected.

**Research:** how shipped games place a level's exit was not looked up for this
issue. Rule A and its band are judgements, and the genre should be checked
before the band is fixed.

### Open questions

1. The 50% to 80% band halves the straight walk to the exit, from about 71 s to
   about 34 s at 4 m/s with nothing in the way. The owner set two to five
   minutes per floor on 2026-08-21, including fights and searching. Is a
   shorter walk wanted, or should the band be higher (for example 65% to 90%)?
2. Should the Demonic Guide, which leads the player to the exit, still be
   offered once the exit is less predictable?
3. Before building: a C++ automation test that measures the shipped generator's
   entrance and exit quarters over a few hundred seeds would confirm the Python
   figures. It needs the build machine.
