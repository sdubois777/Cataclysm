# Proposal: the Psyker, the Demonic Cataclysm's boss fight

**Status: a proposal for the project owner, written 2026-12-04; the owner answered its three questions the same day
(section "The owner's answers, 2026-12-04"), and Mirror Split was rewritten to the owner's shape. Nothing is built,
and `docs/Cataclysm_GDD_v2.md` is not changed by this file.** Every number here is a proposal unless it says it was measured. Issue
[#3037](https://github.com/sdubois777/Cataclysm/issues/3037), slices S3 and S4 of
`docs/Proposal_Cataclysm_Boss_Room.md`.

**Changed on 2026-12-05, after the owner played the fight** (section "The owner's play, 2026-12-05"): every
arena boss holds five times the health its rung gives, the anchors and conduits hold 30% of the Psyker's maximum
health each, four of its areas are larger, Psychic Collapse is the cap for the body it stands in, and three sources
of damage that land without a long warning are added (rows 11 to 13). The figures below are the changed ones, and
what each was is said beside it. **Later the same day** (section "The damage, the bodies and the finale,
2026-12-05") its largest blows struck three times as hard, each split body threw and cast on its own, and Psychic
Collapse became a table by the bodies killed, cast from the room's middle and escaped behind a pillar.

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
seconds**. At 30% it lands for good and fights with everything. At 20% it **splits into three bodies, each holding two and a
half times a third of its remaining health**; every body the player kills before they join again makes its finale, Psychic
Collapse, weaker. **The fight's length comes from when damage can land, not only from how much health it has:** most
of the damage a player deals lands in the windows the mechanics open.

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

Every clip is authored at 24 frames a second. **No clip has root motion turned on.** **No clip carries an animation
notify.** This said `Attack7_Flying` carries one named `Hit`; the editor run of 2026-12-04
(`tools/measure_psyker_clips.py`) listed every one of the 42 clips' notifies and found none on any, that one included.

**Measured 2026-12-04, before S4:** the frame at which each attack strikes, by the three rules of
`tools/measure_attack_impact.py`, is in `game/docs/enemy-source-assets.md`, "The Psyker". **The attack-to-clip
pairings below were chosen from the measured strike times, provisional until the owner has seen it play.** What each
clip looks like has not been judged by eye.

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

- **Every telegraph is escaped by walking**, with `wind-up = 0.4 + radius ÷ 3.5` seconds and a cap of
  `3.5 × (2.0 − 0.4)` metres plus the contact distance: 6.5 m for the standard 0.48 m body, 6.72 m for the
  Psyker's unscaled 0.7 m body, and more for the wider body a higher rung gives it (section "Attack Telegraphs").
  Until 2026-12-05 this said "a 6.5 metre cap", which is the standard body's and smaller than the Psyker's.
- **Except where a Cataclysm's boss is allowed more, since 2026-12-05** (section "The owner's play,
  2026-12-05"): its areas may be larger than their wind-up lets the slowest class walk out of, with the warning
  left as it was, and its steady damage (rows 11 to 13) is meant to land. For it the telegraph rule protects the
  player from the heavy hits only.
- **A boss cannot be stunned** (`UCataclysmSkillEffects::ApplyStun` refuses `IsBoss()`), so nothing here is an
  interrupt.
- **No full invulnerability.** The Gatekeeper's section records that "Last Epoch shipped full invulnerability windows
  and removed them after player backlash". So the Psyker is never wholly immune: the windows below are of reduced and
  increased damage, not of none. **The owner kept this rule on 2026-12-04** (answer 1 below).
- **A phase adds and never takes away; the stat block does not change per phase.**

## The phases

| Phase | Health | How it fights | What changes at the threshold |
|---|---|---|---|
| 1, Grounded | 100% to 65% | On foot, at range and close; three Soul Anchors stand at the room's edge | — |
| 2, Ascended | 65% to 30% | In the air over the room; held up by Psychic Conduits | It plays FlyingUP and hovers. Ground attacks stop; air attacks begin. The anchors still standing stay |
| 3, Unbound | 30% to 0% | On the ground again with every phase 1 attack (not the anchors); Mirror Split at 20%; Psychic Collapse from the moment the bodies join | It lands with FlyingDN and does not rise again |

**Why 65% and 30%** (judgement): the middle phase is where most of the mechanics live, so it gets the largest band,
35%; the Gatekeeper's 60% and 30% were the starting point. The thresholds are proposals for tuning after play.

## The attacks and mechanics

The clip column was chosen from the measured strike times, provisional until the owner has seen it play.

| # | Name | Phase | What it does | Warning, and time to react | What the player must do | The cost of ignoring it | Clip (provisional) |
|---|---|---|---|---|---|---|---|
| 1 | **Mind Lash** | 1, 3 | Its ordinary attack: a 120° cone, 3 m out | The cone marker, 1.26 s (the rule at 3 m) | Step out of the cone | One heavy hit, 150% of a hit since the owner's sixth play (100% until then) | Attack6, 1.625 s |
| 2 | **Hurled Ruin** | 1, 3 | Tears a block of floor up and throws it; the block is a projectile that bursts 4.7 m where it stops (1.5 m until the first play of 2026-12-05, 3 m until the third, 4.4 m until the sixth) | A circle of the burst's size where the player stands, drawn as the throw begins and up for the lift and the flight, 1.1 s: a 0.7 s lift and a 0.4 s flight, its flight's speed set by the distance (1.4 s, 0.7 s each, until the sixth play of 2026-12-05). Until the third play of 2026-12-05 it had no ground marker | Put a pillar between yourself and the Psyker: the block stops on geometry. **Each pillar breaks after three blocks** | Heavy damage; and cover is used up, so ignoring it early leaves no cover later | Attack1, 2.5 s |
| 3 | **Psychic Echo** | 1, 3 | Marks the path the player has walked in the last 3 s; that path erupts | The path, 4 m wide since 2026-12-05 (a 2 m half-width; 1 m before), glows for 1.5 s (the rule asks 0.97 s at 2 m) | Leave the glowing path and do not walk back along it | Damage, 250% of a hit since the owner's sixth play (150% until then), and burning ground on the path for 5 s that shrinks the room the player has used | Attack4, 2.5 s |
| 4 | **Soul Anchors** | 1 | At the fight's start three anchors stand at the room's edge, each tied to the Psyker by a visible tether. **While any stands, the Psyker takes less damage: 75% less with every anchor standing, and that share of 75% for fewer (with three, 25 points for each one standing).** It is one "less" multiplier, so it never passes 75% however many anchors there are (see "How the reductions combine") | The tethers are visible from the first second | Break the anchors. Each holds 30% of the Psyker's maximum health (5% until 2026-12-05), and while it stands it fires at the player (row 13): until 2026-12-05 this said they do not fight back | The Psyker takes 75% less damage with all three up: phase 1 takes about four times as long | Iddle clip while they are made (no attack) |
| 5 | **Ascension** | 2 starts | It rises and hovers above the middle of the room. Three Psychic Conduits rise around the room. **While any conduit stands, it takes 50% less damage**: 50% with one conduit or with all of them, not 50% for each | FlyingUP, 1.125 s, and the conduits rising | Break the conduits. Each holds 30% of the Psyker's maximum health (5% until 2026-12-05), and while it stands it fires at the player (row 13) | It stays up, diving and bombarding, for as long as any conduit stands | FlyingUP, Flying1/2 |
| 6 | **Dive** | 2 | Flies across the room along a line, to the room's wall, passing over the room's stone pillars (2026-12-06), and strikes everything on it, then hovers at the far end; begun at a player anywhere in the room (within 14 m until the sixth play of 2026-12-05, so it was never begun in that fight) | The line marker, 9.4 m wide (radius 4.7 m; 4 m wide until the first play of 2026-12-05, 8 m until the third, 9.6 m until the sixth), from it to the wall; proposed 1.1 s (1.5 s until the sixth play), under the Cataclysm boss's allowance | Step off the line | Heavy hit | Attack7_Flying, 2.5 s (it carries no notify; its landing is timed from its measured strike, in P2) |
| 7 | **Mind Rain** | 2 | Marks three circles of 4.7 m, one every 0.7 s, each where the player stands as it is placed (4.4 m until the sixth play of 2026-12-05; until the third, 4 m and on the player's recent positions; 2.5 m until the first); each bursts; begun at a player anywhere in the room (within 14 m until the sixth play) | Each circle, proposed 1.1 s (1.4 s until the sixth play), under the Cataclysm boss's allowance | Keep moving; do not stop to break a conduit inside a circle | Damage; the conduits are where the player wants to stand still, so this forces a choice of when to break them | Flying2, 2.708 s |
| 8 | **The Fall** | end of 2 | The last conduit breaks; it falls, lands and **takes 50% more damage for 6 seconds** | FlyingDN, then a ring at its feet showing the window | Be near it and spend everything | Nothing; this is the reward | FlyingDN, Gethit3 |
| 9 | **Mirror Split** | 3, once, at 20% | It becomes three bodies, **each holding two and a half times a third of its remaining health** (a third until the owner's sixth play), which jump to three points 22.5 m apart around the room and hold them. Each lashes at a player within reach, casts Psychic Bolt from across the room, and throws Hurled Ruin on a timer of its own, the three throwing as they land, 0.3 s apart (since the owner's sixth play; first 1, 3.5 or 6 s after landing until then, and on one timer shared by the three before that). After 20 seconds, or as soon as one body is left, the bodies still standing join into one, and their health is added back together, divided by 2.5, so the split adds no health and takes none away | A ring marker at each landing point and a line from the Psyker to it, for the whole jump; each body has its own health bar | Choose a body, reach it and kill it, then the next, before they join | Blocks from across the room, and a full-strength finale (row 10). See "Mirror Split" below | Dodge, 1.208 s, then Jump, 2.042 s |
| 10 | **Psychic Collapse** | 3, from the join | Its finale, cast from the room's middle as the bodies join and every 20 seconds after. **It is 22 m whatever the bodies killed, which reaches the whole round room; its damage and warning depend on how many bodies the player killed** (the table under "Mirror Split"): 2600% of a hit with none killed, 1740% with one, 860% with two. Until 2026-12-06 its size shrank too, to 14.7 m with one and 7.3 m with two. What a wall or a stone pillar stands in front of, seen from the room's middle, is spared, traced as Psychic Nova's line is; unlike the Nova it takes no block from the pillar. Until 2026-12-05 it was a ring at its feet, the cap for the body it stood in, at 400% of the Ultimate slot | Only the ground it can reach is marked, as the Nova's: 3.1 s, 4.6 s or 9.3 s | Get behind a pillar | Death from full health if no body was killed | Attack5, 3.0 s |
| 11 | **Psychic Bolt** | 1, 3 | Added 2026-12-05. A flat bolt fired at a target beyond Mind Lash's 3 m and out to 14 m, at 60% of a hit (30% until the owner's sixth play). It flies on past where its target stood to 44 m, twice the round room's wall radius, unless something stops it first; until the owner's seventh play, 2026-12-06, it stopped where its target had stood, and none of the 21 cast in that fight struck the player. Its 1.5-second attack interval (3 s until then) spaces it, as it spaces every attack it starts | None on the ground: a quick cast of 0.5 s with a 0.5 m radius at 14 m a second, the Corrupted Sentinel's Siege Bolt shape, which can be stepped around from beyond 2.28 m | Step aside from the bolt in flight, or take it | 60% of a hit, which lands on a player who stands still to break a pillar | None of its own |
| 12 | **Psychic Pressure** | 1, 2, 3 | Added 2026-12-05. An aura on for as long as it lives: everything hostile within 6 m of it is struck once a second at 40% of a hit (10% until the owner's sixth play). It applies none of the Psyker's on-hit modifiers, since it cannot be stepped out of. Not while it is split into bodies | A ring on the floor at 6 m that follows it, since the owner's second play; an aura held on is exempt from the telegraph rule, and the ring only shows where it reaches | Fight it from beyond 6 m, or recover the health | What standing at it costs a melee build | None |
| 13 | **Pillar shots** | 1, 2, 3 | Added 2026-12-05 as beams, and shots since the owner's second play that day. Each Soul Anchor and Psychic Conduit still standing fires a shot at where the nearest player stands once every 6 seconds, at 30% of a hit: 90% a volley with three standing (every 2 seconds at 10% until the owner's sixth play). A shot flies flat at 10 m a second from the pillar's edge, on past where the player stood to 44 m, twice the round room's wall radius, and stops at the first thing it hits: one of the player's side, a wall or a stone pillar, which does not count it as a block. Until the owner's seventh play, 2026-12-06, it stopped where the player had stood, and none of about 29 struck the player in that fight. Since the sixth play it applies the Psyker's on-hit modifiers, as Mind Lash does, so a shot that lands counts toward Infernal Brand; until then it applied none | Each shot in flight | Step aside from the shots, or break the pillars | Health as well as time: ignoring the pillars costs both | None |
| 14 | **Psychic Nova** | 1, 2, 3 | Added after the owner's third play, 2026-12-05. Every 20 seconds (25 until the sixth play of 2026-12-05) it jumps to the room's middle on the Jump clip, channels for 2.0 s and strikes everything hostile in the room at 1200% of a hit (400% until the coordinating session's ruling later that day), except what a wall or a stone pillar stands between it and the room's middle. It behaves as a projectile does (the owner, 2026-12-05): the line from the room's middle is traced on the channel a projectile's flight stops on, passing through every creature, so its own anchors and conduits and a player's turret never shelter anything. A pillar broken during the channel shelters nothing at the strike. Only in its round room, never while split into bodies, and when Psychic Collapse is due too, Psychic Collapse first | Only the ground it can reach is marked, from the jump to the strike, about 4 s (2.042 s and 2.0 s): drawn from 720 rays out of the room's middle, each the strike's own trace, so the floor behind each pillar is left unmarked and is marked again if the pillar breaks. Each pillar 8 m out, 2 m across since the owner's seventh play of 2026-12-06, shelters a wedge 14.4° wide, 5.5 m across at the wall; the worst-placed player, at the wall half-way between two pillars, is 13.5 m from shelter, 3.4 s at 4 m a second and 2.3 s at the 5.92 m a second assumed since the sixth play. With the 4 m pillars before it, 29°, 11.4 m, 11.2 m, 2.8 s and 1.9 s | Get behind a pillar, as seen from the room's middle | 1200% of a hit; **each Nova a stone pillar shelters the player from takes one of its three blocks** (the owner: "Yes to the nova taking a pillars hits") | Jump, 2.042 s, then Attack5 slowed to strike as the channel ends |

Attack2 and Attack3 (2.0 s and 2.167 s) are left free. Hurled Ruin moved from Attack2 to Attack1 on 2026-12-04:
Attack2 strikes 0.146 s in, before its block could be seen lifting, and Attack1 at 0.672 s. Attack3's three rules
disagree, so it is not used.

## Mirror Split (rewritten 2026-12-04 to the owner's shape)

**The owner rejected images that die to one hit**, verbatim: "Most arpgs the player is screen clearing or shooting
tons of projectiles or has a large aoe. Things that die in 1 hit are basically irrelevant, especially in a boss fight.
Maybe they should be clones and each one gets 33% of the remaining health, and killing them lowers the power of the
finale?"

**What the owner's sentence settles:** the clones hold real health, a third each, and killing them weakens the
finale. **What it leaves open is proposed below, and every item marked "judgement" is this proposal's, not the
owner's.**

| Question | Proposal | Why |
|---|---|---|
| When it happens | Once, when the Psyker's health reaches **20%**, in phase 3. **Judgement** | Phase 3 runs from 30% to 0%; the first 10% lets the player meet the landed Psyker before the split |
| Is the Psyker one of the three? | **Yes. There is no real one and no images: all three bodies are the Psyker**, each holding a third of the health it had at the split (6.67% of its maximum each, at 20%). The split adds no health. **Judgement, read from the owner's "each one gets 33%"** | Three thirds is the whole. If one were the real Psyker and the others extra, the split would add health, which the owner's sentence does not ask for |
| Does "which one is real" still exist? | **No. Judgement.** Each body shows its own health bar | With real health in every body, a hidden real one would make the damage on the other two count for less, which is the "irrelevant" problem the owner named, moved from the clones to the player's damage. Atziri's split (below) asks a question of that kind; this one does not |
| Where the bodies go | **Owner, 2026-12-04: they spread across the arena**, so the player chooses which to chase. **Three points on a circle of 13 m radius around the room's centre, 120° apart, so each pair is 22.5 m apart. The circle is turned so that no point is within 6 m of the player; a point that falls on a pillar or a wall moves to the nearest open floor. Judgement** | The largest area any skill outside the Ultimate slot covers is 10 m in radius (the auras, `Demonic_Warhammer_Special`, `Death_Crossbow_Movement`; `game/Data/WeaponSkills.csv`), 20 m across; with a body's 0.48 m half-width on each side, two bodies 21 m or more apart cannot both be reached by one of those. 22.5 m clears that. The Ultimate slot's 12 to 15 m areas can reach two when the player stands between them; an Ultimate is a build's largest and least frequent attack, so that is left as it is. Judgement. A 13 m circle leaves about 7 m to the edge of the smallest boss room, 40 m across |
| How each body gets there | **It jumps.** At the split three ring markers appear at the landing points, each joined to the Psyker by a line, and stay for the whole jump; the three bodies leave together in the Jump clip (2.042 s) and land on their markers. The landing does no damage. A body can be hit during the jump. **Judgement** | The owner's ruling asks that the player can see where each body went; the markers show it before the bodies arrive. With no damage on landing, the markers are information, not a telegraph, so the wind-up rule does not apply to them |
| What the bodies do once there | **Each holds its point** and lashes (Mind Lash, 3 m) at a player who comes within reach. **Since 2026-12-05 each casts Psychic Bolt from across the room, 100 m, two seconds apart, and throws Hurled Ruin on a timer of its own**, since the owner's sixth play of 2026-12-05 every 6 seconds, the three throwing as they land, 0.3 s apart, about nine blocks in the 20 seconds (until then every 8 seconds, first 1 s, 3.5 s or 6 s after landing, about seven); the coordinating session's ruling, after the owner found the bodies "mostly do nothing". Until then the three threw on one shared timer, one block at a time | If the bodies walked to the player they would gather, and an area attack would reach all three again. See "Hurled Ruin and the pillars during the split" below |
| How damage lands | A hit on a body takes health from that body only. An area attack that covers two bodies damages both | The owner's point that players fight with large areas and many projectiles: with the bodies spread, an area attack outside the Ultimate slot reaches one body, and the choice of which body to chase is the player's |
| When the bodies join | **Owner, 2026-12-04: after 20 seconds** (counted from the landing), or at once when only one body is left. The bodies still standing jump back to the middle of the room and join; **their remaining health is added back into one Psyker**, divided by 2.5 since the owner's sixth play, the multiplier each body's health was raised by | No health is lost or gained by the split. Damage dealt to a body that was not killed still counts, so nothing a player does in the split is wasted |
| A body that is not killed | Gives its remaining health back at the join, and counts as "standing" for the finale | The only thing a kill changes is the finale; health is the same either way |
| All three killed | **Owner, 2026-12-04: the Psyker dies and the finale is skipped.** Its health was the three bodies' health | Killing every body is killing the boss |
| How a kill weakens the finale | Psychic Collapse is cast as the bodies join and every 20 seconds after, for the rest of the fight. **Each body killed makes it about a third weaker and slower to cast, and leaves its size alone**: the owner, 2026-12-06, "For the finale attack, I think we should keep it at it's full size regardless of how many of them you kill. Killing the mirrors only lowers damage and cast speed." From 2026-12-05 until then each kill also made it a third smaller, from the owner's "shrink by 33% per one killed. Probably can do the same sort of thing for the damage and cast speed of it too"; the figures are the coordinating session's. Before that each kill took a third off its damage and 1.5 m off its radius | See the table below |
| The 31% floor | **Does not interact.** The floor holds only while the Psyker is in the air, in phase 2; the split is at 20%, in phase 3, on the ground | — |
| Contributions | Ability level 3 (15 contributions): **four bodies instead of three**, each holding a quarter. Each body killed then takes a quarter off the finale's damage | Replaces "one more image". Judgement |

**The finale, by bodies killed** (three bodies; its damage and wind-up ruled by the coordinating session on
2026-12-05 from the owner's "shrink by 33% per one killed", the same for the damage and, slowing, for the cast; its
radius the owner's of 2026-12-06, the full size whatever the kills; the same at every rung):

| Bodies killed before the join | Psychic Collapse radius | Wind-up | Damage | How it is escaped |
|---|---|---|---|---|
| 0 | 22 m | 3.1 s | 2600% of a hit | Behind a pillar: it reaches the whole round room. The worst-placed player is 13.5 m from shelter, 3.4 s at 4 m a second, more than the 2.8 s left after 0.3 s to see it, so it may take a Movement skill, and 2.3 s at the 5.92 m a second assumed since the sixth play. With the 4 m pillars before 2026-12-06, 11.2 m, 2.8 s and 1.9 s |
| 1 | 22 m | 4.6 s | 1740% of a hit | Behind a pillar, as with none killed, with 1.5 s more to reach it |
| 2 | 22 m | 9.3 s | 860% of a hit | Behind a pillar, with 6.2 s more to reach it than with none killed |
| 3 | — | — | — | The Psyker is dead |

**Until 2026-12-06 the radius shrank by the kills too**: 14.7 m with one killed, which could be walked out of from
the middle in 3.7 s at 4 m a second, after 0.3 s to see it, and 7.3 m with two, walked out of with time to spare. The
owner replaced that with the full size whatever the kills: "For the finale attack, I think we should keep it at it's full size regardless of how many of them you kill. Killing the mirrors only lowers damage and cast speed."

Cast from the room's middle, with Psychic Nova's cover: what a wall or a stone pillar stands in front of is spared,
and only the ground it can reach is marked. **It takes no block from a pillar**, which only the Nova and Hurled
Ruin do, so the finale does not use up the cover it asks the player to take. More than two killed cannot join,
and is read as two.

**Until 2026-12-05 the table was this**, the cap for the body it stood in less 1.5 m a kill, its wind-up the
design document's rule `0.4 + radius ÷ 3.5` with its 2-second ceiling:

| Bodies killed before the join | Psychic Collapse radius | Wind-up | Damage | What the rule says about escaping it |
|---|---|---|---|---|
| 0 | 6.72 m for its unscaled 0.7 m body; 7.76 m at the Cataclysm Boss rung. The cap for the body it stands in | 2.0 s; 2.0 s at the Cataclysm Boss rung. The ceiling | 400% of the Ultimate slot: it kills from full health, as Soul Harvest does | The hardest legal telegraph for that body: the ceiling's 5.6 m of walking plus the contact distance |
| 1 | 5.22 m for its unscaled body; 6.26 m at the Cataclysm Boss rung | 1.89 s; 2.0 s at the Cataclysm Boss rung | Two thirds of that | Below 5.6 m, where the 2-second ceiling begins, the wind-up is the rule's own; easier to escape as well as weaker, and 1.5 m inside the cap at either rung |
| 2 | 3.72 m for its unscaled body; 4.76 m at the Cataclysm Boss rung | 1.46 s; 1.76 s at the Cataclysm Boss rung | One third of that | The rule's own wind-up; the ring covers about 31% of the floor the ring with none killed covers (38% at the Cataclysm Boss rung) |
| 3 | — | — | — | The Psyker is dead |

With four bodies (ability level 3, not built), the table above has no row for three killed; until one is ruled,
three killed would be read as two. **Four points 90° apart on the 13 m circle would
be only 18.4 m apart**, close enough for one 10 m area to reach two; so with four bodies the circle is 15 m, which
puts neighbours 21.2 m apart and leaves about 5 m to the edge of a 40 m room. Judgement.

**Hurled Ruin and the pillars during the split.** Checked because the owner's spread puts the bodies on three sides
of the player, and a pillar is cover from one direction only.

- **Since 2026-12-05 each body throws on its own timer**, the coordinating session's ruling after the owner's
  "they mostly do nothing". A player behind a pillar from one body is open to the other two, and about seven
  blocks in the 20 seconds can break two pillars; the staggered first throws, 1, 3.5 and 6 s after the landing,
  keep the three from arriving together. The two bullets below are what this proposal said until then.
- **If each body threw on its own timer, the pillars would stop working as cover.** A player behind a pillar from
  one body is open to the other two, and three bodies throwing would break pillars three times as fast, so most of
  the cover would be gone before the split ended.
- **So the three bodies share one Hurled Ruin timer** (judgement, in the table above): one block at a time, from one
  body, never a second while one is in flight. The block is seen lifting, as it always is, so the player sees which
  body is throwing and has the lift and the flight across about 13 to 22 m of room to put a pillar between them, or
  to step out of the block's path. Pillars break after three blocks, as before, at the same rate as one Psyker.
- **Mind Lash does not reach across the room** (3 m), so only the body the player is fighting lashes. The two
  others are dangerous only through the shared blocks. The danger of the split is therefore one body at hand and one
  block at a time from elsewhere, not three bodies at once; what leaving bodies standing costs is the finale.

Since 2026-12-05 the row with none killed is larger than the cap for the body it stands in and is answered by
cover, as Psychic Nova is; the rows with one and two killed can also be walked out of in their warning. Until then
this said the cap and the walk-out rule were kept at every row.

**What the research says.** No shipped ARPG was found whose boss divides its health among copies, so **the
division of health is the owner's own idea and not drawn from a source.** Two fights were read for the principles
around it:

| Source, and how it was read | What it does | Principle taken | How Mirror Split differs |
|---|---|---|---|
| Path of Exile (1), Atziri, Queen of the Vaal. Maxroll's guide, updated 2026-03-03, read 2026-12-04 | At "75%, 50% and 25% Health" Atziri "splits into 4 copies of herself"; "You need to kill one copy to stop the split phase"; one copy "has a mirror and reflects 100% of Physical and Elemental damage taken". The page does not say whether the copies share health | A split where the player chooses which body to attack, and the choice matters | Atziri's split ends on one kill, and one copy punishes the player for hitting it. Mirror Split ends on time, every kill counts, no body punishes a hit, and the choice changes the finale rather than the split's length |
| World of Warcraft, the Assembly of Iron (a raid fight, **not an ARPG**). warcraft.wiki.gg, last edited 2026-05-29, read 2026-12-04 | Three bosses; "Defeating a member of the Assembly of Iron will heal the remaining two to full health and grant them Supercharge", which "increases damage and grants access to additional abilities"; the kill order changes the reward | The player's kills during the fight change what the rest of the fight is | The direction is reversed: in the Assembly each kill makes what remains stronger; here each kill makes the finale weaker, and nothing is healed |

Also tried and **not readable**: poewiki.net's Atziri page (bot protection), and Icy Veins' guide to Last Epoch's
Harton's Husk (refused), whose two adds were described in a search summary as having as much health as the boss and
not being worth killing. That summary was not relied on.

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
| Mirror Split | The player's kills during the fight change what follows | Atziri's split (Path of Exile 1) and the Assembly of Iron (World of Warcraft), in the section "Mirror Split" | The health is divided rather than copied, which is the owner's idea; every kill counts, and a kill weakens the finale rather than ending the split or strengthening the survivors |
| Psychic Collapse | A finale at the hardest legal warning | The Gatekeeper's own Soul Harvest in this game | This game's rule (the cap for the body it stands in, 6.5 m for the standard one), already used twice. Since 2026-12-05 it is larger and uses Psychic Nova's cover instead |
| Psychic Nova | Cover by line of sight from one point, which the fight uses up | Sindragosa's Frost Bomb and Ice Tombs (World of Warcraft), Garuda's Mistral Song and stone pillars (Final Fantasy XIV), Xyclucian's stone pillars (Path of Exile 2) | The cover is the room's own stone, its walls and pillars, traced as a projectile's line is, and the Psyker's own anchors and conduits never block it (the owner, 2026-12-05); the source is always the room's middle, so the ground it reaches is drawn before the strike |

## Why it is not a damage sponge

- **Damage lands in windows.** With every anchor standing the Psyker takes a quarter of a hit; with none, all of it.
  In the air it takes half while a conduit stands, and for 6 seconds after The Fall it takes one and a half. A player
  who only attacks the Psyker takes several times longer than one who breaks the anchors and conduits first.

### How the reductions combine

**The design document's rule decides it:** "A source that says "more" or "less" damage taken is a separate
multiplier", and "like every "less" it removes at most 99% of a hit" (`docs/Cataclysm_GDD_v2.md`, the paragraphs
beginning "A source that says" and "Damage taken from one source"). So the Psyker's figures multiply; they never add.

- **The anchors are one multiplier, not one per anchor. Judgement.** Its size is 75% times the share of anchors still
  standing. With three anchors that is 75%, 50%, 25% and 0% as they fall; with five (Horde contributions, below) it is
  75%, 60%, 45%, 30%, 15% and 0%. **The largest reduction the anchors reach is 75%, with any number of anchors.** The
  other way, a multiplier of 0.75 per anchor, was not taken: it would change the proposed three-anchor phase 1 from
  75% to 58% less, and with five anchors it would reach 76% less, above the 75% the three-anchor fight was built on.
- **The conduits are one multiplier of 50% while any stands**, whatever their number (ability level 1 adds a
  conduit, not a reduction).
- **Anchors and conduits can stand together**, because anchors left standing at 65% stay into phase 2. Then the
  Psyker takes 0.25 × 0.5 = 12.5% of a hit: **87.5% less, the most it is ever reduced.** If the two were added it would
  be 125%, full immunity, which the owner kept banned; they are not added.
- **The Fall's 50% more multiplies with any anchors still standing**: with all three it takes 0.25 × 1.5 = 37.5% of
  a hit during The Fall.
- **No figure in this proposal adds to another**, so no number of anchors, conduits or contributions reaches
  immunity.
- **The middle phase does not end on damage at all.** It ends when the conduits are broken, not when a health figure
  is reached. **While it is in the air its health cannot fall below 31%**; damage past that is lost. So the third phase
  always begins on the ground, after The Fall, and a player cannot skip the conduits by dealing damage. **This is new
  code. The owner approved it on 2026-12-04** (answer 1 below).
- **Cover runs out.** Pillars break, so the player decides when to use them.
- **The arena is the player's own history.** Psychic Echo turns the ground they walked into ground they cannot use for
  a while.
- **The finale is what the player made it.** Mirror Split divides the Psyker's last health into three bodies; each
  one the player kills in 20 seconds makes Psychic Collapse weaker and slower to cast, at its full size.

## What the game already has, and what is new

Read from `game/Source/Cataclysm/` on 2026-12-04.

| Mechanic | Reuses | New code |
|---|---|---|
| Phases on health | `ACataclysmEnemyCharacter::PhaseHealthFractions`, `RefreshPhase`, `FCataclysmEnemyAbility::Phase` | A phase that ends on an event (the conduits) rather than on health |
| Markers and wind-ups | `ACataclysmEnemyController::ShowWindUpMarker`, `ACataclysmTelegraphMarker::ShowCircle` and `ShowLine` | — |
| Mind Lash | The Strike shape and its marker | — |
| Hurled Ruin | Projectiles stop on geometry (`ACataclysmProjectile`, `bBlockedByGeometry`) | **Pillars in the boss room** (the floor generator places none today; `ACataclysmFloorObstacle` exists for pillars raised in play) and a pillar that breaks after three hits |
| Psychic Echo | `ACataclysmGroundZone::SpawnAlong` and burning ground | Recording the player's last 3 seconds of path |
| Soul Anchors, Psychic Conduits | `ACataclysmFloorSourceCharacter`, the destroyable floor creatures the dungeon rules already use; the drawn tether of the Demonic Guide (`ACataclysmDeviceWire`) | **Damage reduction tied to how many stand.** The Phalanx modifier's "less damage per ally near" is the closest pattern; `UCataclysmDamageTakenMultiplier` can only raise damage, so a reduction is new |
| Ascension, Dive, Mind Rain | The Movement shape's path marker; circle markers | **Flight**: nothing lifts an enemy today. Proposed as animation and a raised mesh only, with the capsule left on the floor, so every skill still reaches it |
| The Fall | `UCataclysmDamageTakenMultiplier::Hold` (raises damage taken) | — |
| Mirror Split | Spawning creatures beside a boss (the Gatekeeper's Call the Damned); the boss health bar; ring and line markers | **Bodies that divide the boss's health**: three bodies made from the Psyker, each with its own health, whose remaining health is added back into one Psyker when they join; a jump to chosen landing points that keeps clear of pillars and walls; one Hurled Ruin timer shared by several bodies; and a count of bodies killed that sets Psychic Collapse's radius and damage |
| Psychic Collapse | The Strike shape and its marker | Damage and a wind-up set at cast time from the bodies killed, at one radius |
| Psychic Nova | Mirror Split's jump, moved from its bodies to the Psyker; the round room's breakable pillars; the Visibility channel a projectile's flight stops on | A trace that passes through every creature (`ACataclysmPsykerCharacter::ReachAlongCm`), and a marker drawn from rays, each ending where its trace is stopped (`ACataclysmTelegraphMarker::ShowReach`) |
| The arena | The boss room of issue #3047 (`FCataclysmFloorRequest::bBossRoom`, 10 to 12 cells, 40 to 48 m, a 3-cell doorway); the Cataclysm Boss's stairs seal | The door sealing at the first arena (S3) |

**One thing found that the design says and the code does not do.** The design document's Gatekeeper section says
each phase change is "a ~2 second channel ... and takes 90% reduced damage while it plays". `RefreshPhase` only
writes a log line; its comment calls the transition future work. The Psyker's transitions would need the same code,
so it is listed here rather than assumed.

## Which parts are every Cataclysm boss's, which are the Psyker's, and what contributions raise

| Part | Every Cataclysm boss | The Psyker's own | Raised by contributions (S4) |
|---|---|---|---|
| Phases that only add, a finale at the cap for its body | Yes | | |
| Things to break that make the boss harder to hurt while they stand (anchors) | Yes: each boss gets its own form | The Soul Anchors' look and tethers | **Horde contributions add one anchor every 4, up to 5.** More anchors are more to break, **not a larger reduction**: the anchors' 75% is shared among however many there are (section "How the reductions combine"). The boss-room proposal gives Horde "one more creature per call", and the anchors are this boss's adds. Judgement |
| A phase that ends on an event, not on health | No | Ascension and the conduits | Ability level 1 (5 contributions of any kind): one more conduit, to break before the Psyker falls; the 50% stays 50% |
| The player's own path made dangerous | No | Psychic Echo | Ability level 2 (10): the recorded path grows from 3 s to 4 s |
| A split whose kills weaken the finale | No | Mirror Split | Ability level 3 (15): four bodies instead of three, each holding a quarter |
| Cover that breaks | No | Hurled Ruin | Ability level 4 (20): pillars break after two blocks, not three |
| Health, damage, speed, armour, modifiers, item quantity | Yes | | Elite, Sacrificial, Timed, Siege, Volatile and Cow Level, exactly as the boss-room proposal sets them |

The ability levels are the boss-room proposal's "every 5 contributions, of any sub-type, raise it one ability level,
up to 4"; which attack each level strengthens is this proposal's judgement.

## Tests that will need the mesh

The Psyker's mesh and clips exist only in the main checkout, like the Paragon creatures. Its tests will check the
mechanics with a stand-in body and report the art half with `CataclysmTestSkip::ReportSkippedHalf`, as the Paragon
creatures' tests do, so a worktree run says what it did not check.

## The owner's answers, 2026-12-04

Relayed by the coordinating session. The option labels and their descriptions were the coordinating session's
wording; the owner chose among them on questions 1 and 2 and wrote their own answer on question 3.

| Question | The owner's answer |
|---|---|
| 1. Full invulnerability, and the 31% floor while in the air | Chose **"Keep ban + 31% floor"**, described as "Never fully immune. While flying, health stops at 31% until the conduits break." The design document's rule against full invulnerability stands, and so does the floor |
| 2. Does the middle phase end on the conduits or on health? | Chose **"Ends on conduits"**, described as "It falls when the last conduit breaks, then takes 50% more damage for 6 seconds." As proposed |
| 3. Mirror Split's tell | Rejected images that die to one hit, verbatim: "Most arpgs the player is screen clearing or shooting tons of projectiles or has a large aoe. Things that die in 1 hit are basically irrelevant, especially in a boss fight. Maybe they should be clones and each one gets 33% of the remaining health, and killing them lowers the power of the finale?" Mirror Split is rewritten to that shape in the section "Mirror Split"; what the answer left open is proposed there and labelled as judgement |

**Three further answers on Mirror Split, 2026-12-04**, relayed the same way: the option labels and their
descriptions are the coordinating session's wording, and the owner chose among them. The second was the coordinating
session's own question, asked because an area attack covering all three bodies would make the split three times the
damage for area builds.

| Question | The owner's answer |
|---|---|
| What happens when all three bodies are killed? | Chose **"Psyker dies, no finale"**, described as "Killing all three is the win; the finale is skipped." As proposed |
| Where do the bodies go? | Chose **"Spread across arena"**, described as "On the split they jump to three separate points around the arena, so you choose which to chase." Written into the section "Mirror Split" |
| When do the bodies join again? | Chose **"Rejoin after 20 s"**, described as "After 20 seconds the survivors merge back into one Psyker with their remaining health, and the finale starts. Damage you dealt still counts." As proposed |

These remain this proposal's judgements, with no owner ruling: that the three bodies are equal with no real one;
that each body killed takes a third off the finale's damage and 1.5 m off its radius; the split at 20%; what the
bodies do (Mind Lash, and Hurled Ruin on one shared timer); the landing points; and four bodies at ability level 3.
The finale's figures and what the bodies do were ruled on 2026-12-05 (section "The damage, the bodies and the
finale, 2026-12-05").

## The owner's play, 2026-12-05

The owner played the fight in a packaged build and said, verbatim:

- "I did the boss fight, and it was extremely easy. That guy needs a lot more health"
- "and much larger aoes on some of his attacks... it takes no effort to avoid them"
- "the things that spawn that you have to destroy need a lot more health as well. They died in seconds"
- "Also, make sure that boss actually does damage. Not everything needs to be some slow wind up ability the player can dodge, it's ok if they get hit by stuff. This is a gear check as well as a boss fight"

Asked how, they chose "About 3 minutes (Recommended)" for the fight's length, "About 10 seconds each
(Recommended)" for a pillar, and "Bigger, same warning" for the areas, whose description read: "Bosses may go past 6.5 m without a longer warning, so the slowest classes sometimes need a movement skill to get out."

**What the log showed** (`Saved/Logs/Cataclysm.log` of the packaged game): the fight took about 23 seconds.
Phase 1 lasted 14 seconds; all three conduits died during the 2-second change into phase 2, so Dive and Mind Rain
were never cast; the three bodies died within 0.4 seconds of the split, so Psychic Collapse was never cast. No
blow of the Psyker's reached the player.

**What changed, ruled by the coordinating session on 2026-12-05 under the owner's delegation** (the reasons are in
`docs/DECISIONS.md`):

| Change | Before | Now |
|---|---|---|
| Every arena boss's health, all three Cataclysms, both rungs | its rung's | five times its rung's (1.75 times at tier 1, with 0.053 times its damage, since 2026-12-18) |
| Each Soul Anchor's and Psychic Conduit's health | 5% of the Psyker's maximum | 30% |
| Hurled Ruin's burst | 1.5 m | 3 m |
| Psychic Echo's path | 2 m wide | 4 m wide |
| Mind Rain's circles | 2.5 m | 4 m |
| Dive's line | 4 m wide | 8 m wide |
| Psychic Collapse with none killed | 6.5 m | the cap for the body it stands in: 6.72 m unscaled, 7.76 m at the Cataclysm Boss rung |
| Damage that lands without a long warning | none | Psychic Bolt, Psychic Pressure and the pillar beams (rows 11 to 13); the beams became shots after the second play |

Every wind-up and Mind Lash are unchanged. **The pillars fight back now**: the proposal's "Each has its own
health and does not fight back" changed with the owner's fourth sentence above. **The three new percentages are
provisional**, set from the design's two hits that kill a geared player, until a play of the fight measures the
boss's real hit against the player's character; three log lines were added for that play (an enemy beginning an
attack, a blow on one of the player's minions, and the boss's health and hit in figures).

## The owner's second play, 2026-12-05

The owner fought the changed Psyker on the packaged build of development `f601004b4` and died about 30 seconds in,
writing "I got wrecked. Not entirely sure why". From the log: **five Infernal Brand explosions killed them**, one
of the five modifiers the boss drew. Each explosion sent 1911 (five times the boss's attack damage at that moment)
and 560 reached health, every 2 to 3 seconds, and a sixth took the last 154. The brand's stacks were the pillar
beams and Psychic Pressure, which were hits and took a little health each, two or three a second. The
explosions took 2954 of the roughly 3030 the character lost; the beams and pulses about 80. Psychic Bolt and Hurled
Ruin, aimed at the player, both missed. The first fight drew the same five modifiers and its boss landed nothing,
so the brand was never stacked.

**What changed, ruled by the coordinating session on 2026-12-05** (the reasons are in `docs/DECISIONS.md`):

| Change | Before | Now |
|---|---|---|
| Psychic Pressure and the pillar beams apply the Psyker's on-hit modifiers | yes | no, as a tick does not |
| Psychic Pressure | 5% of a hit a second | 10% |
| Each pillar beam | 2% of a hit a second | 5% |
| The hit log's line for an enemy modifier's blow | "attack" | its name: "Infernal Brand explosion" |

**Both percentages are provisional, and rest on one character.** That character's defences let 29% of every blow
through; for it, the new figures land about 28 health a second with three pillars up and the player inside 6 m,
about 1% of its 2734 health a second. **Two things in that log were not confirmed**: what absorbed every beam
before about 21:25:30 (the line says nothing reached health; the energy shield is the likely one), and what cut
the boss's attack damage by 20%, from 478 to 382, before the explosions.

**Then the beams became shots.** The owner fought it once more on the same build, lost again, and wrote, verbatim:
"Ok, the issue is the beams from the pillars are instant, undodgeable, an have no projectile you can even see." In that 83-second fight 13 Infernal Brand explosions took
97.7% of the health the character lost, and 17 of the boss's 18 targeted casts were begun on the player's minions.
Ruled by the coordinating session on 2026-12-05:

| Change | Before | Now |
|---|---|---|
| The pillars' damage | a beam once a second at 5% of a hit, which could not be walked out of | a shot every 2 seconds at 10% of a hit, flying flat at 10 m a second toward where the player stood |
| Psychic Pressure's reach | not drawn | a ring on the floor at 6 m that follows it |
| Infernal Brand on the player | no count anywhere on screen | "Infernal Brand n/5" in the combat overlay and the effects list |

**And it attacks the player.** The 17 casts at minions were the nearest search finding the player's Bolt Turrets.
The owner ruled, verbatim, "it should target you unless a minion/gadget/trap has a taunt effect or something that pulls aggro", and of which creatures, "Just the cataclysm bosses". So a Cataclysm
arena boss, and each of the Psyker's split bodies, takes the player below a taunt and above every other choice
(`docs/DECISIONS.md`, decision 8).

**Found in that log and not changed here**, for the owner to rule on: Hurled Ruin flies with no rock on it,
although a comment in the code says the block is seen lifting.

## The owner's third play, 2026-12-05

The owner won, on the packaged build of development `a427f2554`, in 83 seconds. All 16 of the boss's targeted
casts were begun on the player, and none of its attacks reached the player's health: 8 blows landed 156 in all,
and something absorbed every one (the energy shield is the likely one; the log did not say). In that log:

- **The boss ate its own Soul Anchors.** A Sacrificial dungeon gave it Infernal Sacrifice, which kills the nearest
  ally every 6 seconds and heals it 25%, and it took all three anchors in its first 24 seconds, ending their 75%
  reduction before the player had broken any. A defect: a floor source is a rule's object, not an ally.
- **Hurled Ruin, Mind Rain and Dive missed a player who kept moving.** Mind Rain's circles fell where the player
  had been, and Hurled Ruin had no marker.
- **The log could not say what absorbed the blows, nor how fast the player moved.**

**What changed, ruled by the coordinating session on 2026-12-05** (the reasons are in `docs/DECISIONS.md`):

| Change | Before | Now |
|---|---|---|
| Infernal Sacrifice and 1 On 1's eating | took the nearest ally, a Soul Anchor or Psychic Conduit included | never take a floor source |
| The player's hit line | the part that reached health | and the parts the energy shield and the temporary absorb took |
| The fight's start | no line | one line with the player's walk speed, energy shield and health |
| Hurled Ruin | 3 m; no marker; a 1.0 s wind-up, then a flight at 12 m a second | 4.4 m; a circle where the player stands, 1.4 s: a 0.7 s wind-up and a 0.7 s flight |
| Mind Rain | three circles of 4 m on the player's recent positions, together | three circles of 4.4 m, one every 0.7 s, each where the player stands as it is placed |
| Dive | a line 8 m wide and 14 m long | 9.6 m wide, to the room's wall |
| Psychic Nova | none | every 25 s: a jump to the room's middle, a 2.0 s channel, then 400% of a hit to everything in the room no wall or pillar shelters; only the ground it can reach marked (row 14) |

**The three sizes follow one rule, a judgement:** an area centred on the player has radius = 4 m/s x (warning -
0.3 s). A player at the default walking speed, 4 m a second, who moves 0.3 s after the marker appears gets out
from its middle with nothing to spare; a faster one has some spare. Hurled Ruin's 1.4 s is split 0.7 s and 0.7 s
rather than the 0.6 s and 0.8 s first proposed, so its clip still strikes inside its wind-up at its authored speed.
Dive's line runs to the wall, less the Psyker's body, because a line 9.6 m wide that stopped 14 m out would leave
ground it crosses unmarked. **Since the owner's sixth play the speed is 5.92 m/s and every one of these warnings 1.1 s**: see "The owner's sixth play, 2026-12-05" below. **No health changed**: half the boss's damage in that fight was the player's Bolt
Turrets, so a health figure tuned to it would be wrong for another build.

**Psychic Nova is the attack that answers "none of its attacks reached the player"**: it covers the whole room, so moving does not escape it, and only cover does. Its figures are the coordinating session's judgements: 25 s between Novas, 400% of a hit (Psychic Collapse's figure at its cap; 1200% since the section below), about 4 s of warning. It marks only the ground it can reach, drawn from the same traces that decide its strike, so the floor behind each pillar is left unmarked and is marked again if the pillar breaks: the owner's direction of the same day. Its clip is Attack5 slowed to about half speed so it strikes as the channel ends, rather than a new hover loop: the slowing reuses the timing code Psychic Collapse already uses, and Collapse is the same kind of burst. **Its marking is larger than the marker cap** in the design document's "The wind-up has a ceiling", on purpose: an attack answered by cover is not one answered by walking out, and the sheltered floor is left unmarked instead. Two judgements differ from what was proposed: it strikes everything hostile in the room, the player's minions included, as its other areas do; and when Psychic Collapse is due at the same time, Psychic Collapse goes first.

## The damage, the bodies and the finale, 2026-12-05

After the owner's third play the project owner said, verbatim: "When he splits into his mirrors they just mostly
stand around for a long time doing nothing? Youd expect them to launch their big fireball attacks and try to kill
you from range but they mostly do nothing. The finale is a pretty small circle"; and "For the finale, it should be
bigger if all 3 of the mirrors remain alive, and shrink by 33% per one killed. Probably can do the same sort of
thing for the damage and cast speed of it too". The third play's log had shown 8 of its blows landing 156 in all.

**What changed, ruled by the coordinating session on 2026-12-05** (the reasons are in `docs/DECISIONS.md`):

| Change | Before | Now |
|---|---|---|
| Hurled Ruin, and each Mind Rain circle | 150% of a hit | 450% |
| Dive | 200% of a hit | 600% |
| Psychic Nova | 400% of a hit | 1200% |
| Mind Lash, Psychic Echo, Psychic Bolt | 100%, 150%, 30% | unchanged |
| Each split body | Mind Lash, and Hurled Ruin on one timer shared by the three | Mind Lash; Psychic Bolt out to 100 m, two seconds apart; Hurled Ruin on a 6-second timer of its own, first 0, 0.3 or 0.6 s after it lands (an 8-second timer, first 1, 3.5 or 6 s, until the sixth play) |
| Psychic Collapse | a ring at its feet, the cap for its body (6.72 m unscaled, 7.76 m at the Cataclysm Boss rung) less 1.5 m a kill, at 400% less a third a kill | from the room's middle with the Nova's cover: 22, 14.7 or 7.3 m, 2600%, 1740% or 860% of a hit, warned 3.1, 4.6 or 9.3 s, by the bodies killed; it takes no block from a pillar |
| Its flight | it rose 3 m of its own space, 7.46 m at the Cataclysm Boss rung, and could drift past the wall | 1.5 m in the world, and kept inside the room's wall |

**Only room geometry gives cover**, to the Nova and to Psychic Collapse alike: a wall, a stone pillar, the floor's
ridges. A dropped item, a ground zone, a deployed trap or gadget, a telegraph marker and a projectile never do.

## The owner's sixth play, 2026-12-05

The owner won again. The log showed it 33 seconds in the air and making two attacks there, and Dive was never
begun: Mind Rain and Dive reached 14 m, the player stood 18 to 20 m out, and the flying Psyker never walks, so its
brain waited. Mind Rain began only when the player came within 14 m. The fight's first line gave the owner's
character's speed: "moves at 592 cm/s". The project owner, verbatim: "I'm not sure what it is, maybe its abilities need shorter cooldowns or something to make it interesting. I think we can assume a player at the end of t1 will have a higher movespeed like I do."

**What changed, ruled by the coordinating session on 2026-12-05** (the reasons are in `docs/DECISIONS.md`):

| Change | Before | Now |
|---|---|---|
| The walk-out speed | 4 m/s, the default walking speed | 5.92 m/s, assumed for a player at the end of tier 1 |
| Hurled Ruin | 4.4 m; a 0.7 s lift and a 0.7 s flight; every 8 s | 4.7 m; a 0.7 s lift and a 0.4 s flight; every 6 s |
| Mind Rain | circles of 4.4 m, warned 1.4 s; every 6 s; within 14 m | circles of 4.7 m, warned 1.1 s; every 4 s; anywhere in the room |
| Dive | 9.6 m wide, warned 1.5 s; within 14 m | 9.4 m wide, warned 1.1 s; anywhere in the room |
| Psychic Echo | every 12 s | every 8 s |
| Its attack interval | the Gatekeeper's 3 s | 1.5 s, its own; the Gatekeeper's stays 3 s |
| Psychic Nova | every 25 s | every 20 s |
| The split bodies' first throws | 1, 3.5 and 6 s after landing | as they land, 0.3 s apart |
| Mind Lash, Psychic Echo, Psychic Bolt | 100%, 150%, 30% of a hit | 150%, 250%, 60% |
| Psychic Pressure | 10% of a hit a second | 40%, still applying no on-hit modifiers |
| Each split body's health | a third of the Psyker's at the split | 2.5 times that; the Psyker's own health while split, and when the bodies join, is what they have left divided by 2.5 |
| Pillar shots | every 2 s at 10% of a hit, applying no on-hit modifiers | every 6 s at 30%, applying the Psyker's on-hit modifiers, Infernal Brand among them; every pillar standing still fires at once, with no cap on a volley |
| The log | no line for a choice, a pillar's block or the hover | a line when it chooses an ability, with what was ready, cooling down and out of range; a line for each block a pillar takes; the stone pillars standing on each Nova's line; and how high its feet stand when it rises |

**The rule is the same and its speed is new:** radius = 5.92 m/s x (warning - 0.3 s), each warning 1.1 s, so each
radius is 4.736 m rounded down to the 10 cm, 4.7 m. A player at 5.92 m/s who moves 0.3 s after the marker appears
gets out from its middle with nothing to spare. One at the default 4 m/s does not, and must not stand at the
middle, or must use a Movement skill. Psychic Collapse and the Psychic Nova are escaped by cover and keep their
warnings. Psychic Bolt was already last in its order, so it is cast only when nothing before it is ready.

**Its smaller attacks strike harder, and the pillar shots brand.** The project owner, verbatim: "the smaller attacks should probably do more damage. Like the fireballs from the pillars, you just don't need to dodge them at all"; and "The pillars' fireballs can probably contribute to infernal brand stacks now since they're projectiles you can see and dodge". A shot can be seen and stepped aside from, so it counts toward
Infernal Brand as Mind Lash does; Psychic Pressure cannot be stepped out of, so it still does not. With six
pillars standing in the air, all three anchors left standing into the rise and three conduits, a player who
never steps aside takes six shots every 6 seconds, five stacks and an explosion about every 5 seconds. No cap on
a volley was set: that player kept the anchors' 75% reduction by leaving them, and an explosion every 5 seconds
from shots that can be dodged is the price.

**The split bodies hold 2.5 times their third.** In the sixth fight they were struck from the split onward,
through the 3.25 second dodge and jump, and took 45,714 in 12.2 seconds, so they died before they acted. The
Psyker's own health while it is split, and when the bodies join, is what they have left divided by 2.5: with
nothing dealt it joins with the health it split at, and damage dealt to a body counts 1/2.5 of itself toward the
joined Psyker. Making the bodies unhurtable until they land is the alternative, not taken now.

## Dive and the pillars, 2026-12-06

In the owner's play of the packaged build at bd099597c, the Psyker's Dive ran into the room's stone pillars and stopped
there (issue #3198). A dive is a charge: its capsule stays on the floor while its mesh flies, and each step of a charge
stops on the level at body height, which a pillar is.

**The owner's answer, asked by the coordinating session:** "Flies over pillars (Recommended)": the dive passes over the
pillars to the end of its line; the pillars still shelter the player from the finale and still block the player.

So while the Psyker is in the air its charge, which is only ever the Dive, passes over every standing pillar and runs
to the end of the line its wind-up drew. The room's wall still ends it. The pillars keep their collision: they still
stop the player and every other body, Hurled Ruin's block, and the trace of Psychic Nova and Psychic Collapse.
`docs/DECISIONS.md`, 2026-12-06, has the decision.

## What happens next

1. One editor run, in a window the coordinating session schedules: `tools/measure_animation_impact.py`-style probes
   of Attack1 to Attack7 for their striking frame and any root movement, and a look at each clip. It reads and writes
   nothing in the project.
2. The clip column above is settled from it, and this proposal is revised. **Done 2026-12-04.**
3. On the owner's answers, the design document's Demonic Cataclysm Boss text and a `docs/DECISIONS.md` entry (S0).
