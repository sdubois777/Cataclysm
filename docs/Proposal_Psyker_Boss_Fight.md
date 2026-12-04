# Proposal: the Psyker, the Demonic Cataclysm's boss fight

**Status: a proposal for the project owner, written 2026-12-04. Nothing is built, and `docs/Cataclysm_GDD_v2.md` is
not changed by this file.** Every number here is a proposal unless it says it was measured. Issue
[#3037](https://github.com/sdubois777/Cataclysm/issues/3037), slices S3 and S4 of
`docs/Proposal_Cataclysm_Boss_Room.md`.

## What the owner asked for

Relayed by the coordinating session on 2026-12-04, verbatim:

- "I have that "Psyker" enemy that I think we should use for the demonic cataclysm boss. I think it has a bunch of
  attack animations and stuff too we can build around to make a real boss fight"
- "Yeah, I want it to feel like a real boss fight. Not just a damage sponge where you just go dps it down and it dies.
  It should be challenging, have phases/abilities/etc, mechanics you have to play around, you know... a boss fight."
- "Don't just copy poe2 by the way. Inspiration is fine, copying is not"

## The fight in one paragraph

The Psyker is a winged demon that fights with its mind. It has **three phases**. On the ground it throws the arena
at the player, and draws on three Soul Anchors at the room's edge that make it hard to hurt while they stand. At 65%
health it **rises into the air** and is held there by Psychic Conduits; while it is up it dives across the room
and the player brings it down by breaking the conduits, which drops it to the floor **open to more damage for a few
seconds**. At 30% it lands for good and fights with everything, adding a split into **mirror images** of which only
one is real. **The fight's length comes from when damage can land, not only from how much health it has:** most of
the damage a player deals lands in the windows the mechanics open.

## What the Psyker replaces

**Today the Demonic Cataclysm's boss is the Gatekeeper** (`ACataclysmGatekeeperCharacter`, dressed in the Paragon
Sevarog mesh), placed at the Cataclysm Boss rung on the last floor of the Cataclysm dungeon. Its fight is the
design document's "The Gatekeeper" section: three phases at 60% and 30%, Dread Cleave, Soulfall, Call the Damned and
Soul Harvest. Since issue #3047 the Gatekeeper also stands at the Boss rung at the exit of every boss floor of every
ordinary dungeon, and it stands in for Death's and War's bosses, which are not designed yet.

**Proposed: the Psyker replaces the Gatekeeper in one place only, the Demonic Cataclysm's arena.** The Gatekeeper
stays as the ordinary dungeons' floor boss and as the stand-in in Death's and War's arenas until their own bosses
exist. The tests that place the Gatekeeper as the Cataclysm Boss (`Cataclysm.BossFloor.`, `Cataclysm.EarnedBoss.`)
are rewritten in S3 for whichever boss each arena holds.

## What the Psyker pack has (measured)

The pack is `game/Content/PsykerEpic/`. It is not in git (`.gitignore` line 97), so it exists only in the main
checkout at `C:\Projects\Cataclysm`. Read on 2026-12-04 from the `.uasset` files' bytes, without opening the editor;
the same reading gives the Gatekeeper's recorded clip lengths exactly (1.8333 s, 2.8667 s and 0.9667 s for
`Soul_Siphon`, `Subjugation` and `Death_front`, against `game/docs/enemy-source-assets.md`).

| Clip | Seconds | Clip | Seconds |
|---|---|---|---|
| Attack1 | 2.500 | Flying1 | 1.208 |
| Attack2 | 2.000 | Flying2 | 2.708 |
| Attack3 | 2.167 | FlyingUP / FlyingDN | 1.125 / 1.125 |
| Attack4 | 2.500 | FlyingL / FlyingR / FlyingBack | 1.208 each |
| Attack5 | 3.000 | FlyingDead | 2.125 |
| Attack6 | 1.625 | Dodge | 1.208 |
| Attack7_Flying | 2.500 | Jump | 2.042 |
| Gethit1 / 2 / 3 | 0.958 / 1.042 / 1.667 | Dead1 / 2 / 3 | 3.625 / 2.375 / 2.667 |
| Iddle1 / 2 / 3 / 4 | 4.000 / 7.500 / 4.000 / 4.167 | Turn180 | 1.625 |
| Walking (and Back, L, R) | 1.417 (1.333, 1.167, 1.167) | Run / Run2 | 0.625 / 0.792 |
| Crouchedwalking | 1.667 | | |

