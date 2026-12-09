# Proposal: minions choose their targets by threat

**Status: ruled by the owner on 2026-12-09, not yet built.** The ruling is in "Ruled 2026-12-09" at the end of this
file, and in `docs/DECISIONS.md`. Written 2026-12-09 against `origin/development` at `eb45ec4f0`.
**Every number in this file is a play-test value.** The coordinating session ruled them as the starting values on
2026-12-09, under the owner's delegation of numbers the owner has not stated. None is derived from a source.

## What the owner asked for

The owner, 2026-12-09: "I'm not sure I like the minions targeting near the cursor. it kinda makes it so you get swarmed
pretty easy."

A friend's idea, which the owner passed on: "Build a threat curve and have nearby enemy actions build up their values,
actions that affect the player probably the highest multiplier to enemy's threat level. Then evaluate actions on a curve
from 0 (attack cursor) to 1 (defend player) where 0.5 would be defend themselves."

Asked to choose, the owner picked these options:
- the rule: "Threat curve";
- Guard the Master: "New effect", with options to choose from (section 4);
- the cursor: "Yes, movement only (Recommended)". The cursor keeps deciding where minions walk, and stops deciding what
  they attack.

## How a minion chooses its target today

`ACataclysmEnemyController::ChooseTarget` (`Character/CataclysmEnemyController.cpp`) runs on every think, four times a
second. For a minion the order is:

1. a taunt;
2. a Quarry order (`UCataclysmCommand::OrderedTargetFor`);
3. **Guard the Master**: the last enemy that hit the player. This applies only when the player holds that Necromancer
   node (`UCataclysmCommand::CommandersLastAttackerFor`, the stat `minions_turn_on_your_last_attacker`);
