# Cataclysm — Unreal project

The game. `sim/` at the repository root is a separate Python model of the empire
layer, used to derive tuning numbers; it is not part of this project and does not
build with it.

## Requirements

| | |
|---|---|
| Engine | **Unreal Engine 5.9.0** (changelist 61469031), installed at `C:\Users\iamst\Epic Games\UE_5.9`, not under Program Files. The tools read it from `tools/unreal_build.py`'s `ENGINE_ROOT`; set `UE_ROOT` for an install elsewhere. The previous engine was 5.8.1, changelist 56057345 |
| Compiler | Visual Studio 2022 with the **Desktop development with C++** workload |
| Windows SDK | 10.0.22621 or later |
| Git LFS | Required. Assets are stored through it; see `.gitattributes`. |

The engine bundles its own .NET 10 runtime. A system-wide .NET 10 install is not
needed, and running `UnrealBuildTool.exe` directly will fail without one — use the
batch files below, which set up the bundled runtime.

## Build

Generate Visual Studio project files. They are not committed, because
UnrealBuildTool regenerates them from the `.uproject` and the `Source` tree:

```
"C:\Users\iamst\Epic Games\UE_5.9\Engine\Binaries\ThirdParty\DotNet\10.0\win-x64\dotnet.exe" ^
  "C:\Users\iamst\Epic Games\UE_5.9\Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.dll" ^
  -projectfiles -project="%CD%\Cataclysm.uproject" -game -rocket -progress
```

Build the editor:

```
"C:\Users\iamst\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" ^
  CataclysmEditor Win64 Development -Project="%CD%\Cataclysm.uproject" -WaitMutex
```

Build the packaged game:

```
"C:\Users\iamst\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" ^
  Cataclysm Win64 Development -Project="%CD%\Cataclysm.uproject" -WaitMutex
```

A clean build of both targets takes about 90 seconds on the reference machine
(Ryzen 7 9800X3D, 32 GB, RTX 3070). That will grow substantially as real code
lands.

**To find compile faults without a build**, run one of these from the repository
root. Neither takes the Unreal lock, so another session may be using the engine:

```
python tools/compile_check.py          # what this branch changes since it left origin/development
python tools/compile_check.py --all    # every file; some minutes
```

It makes the generated headers, puts the source files into the groups
UnrealBuildTool would make, and has the compiler read each group without writing
anything. It needs one checkout on the machine that has been built, for its
compiler options. **It does not check linking**: a function that is declared, called
and never written passes.

## Module layout

Three modules, split so that the strategy layer stays testable on its own and
editor tooling can never reach a packaged build.

| Module | Type | What belongs in it |
|---|---|---|
| `Cataclysm` | Runtime | The primary game module. Player, combat, abilities, items, dungeons, user interface. |
| `CataclysmEmpire` | Runtime | The empire and strategy layer: the day clock, cities, surges, dungeon timers and resolution, the empire upgrade tree. |
| `CataclysmEditor` | Editor | Editor-only tooling: data import and validation, asset actions, the spreadsheet-to-DataTable pipeline. |

Two targets:

- `Source/Cataclysm.Target.cs` — the packaged game. Ships `Cataclysm` and
  `CataclysmEmpire` only.
- `Source/CataclysmEditor.Target.cs` — the editor. Adds `CataclysmEditor` on top.

### Why the empire layer is its own module

It is a port of the Python rig in `sim/`, whose rules are deliberately plain
arithmetic on plain structs so they transliterate directly. Keeping it separate
means it can be tested without combat, rendering or input, and it makes the
dependency direction explicit.

**`CataclysmEmpire` must not depend on `Cataclysm`.** The dependency runs one way:
the game module may use the empire layer, never the reverse. `CataclysmEditor`
depends on both.

## What is here

The Gameplay Ability System is wired up.
`Source/Cataclysm/Cataclysm.Build.cs` takes `GameplayAbilities`, `GameplayTags`
and `GameplayTasks` as public dependencies, and `Source/Cataclysm/AbilitySystem/`
holds an ability system component, five attribute sets (primary attributes,
vitals, combat, resistances, class resource), the damage calculation, seven
shared skill templates that the designed skills are configured from, and the
two-team friend-or-foe model. `game/docs/ability-system.md` explains where the
component lives and why.

`Content/` holds generated assets, third-party asset packs, and a place for
authored work. [`docs/content-layout.md`](docs/content-layout.md) is the full
convention: where things go, what they are called, and the three rules that are
easy to get wrong.

**Generated. A generator owns these and overwrites them wholesale.** Do not edit
them by hand.

| Path | What it is |
|---|---|
| `Content/Maps/L_Sandbox.umap` | A flat test level: a floor, a directional light and sky, a player start and a navigation bounds volume. Built by `tools/generate_input_assets.py`, which owns it. No enemy is in the map — `ACataclysmGameMode` spawns them at play time. Reached only by opening it in the editor since issue #2733 slice 2, and not cooked into the packaged game since the owner's ruling of 2026-12-03. |
| `Content/Maps/L_FrontEnd.umap` | The level the game and the editor open on: a player start and nothing else, its world settings naming `ACataclysmFrontEndGameMode`, which shows the character select screen. Built by `tools/generate_interface_assets.py`, which owns it. The editor opened on `L_Sandbox` until issue #2733 slice 2, so pressing Play now opens the front end. Issue #753. |
| `Content/Maps/L_Capital.umap` | The capital, the empire map's home: a floor, a directional light and sky, and a player start, its world settings naming `ACataclysmCapitalGameMode`, which loads the chosen character, spawns no creatures and opens the empire map. Start and every Continue not saved inside a dungeon open it. A Walk button on its map takes the character to `L_Dungeon` to walk that dungeon, and the end of the walk brings it back here (since issue #2733 slice 3). Built by `tools/generate_capital_map.py`, which owns it. Issue #2733. |
| `Content/Data/` | Thirty-five DataTable assets: twenty-seven imported from the design workbook, two from the simulation package's enemy model, and six from the tree files: the class passive trees and the empire upgrade tree. See below. |
| `Content/Input/` | The Enhanced Input mapping contexts, twenty-two input actions and the input config data asset. Built by `tools/generate_input_assets.py`. |

**Not in git.**

| Path | What it is |
|---|---|
| `Content/Paragon*/` | Twelve free Fab character packs: six, 17.31 GB, supplying the art for the vertical slice enemies, and six, 14.02 GB, for War's creatures (2026-12-10); and a thirteenth, Greystone, for War's Cataclysm boss (2026-12-11, not measured). Re-acquired from Fab rather than committed. [`docs/enemy-source-assets.md`](docs/enemy-source-assets.md) says which pack plays which enemy. |
| `Content/Developers/` | Unreal's per-user sandbox. Not project content. |

**Authored, and committed.**

| Path | What it is |
|---|---|
| `Content/Enemies/<Cataclysm>/<Enemy>/` | Blueprints, animation Blueprints, retargeted animations and material instances for one enemy. Only `Enemies/Demonic/Brute/` exists so far and it is still empty, because the Brute is entirely C++. |

**Work derived from a third-party pack must not be saved inside that pack's
folder.** Those folders are excluded from git, so an asset saved there is dropped
by `git add` with no error and no warning. Guarded by
`tools/tests/test_third_party_packs_are_not_committed.py`.

## What is not here yet