Every clip is authored at 24 frames a second. **No clip has root motion turned on.** Only `Attack7_Flying` carries an
animation notify, named `Hit`.

**What is NOT known yet, and needs one editor run before S4:** what each of Attack1 to Attack6 looks like, the frame
at which each strikes, and whether any clip moves the body away from its root. The bytes do not say. The project
already measures exactly this with `tools/measure_animation_impact.py`, which evaluates a clip's pose in the editor
and reads nothing back into the project; it needs the editor lock, so it waits for a window. **The attack-to-clip
pairings below are by length and are provisional until that run.**

## What the research settles, and what it does not

**Path of Exile 2's endgame bosses were read for principles, not for parts** (the owner's "Inspiration is fine,
copying is not"). Pages read on 2026-12-04, all of them loaded: Maxroll's guides to Xesht (updated 2026-10-27) and the
King in the Mists (2025-04-07), and Poe-Vault's guides to the Arbiter of Ash and to Xesht. **None of them states a
warning time in seconds**, so every warning time below comes from this game's own telegraph rule
(`docs/Cataclysm_GDD_v2.md`, "How long a wind-up lasts"), not from them.

| Principle | Where it shows | What this proposal takes from it |
|---|---|---|
| A phase change changes how the boss fights, not only what it adds | Arbiter of Ash "At 55%, The Arbiter picks up his weapon" (Poe-Vault): a caster becomes a swordsman | The Psyker's middle phase is fought in the air, with a different set of attacks |
| Some things must be killed because the arena is worse while they live | King in the Mists: "The more mystic fetishes are active the more dangerous the arena becomes" (Maxroll) | Soul Anchors and Psychic Conduits are things to break; what they do is this game's own |
| A mechanic can invert the usual answer | Arbiter of Ash's Flame Seed explodes "everywhere but in the circle" (Poe-Vault) | Psychic Echo punishes the player's own recent path, so the safe answer is new ground |
| Each dangerous attack has its own cue | Xesht: "a sound plays to announce this attack" (Maxroll); Arbiter: "flashing red and an accompanying sound cue" (Poe-Vault) | Each attack below names its marker and its cue |
| The player can choose when a phase changes | Arbiter: "Try not to push him to Phase 2 while dealing with Flame Seeds" (Poe-Vault) | A player who holds damage before 65% keeps the anchors' choice for themselves |
| Escalation adds abilities; it does not raise numbers | Xesht's arms "will spawn periodically throughout the rest of the fight" (Poe-Vault) | Phases only add; this matches the design document's own finding that no boss gains damage at a transition |

**What the research does not settle, and is this game's judgement:** every mechanic's form, every number, the
health thresholds, the number of anchors and conduits, and how much damage reduction a mechanic gives.

## The rules this fight must keep, from the design document

- **Every telegraph is escaped by walking**, with `wind-up = 0.4 + radius ÷ 3.5` seconds and a 6.5 metre cap
  (section "Attack Telegraphs").
- **A boss cannot be stunned** (`UCataclysmSkillEffects::ApplyStun` refuses `IsBoss()`), so nothing here is an
  interrupt.
- **No full invulnerability.** The Gatekeeper's section records that "Last Epoch shipped full invulnerability windows
  and removed them after player backlash". So the Psyker is never wholly immune: the windows below are of reduced and
  increased damage, not of none. **This is the one place the owner may want to overrule the document**, and it is
  asked as question 1 below.
- **A phase adds and never takes away; the stat block does not change per phase.**

## The phases