4. a gadget's own rows (the healthiest, or the furthest, within its reach);
5. **while the player moves:** the nearest enemy within 10 m of a lead point, which is 6 m from the player toward the
   cursor (`LeadPointOf`, issue #3039, 2026-12-02). This is the cursor targeting the owner dislikes;
6. otherwise, the nearest enemy to the minion itself, within its notice distance.

While the player travels fast, steps 3, 5 and 6 only take enemies within 10 m of the player
(`Cataclysm.MinionLeash.ResumeMetres`). The leash breaks at 20 m.

**Why the player gets swarmed:** step 5 sends minions toward the cursor, and step 6 takes what is nearest to the
minion, not what is attacking the player. Nothing outside Guard the Master looks at who is attacking whom.

## What the research says

Each source below was fetched and read again on 2026-12-09. Sources that could not be read again were dropped: the
Torchlight II wiki page answered 402, and the Grim Dawn wiki and a Titan Quest forum thread were not re-read.

| Game | What it does | Source |
| :-- | :-- | :-- |
| Path of Exile 1 | Minions used to choose enemies around where the player aimed. Since patch 1.0.6 that aim point is "sticky": it stays after the player stops acting, and is reset when the player moves away from it. The reset distance was cut by 25% to 60 units after complaints | [Official forum, developer posts, 2014](https://www.pathofexile.com/forum/view-thread/777375/filter-account-type/staff) |
| Path of Exile 1 | The Aggressive and Defensive minion settings change only the radius a minion notices enemies in: Aggressive sets a minimum and Defensive a maximum. The game's reminder text says Defensive minions "always target enemies around you" | [A developer's post, archived](https://devtrackers.gg/pathofexile/p/adb76641-ggg-rory-couple-more-question-on-minions); [a second](https://devtrackers.gg/pathofexile/p/c0856471-what-minions-are-now-a-consideration-with-the-new-aggressive-ai-support) |
| Last Epoch | Since August 2025 there are two modes. Protect is the default and keeps minions near the player. Assassinate is chosen by the player and lets minions go further after bosses and rares. Target choice was made stickier: a minion gives priority to the target it is already attacking. No time is stated | [Developer announcement](https://forum.lastepoch.com/t/quality-of-life-minion-ai-coming-to-last-epoch-august-21st/78609); [patch notes](https://forum.lastepoch.com/t/last-epoch-beneath-ancient-skies-patch-notes/78635/3) |
| Last Epoch | The explicit attack command picks high-priority targets nearest the cursor | [Patch 1.4.5 notes](https://forum.lastepoch.com/t/last-epoch-patch-1-4-5-notes/81384) |
| Grim Dawn | Pets shown at the top left can be set to Normal, Defensive or Aggressive | [Forum, players](https://forums.crateentertainment.com/t/pets-stances-how-to-change/98382) |
| World of Warcraft | A Defensive pet attacks any enemy that attacks it or its master. An Assist pet attacks what its master attacks, switching after a few seconds. Aggressive, which attacked anything entering its radius, was removed in patch 4.2.0 | [Defensive](https://warcraft.wiki.gg/wiki/Defensive_mode), [Assist](https://warcraft.wiki.gg/wiki/Assist), [Aggressive](https://warcraft.wiki.gg/wiki/Aggressive) (community wiki) |
| Diablo IV | No official statement was found. Players report no targeting or stance command: minions engage a cursed target and otherwise spread out | [Official forum, players](https://us.forums.blizzard.com/en/d4/t/directing-minions/67013) |

**What the research settles:**
- Answering whoever attacks the owner is a shipped, standard behaviour (World of Warcraft's Defensive, Path of Exile's
  Defensive).
- Keeping minions near the player by default, with long range as an opt-in, is what Last Epoch moved to in 2025.
- Making targets sticky, so a minion does not keep switching, is what both Path of Exile and Last Epoch did. Neither
  states a time.

**What it does not settle, and is this game's judgement:**
- **No shipped game was found that keeps a threat value per enemy and blends between modes on a 0-to-1 scale.** The
  friend's curve is this game's own design.
- Every weight, every time and every distance below.

## 1. Threat: what builds it and how it fades

**One threat table per player, shared by all of that player's minions and thralls.** It is kept on a world subsystem
and keyed by enemy. Each enemy has two values:
- its threat **against the player**;
- its threat **against the player's minions**.

Each value is raised by these events:

| Event | Where it is heard | Adds to | Weight (placeholder) |
| :-- | :-- | :-- | :-- |
| The enemy's blow lands on the player | `UCataclysmCombatEvents::NoteBlow`, already called for every resolved blow | against the player | 10 |
| The enemy begins an attack aimed at the player (its wind-up starts) | the enemy controller's wind-up start | against the player | 5 |
| The enemy stands within 4 m of the player | the table's own pass, 4 times a second | against the player | 2 a second |
| The enemy's blow lands on one of the player's minions | `NoteBlow` | against the minions | 4 |
| The enemy begins an attack aimed at one of the player's minions | the wind-up start | against the minions | 2 |

The ordering follows the friend: actions against the player weigh most.

**Threat fades with a half-life of 3 seconds** (placeholder). Each value is stored with the time it was last changed
and halved per 3 seconds when read, so fading costs nothing between reads. An entry is dropped when both values are
below 0.1, and when its enemy dies or is destroyed.

**A blocked or evaded blow counts.** `NoteBlow` already hears blocked and evaded blows, and an enemy swinging at the
player is a threat whether or not it lands. This is a judgement.

## 2. The 0-to-1 value, and what each point makes a minion attack

**The value, D, is computed per player on each minion's think, from the table's totals:**

- P = the sum of every enemy's threat against the player;
- M = the sum of every enemy's threat against the minions;
- R = a constant rest weight, placeholder 5. It pulls D toward 0 when little is happening.

**D = (0 x R + 0.5 x M + 1 x P) / (R + M + P)**

This is a weighted average of the friend's three anchors:
- with no threat, D is 0;
- with only minions under attack, D rises toward 0.5;
- with the player under attack, D rises toward 1.

**Each minion then scores every candidate enemy and takes the highest:**

score(e) = w0(D) x Ahead(e) + w½(D) x Minions(e) / max Minions + w1(D) x Player(e) / max Player

- Player(e) and Minions(e) are e's two threat values.
- Ahead(e) is the 0 end's score (below).
- The three weights are triangles on D, each 1 at its own anchor and 0 at the next anchor:
  - w0 = 1 at D = 0, and 0 from D = 0.5;
  - w½ = 1 at D = 0.5, and 0 at D = 0 and at D = 1;
  - w1 = 0 up to D = 0.5, and 1 at D = 1.
- So at every D a minion weighs at most two of the three things, in the proportion D says. That is the friend's "curve".

**What D makes a minion attack, at three points:**

| D | What a minion attacks |
| :-- | :-- |
| 1 | the enemy with the most threat against the player |
| 0.5 | the enemy with the most threat against the minions |
| 0 | the 0 end, below |

The candidates are the enemies in the threat table plus the one the 0 end names. They are held, as today, to the leash:
while the player travels, only enemies within 10 m of the player.

### The conflict at the 0 end: a question for the owner

**The friend's 0 is "attack cursor". The owner answered that the cursor is for movement only.** These cannot both
hold, so 0 needs a new meaning. Three options:

- **(a) Along the player's walk (recommended).** While the player moves, the nearest enemy within 10 m of a point 6 m
  ahead along the walk, measured by the player's velocity, not the cursor. When the player stands, the nearest enemy
  to the player.
  - This keeps #3039's "clear the way" without the cursor.
  - The code already has this path: today it is the lead point's fallback when the cursor points at nothing.
- **(b) The nearest enemy to the player**, moving or not. Nothing is cleared ahead.
- **(c) The nearest enemy to the minion**: today's step 6. This is the behaviour that lets the player be swarmed.

## 3. Sticky targets

**A minion's current target scores 1.25 times its value** (placeholder) when it re-chooses, on every think. A new
target has to score more than that to take the minion away. Last Epoch describes its change the same way: a minion
gives priority to the target it is already attacking.

These still take a minion at once, ignoring stickiness: a taunt, a Quarry order, and its target dying.

No minimum hold time is proposed. One mechanism is enough, and neither source states a time.

## 4. Guard the Master: a new effect

**Today** the node reads: "Your minions turn on the last enemy that hit you, and deal +3% increased damage per point to
it." Section 2 makes turning on the player's attackers part of every minion's choice, so the first half no longer
gives anything.

Options (the damage half stays in each):

- **A. Recommended: "Enemies that hit you build twice the threat with your minions, and your minions deal +3% increased
  damage per point to enemies with threat against you."**
  - The node becomes a lever on the curve: D rises faster toward 1, and the player's attackers score higher.
  - It fits the system the owner chose.
- **B. "When an enemy hits you, your nearest minion taunts it for 2 seconds"**, keeping +3% damage per point to that
  enemy.
  - This changes what a minion does to an enemy, not only whom it picks. Per the owner's stated taste for effects that
    change delivery, it may read better in play.
- **C. "Your minions deal +3% increased damage per point to enemies with threat against you"** alone.
  - The simplest, and the weakest: a damage node with no behaviour.

Each option keeps the node at 6 points. The stat name `minions_turn_on_your_last_attacker` would be retired. The
passive row and its tests change with it.

## 5. Cost

- **Events:** a constant-time table update inside `NoteBlow`, which already runs on every blow, and at each wind-up
  start. No search.
- **Nearness:** one pass of the table, 4 times a second per player, over the enemies within 4 m of the player. It uses
  the existing candidate lists (`UCataclysmTargetCandidates`), not a physics query.
- **Fading:** computed when a value is read. No per-frame work.
- **Each minion think:** one call of the existing search for the 0 end, plus arithmetic over the table's entries.
  - **Cap: the 16 entries with the most total threat** (placeholder). The table keeps at most 32 entries and drops the
    lowest.
  - So a minion's think adds at most 16 scores and no trace.
  - Example (arithmetic, not a measurement): 20 minions at 4 thinks a second is 80 thinks a second, at most 1,280
    scores a second.
- **A CSV timing stat** (`MinionThreatChoice`) beside the existing `EnemyTargetSearch`, so a capture shows the cost.

## 6. Tests, proofs and what changes

**Unreal, new, `Cataclysm.MinionThreat.`. Each test has a control:**

1. A blow on the player adds more threat than a blow on a minion. Control: an enemy that did nothing has none.
2. Threat halves in 3 seconds of world time. Control: none fades at 0 seconds.
3. D is 0 with no threat, below 0.5 with only minion threat, and above 0.5 once the player is hit.
4. **The swarm case:** a minion beside one enemy turns to a second enemy that is hitting the player. Control: with no
   hits, it takes the nearer one.
5. With only minions under attack, a minion takes the enemy attacking minions.
6. A new enemy that scores a little more does not take a minion off its target; one past 1.25 times does.
7. The 0 end: a walking player's minion takes the enemy ahead along the walk. Control: moving the cursor elsewhere does
   not change the choice.
8. A taunt and a Quarry order still come first.
9. The chosen Guard the Master option does what its text says. Control: the same world without the node.

**Proofs, three, each registered with its named failures:**
- the two weights for the player and the minions swapped;
- fading removed;
- the stickiness factor set to 1.

**Existing tests that would change, from a reading of their names; the real list comes from a run:**
- `Cataclysm.MinionLead.`:
  - `AMinionBehindAWalkingPlayerChoosesAMonsterFourteenMetresAheadNearTheLeadPoint`,
    `WhileThePlayerTravelsAMonsterNearTheLeadPointIsChosen` and
    `WhileThePlayerTravelsGuardTheMastersAttackerNearTheLeadPointIsTaken` choose targets by the cursor's lead point.
  - The movement tests should not change, because the cursor still leads where minions walk.
- `Cataclysm.ShadowStrikes.GuardTheMastersMinionsTurnOnTheLastAttackerAndDealMoreToIt`: replaced with the new effect's
  test.
- `Cataclysm.MinionLeash.`: the travelling rule stays, so these should not change. `WhileThePlayerTravelsAQuarryFifteenMetresFromThePlayerIsStillObeyed`
  reads Guard the Master and has to be checked.
- Python readers of the controller's source and of the passive rows: found by a run.

**Documents:**
- `docs/Cataclysm_GDD_v2.md`, the paragraph that opens "While the player moves, every minion and thrall the player
  commands walks ahead of the player": its target sentence changes.
- Guard the Master's text in `docs/Necromancer_Class_Tree_Final.json`, and its rows.

## Ruled 2026-12-09

The questions were put to the owner by the coordinating session. The owner chose:

1. **The 0 end:** "Ahead of your walk (Recommended)", which is option (a) in section 2.
   - While the player moves, minions take the nearest enemy within 10 m of a point 6 m ahead along the player's walk,
     measured by velocity, not by the cursor.
   - When the player stands, they take the enemy nearest the player.
2. **Guard the Master:** "Double threat + damage (Recommended)", which is option A in section 4.
   - Enemies that hit the player build twice the threat with the player's minions.
   - The minions deal +3% increased damage per point to enemies with threat against the player.
3. **Thralls:** "Yes (Recommended)". A thrall uses the same threat table as the player's minions.

Before these, the owner chose the threat curve over a fixed protect-the-player rule ("Threat curve"), a new effect for
Guard the Master ("New effect"), and the cursor for movement only ("Yes, movement only (Recommended)").

**The numbers**, ruled by the coordinating session as play-test values:

| Value | Starting value |
| :-- | :-- |
| weights | 10 for a blow on the player, 5 for an attack begun at the player, 2 a second for standing within 4 m of the player, 4 for a blow on a minion, 2 for an attack begun at a minion |
| threat half-life | 3 seconds |
| rest weight R | 5 |
| stickiness | x1.25 |
| cap | 16 entries scored per minion think, 32 kept |