- **Fourteen characters have art. Everything else is an engine primitive.** The
  Brute wears the Paragon Rampage model, the Abyssal Warden wears GruxMolten
  from the Paragon Grux pack, the Succubus
  wears SM_Countess from the Paragon Countess pack, and the Gatekeeper wears
  Sevarog. War's Shieldbearer, Archer and Legionary wear Paragon's Terra,
  Sparrow and Feng Mao, each in a skin the owner has still to confirm (slice 1a
  of the War creatures plan, 2026-12-10), and its Gunner, Diver and Centurion
  wear Murdock, Serath and Kwang the same way (slice 1b, the same day). The
  Death boss's headstones wear HauntedVillage's tombs under Sevarog's green
  flame (the owner's picks, 2026-12-11). The Warlord, War's Cataclysm boss,
  wears Paragon's Greystone in the White Tiger skin with its tiger helm
  (slice L1a, 2026-12-11; the helm is provisional). The Void Nexus, the Void
  Cataclysm's boss, wears the Paragon Minions pack's golem, Prime Helix, in
  black and purple (step 6 of the Void plan, 2026-12-21). The Void's Voidling
  wears bodies of our own and names that pack's melee lane minion in its Dusk
  colours only for `Cataclysm.OwnBodies` 0, and for when their files are absent. The Void's Watcher and its Angler wear bodies of
  our own from `game/Content/Creatures`, and the Watcher's dropped eyes the Voidling's;
  `CataclysmVoidBodies.cpp` alone says so (2026-12-24). The count is of character classes
  naming a Paragon content path, so the Wraith, the Lich, the Psyker and the
  Void's Rift Duelist, which
  wear packs of their own, and the Imp and the Corrupted Sentinel, whose bodies
  are our own since 2026-12-23, are not in it, and nor are the graveyard's arch,
  steps and bier or the soul ember, which are not characters. The Hellhound
  wears four bodies of our own since 2026-12-24 and is not in it either. The
  training dummies are still primitive meshes from
  `/Engine/BasicShapes/`. **The Imp stands
  1.04 to 1.12 metres high** since 2026-12-23, which answers issue
  [#760](https://github.com/sdubois777/Cataclysm/issues/760): the person-sized
  minion it wore before is gone. The six free
  Paragon packs that will play the seven vertical slice enemies are downloaded
  into `Content/` but are excluded from git, so on a fresh clone both fall back
  to a primitive and say so in the log. **Only the Brute has an animation
  Blueprint.** The other three play single clips instead, so their attacks are
  visible but their walks do not blend and are rate-scaled to the speed each
  creature is designed to move at. Which pack plays which enemy, and
  the animation durations measured from them, are in
  [`docs/enemy-source-assets.md`](docs/enemy-source-assets.md). There are still
  no authored materials, particle systems or sounds, and the asset and animation
  pipelines for everything Paragon does not cover are still being chosen (issues
  [#17](https://github.com/sdubois777/Cataclysm/issues/17),
  [#18](https://github.com/sdubois777/Cataclysm/issues/18) and
  [#19](https://github.com/sdubois777/Cataclysm/issues/19)).
- **A dungeon generates, can be walked down, and has a bottom.** `L_Dungeon`
  builds one floor from a seed when play begins
  and stands the player on it. The floor is a grid of four-metre cells carved
  by one of three layout families, drawn as untextured blocks, with a
  navigation mesh over it that a character can path across. Creatures stand on
  it, the stairs down build the next floor — except in a Horde dungeon, which
  has none and reaches its next floor by the player beating the wave standing in
  the arena — and the last floor of a dungeon ends with a Gatekeeper. **What `L_Dungeon` still does not have on its own is an
  empire behind it** — no city, no timer, no resolution — so pressing Play
  gives a dungeon ten floors deep with no consequences off it. `L_Sandbox` is
  still where creatures are fought without a floor (issues
  [#40](https://github.com/sdubois777/Cataclysm/issues/40) and
  [#41](https://github.com/sdubois777/Cataclysm/issues/41)).
- **Every screen is a first version nobody has designed, and the heads-up display
  is still drawn on the canvas.** The screens are UMG: the logic is a C++
  `UUserWidget` and the layout a Widget Blueprint that
  `tools/generate_interface_assets.py` makes once and then leaves alone — a dark
  panel of plain headings and lists (`docs/DECISIONS.md`, 2026-08-24). There are
  eleven, and `WBP_ChoiceButton` is the button they all copy: the character
  select and new-character screens the game opens on (`L_FrontEnd`), the
  character creator, the character sheet, the passive tree, the skill choice
  screen, the empire map, a city's screen, the empire upgrade tree (since
  2026-11-18, issue [#2741](https://github.com/sdubois777/Cataclysm/issues/2741)
  slice 2), what a floor object offers, and the floor's dungeon modifiers. The
  carried inventory, `UCataclysmInventoryWidget`, is UMG built wholly in C++.
  `ACataclysmHUD` still draws the rest on the canvas: the empire status bar, the
  player's pools and potions, the skill bar, bars and names over creatures, and a
  floating number where each blow lands. The minimap is not built (issue
  [#49](https://github.com/sdubois777/Cataclysm/issues/49)), and the port of the
  canvas overlay to UMG is issue
  [#650](https://github.com/sdubois777/Cataclysm/issues/650).
- **The game saves itself and cannot load what it saved.** Three `USaveGame`
  records in `Source/Cataclysm/Save/` are written as JSON, with a schema
  version, and only the current version is read: an older save is refused and left
  on disk (issues [#529](https://github.com/sdubois777/Cataclysm/issues/529) and
  [#2928](https://github.com/sdubois777/Cataclysm/issues/2928), 2026-11-27); `UCataclysmSaveWriter` writes them on a 15 second
  clock and immediately when a fight starts, a creature dies, health falls
  through half, or an item moves, and **a death is written before the frame
  ends** (issue [#750](https://github.com/sdubois777/Cataclysm/issues/750)); and a live floor can be read into a
  record and put back with every creature's damage kept (issue [#751](https://github.com/sdubois777/Cataclysm/issues/751)).
  **Nothing reads a save back at start-up**, because nothing chooses between
  starting a run and continuing one, so `ACataclysmGameMode` begins a fresh
  run each session and its files are never read.
- **An empire that only moves when a console command says so.**
  `CataclysmEmpire` holds four things. `UCataclysmDayClock` advances the day,
  counts every dungeon's resolve timer down and pauses the one the player is
  standing in (issue
  [#41](https://github.com/sdubois777/Cataclysm/issues/41)).
  `UCataclysmEmpireMap` lays out the 25 cities, opens a lane into the empire
  when one falls, seals it again when one is retaken, and answers how many more
  cities must fall before the Cataclysm reaches the Pillar (issue
  [#1081](https://github.com/sdubois777/Cataclysm/issues/1081)).
  `UCataclysmSurgeScheduler` decides when the next wave comes, how many dungeons
  it brings, which cities they land on and how deep each one is (issue
  [#1083](https://github.com/sdubois777/Cataclysm/issues/1083)).
  `UCataclysmEmpireRun` owns those three and advances a day: a wave lands, timers
  move, every Siege takes its daily share, an ordinary dungeon that runs out
  takes points off its host city and leaves the map, a Quest dungeon that runs
  out takes an ordinary dungeon's hit off its host and then refreshes and may
  move, a city whose defence reaches zero falls, and its fall opens
  the lane behind it (issue
  [#1084](https://github.com/sdubois777/Cataclysm/issues/1084)). Every run the
  game begins fires its first wave on day 0, before any day has passed, so a new
  run's map shows its dungeons at once; the simulation in `sim/` still lands it on
  day 1 (issue [#2733](https://github.com/sdubois777/Cataclysm/issues/2733)). The module also
  holds `Empire/CataclysmDungeonKind.h`, the two enumerations naming what kind a
  dungeon is and what it does differently, which moved down from the `Cataclysm`
  module so that both modules can name the same kind, city upgrades
  (`Empire/CataclysmCityUpgrade.h`), and `Empire/CataclysmSeedMix.h`, the one
  function every random stream either module derives takes its seed from, so
  that no two streams are a fixed distance apart (issue
  [#2749](https://github.com/sdubois777/Cataclysm/issues/2749)'s placement
  seeding slice). **It reads the empire upgrade tree's city
  nodes**, since issue [#2741](https://github.com/sdubois777/Cataclysm/issues/2741)
  slice 3a: `FCataclysmEmpireTreeBonuses` (declared in `Empire/CataclysmEmpireMap.h`,
  its rules in `Empire/CataclysmEmpireTreeBonuses.cpp`) is what the `Cataclysm`
  module adds the bought nodes up to, and the map, the timers and the surge gap
  apply it where each number is read. None of it is saved: the saved cities,
  timers and next surge day hold the base, so a load cannot count it twice.
  Since slice 3b the run also acts on the seven nodes that act at an event --
  a retake, a run day, a clear, a reclaim, a Sanctuary's fatal hit, an upgrade's
  age -- and what those count is saved, on the run record at version 9: the
  clears since the last surge, the cities reclaimed, whether the Last Stand
  has held, and the day each city upgrade was bought.

  **The layer knows which Cataclysms a campaign faces, and which one sent each
  dungeon.** `UCataclysmRoster` names the eight, draws the order a character adds
  them in from its seed -- the built ones, Demonic, Death and War, first, by the
  project owner's ruling of 2026-11-26 -- and answers how many quest dungeons each of them asks
  for. `UCataclysmEmpireRun` faces as many of them as the difficulty tier says,
  stamps every dungeon a surge lands with the Cataclysm that sent it, counts
  cleared quest dungeons per Cataclysm rather than only per run, and answers
  whether the Cataclysm dungeon has been unlocked: **half of the active
  Cataclysms, rounded up, with each of them having met its own objective count**,
  which the project owner ruled on 2026-09-06. Until issue
  [#1357](https://github.com/sdubois777/Cataclysm/issues/1357) none of that
  existed and neither rule the owner had given could be built. **What is still
  generic is how the eight differ in attack** — the simulation gives each its own
  shape of wave and this draws uniformly, issue
  [#53](https://github.com/sdubois777/Cataclysm/issues/53). **The unlock opens
  the Cataclysm boss dungeon**, since 2026-11-02: the quest clear that meets it
  puts the boss on the board on no city (the owner, verbatim, "On no city
  (Recommended)"), where it never bites a city and no timer runs out on it, as
  deep as its roll plus every ordinary dungeon defeated in the run, before it
  opened and after. **Beating it wins the run**, since slice 6e of issue
  [#1324](https://github.com/sdubois777/Cataclysm/issues/1324) (2026-11-03): the
  character is paid the first-kill 10 passive points for its draw's Cataclysm at
  that tier, its tier rises by one (held at 8) before its record is written, the
  walk's owed days are not run, and its next run begins at once against the won
  run's Cataclysms and one more, with a line on the map saying the last run was
  won. This said no run was won yet. The empire map shows the boss, since
  2026-11-03 (slice 6c; below). This said the enemy capital and the loss
  condition were missing until then; the owner had answered both on 2026-09-06.

  **Every dungeon a surge creates has a sub-type, and six of the seven do
  something.** The dungeon the player walks carries it into the creature-scoring
  model. A Cow Level costs twice the days to walk and the walk-shortening city
  upgrade does not apply to it; a Siege takes 1% of its host city's maximum
  defence and maximum population every day it stands, and a city may hold only
  one; a Sacrificial dungeon carries twice as many dungeon modifiers, which is
  the paragraph below.

  **And three of them change the floors the dungeon generates.**
  `FCataclysmDungeonFloorRules` in
  `game/Source/Cataclysm/Dungeon/CataclysmFloorBrief.h` turns what a dungeon is
  into what one of its floors is, and three sub-types read it. A **Volatile**
  dungeon re-draws its dungeon modifiers on every floor, so its creatures are
  worth a different amount on floor 3 than on floor 2. An **Elite** dungeon
  stands a Gatekeeper on every floor's exit rather than only on its last. A
  **Horde** dungeon is one arena and its floor count is its wave count: it
  carves one open space and fights every one of its floors as a wave into that
  same space, so a 20-floor Horde dungeon is 20 waves. Each wave spawns around
  the outside of the arena and runs at the player, every creature in it notices
  from thirty times its ordinary distance so all of them come, the next wave
  arrives when a tenth or less of the last is still standing, and there are no
  stairs — the way to the next floor is beating the wave. Its floor count, its
  day cost and what it is worth are all unchanged. The project owner's four
  rules for it are `docs/Cataclysm_GDD_v2.md`'s **Horde Dungeons** section.
  Every other dungeon keeps a boss on its last floor and nothing else changes.

  **Timed alone is still rolled and named and changes nothing**, because it is a
  clock on the run and a reward multiplier rather than anything about a floor.
  One further part of the Siege — what "pauses city
  upgrades" means — is undecided rather than unbuilt. What "increases in power
  by N points per day" means was settled by the owner on 2026-09-05 as the
  damage it does to the city and population, and the N was cut from 10 to 2.5 on
  [#1349](https://github.com/sdubois777/Cataclysm/issues/1349) on 2026-09-06.
  Issues
  [#41](https://github.com/sdubois777/Cataclysm/issues/41) and
  [#1293](https://github.com/sdubois777/Cataclysm/issues/1293).

  **Every dungeon carries dungeon modifiers, and as of 2026-10-23 119 of the 123
  do what their rows say.** `UCataclysmDungeonModifierRules` gives a dungeon one modifier per
  difficulty tier, doubled for a Sacrificial one, drawn without repeats from the
  modifiers of every Cataclysm the run is facing. The sum of their danger scores
  is the dungeon's Modifier Score, which
  `ACataclysmDungeonGameMode::EnterEmpireDungeon` carries over when the player
  walks in, and which makes every creature on every floor worth more experience
  — and nothing else yet. The design says it should make them harder too, and
  on 2026-09-11 the project owner kept that: creature health and damage are to
  follow the enemy score on every floor, which is issue
  [#1569](https://github.com/sdubois777/Cataclysm/issues/1569).
  Before this, `game/Data/DungeonModifiers.csv` had held 117 rows that nothing in
  the game had ever read, and the Modifier Score was a hard-coded zero.

  **As of 2026-12-03, 121 of the 123 modifiers do what their rows say, one does
  part of it, and one is a name and a number.** Counted from
  `UCataclysmDungeonModifierEffects::BuiltStateOf` against every row of
  `game/Data/DungeonModifiers.csv`: every Celestial, Chaos, Death, Demonic,
  Famine and Pestilence row is built; Void's Insanity Bursts is partly built,
  because its "attack allies" waits on co-op; the Generic Corrupted Stalker is
  built since 2026-11-17, when the last six of its seven non-War entries were
  authored (issues [#1308](https://github.com/sdubois777/Cataclysm/issues/1308)
  and [#2580](https://github.com/sdubois777/Cataclysm/issues/2580)), and was
  partly built from 2026-10-25 until then; War's Siege Lines (`War_Siege_Lines`)
  is built since 2026-12-03, when it replaced Battlefield Tactics, which was not;
  and War's Supply Lines is not built. The rules
  live in `UCataclysmDungeonModifierEffects` and `FCataclysmDungeonFloorRules` in
  `game/Source/Cataclysm/Dungeon/`: some change the player's own numbers once a
  floor, some change while the player plays on the dungeon game mode's
  quarter-second beat, and some place things on the floor. `docs/DECISIONS.md`
  records each rule and every number in it that is a judgement rather than its
  row's. **Nothing on screen yet shows the player a stack or a lost point**,
  which is issue
  [#1591](https://github.com/sdubois777/Cataclysm/issues/1591). A panel in the
  top right corner of the screen lists the modifiers in force on a floor and
  marks the ones that do nothing yet, and `Cataclysm.DungeonModifiers` puts
  chosen modifiers on the dungeon being played, by row key or by name. The one
  Generic modifier, the Corrupted Stalker, is never drawn into a slot: the project
  owner ruled it is granted separately, and since 2026-10-25 every dungeon has an
  independent 5% chance of carrying it (`UCataclysmEmpireRun::GiveModifiers`,
  issue [#1308](https://github.com/sdubois777/Cataclysm/issues/1308)). What it does
  on a floor is not built. Two further gaps are open. A
  Sacrificial dungeon's doubled modifiers cannot be shed by sacrificing
  materials, because there is nothing to sacrifice to. And **no modifier is
  rarer than any other**: which ones a dungeon gets is an equal chance across the
  pool, which the project owner ruled on 2026-09-07 because no design document
  states a selection rule. That is the absence of a designed rarity rather than
  one, and `docs/DECISIONS.md` records what was rejected alongside it. Issue
  [#41](https://github.com/sdubois777/Cataclysm/issues/41).

  **A dungeon modifier can now react to a hit, a death or a skill used, and
  none does yet.** `UCataclysmCombatEvents`, a world subsystem in
  `game/Source/Cataclysm/AbilitySystem/`, sends `OnHit` once a blow's damage is
  worked out on the character it landed on, `OnDeath` when a death is recorded,
  and `OnSkillUsed` when a skill is paid for or a creature starts an ability. A
  hit or a death names the skill that dealt it, and whether the blow was melee,
  ranged or a spell and whether a boss dealt it. A death names the character
  credited with it and, for a minion's kill, the minion that dealt it. Nothing
  is built when nothing listens. `docs/DECISIONS.md` records what each notice
  carries. Issue
  [#41](https://github.com/sdubois777/Cataclysm/issues/41).

  **A dungeon can still have no sub-type; nothing a surge creates has one.** One
  entered outside the empire has none. A Siege rolled for a city that already
  holds one is spread across the other six sub-types in proportion to their
  weights, rather than being rolled again or left plain: measured at none at all
  over twenty campaigns and 10,914 simulated days.

  **A Cataclysm dungeon may not be a Cow Level or a Siege, and those are the only
  pairs of the twenty-eight that are barred.** The owner ruled the first on
  2026-09-06 because a Cow Level Last Stand was losing the doubled walk it is
  supposed to keep; the situation was removed rather than the symptom repaired.
  The coordinating session barred the Siege on 2026-11-02, because the boss
  dungeon stands on no city and a Siege's whole effect is a daily bite on one.
  `BarredSubTypeOn` and `AlsoBarredSubTypeOn` are the rule and `RollSubType`
  takes both off the line before its single draw, so the weight is spread over
  the other five and no second draw is taken. **Nothing may be inferred from them
  about any other pair** — the other 26 stay legal. Issue
  [#1333](https://github.com/sdubois777/Cataclysm/issues/1333). The rule fires
  on the boss dungeon a run earns, since 2026-11-02; until then nothing built a
  Cataclysm dungeon and it only answered.

  `Empire/CataclysmCityUpgrade.h` names what a city upgrade does, how many slots
  a city has — three, or two on Heretic — and which effects are built.
  A city holds what it bought, `UCataclysmEmpireRun::BuyCityUpgrade` spends a
  slot, and since issue #2825 a purchase takes days to build: 6, 12 or 24 by the
  upgrade's tier (`UCataclysmCityUpgradeRules::BuildDaysFor`). It waits on the
  city's `Building` list, `UCataclysmEmpireRun::AdvanceCityBuilds` counts a day of
  it each day the city is neither fallen nor besieged, and it does nothing until
  it is finished. And **fourteen of the 24 upgrades in `game/Data/CityUpgrades.csv` do
  something**: the ten Architect ones, which raise a city's maxima, restore its
  defence and population, resist what a dungeon takes, repair it on a schedule,
  and disperse the dungeons standing on it; and all four Explorer ones that shape
  the dungeons a city receives. Those four are applied by
  `UCataclysmSurgeScheduler` as a dungeon is rolled: two move its floor count,
  one lowers the days walking it costs, and the fourth stops a city being a
  target once it holds its cap of dungeons, so the wave lands elsewhere rather
  than the dungeon vanishing.

  Since issue #2838 the cleanse, the last resort, is built as well: offered from
  difficulty tier 3 and once a run (`UCataclysmEmpireRun::bCleanseBoughtThisRun`),
  it removes half of each standing city's dungeons, soonest first, leaving Quest,
  Fallen City and Cataclysm dungeons, and takes half of what each city holds
  (`UCataclysmEmpireRun::CleanseEveryCity`). Its tests are in
  `Tests/CataclysmCityCleanseTests.cpp`.

  Since issue #1265 a bought upgrade can be raised to tier 2 and tier 3 in its
  own slot, for the next tier's gold and build days
  (`UCataclysmEmpireRun::RaiseCityUpgrade`); it acts at its old tier until the
  raise is finished, when `UCataclysmEmpireMap::RaiseUpgrade` sets the new
  tier's figures. Its tests are in `Tests/CataclysmCityUpgradeRaiseTests.cpp`.

  Since 2026-12-30 what a player owns from earlier runs opens with the run's
  tier (`UCataclysmEmpireRun::OpenTier`): tier 2 of a city upgrade can be raised
  from difficulty tier 2 and tier 3 from 3, and the run counts the gold it
  earned and the gold of earlier runs it used, so that only 50,000, 150,000 or
  400,000 of the earlier gold can be used before tier 4
  (`UCataclysmEmpireRun::UsableGoldOf`). The balance itself is the `Cataclysm`
  module's. The count's tests are in `Tests/CataclysmEarlierGoldTests.cpp`.

  Since issue #51 slice B2 Demonic's Infernal Rifts are on the map: a Rift is a
  Quest dungeon Demonic sent (`FCataclysmDungeon::IsARift`), four floors with
  eight modifiers, opening on any standing city but the Pillar; every 5 days an
  unsealed Rift sends a Basic Demonic dungeon to a neighbour a surge could target
  (`UCataclysmEmpireRun::SendFromRifts`), and a death in one brings a surge
  (`SurgeForADeathInARift`). Nothing about them is saved beyond what a dungeon
  already saves. Its tests are in `Tests/CataclysmRiftsTests.cpp`.

  **Depth and reward are the same axis; depth and time are not, once a player has
  invested.** A floor costs one day to begin with, so the two floor upgrades move
  the resolve timer with the floor count — a deeper dungeon is slower to walk,
  worth more, and slower to bite. Neither changes what the dungeon takes from
  its city: `FCataclysmDungeon::BiteScale` sizes the hit by the floors the
  dungeon was rolled with, and `UpgradeFloors` holds what the upgrades moved.
  The upgrade that lowers the days a dungeon takes
  to walk moves **only** that: `FCataclysmDungeon::WalkDays` is separate from
  `Floors`, so a fifty floor dungeon can be made to cost twenty-five days while
  staying fifty floors deep, worth what that is worth, and biting on the same
  schedule. A walk is a whole number of days, rounded to the nearest, and
  `UCataclysmEmpireRun::WalkDaysForFloor` charges each floor whole days that add
  up to it; `UCataclysmEmpireRun::SpendFloorTime` spends them through the
  ordinary day loop.

  The other ten are refused at purchase rather than sold, because each waits on a
  system that does not exist — a dungeon sub-type roll, a walk that reads a
  city's reward upgrades, or an upgrade tier above one.
  `Cataclysm.CityUpgrades` lists what a city can buy, with each price, and marks
  the ones that do nothing yet; `Cataclysm.BuyCityUpgrade` spends the slot, as the
  city screen does. It costs the character playing gold — 10,000 at difficulty
  tier 1, scaled to the run's tier — and takes effect at once, because no build
  time is designed (issues
  [#1264](https://github.com/sdubois777/Cataclysm/issues/1264) and
  [#2742](https://github.com/sdubois777/Cataclysm/issues/2742)).

  A run lives on `UCataclysmGameInstance`, which survives travelling between
  levels, and `UCataclysmEmpireMapWidget` draws it: the 25 cities in their
  diamond, each reading as sealed, exposed or fallen, with the day, the surge
  countdown and how far the Cataclysm is from the Pillar (issue
  [#1087](https://github.com/sdubois777/Cataclysm/issues/1087)).
  M opens and closes it, in both control schemes, and so does
  `Cataclysm.EmpireMap`; both start a run when there is none. M since
  2026-11-17 (issue [#2733](https://github.com/sdubois777/Cataclysm/issues/2733)
  slice 3), once the input assets are regenerated in the editor. The capital
  opens it on arrival.

  **The Cataclysm boss dungeon has a box of its own on the map**, since
  2026-11-03, because it stands on no city: once the run has opened it, the
  map panel's top left corner, where the diamond has no city, says "Cataclysm
  boss: 137 floors", and the cursor on it says who sent it, how many of its
  floors the ordinary dungeons defeated added, and that it never resolves. The
  status line counts the Cataclysms finished against the number that opens it,
  "1 of 5 Cataclysms finished; the boss dungeon opens when 3 are finished", and
  the opening is the screen's latest event until something later happens.
  Pressing the box says what it is (issue
  [#1324](https://github.com/sdubois777/Cataclysm/issues/1324) slice 6c); the
  **Walk** box under it enters it, since 2026-11-03 (issue
  [#2715](https://github.com/sdubois777/Cataclysm/issues/2715)), and so does a
  **Walk** button under each dungeon line on a city's screen. A press calls
  `ACataclysmDungeonGameMode::EnterEmpireDungeon` and closes the empire
  screens. It works only in a dungeon level, because there is no travel from
  the map (below); anywhere else the press is refused and the screen says why.
  `Cataclysm.EnterDungeon <id>` still walks any of them from the console.

  **`Cataclysm.OpenDungeon` walks a dungeon of one Cataclysm at any difficulty
  tier**, for playing one that is still being built, as the Void, which no run
  below difficulty tier 4 meets yet: `Cataclysm.OpenDungeon void 1 yes`. It begins
  a fresh run that faces only that
  Cataclysm and then does what a Walk button does, in the capital or in a dungeon
  level: it walks the shallowest ordinary dungeon, never a boss's. **It throws away
  the run in progress**, so while there is one it does nothing without the word
  `yes` and names the run that would go. The character is the real one and keeps
  what it earns. A number after the tier is the run's seed, which the line always
  prints, so the same floors can be opened again (step 5a of the Void plan,
  2026-12-21).

  **`Cataclysm.VoidTown [tier] [seed] yes` does the same for the Void and makes
  every floor of that dungeon a town** over a depth, in plain grey blocks: the first
  of four steps, and no other dungeon uses it yet. It throws away the run in
  progress in the same way (`docs/DECISIONS.md`, 2026-12-23).

  **`Cataclysm.WarField [tier] [seed] yes` does the same for War**: every floor is a
  battlefield with trenches across it, in plain grey blocks, the first of three steps.

  **Clicking a city opens its screen.** `UCataclysmCityScreenWidget` shows what
  the city is worth, the dungeons standing on it soonest to bite first, what it
  has already built, and one button per upgrade it can still buy; pressing one
  spends a slot. The ten upgrades whose effect is not built are shown in a
  section of their own with the reason beside each, rather than hidden, so the
  game does not look as though it has fourteen city upgrades rather than
  twenty-four.
  `UCataclysmCityScreenLayout` decides every word, for the reason
  `UCataclysmEmpireMapLayout` exists. `Cataclysm.CityScreen <cityId>` opens the
  same screen without the map (issue
  [#42](https://github.com/sdubois777/Cataclysm/issues/42)).

  Walking a dungeon spends the empire's days. `Cataclysm.EnterDungeon` starts
  one of the dungeons standing on the map, and each floor descended costs one
  day, and reaching the bottom takes it off the map so its host city stops being
  bitten by it (issue
  [#1092](https://github.com/sdubois777/Cataclysm/issues/1092)). **Nothing
  happens in the empire while the player is inside**, by the owner's decision of
  2026-10-24: the days a walk spends are counted, `UCataclysmEmpireRun::DaysOwed`,
  and run in order when the player leaves -- after a clear is credited, or after
  a death's resolve and before the death's own days. In those days the walked
  dungeon's own timer stays stopped and every other one counts, so a city can
  fall in them; the empire map's status line says how many days will pass.
  `Cataclysm.EmpireAdvance` refuses while a dungeon is being walked.

  **A walk is a trip from the capital and back, since issue
  [#2733](https://github.com/sdubois777/Cataclysm/issues/2733) slice 3.** A Walk
  button on the capital's map takes the character to `L_Dungeon`, which enters
  that dungeon on floor 1 once the character has loaded; the last floor's stairs,
  or a death, take it back to `L_Capital`, whose map then says what the walk did
  and what the days away did. Each trip is a save and a load: the level being left
  writes the character and run records and the next level loads them, so the
  character arrives with its level, experience, gear, health and potions and not
  its place. **To play the whole loop with one press of Play**, follow
  [docs/Play_Loop_Checklist.md](../docs/Play_Loop_Checklist.md): what to click,
  and what each step shows on screen and as a `PLAY LOOP:` line in the log
  (issue [#2733](https://github.com/sdubois777/Cataclysm/issues/2733) slice 4).
  **No walk can be left early**: a Walk press, `Cataclysm.LeaveDungeon`,
  `Cataclysm.EnterDungeon` and `Cataclysm.OpenDungeon` are refused while one is
  under way. `L_Dungeon` opened directly in the editor still enters a dungeon by a
  Walk button or the console. **Only walking a dungeon, dying in one, a respec, an upgrade at the forge
  and the console commands move the day**: a death
  inside a dungeon of the
  empire costs 5, 10 or 15 days by
  lethality mode, resolves an ordinary dungeon at once so that it hits its city
  and leaves the map, and stands the player up whole and sends it to the capital
  (issue [#41](https://github.com/sdubois777/Cataclysm/issues/41)); a death in the
  Cataclysm boss dungeon stands the player back up inside it. A respec of the
  empire upgrade tree costs the same 5, 10 or 15 days (issue
  [#2741](https://github.com/sdubois777/Cataclysm/issues/2741)), offered by the
  tree's screen, two presses, since slice 2, and so, since 2026-12-21, does a
  respec of the class passives, from the passive tree screen, and one of the
  attribute points, from the character sheet. An upgrade at the Cataclysmic Forge
  raises an item one gear level for a day and the residue's time penalty,
  offered by the forge's screen from the empire map's "Forge" button, two presses,
  ruled 2026-11-19; a combine of two upgrade stones costs no day, and the forge's
  other sixteen crafts are not built. The equipment a death costs in Hardcore and
  Heretic is not built. A fallen city does not
  become a retakeable Dungeon City (issue
  [#41](https://github.com/sdubois777/Cataclysm/issues/41)), the Last Stand does
  not fire when the path to the Pillar opens (issue
  [#43](https://github.com/sdubois777/Cataclysm/issues/43)), and the empire
  upgrade tree is game data whose points can be bought, chosen and respecced and
  are saved on the account record -- or, for a Solo Self-Found character, on its
  own character record -- but no screen offers it and no node acts yet
  (issue [#2741](https://github.com/sdubois777/Cataclysm/issues/2741)); until
  then the Python model in `sim/` is the only place a node does anything (issue
  [#52](https://github.com/sdubois777/Cataclysm/issues/52)). **10 of the 24 city
  upgrades are refused** because their effect is not built (issue
  [#42](https://github.com/sdubois777/Cataclysm/issues/42)). The simulation in
  `sim/` still has no city upgrade system at all, so Heretic's two slots instead
  of three cannot be measured in a sweep (issue
  [#318](https://github.com/sdubois777/Cataclysm/issues/318)). **The empire is
  written to a save record now and still cannot be read back.** `UCataclysmRunSave`
  carries the day and the part of a day, the 25 cities with their upgrades, the
  dungeons standing on the map with their resolve timers, and the surge schedule
  with the position the run's random stream reached (issue
  [#1307](https://github.com/sdubois777/Cataclysm/issues/1307)). Nothing loads any
  of it, so quitting the game still loses the empire until issue
  [#753](https://github.com/sdubois777/Cataclysm/issues/753) lands.

## Running the tests

The C++ tests are Unreal automation tests, under
`Source/Cataclysm/Tests/`. They need no play session and no rendering. Run them
all from this folder:

```bash
"/c/Users/iamst/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" \
  "$PWD/Cataclysm.uproject" \
  -ExecCmds="Automation RunTests Cataclysm" \
  -unattended -nopause -nosplash -nullrhi \
  -testexit="Automation Test Queue Empty" -log
```

Narrow it by replacing `Cataclysm` with any prefix of a test name, for example
`Cataclysm.AbilitySystem` or `Cataclysm.Skills`.

**The results are not on standard output.** Redirecting the command captures only
the SDK validation banner. The run writes to `Saved/Logs/Cataclysm.log`; read the
counts from there:

```bash
grep -cE "Test Completed. Result=\{Success\}" Saved/Logs/Cataclysm.log
grep -E "Test Completed. Result=\{Fail" Saved/Logs/Cataclysm.log
grep -E "Automation Test Queue Empty" Saved/Logs/Cataclysm.log
```

**The editor cannot be open while `Build.bat` runs.** Live Coding holds the
binaries and the build refuses to start. Close the editor, build, run the tests,
reopen it.

## Packaging a playable build

A packaged build is an ordinary `.exe`. Playing it holds no binaries, so builds
and test runs carry on while it is open, which they cannot while the editor is.

```bash
python tools/package_game.py --dry-run   # the command it would run, and the cook-list checks
python tools/package_game.py             # build, cook, package, and swap the new package in
```

Run it from any checkout or worktree: it always packages **the main checkout**
(`C:\Projects\Cataclysm`), because the art packs are gitignored and exist only
there. Close the editor first, and make sure the main checkout is at the code you
want to play. The script refuses to start while an `UnrealEditor` process is
running or a session holds `tools/unreal_lock.py`'s lock, takes that lock as
`package` while it runs, and releases it at the end.

It runs the engine's `RunUAT BuildCookRun` for the `Cataclysm` game target,
Win64, **Development** (so the `~` console and commands such as
`Cataclysm.GrantExperience` work), with no time limit. It prints how long each
stage took, the package size and the path of the game. The full output is in
`Saved/Logs/PackageGame.log`.

| | |
|---|---|
| The game | `C:\Projects\Cataclysm\Packaged\Windows\Cataclysm.exe` |
| Its log | `C:\Projects\Cataclysm\Packaged\Windows\Cataclysm\Saved\Logs\Cataclysm.log` |
| Its saves | `C:\Projects\Cataclysm\Packaged\Windows\Cataclysm\Saved\SaveGames\` |

**A Development build keeps its saves and its log inside the package, not under
`%LOCALAPPDATA%`.** That is the engine's rule, read from its source rather than
measured from a running package, which nobody has made yet. `FPaths::ProjectUserDir`
(`Runtime/Core/Private/Misc/Paths.cpp`) is the project's own folder unless
`ShouldSaveToUserDir` is true, which needs `FApp::IsInstalled` (true for a
Shipping build), `-SaveToUserDir` on the command line, or a `-userdir=`; only then
is it `%LOCALAPPDATA%\Cataclysm\`. The log is `ProjectSavedDir()/Logs` on
Windows, and with no `SaveGameSystemModule` configured the save system is the
engine's `FGenericSaveGameSystem` (`Runtime/Engine/Public/SaveGameSystem.h`),
which writes `ProjectSavedDir()/SaveGames/<slot>.sav`.

**Each run replaces the previous package, but only after the new one succeeded.**
The new package is archived into `Packaged.staging` and moved into place only if
BuildCookRun exited 0 and the `.exe` is there; a failed run leaves the old package
playable. Because the saves live inside the package, the swap carries the old
package's `Saved` folder into the new one. If the game is still running when the
swap comes, Windows refuses to move its folder: the old package is put back, the
new one waits in `Packaged.staging`, and `python tools/package_game.py --swap-only`
finishes the job once the game is closed.

**What gets cooked.** The cooker cooks the maps it is told to and what they
reference, and the game loads most of its art by a path written as text, which
the cooker cannot follow. `Config/DefaultGame.ini` therefore lists each folder
those paths point into under `DirectoriesToAlwaysCook`, and the four maps under
`MapsToCook`. `tools/tests/test_package_game.py` sweeps `Source/` (less the
tests and `CataclysmEditor`), `Data/` and `Config/` for every `/Game/` and
`/Engine/` path, and fails when one falls outside them. **A new creature, weapon
or screen loaded by path needs its folder added there**, or it is missing from the
package while every editor test passes. The script refuses to start when that
check fails, or when a listed folder or map does not exist in the main checkout.

**The movements taken from hero packs are not in git** (`Content/PlayerMovementsFromPacks`, since 2026-12-22), because a clip made
from a pack may not be published. Make them in the main checkout after it is built, once, and again whenever
`tools/player_movements.json` gains a clip:

```bash
python tools/unreal_build.py build
python tools/run_editor_python.py tools/generate_player_movements.py
```

Without one of them its skill makes the old punch, and the game does not say so. `tools/package_game.py` therefore refuses to start and
names each clip that `CataclysmSkillMovements.cpp` asks for and that is missing.

## Measuring the frame rate

`tools/frame_benchmark.py` runs a packaged game that plays one fixed fight by
itself, then says what a frame took and what it was spent on. Nobody plays. Issue
#3032 asks for a steady 60 frames a second.

```bash
python tools/frame_benchmark.py run --exe <package>/Windows/Cataclysm/Binaries/Win64/Cataclysm.exe --out <empty folder> --runs 2
python tools/frame_benchmark.py report <folder>/run1
python tools/frame_benchmark.py compare <before> <after>
```

It takes the Unreal lock, and **the game draws on the main monitor while it runs**,
so nothing else may use the machine. Each run has a user folder of its own, and no
character's save is read or written. The fight starts only from the switch
`-CataclysmBenchmark=fight`: there is no key and no console command for it, and a
Shipping build does not contain it. `CataclysmFrameBenchmark.h` says what is in the
fight. The run fails when the picture was not drawn with the settings in
`OWNERS_SETTINGS`, because figures from other settings cannot be compared.

The game's clock is fixed at a sixtieth of a second a frame, so every build plays
the same fight, and what is recorded is the real time each frame took. `--trace`
also records an Unreal Insights trace, which slows the game: do not compare a run
that has one with a run that has not.

## Regenerating the content the workbook produces

Two kinds of asset in `Content/` are generated rather than authored, and both
need the editor, because they run inside its Python interpreter. Run them from
this folder.

**The data tables.** `docs/All_Things_Cataclysm.xlsx` is turned into CSV files
under `Data/` by `tools/generate_datatables.py`, which needs no editor. Those
CSV files are the reviewable form: they are text, a pull request shows a diff of
them, and `--check` compares them. They are **not content**. Nothing in the
engine can reference one, `Data/` is not cooked, and a packaged build does not
contain them. So they are then imported as DataTable assets under `/Game/Data/`:

Eight of the thirty-five do not come from the workbook. `EnemyArchetypes.csv` and
`EnemyRarities.csv` are built from `sim/cataclysm_sim/enemy_stats.py`, which is
where the enemy stat block is designed and where its self-checks live.
`PassiveNodes.csv` and `PassiveEdges.csv` are built from the class passive
tree files in `docs/`, and `EmpireTreeNodes.csv`, `EmpireTreeEdges.csv` and
`EmpireTreeDecorations.csv` (the rings, lines and labels the empire tree screen draws
around the nodes) from `docs/Empire_Development_Tree_Final.json` (issue #2741). Those tree files are exported
from `C:\Projects\PassiveTreeCreator`, and the game cannot read them directly,
because `docs/` is not packaged. `EmpireTreeEffects.csv` is what each built node
of that tree does, stated in the generator itself (`EMPIRE_TREE_EFFECTS`) against
the node identifiers the tree file gives, and checked against each node's own
words (issue #2741 slices 3a and 3b). The same generator writes all seven and the same
`--check` compares them, so editing any of those CSVs by hand achieves nothing.

```bash
python ../tools/generate_datatables.py
python ../tools/run_editor_python.py tools/generate_datatable_assets.py
```

**`tools/run_editor_python.py` starts the editor for you and checks the run.** It
refuses to start when the project's compiled C++ modules are missing, and it
fails afterwards unless the editor's own log says the script both started and
finished without errors. Run the editor by hand and neither is checked. It works
with the editor open.

**`tools/run_editor_shares.py` runs one script in up to three editors at once**,
and starts them again until the script has nothing left to make. Only a script
that says which things it takes can be run so; the top of that file says how.
It checks each start as `tools/run_editor_python.py` does, and lists the changed files
once for the whole run. No real editor had been started by it when this was
written (2026-12-23).

**`tools/run_editor_python.py` also lists every file the run left changed.** Running the editor dirties the
working tree in ways the script did not ask for: it re-saves assets it merely
happened to load. A re-saved `.uasset` is a new git LFS object rather than a
readable diff, so one committed by accident inside a pull request about something
else cannot be reviewed by anybody. The list is printed after the run, flags the
binary entries, and gives the command that discards each kind. It reports and
does not revert: the script's own output is a change to the working tree too, and
only the person who ran it knows which is which. Issue #414.

The editor also rewrites `Config/DefaultEditor.ini` with about 57 kilobytes of
asset-viewer preview scene profiles. That file is gitignored, so it does not
reach the report or a commit. Its only committed content used to be
`bAllowMultiplePIEInstances=True`, which issue
[#427](https://github.com/sdubois777/Cataclysm/issues/427) established did
nothing: the name appears nowhere in Unreal 5.8's source, and `UEditorEngine` is
declared `config=Engine` so it would not read the Editor ini anyway.

**It does not work from a checkout whose C++ modules are not built, and it says
so instead of doing nothing.** The editor cannot load such a project.
`game/Binaries/` is gitignored, so a **fresh** worktree has none. Before this
check existed the editor started, ran for about twenty seconds, wrote nothing and
exited normally, and the only sign was
`tools/tests/test_datatable_assets_are_current.py` failing later about stale
assets. That was issue
[#279](https://github.com/sdubois777/Cataclysm/issues/279).

**BUILDING THE EDITOR TARGET IN THE WORKTREE IS THE FIX, and it is the one to
reach for.** Measured on 2026-09-07 in
`.claude/worktrees/friendly-dirac-2b1368`: after
`python tools/unreal_build.py build`, `game/Binaries/Win64/` held the three
module libraries the runner checks for, and
`python tools/run_editor_python.py tools/generate_datatable_assets.py` ran the
editor there and reported `rebuilt 0 DataTable assets and left 28 already
current, 2304 rows in total across /Game/Data`. **This paragraph previously said
building the worktree its own binaries was not the fix. That was wrong.** The
reasoning it gave — that the binaries would not match the source beside them —
applies to sharing another checkout's binaries through a junction, which is still
true and still a bad idea. A worktree's own build is compiled from its own
`Source/`, so it matches by construction.

Note that the run rewrites `game/Data/datatable_asset_sources.json` with LF line
endings even when it rebuilds nothing, which shows up as a modified file with an
empty diff. `git checkout -- game/Data/datatable_asset_sources.json` puts it back.

**The old way round, which is now the fallback and not the first choice.** If for
some reason you cannot build in the worktree: make the same CSV change in the
ordinary checkout, run the generator there, copy the changed asset out of
`Content/Data/` and the whole of `Data/datatable_asset_sources.json` back into the
worktree, then `git restore game/` in the ordinary checkout to leave it clean.

**THAT LAST STEP DESTROYS OTHER SESSIONS' WORK, AND NOTHING WARNS YOU.**
`git restore game/` discards every uncommitted change under `game/` in that
checkout — not only the ones this procedure made. Several Claude sessions work on
this repository at once and they all share the ordinary checkout at
`C:\Projects\Cataclysm`, so anything another session has in progress there is
gone, with no prompt and nothing to recover it from. **Before starting this
procedure, check that nothing else is live in that checkout**: `git status` there,
and `python tools/unreal_lock.py status` for whether somebody is driving the
editor. If another session is working, wait or ask it to land first. The
procedure is safe only when you are the only writer.

**Sharing the ordinary checkout's binaries through a junction is not the fix.**
Those binaries are compiled from that checkout's `Source/`, and a worktree exists
to hold a different version of that tree, so the editor would load C++ that does
not match the source beside it and report nothing. Build in the worktree instead,
as above.

**If you do run the editor by hand, `-script=` must be an absolute path.** A
relative one resolves from the engine's own binaries directory rather than from
this folder, and fails with `Could not load Python file 'C:/Users/iamst/Epic
Games/UE_5.9/Engine/Binaries/tools/...'`.

**It rebuilds only the tables whose CSV changed**, as of issue
[#444](https://github.com/sdubois777/Cataclysm/issues/444). It used to rewrite
every asset on every run, which left a reviewer one modified binary file per
table and no way to tell which one carried the change. There is nothing to
restore afterwards, because the tables it skipped were never touched. Set
`CATACLYSM_REBUILD_ALL_DATATABLES` to any non-empty value to rebuild every asset
regardless, which is what an asset hand-edited in the editor needs.

**Close the interactive editor before running it.** An open editor holds the
`.uasset` files, and Windows then refuses the rename Unreal performs when it
saves a package, with error code 32. This is the same class of problem as
`Build.bat` refusing to run while the editor is open, but it used to be silent:
the failure reached the log only as a warning, the run reported a rebuild it had
not performed, and the record then said the asset was current when it was not.
As of issue [#587](https://github.com/sdubois777/Cataclysm/issues/587) the run
exits non-zero and names each asset it could not write. Whether it happens
depends on which assets the editor has loaded, so a run that worked yesterday
with the editor open is not evidence that it will work today.

**Check `git status --short Content/Data/` afterwards** and confirm the asset you
expected to change is in the list, not only `Data/datatable_asset_sources.json`.

Run the second whenever the first changes anything. Neither script can compare
bytes to tell you it is needed, because a `.uasset` carries generated
identifiers that differ between runs. The automation test
`Cataclysm.Data.EveryGeneratedTableHasAnAssetThatMatchesIt` compares each asset
against the CSV it came from instead, and names the script to run when they
disagree.

**Two checks tell you the second script was skipped, and they are not the same.**

| Check | Runs where | Proves |
|---|---|---|
| `Cataclysm.Data.EveryGeneratedTableHasAnAssetThatMatchesIt` | Unreal automation tests, needs the editor | The asset's rows match the CSV |
| `tools/tests/test_datatable_assets_are_current.py` | `python -m pytest`, needs nothing | The generator was run since the CSV last changed |

The second exists because nothing on a pull request runs the first: continuous
integration runs the Python tests only. It reads
`Data/datatable_asset_sources.json`, which the asset generator writes at the end
of a successful run, holding the SHA-256 of each CSV at the moment its asset was
built. That file is generated; do not edit it by hand. Issue #226 has the two
pull requests that merged with stale assets and prompted it.

**The input assets and the sandbox level.**

```bash
python ../tools/run_editor_python.py tools/generate_input_assets.py
```

Both scripts overwrite every property of every asset they own, so an asset
edited by hand in the editor loses that edit on the next run.
## Regenerating after changing modules

Editing any `.Build.cs` or `.Target.cs`, or adding a module to the `.uproject`,
requires regenerating project files before building. UnrealBuildTool compiles
those files into a rules assembly, and a stale assembly produces confusing errors
that look like missing symbols.

## Toolset plugins, and why `AllToolsets` is not all of them

Unreal ships toolset plugins in
`Engine/Plugins/Experimental/Toolsets`. Each one exposes a slice of the editor to
an agent through Epic's Model Context Protocol server. The project enables
`ModelContextProtocol` and `AllToolsets` in `Cataclysm.uproject`.

**`AllToolsets` does not enable all of them, despite the name.** It is an
aggregator whose own `.uplugin` lists 43 toolsets in 5.9.0, 40 of them in that
directory. The directory holds 46 besides the aggregator itself, so **six are
outside it** and have to be named in `Cataclysm.uproject` one at a time. (In 5.8
it listed 21 of 26, and five were outside. `ChaosClothAssetToolset`,
`LiveCodingToolset` and `MVVMToolset` were outside in 5.8 and are inside
`AllToolsets` in 5.9, so they are now enabled through it.)

| Toolset plugin | What it exposes | Enabled here |
|---|---|---|
| `MetaHumanGenerator` | Creating and editing MetaHuman characters | **Yes.** Issue #267 |
| `AllMetaHumanToolsets` | An aggregator of the MetaHuman toolsets, including MetaHuman calibration and `CaptureManagerToolset` | No. `MetaHumanGenerator` above is the one the project uses |
| `CaptureManagerToolset` | Inspecting Capture Manager takes and footage capture data | No. The project does no performance capture |
| `GeometryToolset` | Authoring procedural geometry: dynamic mesh actors, primitive shapes, boolean operations | No. Not yet decided; new in 5.9 |
| `KnowledgeBaseToolset` | Discovering, searching and writing knowledge bases through the toolset registry | No. Not yet decided; new in 5.9 |
| `SequencerAnimMixerToolset` | Animation mixing in Sequencer | No. The animation pipeline is undecided; issue #18 |
| `ShellToolset` | Running any shell command or process on this machine, as the user who opened the editor (`RunShellCommand`, `RunProcess`) | **No, and inside `AllToolsets`, so it is switched off explicitly.** It would let any agent connected to the editor run commands that bypass Claude Code's own permission checks, and sessions already have a shell those checks govern. Ruled 2026-12-17. `"Enabled": false` in `Cataclysm.uproject` is not enough on its own in 5.9: `bDisabledPluginsOverrideDependencies` in `Source/CataclysmEditor.Target.cs` keeps the dependency from enabling it again |

Each enabled plugin costs editor startup time and adds to the surface an agent
has to reason about, so they are enabled when something needs them rather than
in advance.

### What `MetaHumanGenerator` actually does

Its whole surface is nine functions: `create`, `begin_edit`, `end_edit`, and a
getter and setter each for body shape, skin tone and eye colour. It creates a
character and adjusts three things about it. It does not sculpt faces, and it does
not do hair or clothing.

It matters anyway because **a MetaHuman arrives rigged**. The asset pipeline
research on issue #17 found that the hard part of generating a character is not
the mesh but that a generated mesh has no skeleton and no skin weights. It
produces humans only, so it does nothing for the non-humanoid half of the
bestiary.

**Enabling it also enables `MetaHumanCharacter`, `MetaHumanCoreTech` and
`MetaHumanSDK`**, which are its declared dependencies and were all disabled
before. All three ship with the engine.

**A plugin change only takes effect on the next editor restart.** The plugin was
added to `Cataclysm.uproject` by editing the file; `PluginToolset.SetPluginEnabled`
does the same thing through the running editor and also needs a restart.
