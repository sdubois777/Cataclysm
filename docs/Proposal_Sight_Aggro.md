# Proposal: enemies notice the player by sight

**Status: ruled by the owner on 2026-12-06, built on 2026-12-23 and 2026-12-24.** The ruling is in "Ruled 2026-12-06" below, and the
rules are in `docs/Cataclysm_GDD_v2.md` ("How an enemy notices the player"), with the sources in `docs/DECISIONS.md`.
The plugin is not enabled in `game/Cataclysm.uproject`. Issue [#3188](https://github.com/sdubois777/Cataclysm/issues/3188).

Written 2026-12-06 against `origin/development` at `2e21861a7`.

## What the owner asked for

The owner, 2026-12-06:

> "oh, I also got this NPC Eyes Sight System PRO from FAB which I thought might be a more interesting way to
> set up enemy aggro. So if you're in their vision that's when they aggro and attack? Would allow for us to do
> some cooler stuff later"

> "if you wanna write an issue to implement it that would be cool"

And later the same day:

> "Actually sight based aggro would also really help the Shadow since a lot of their abilities and passives
> rely on hitting from behind. I think it's a good idea overall and we can iron out how it works in the sense
> of this being an arpg later"

## Ruled 2026-12-06

The owner answered four questions, verbatim:

1. Who sees: "Cone for ordinary enemies (Recommended)".
2. Turning away: "Yes, it can lose you (Recommended)".
3. The plugin: "Agree, don't use it (Recommended)".
4. What the player sees, in the owner's own words rather than an option: "It's an arpg, we dont' need to let the
   player know enemies have realized they're nearby."

**What that rules:**
- Ordinary enemies see in a 120° cone that walls block, plus a 3 m ring all round. Bosses notice their whole room. Horde waves and minions keep the radius.
- An enemy can lose the player: it can turn to a minion that hits it, or forget the player after some seconds out of sight.
- The cone and the wall trace are built in the game's own code. The plugin stays installed and unused.
- **Nothing is shown to the player**: no mark above the head and no cone on the ground. Rule 4 below is removed. This is the owner's exception, for this system, to the practice that every system needs a basic UI.

**The numbers**, ruled by the coordinating session under the owner's delegation of numbers the owner has not stated:
- 120°, 3 m and the 6 m call to allies stand, as placeholders to tune in play.
- **The time an enemy takes to forget the player is 5 seconds out of sight.** This figure is a placeholder proposed in this file, not derived from any source.

**A correction to this proposal as first written.** Question 3 said that today an enemy that has noticed the player never turns away. That was wrong.
- `ACataclysmEnemyController` calls `ChooseTarget()` on every think, and `ChooseTarget()` answers the nearest hostile within the notice distance (after a taunt, a Quarry mark and a gadget).
- So today an enemy already turns to a minion that is nearer than the player, and drops the player at once when the player leaves its notice distance. It has no memory of a target.
- The ruled rules in `docs/Cataclysm_GDD_v2.md` are written against what the code does.

## How enemies notice the player today

- **Every enemy notices the nearest hostile within a radius.** It does not matter which way the enemy faces, and walls do not block it.
  - `ACataclysmEnemyController` asks `UCataclysmTargetCandidates::NearestHostile` with `NoticesFromCm()`.
  - `NoticesFromCm()` is the creature's `SightRadiusCm()` times the floor's `SightRadiusMultiplier` (`CataclysmCharacterBase.h`).
- **The radius by creature:** 10 m for the Imp, Hellhound, Brute and Abyssal Warden, 14 m for the Gatekeeper, 16 m for the Corrupted Sentinel. The default `NoticeRadiusCm` is 15 m.
  - A Horde floor widens the radius, so that a wave rushes the player across an arena of up to 271 m.
- **The search was made cheap on purpose.** Issue #1547 replaced a physics sphere query that the owner's capture of 2026-09-10 measured at 94% of the enemies' thinking time.
  - Any sight check has to sit on top of that search, and not bring back a per-enemy sweep of the world.
- **What stays the same under every option below:**
  - sides come from `IGenericTeamAgentInterface` (`CataclysmTeams.h`);
  - the project already links `AIModule`, which contains the engine's own sight sense, `UAISense_Sight`.

## Why it matters to the Shadow

A hit is "from behind" when the attacker stands inside a 90° arc behind the target's facing
(`UCataclysmSkillEffects::IsBehindFrom`, `RearArcDegrees = 90`). These rows read it:

| Row | What it gives from behind |
| :-- | :-- |
| From Behind (`Shadow_basic_b_b0`, passive, 8 points) | +3% increased critical strike chance per point |
| Emberpierce (`Demonic_Dagger_Heavy`) | 40% more damage |
| Gravepoint (`Death_Dagger_Heavy`) | 40% more damage |
| Slipstream (`Demonic_Dagger_Support`) | each enemy struck from behind returns the movement skill |

**Some skills count every hit as from behind, whatever the geometry,** so sight does not change them:
- Veilstep (`Death_Dagger_Movement`);
- Danse Macabre (`Death_Sword_Ultimate`);
- Everywhere at Once (`Demonic_Dagger_Ultimate`).

**What sight changes, stated plainly.** Today an enemy that has noticed the player turns to face it. So a hit from behind needs a skill that counts it as from behind, or a player who moves around the enemy.
- With sight, an enemy that has not yet seen the player keeps facing where it was facing. The player can walk up behind it and open with a hit from behind.
- **That helps the opening hit of each fight, not the hits after it**, unless something else holds the enemy's attention: a minion it is attacking, or a taunt.
- How much more often the four rows above fire cannot be measured until it is built. This is a judgement, not a figure.

## What the plugin is

NPC Eyes Sight System PRO, version 1.3.5, by BitProtectStudio. Installed at
`C:\Program Files\Epic Games\UE_5.8\Engine\Plugins\Marketplace\NPCEyesS9dd5796ed7feV11`.

- **C++, one runtime module** (`NPCEyesSightPRO`), about 1,080 lines of source. It states engine version 5.8.0.
- **Dependencies:** `Core`, plus private `CoreUObject`, `Engine`, `Slate` and `SlateCore`. It has no `AIModule` dependency.
- **It ships prebuilt editor libraries:** `UnrealEditor-NPCEyesSightPRO.dll` on Windows and a Mac `.dylib`.
- **Two components:**
  - `UNPCEyesSightProComponent` goes on the one who sees. It takes a viewing angle (90° by default), a viewing distance (50 m by default), a trace channel, a rate, and a list of actor classes to look for. It broadcasts `OnSeeEnemiesActors` and `OnNotSeeEnemiesActors`.
  - `UNPCEyesPointsPro` goes on the one who is seen. It names the skeleton sockets to test, such as head and hands, and the lights that can light them.
- **What it adds beyond `UAISense_Sight`:**
  - several body points per target, instead of one;
  - whether the target is lit by a light the designer registers;
  - seeing a target's shadow on the ground;
  - an option to run on clients as well as the server.
- **What it does not have:** alert states (unaware, suspicious, alerted), a separate peripheral-vision angle, or memory of a target it has lost. It reports "I see" and "I do not see", and the game decides the rest. Its source calls `DrawDebug` once.
- **How it works, read from `NPCEyesSightProComponent.cpp`:**
  - **It starts one operating-system thread per seeing component** (`FRunnableThread::Create`, line 218).
  - On that thread it reads socket and component positions, and calls the blocking `LineTraceSingleByChannel` (line 611), off the game thread.
  - It finds its candidates with `UGameplayStatics::GetAllActorsOfClass` over the class list (line 94), not through the project's sides.

## The choice: plugin or engine

| | A. Extend today's search (recommended) | B. The engine's sight sense | C. The plugin |
| :-- | :-- | :-- | :-- |
| What it is | A cone and one line-of-sight trace, added to `NearestHostile`'s answer for an enemy that has not yet noticed anyone | `UAIPerceptionComponent` with `UAISenseConfig_Sight` on each enemy controller | `UNPCEyesSightProComponent` on each enemy, `UNPCEyesPointsPro` on the player |
| New dependency | None | None (`AIModule` is already linked) | An engine Marketplace plugin, which every build machine and the packaged game must carry |
| Uses the project's sides | Yes | Yes; `CataclysmTeams.h` was written for it | No: a class list |
| Cost per enemy | One trace per enemy per think, and only while it has not noticed anyone | The perception system's own budgeted queries | One thread per enemy; a floor holds dozens |
| Thread safety | Game thread | Game thread | Traces and position reads off the game thread. **Judgement: a risk.** Unreal does not promise that a blocking trace or a component's transform is safe to read from another thread while the game thread moves things |
| Light and shadow | No | No | Yes |
| Fits a top-down ARPG | Yes | Yes | It was built for a stealth game, where lighting matters. A top-down camera shows the whole room, so detection by light is hard to read |

**Recommendation: A.**
- It needs no new dependency.
- It keeps the cheap search issue #1547 built, and it adds only what the owner asked for: an enemy sees in front of it, not through walls.
- B is the fallback if A grows beyond a cone and a trace.
- **C is not recommended for aggro**, for the thread-per-enemy design and the reads off the game thread. Its light and shadow tests are the one thing neither A nor B can do. If a future stealth mechanic wants "unseen in the dark", the plugin is worth reading again then, behind its own issue.

## What the research says

| Game | How a monster notices the player | Source |
| :-- | :-- | :-- |
| Path of Exile 1 | A "visibility range": a monster aggroes a target within it. Stealth "reduces the range at which a monster will aggro a target", multiplicatively. No cone, and no facing | [poedb.tw/us/Stealth](https://poedb.tw/us/Stealth) (game text) |
| Path of Exile 2 (the Shadow, previewed, not yet released) | Enemies show a highlighted area. Entering it makes "a vision cone ... spread towards the player", and the cone touching the player breaks Stealth. Using a skill, landing a hit or being hit also breaks it. "Most Bosses have a detection area that spans their entire area". "Daggers gain extra bonuses when done from Stealth", with no numbers given | [poe-vault.com, the PoE2 Shadow preview](https://www.poe-vault.com/poe2/news/path-of-exile-2s-shadow-is-a-stealth-and-trap-class-with-assassin-and-infiltrator-ascendancies) (a guide site's preview, not game text) |
| Diablo IV | No facing rule was found. The Rogue's Concealment is a timed stealth: attacking breaks it, and the skill that breaks it makes the enemy Vulnerable, or with an upgrade always critically strikes | [Fextralife: Concealment](https://diablo4.wiki.fextralife.com/Concealment), [PureDiablo: Concealment](https://www.purediablo.com/diablo4/Concealment) (the sources disagree on durations) |
| Last Epoch | No official statement found. Players on the official forum describe aggro by approach, and enemies attacking from off screen | [forum.lastepoch.com: off-screen attacks](https://forum.lastepoch.com/t/stop-off-screen-range-attacks/34989) (players, not developers) |
| Grim Dawn, Titan Quest, Torchlight | No rule for attacks from behind or for facing was found | [Grim Dawn combat guide](https://www.grimdawn.com/guide/gameplay/combat/) (silent on it) |

**What the research settles:**
- Shipped ARPGs notice by radius.
- The one that adds a cone, Path of Exile 2, does it only for a stealth mechanic, shows the cone on screen, and gives bosses detection over their whole arena.
- Breaking stealth with the opening hit, and rewarding that hit, is the shape both Path of Exile 2 and Diablo IV use.

**What it does not settle, and is this game's judgement:**
- whether ordinary enemies get a cone at all;
- every number;
- whether "from behind" should be rewarded beyond the opening hit.

**No shipped ARPG was found that rewards hitting from behind by facing.** This game's Shadow rows are its own design.

## The proposed rules (judgements, for the owner to rule)

1. **Ordinary enemies see in a cone, and also sense a short ring all round.**
   - Proposed: a 120° cone out to the enemy's notice radius, blocked by walls, plus a 3 m ring in which it notices the player whichever way it faces.
   - The ring is so that a player cannot stand touching an enemy's back forever.
   - **Bosses and Cataclysm bosses notice their whole room**, as in Path of Exile 2.
   - The coordinating session first recommended the reverse: radius as the default, sight as a trait some enemies carry. The owner's words ask for sight as the way enemies aggro, so this proposal makes the cone the default and keeps the radius for bosses. **The owner chooses.**
2. **Being hit always makes an enemy notice the attacker.** What happens after it notices (chasing, the leash, choosing a new target) is not changed by this proposal.
3. **An enemy that notices calls the enemies near it.** Proposed: those within 6 m that can see it.
   - Without this, a pack can be killed one at a time from behind, which turns every fight into a stealth puzzle.
   - Noise is not proposed. No source supports it, and the game has no sound model to hang it on.
4. ~~**The player sees it:** a mark above an enemy's head the moment it notices, and optionally the cone drawn on the
   ground.~~ **Removed by the owner's ruling of 2026-12-06:** nothing is shown.
5. **Horde floors keep the radius.** A wave is meant to rush the player.
6. **Minions and thralls keep the radius.** Sight is about enemies noticing the player.

## Questions for the owner

**All five were answered on 2026-12-06.** See "Ruled 2026-12-06" near the top.

1. **Cone for every ordinary enemy (rule 1), or sight only as a trait some enemies or modifiers carry?**
2. **The numbers:** a 120° cone, a 3 m ring, and a 6 m call to allies. All are placeholders to tune in play.
3. **Should an enemy that has noticed the player ever turn away again?** For example, toward a minion attacking it, or after losing sight for some seconds. ~~Today it does not.~~ (This was wrong: today it already turns to a nearer minion. See "Ruled 2026-12-06".) If it never does, sight helps the Shadow's opening hit only.
4. **The plugin:** you bought it. This proposal recommends not using it for aggro, for the reasons in the table. Do you agree, or do you want its light and shadow tests in the game?
5. **The cone on the ground (rule 4):** do you want it, or only the mark above the head?

## After a ruling

- The ruling goes into `docs/Cataclysm_GDD_v2.md`, with the sources into `docs/DECISIONS.md`.
- The build follows issue #3188's "Done when": automation tests, each guard-proven, that an enemy with sight does not notice a player behind it or behind a wall, does notice one in its cone, and that an enemy without sight still notices by radius.