| Phase | Health | How it fights | What changes at the threshold |
|---|---|---|---|
| 1, Grounded | 100% to 65% | On foot, at range and close; three Soul Anchors stand at the room's edge | — |
| 2, Ascended | 65% to 30% | In the air over the room; held up by Psychic Conduits | It plays FlyingUP and hovers. Ground attacks stop; air attacks begin. The anchors still standing stay |
| 3, Unbound | 30% to 0% | On the ground again with every phase 1 attack, plus Mirror Split | It lands with FlyingDN and does not rise again |

**Why 65% and 30%** (judgement): the middle phase is where most of the mechanics live, so it gets the largest band,
35%; the Gatekeeper's 60% and 30% were the starting point. The thresholds are proposals for tuning after play.

## The attacks and mechanics

The clip column is provisional (see "What is NOT known yet").

| # | Name | Phase | What it does | Warning, and time to react | What the player must do | The cost of ignoring it | Clip (provisional) |
|---|---|---|---|---|---|---|---|
| 1 | **Mind Lash** | 1, 3 | Its ordinary attack: a 120° cone, 3 m out | The cone marker, 1.26 s (the rule at 3 m) | Step out of the cone | One heavy hit | Attack6, 1.625 s |
| 2 | **Hurled Ruin** | 1, 3 | Tears a block of floor up and throws it; the block is a projectile that bursts 1.5 m where it stops | No ground marker: the block is seen lifting, then in flight, as the design's quick casts are | Put a pillar between yourself and the Psyker: the block stops on geometry. **Each pillar breaks after three blocks** | Heavy damage; and cover is used up, so ignoring it early leaves no cover later | Attack2, 2.0 s |
| 3 | **Psychic Echo** | 1, 3 | Marks the path the player has walked in the last 3 s; that path erupts | The path glows for 1.5 s (the rule asks 0.61 s at its 0.75 m half-width) | Leave the glowing path and do not walk back along it | Damage, and burning ground on the path for 5 s that shrinks the room the player has used | Attack4, 2.5 s |
| 4 | **Soul Anchors** | 1 | At the fight's start three anchors stand at the room's edge, each tied to the Psyker by a visible tether. **While any stands, the Psyker takes 25% less damage for each one standing** | The tethers are visible from the first second | Break the anchors. Each has its own health and does not fight back | The Psyker takes 75% less damage with all three up: phase 1 takes about four times as long | Iddle clip while they are made (no attack) |
| 5 | **Ascension** | 2 starts | It rises and hovers above the middle of the room. Three Psychic Conduits rise around the room. **While any conduit stands, it takes 50% less damage** | FlyingUP, 1.125 s, and the conduits rising | Break the conduits | It stays up, diving and bombarding, for as long as any conduit stands | FlyingUP, Flying1/2 |
| 6 | **Dive** | 2 | Flies across the room along a line and strikes everything on it, then hovers at the far end | The line marker, 4 m wide (radius 2 m); 0.97 s by the rule; proposed 1.5 s | Step off the line | Heavy hit | Attack7_Flying, 2.5 s (its `Hit` notify gives the landing) |
| 7 | **Mind Rain** | 2 | Marks three circles of 2.5 m under the player's recent positions; each bursts | Each circle, 1.11 s by the rule; proposed 1.4 s | Keep moving; do not stop to break a conduit inside a circle | Damage; the conduits are where the player wants to stand still, so this forces a choice of when to break them | Flying2, 2.708 s |
| 8 | **The Fall** | end of 2 | The last conduit breaks; it falls, lands and **takes 50% more damage for 6 seconds** | FlyingDN, then a ring at its feet showing the window | Be near it and spend everything | Nothing; this is the reward | FlyingDN, Gethit3 |
| 9 | **Mirror Split** | 3 | It dodges and becomes three: itself and two images. Only the real one takes damage; each image dies to one hit and casts Mind Lash | Dodge, 1.208 s, then three bodies. **The real one keeps its tether marks from the anchors; the images do not** | Find the real one and hit it; break images that are in the way | Damage from three Mind Lashes at once; time spent hitting images | Dodge, 1.208 s |
| 10 | **Psychic Collapse** | 3 | Its finale: a ring of 6.5 m at its feet, the largest the rules allow | 2.0 s, the ring marker | Walk out | It kills from full health, as Soul Harvest does | Attack5, 3.0 s |

Attack1 and Attack3 (2.5 s and 2.167 s) are left free in this table on purpose: the editor run decides which clip
fits which attack, and two spare clips leave room to swap.

## How each mechanic differs from what inspired it

The owner: "Inspiration is fine, copying is not". For each mechanic, the principle it takes and why it is not the
source's mechanic.

| Mechanic | Principle taken | Nearest thing in the research | How it differs |
|---|---|---|---|
| Soul Anchors | Break things that make the fight worse while they stand | The King in the Mists' fetishes make "the arena ... more dangerous" | The anchors do nothing to the arena and nothing to the player; they protect the boss. Breaking them is how damage gets through, which is the anti-sponge mechanic |
| Ascension and conduits | A phase change changes how the boss fights | The Arbiter of Ash picks up a weapon and turns from caster to swordsman | The Psyker leaves the ground and the phase ends on the conduits, not on health. Built from the pack's flying clips, which is the owner's reason for choosing it |
| Hurled Ruin and breaking pillars | Line of sight as an answer | Xesht's Finger Gun is answered by hiding "behind a wall" | The cover is the arena's own pillars and is used up: each takes three blocks. The answer runs out over the fight |
| Psychic Echo | An attack whose safe answer is not the obvious one | The Arbiter's Flame Seed is safe only inside its circle | Echo has no circle: it reads the player's own last 3 seconds of walking, so the danger is wherever the player has been. Nothing in the research tracks the player's path |
| Mind Rain | Force a choice between two things the player wants | The Arbiter's advice not to push phase 2 during Flame Seeds | The choice is when to stand still at a conduit, against circles that follow where the player stood |
| The Fall | Damage that lands only at certain times | Xesht and the King each have a stretch where they cannot be hurt | The reverse: a stretch where it takes more, earned by breaking the conduits, and never a stretch of none |
| Mirror Split | A question the player must answer by looking | None of the three bosses read uses copies | Built from the pack's Dodge clip and the anchors' tether marks |
| Psychic Collapse | A finale at the hardest legal warning | The Gatekeeper's own Soul Harvest in this game | This game's rule (the 6.5 m cap), already used twice |

## Why it is not a damage sponge

- **Damage lands in windows.** With three anchors standing the Psyker takes a quarter of a hit; with none, all of it.
  In the air it takes half while a conduit stands, and for 6 seconds after The Fall it takes one and a half. A player
  who only attacks the Psyker takes several times longer than one who breaks the anchors and conduits first.
- **The middle phase does not end on damage at all.** It ends when the conduits are broken, not when a health figure
  is reached. **While it is in the air its health cannot fall below 31%**; damage past that is lost. So the third phase
  always begins on the ground, after The Fall, and a player cannot skip the conduits by dealing damage. **This is new
  code and a judgement.**
- **Cover runs out.** Pillars break, so the player decides when to use them.
- **The arena is the player's own history.** Psychic Echo turns the ground they walked into ground they cannot use for
  a while.
- **The finale asks a question.** Mirror Split asks the player to look before hitting.

## What the game already has, and what is new

Read from `game/Source/Cataclysm/` on 2026-12-04.

| Mechanic | Reuses | New code |
|---|---|---|
| Phases on health | `ACataclysmEnemyCharacter::PhaseHealthFractions`, `RefreshPhase`, `FCataclysmEnemyAbility::Phase` | A phase that ends on an event (the conduits) rather than on health |
| Markers and wind-ups | `ACataclysmEnemyController::ShowWindUpMarker`, `ACataclysmTelegraphMarker::ShowCircle` and `ShowLine` | — |
| Mind Lash, Psychic Collapse | The Strike shape and its marker | — |
| Hurled Ruin | Projectiles stop on geometry (`ACataclysmProjectile`, `bBlockedByGeometry`) | **Pillars in the boss room** (the floor generator places none today; `ACataclysmFloorObstacle` exists for pillars raised in play) and a pillar that breaks after three hits |
| Psychic Echo | `ACataclysmGroundZone::SpawnAlong` and burning ground | Recording the player's last 3 seconds of path |
| Soul Anchors, Psychic Conduits | `ACataclysmFloorSourceCharacter`, the destroyable floor creatures the dungeon rules already use; the drawn tether of the Demonic Guide (`ACataclysmDeviceWire`) | **Damage reduction tied to how many stand.** The Phalanx modifier's "less damage per ally near" is the closest pattern; `UCataclysmDamageTakenMultiplier` can only raise damage, so a reduction is new |
| Ascension, Dive, Mind Rain | The Movement shape's path marker; circle markers | **Flight**: nothing lifts an enemy today. Proposed as animation and a raised mesh only, with the capsule left on the floor, so every skill still reaches it |
| The Fall | `UCataclysmDamageTakenMultiplier::Hold` (raises damage taken) | — |
| Mirror Split | — | **Images**: bodies that share the boss's look, die to one hit and cast one attack |
| The arena | The boss room of issue #3047 (`FCataclysmFloorRequest::bBossRoom`, 10 to 12 cells, 40 to 48 m, a 3-cell doorway); the Cataclysm Boss's stairs seal | The door sealing at the first arena (S3) |

**One thing found that the design says and the code does not do.** The design document's Gatekeeper section says
each phase change is "a ~2 second channel ... and takes 90% reduced damage while it plays". `RefreshPhase` only
writes a log line; its comment calls the transition future work. The Psyker's transitions would need the same code,
so it is listed here rather than assumed.

## Which parts are every Cataclysm boss's, which are the Psyker's, and what contributions raise

| Part | Every Cataclysm boss | The Psyker's own | Raised by contributions (S4) |
|---|---|---|---|
| Phases that only add, a finale at the 6.5 m cap | Yes | | |
| Things to break that make the boss harder to hurt while they stand (anchors) | Yes: each boss gets its own form | The Soul Anchors' look and tethers | **Horde contributions add one anchor every 4, up to 5.** The boss-room proposal gives Horde "one more creature per call", and the anchors are this boss's adds. Judgement |
| A phase that ends on an event, not on health | No | Ascension and the conduits | Ability level 1 (5 contributions of any kind): one more conduit |
| The player's own path made dangerous | No | Psychic Echo | Ability level 2 (10): the recorded path grows from 3 s to 4 s |
| Images | No | Mirror Split | Ability level 3 (15): one more image |
| Cover that breaks | No | Hurled Ruin | Ability level 4 (20): pillars break after two blocks, not three |
| Health, damage, speed, armour, modifiers, item quantity | Yes | | Elite, Sacrificial, Timed, Siege, Volatile and Cow Level, exactly as the boss-room proposal sets them |

The ability levels are the boss-room proposal's "every 5 contributions, of any sub-type, raise it one ability level,
up to 4"; which attack each level strengthens is this proposal's judgement.

## Tests that will need the mesh

The Psyker's mesh and clips exist only in the main checkout, like the Paragon creatures. Its tests will check the
mechanics with a stand-in body and report the art half with `CataclysmTestSkip::ReportSkippedHalf`, as the Paragon
creatures' tests do, so a worktree run says what it did not check.

## Questions for the owner

1. **Full invulnerability.** The design document rejects windows where a boss cannot be hurt at all. This proposal
   keeps that rule: the Psyker is never wholly immune, only harder or easier to hurt. Keep the rule (recommended), or
   allow the Psyker to be untouchable while it is in the air?
2. **The middle phase ends on the conduits, not on health** (recommended), or on health as the other phases do?
3. **Mirror Split's tell**: the real one keeps the anchors' marks (recommended), or something else the owner prefers?

## What happens next

1. One editor run, in a window the coordinating session schedules: `tools/measure_animation_impact.py`-style probes
   of Attack1 to Attack7 for their striking frame and any root movement, and a look at each clip. It reads and writes
   nothing in the project.
2. The clip column above is settled from it, and this proposal is revised.
3. On the owner's answers, the design document's Demonic Cataclysm Boss text and a `docs/DECISIONS.md` entry (S0).
