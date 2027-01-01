# The play loop: one press of Play

What to click, in order, to play the main loop once, and what each step should show on screen and in the log. Issue
[#2733](https://github.com/sdubois777/Cataclysm/issues/2733), slice 4.

**The loop:** the front end, a new character, the capital with the empire map, a walk through a dungeon, back to the
capital with the days away shown, a second walk ended by a death, and a Continue.

## Before you start

- **Rebuild the editor after updating the code.** After a `git pull`, close the editor and run
  `python tools/unreal_build.py build` from the repository root before opening the project. The editor loads the game
  libraries in `game/Binaries/Win64` as they are, and it did not warn that they were older than the code on
  2026-11-18: it ran a library built on 2026-09-16, which has no character select screen, so Play put a test dungeon's
  creatures into the front end level and the screen was black. **If Play shows anything other than the character select
  screen, rebuild first.**
- **Open the project in the editor.** It opens on `L_FrontEnd`, the character select level.
- **Esc pauses the game; Shift+Esc stops Play.** Since 2026-11-24 the project moves the editor's Stop from Esc to
  Shift+Esc (`game/Config/DefaultEditorSettings.ini`), so that Esc reaches the game's pause. The Stop button on the
  toolbar still stops Play. Step 34 checks the pause.
- **Open the log:** Window > Output Log, and type `PLAY LOOP` in its search box. Every step below writes one line that
  begins `PLAY LOOP:`, and the search box then shows those lines and nothing else. The same lines are in
  `game/Saved/Logs/Cataclysm.log`.
- **The lines quoted below are examples.** Your numbers, names and dungeons will differ: every new character's run is
  drawn afresh. What should match is the shape of each line, and that the figures in one line agree with the next.
- **There is no shortcut to the last floor or to a death.** `Cataclysm.DungeonFloor` only chooses the floor a dungeon
  level builds when it starts, and it does not move a walk under way; no console command kills the character. So walk
  the floors and fight. **To keep the walk short, choose a dungeon with few floors**: the city screen shows each
  dungeon's floor count.

## What the screens show about a dungeon, and what only the log shows

| What | On screen | In the log |
| :-- | :-- | :-- |
| Its floors | The city screen: "12 floors" in the dungeon's line. Hovering a city on the map: "Horde dungeon of 12 floors, 9 days left", with "Quest" after the sub-type for a Quest dungeon (issue #2800) | The `standing:` lines |
| Its timer | The city screen: "9 days until it bites". The map's hover line: "9 days left" | The `standing:` lines |
| Its sub-type (Horde, Timed, Cow Level, and the rest) | The city screen: the first word of the dungeon's line, when it has one | The `standing:` lines, in its name: "the Horde dungeon" |
| A Timed dungeon's clock | In the dungeon only: the time left, at the top of the screen, red from 0:30 down | `Timed dungeon: the clock ran out on floor 3.`, only when it did |
| **Its kind** (ordinary, Quest, Fallen City, Cataclysm) | **Not shown on any screen** | The `standing:` lines, in its name: "the Quest dungeon"; an ordinary one has no kind word |
| **Its modifiers** | **Not shown on any screen before the walk.** In the dungeon, each floor's modifiers are listed on the floor | The `standing:` lines: "modifiers Brand of the Aggressor, Hard Mode", or "no modifiers" |
| Its city's damage | The city screen's status line: the city's tier, its defence "X of Y" and its people "X of Y". The map's city box: the share of defence left, and "Void 4/10" on a second line while the city holds Void stacks | The capital's line after a walk: "cities hit: ... lost ... defence and ... people", and "took 3 Void stacks (7 / 10)" for a dungeon of the Void |

## The steps

### 1. Press Play

- **On screen:** the character select screen, titled "Choose a character", with a row for each saved character and the
  buttons "New character" and "Delete a character".
- **In the log:** `PLAY LOOP: the front end is open: no saved character to continue, or New character to make one`

### 2. Click "New character", fill it in, click "Begin"

- **On screen:** "Create a character": a name, a weapon and a damage type. "Begin" opens the capital.
- **In the log:** `PLAY LOOP: new character 'Ash' (Greatsword, War) begun: opening the capital`

### 3. The capital opens, with the empire map

- **On screen:** a nearly empty level, and the empire map open over it. The map's status line begins "Day 0", says
  "12 dungeons standing", with how many of them are Quest dungeons in brackets when any is, such as "(2 Quest)"
  (issue #2800), and ends with the gold balance, "0 gold" for a new lethality mode. Each city's box shows its tier and the share of its defence left, "Outpost 100%".
  **M** closes the map and opens it again.
- **The new character is level 1, with no experience.** Close the map with **M** and look at the bottom-left corner:
  the lowest bar, under health, is the level and experience bar. It reads "Level 1: 0.0%" and is empty. Health, mana
  and the shield, when there is one, are full. Issue
  [#2744](https://github.com/sdubois777/Cataclysm/issues/2744): until then a new character arrived at level 20 with 30
  passive points. A level 1 character has 1 passive point and 1 attribute point. **Nobody has played tier 1 at level 1
  yet**, so floor 1 may be too hard; note how it goes.
- **In the log:** one line for the capital, then one `standing:` line for each dungeon:

  `PLAY LOOP: in the capital on day 0, tier 1: 12 dungeons standing, 0 cities fallen; level 1, 0 experience into it`

  `PLAY LOOP: standing: dungeon 3, the Horde dungeon on Outpost (-3,0): 12 floors, 9 days until it bites, modifiers Brand of the Aggressor, Hard Mode`

### 4. Before the first walk: note a second dungeon

Choose a dungeon on **another** city than the one you will walk. This is how you check what the days away did.

- **Click its city** on the map to open the city screen. Write down its dungeon's line: "Horde, 12 floors, 9 days
  until it bites". Write down the city's status line: its defence and its people.
- **Find the same dungeon's `standing:` line in the log** for what the screen does not show: its kind and its
  modifiers.
- Click the city again to close its screen.

### 5. Walk a dungeon

- **Click the city of the dungeon you will walk**, then the **Walk** button under that dungeon's line.
- **On screen:** the dungeon level, on floor 1. The map and the city screen close. Two in three of the ordinary dungeons of
  Demonic, of Death, of the Void and of War are open land on every floor: lava islands, a silent village at night, a town over a
  dark depth, a battlefield with trenches across it.
- **In the log**, one line for the press and one for arriving:

  `PLAY LOOP: Walk pressed: dungeon 3, the Horde dungeon on Outpost (-3,0): 12 floors, 9 days until it bites, modifiers Brand of the Aggressor, Hard Mode; travelling to the dungeon level`

  `PLAY LOOP: entered dungeon 3, floor 1 of 12; the walk owes 1 day`

  A Cow Level owes 2 days a floor: "the walk owes 2 days" after floor 1.

### 6. Leaving early is refused

- Press **M**, click any city, and click **Walk** on any dungeon.
- **On screen:** the city screen says "You are walking dungeon 3. There is no leaving a dungeon early: clear its last
  floor, or die in it." Nothing else happens.
- **In the log:** no PLAY LOOP line.
- Press **M** to close the map.

### 7. Take each floor's stairs

- **On screen:** the next floor. Experience and drops come from the creatures you kill on the way. **Gold** lies on
  the floor as a name such as "12 gold" in a muted gold, and is picked up without a click when you come within 15
  metres of it, as crafting materials are. Gold is not put in the bag.
- **In the log**, one line per floor:

  `PLAY LOOP: dungeon 3: down to floor 2 of 12; the walk owes 2 days`

- **Watch the level and experience bar** in the bottom-left corner as you kill. It fills with each kill that grants
  experience. When it fills, the level number rises, the bar starts again from the remainder, and maximum health and
  mana rise. Health and mana themselves do not rise with the maximum.
- **In the log**, one line for each level gained:

  `PLAY LOOP: level 2 reached, from level 1: 3120 experience into it, 46280 more to level 3`

- **Pick up a piece of gear** by clicking its name on the floor; gear is never picked up without a click. Press **I**
  to open the inventory and hover the piece: the comparison's last two lines are the basic attack's hit, and its hit
  on the health of a creature of the run's Cataclysm, before and after wearing it. A piece of "increased damage
  against" another Cataclysm's enemies moves neither. **Right-click** the piece to wear it.
- **In the log**, one line for the piece picked up and one for the piece worn. The hit on a creature is the plain hit
  with the weapon's Slashing bonus and the damage against that Cataclysm added; a Greataxe +0 with nothing else worn
  hits for 57.6, and 63.4 on a creature's health:

  `PLAY LOOP: picked up Quality Torc of Warding, +0`

  `PLAY LOOP: wore Quality Torc of Warding in Necklace: basic attack hit 57.6 to 57.6; on a Demonic creature's health 63.4 to 97.2`

- **Watch the skill bar's boxes too.** A skill levels as it is used (issue
  [#2764](https://github.com/sdubois777/Cataclysm/issues/2764)): when a creature it hurt dies, it earns that creature's
  experience times the share of its health it removed. Its level is the number in its box's top left corner, and the
  thin bar along the box's foot is the experience into that level; holding the cursor over the box says it in words,
  "Level 2: 45.2%". The basic attack does not level, and the bar has no box for it. Each level adds 5.7% to the skill's damage, and
  a first dungeon takes a skill to about level 2 or 3. A skill whose next level waits on the character's level reads
  "Level 2: waits for character level 4". **In the log**, one line for each skill level gained:

  `PLAY LOOP: skill Molten Cleave reached level 2, from level 1`

  **On a Staff character, let Summon Imp's imps do the killing:** a creature its imps hurt pays Summon Imp by the share
  of its health they removed, so Summon Imp's box fills and levels without the character striking at all, and the log
  says `PLAY LOOP: skill Summon Imp reached level 2, from level 1`.

  **On a Ritualist holding the tree's first node, watch the Fervour bar when a cursed enemy rises as an imp:** the
  bar's right-hand end turns dark and reads `10 reserved` with one imp standing and `20 reserved` with two, and the
  bar's fill stops where that section begins. When an imp's 20 seconds run out, its 10 goes. Issue #2787.

### 8. Take the last floor's stairs

- **On screen:** back in the capital, with the map open. The map's status line shows the new day. Its second line says
  what the walk did and what the days away did. The dungeon you walked is gone from the map.
- **In the log**, the clear, then the gold the walk picked up, then the capital with the days away, then the dungeons
  standing:

  `PLAY LOOP: cleared dungeon 3 on day 12: +1.0 empire points; level 4: back to the capital`

  `PLAY LOOP: dungeon 3's walk picked up 8,412 gold; 8,412 gold held`

  **Gold:** the map's status line ends with the same balance, "8,412 gold". A first walk's two figures are equal; after
  that the balance is the walks' gold added together.

  `PLAY LOOP: in the capital on day 12, tier 1: 9 dungeons standing, 0 cities fallen; level 4, 310 experience into it; while away, days 0 to 12: dungeons resolved: 5 (the dungeon on Outpost (-2,-1)); cities hit: Outpost (-2,-1) lost 750 defence and 1200 people; cities fallen: none; 1 surge brought 8 dungeons`

### 9. Check the dungeon you noted in step 4

The days away are the two numbers after "while away, days": 12 days in the example above.

- **If it is still standing:** its city screen line, and its `standing:` line, show its timer lower by the days away.
  9 days before a 12-day walk would have resolved it. A 3-day walk would leave "6 days until it bites".
- **If it resolved:** it is gone from its city screen and from the `standing:` lines. Its number is in the capital
  line's "dungeons resolved". Its city's status line shows the defence and people that the capital line's "cities hit"
  says it lost.
- **The map's second line names at most three cities.** The log's capital line names every city hit.

### 10. Walk a second dungeon, and die in it

- **Walk** another dungeon, and fight until the character dies. Three seconds after the death it stands up, and the
  game goes back to the capital.
- **On screen:** the capital with the map. The map's second line begins "Day ...: you died in the dungeon ..." and
  says the days the death cost.
- **In the log:** the death, then the capital, whose days away include the death's own days. An ordinary dungeon
  resolves at once when you die in it, so it is among "dungeons resolved", and its city among "cities hit":

  `PLAY LOOP: died in dungeon 7 on floor 3 of 8: the death cost 5 days: back to the capital`

  `PLAY LOOP: dungeon 7's walk picked up 1,930 gold; 10,342 gold held`

  The death keeps the gold picked up before it: the balance is step 8's plus this walk's.

  `PLAY LOOP: in the capital on day 20, tier 1: 10 dungeons standing, 0 cities fallen; level 5, 40 experience into it; while away, days 12 to 20: dungeons resolved: 7 (the Timed dungeon on Bulwark (1,2)); cities hit: Bulwark (1,2) lost 300 defence and 600 people; cities fallen: none; no surge`

- **A dungeon with Supply Lines is also lost with its wagon.** The wagon destroyed, the screen says so, and four seconds
  later the game goes back to the capital. No day is charged for a death, and the map says nothing of one. In the log,
  in place of the death:

  `PLAY LOOP: lost dungeon 7 on floor 3 of 8 with its supply wagon: back to the capital`

### 11. Buy a city upgrade with gold

- **Open a city's screen** from the map. Its slot line ends with the balance: "0 of 3 upgrade slots filled.   10,342
  gold". Each upgrade it can build has a button ending with its price, "--  10,000 gold" at difficulty tier 1. One the
  character cannot afford is greyed and says how much more it needs: "Costs 10,000 gold; 2,500 more needed."
- **Click an upgrade you can afford.** It moves under "What this city has", and the balance falls by its price.
- **In the log:**

  `PLAY LOOP: bought 'Increase max defense by 20%' on Outpost (-3,0) for 10,000 gold; 342 gold held`

  **Gold:** the map's status line ends with the same balance, "342 gold".

- **With Economic Bailout held** (issue #2741 slice 9), when a dungeon takes an Outpost, a Bulwark or a Sanctuary to 0
  defence for the first time in the run and the balance holds its fee, the city is saved with half its maximum
  defence, its screen says "saved once by Economic Bailout", and the log says:

  `PLAY LOOP: Economic Bailout saved Outpost (-3,0) from falling for 50,000 gold; 12,345 gold held`

  When the balance is short the city falls and the log says why:

  `PLAY LOOP: Economic Bailout did not save Outpost (-3,0): its fee is 50,000 gold and 40,000 is held`

- **With Treasury Guard held** (the owner's edit of 2026-12-17), on run day 30, 60, 90 and so on, the living city with
  the lowest defence below its maximum regains 5% of its maximum defence a point when the balance holds 100,000 gold at
  difficulty tier 1. The balance falls by the fee and the log says:

  `PLAY LOOP: Treasury Guard paid 100,000 gold to restore Outpost (-3,0)'s defence; 12,345 gold held`

  When the balance is short the city regains nothing and the log says why:

  `PLAY LOOP: Treasury Guard did not restore Outpost (-3,0): its fee is 100,000 gold and 40,000 is held`

- **With Bribery held** (issue #2741 slice 9), each dungeon on the city screen has a second button under its Walk
  button, "Bribe: reset its timer for 20,000 gold" at difficulty tier 1. Click it on a dungeon whose timer has run
  down. The dungeon's line shows its timer back at its start, the balance falls by the fee, and the log says:

  `PLAY LOOP: Bribery reset dungeon 7's timer for 20,000 gold; 342 gold held`

  Click it again before the next surge, or on another dungeon: it refuses, says why on the screen, and the log says:

  `PLAY LOOP: Bribery refused for dungeon 7: Bribery has been used this surge; it can be used again after the next surge.`

### 12. Open the empire upgrade tree, buy a point, and respec

- **Click "Empire upgrade tree"** in the top right corner of the map. The tree's screen opens on the Architect branch,
  one box per node with its name and points: "Structural Integrity  0/10". The line under the title shows the bank:
  "1 empire upgrade point to spend", whole points only (issue #3012). A node waiting on a system the game does not have
  yet can still be bought, and the cursor on it says "(not built yet: it does nothing)" (issue #3015).
- **Click Structural Integrity.** It shows "1/10" and the bank falls by one point.
- **In the log:**

  `PLAY LOOP: bought a point in Structural Integrity (Architect): 1 of 10; 0.0 empire points banked`

- **Click Respec**, under the branch. It reads "Press again to respec: 5 days of the run". Click it again. Structural
  Integrity shows "0/10", the bank is back, and the map's status line shows a day 5 days later (10 on Hardcore, 15 on
  Heretic). Any other click before the second press cancels it.
- **In the log:**

  `PLAY LOOP: respecced the empire upgrade tree: 1 point back, 1.0 points banked; it cost 5 days, day 20 to day 25`

  **and then what those 5 days did** (issue #2857):

  `PLAY LOOP: for the respec, days 20 to 25: dungeons resolved: none; cities hit: none; cities fallen: none; no surge`

  When a dungeon's timer runs out within the respec's days, the first press says which, the city it hits and the
  day, under the branch ("Within 5 days, 1 dungeon's timer runs out: ..."), and the second says what the days did
  ("Meanwhile, days 20 to 25: dungeons resolved: ...").

- **Dungeons already on the map change with the tree** (2026-12-31). When a point you buy or a respec changes how many
  floors dungeons have, or a run is loaded whose dungeons were made under another tree, the map shows the new floors and
  days at once, and the log names each dungeon that changed by its number. The run's first seconds may say it too:

  `PLAY LOOP: 2 standing dungeons follow the upgrades held now: 3 has 12 floors and 41 days left, 7 has 9 floors and 30 days left`

- **A centre capstone's choice is not reached in one session**: the first, Foundations of the Empire, opens at 25
  points spent in the tree. When it has, click it in the fifth list entry, "The centre", then one of the three options
  the list shows in its place:

  `PLAY LOOP: chose The Delver for Foundations of the Empire`

- **During a walk** the screen opens from the map as well, to be read, and every click on a node or on Respec says
  "The empire upgrade tree can be changed in the capital, not during a walk." and changes nothing.
- **Close** the screen with its Close button.

### 13. Buy Foundation and see a city's maximum defence rise

- **Once 3 points are banked** -- each dungeon defeated adds to the bank, as the line under the tree's title shows --
  open the tree in the capital and buy 2 points of **Urban Planning**, which opens Foundation, and then 1 of
  **Foundation**. Each is a "bought a point" line, the last:

  `PLAY LOOP: bought a point in Foundation (Architect): 1 of 10; 0.0 empire points banked`

- **Close the tree and click an Outpost at full defence** on the map -- not the one step 11 upgraded, whose maximum is
  1200 and now reads 1260. Its screen reads "defence 1000 of 1050 (95%)"
  and "5000 of 5500 people": the maxima rose -- 5% for Foundation's point, 10% of an Outpost's people for Urban
  Planning's two -- and what the city holds did not. The map shows the Outpost at 96%. That is the rule for a maximum
  the tree raises mid-run, as for a player's own health: raising the maximum raises nothing. A run begun after this
  builds every city full at the raised maximum, "1050 of 1050".
- **Keep the points** for step 15.

### 14. Spend a passive point and an attribute point, and choose a skill

Each of these writes the character record at once, so stopping the game straight afterwards keeps it. Issue [#2763](https://github.com/sdubois777/Cataclysm/issues/2763):
until then they waited for the next item, death or trip to be written, and stopping Play In Editor first lost them.

- **Press P** for the passive tree, and click a node you can reach: the first node of your class's tree. It shows one
  more point, and the count of points left falls by one.
- **In the log:**

  `PLAY LOOP: spent a passive point in Fervour (Masochist): 1 of 1; 1 of 2 passive points spent`

  A capstone's option, once its tree holds enough points, is a line of its own:

  `PLAY LOOP: took the option Reprisal Wave at the capstone The First Vow; 26 of 33 passive points spent`

- **Press C** for the character sheet (since issue [#2770](https://github.com/sdubois777/Cataclysm/issues/2770); C opened
  the character creator before). Click the button **Ferocity 0**. It reads "Ferocity 1". **Press C again**: the sheet
  closes and the character moves as before.
- **In the log:**

  `PLAY LOOP: spent 1 attribute point on Ferocity: 1 in it; 1 unspent`

- **Press K** for the skill screen, click the **Heavy** slot, then a skill from the pool. Then click **Clear the
  slot**, and choose it again.
- **In the log**, one line for each:

  `PLAY LOOP: put Pyroclasm in the Heavy slot`

  `PLAY LOOP: forgot the Heavy slot's skill choice: it shows its default again`

- **With two weapons worn** that both have a basic attack, a Dagger and a Crossbow, press **K** and click the
  Crossbow in the **Basic** column (since 2026-12-03). The line above the keys says "Basic attack: from the
  Crossbow", and the left mouse button fires the Crossbow's bolt. **In the log**:

  `PLAY LOOP: the basic attack now comes from the Crossbow`

- **Put a second weapon on** from the bag beside the one worn, of a type not worn yet (since issue #837 slice 2). The
  keys stay as they were; a notice says what the weapon added: "The Fist adds 5 skills to your pool. Press K, or click
  a skill box, to choose." **Click a skill box** on the bar: the skill screen opens with that key selected.
- **In the log:**

  `PLAY LOOP: the Fist added 5 skills to the pool on no key, and 0 not built yet`

- **A respec** gives every point back for 5, 10 or 15 days of the run, by the character's lethality mode: the Respec
  button on the passive tree screen for the class passives, and the one on the character sheet for the attribute points
  (since 2026-12-21). The first press asks, naming the days and any dungeon whose timer they run out; the second does
  it. **Skip both here**, so step 15 has the points to show. **In the log**, followed by what the days did:

  `PLAY LOOP: respecced the class passives: 3 points back, 3 to spend; it cost 5 days, day 12 to day 17`

- **A reset** by the console, `Cataclysm.ResetPassivePoints` or `Cataclysm.ResetAttributePoints`, gives them back for
  nothing, and has a line of its own. **Skip these too**:

  `PLAY LOOP: reset the passive tree: 3 points back; 3 to spend`

  `PLAY LOOP: reset the attribute points: 2 points back; 2 unspent`

- **Stop the game now**, straight after the last choice, without walking or picking anything up. Step 15 shows what
  was kept.

### 15. Stop, press Play, and Continue

- Stop the game, if step 14 has not, and press Play again.
- **On screen:** the character select screen, with your character's row. Click the row.
- **In the log:**

  `PLAY LOOP: the front end is open: 1 saved character to continue, or New character to make one`

  `PLAY LOOP: continuing 'Ash': opening the capital`

- **Then:** the capital and the map, as at the end of step 13 -- the city still holds the upgrade, the balance is
  what the purchase left, the empire upgrade tree holds what steps 12 and 13 left in it, and the Outpost of step 13
  still reads "defence 1000 of 1050": the tree's bonus is applied once, on loading, and not saved into the city -- and
  the capital's line. It says no days away, because no walk has just ended.
- **And what step 14 chose is still chosen.** P shows the passive point in its node, C shows "Ferocity 1" on the
  character sheet, and K shows the skill on the Heavy slot. If any of them is gone, the save did not hold it: copy step
  14's PLAY LOOP lines and note which.

**A character saved in the middle of a walk** opens the dungeon level instead, and goes on walking:

`PLAY LOOP: continuing 'Ash': opening the dungeon level, to resume the walk it was saved in`

### 16. Raise a piece at the forge, and combine two stones

The walks of steps 5 to 10 leave upgrade stones in the bag: a +1 or +2 stone is a Common material, collected without a
click like any other.

- **Click "Forge"**, under the empire upgrade tree's button in the top right corner of the map. Its screen lists every
  worn piece, then every carried one, and the stones held: "Upgrade stones held: +1 x16, +2 x19, +3 x5".
- **Click a piece**, then **Upgrade to +1**. The line under the buttons asks first: "Press again to upgrade to +1: two
  +1 stones, 510 gold, residue 52 to 77, 1 day of the run." Click it again. The piece's button now ends "+1", two +1
  stones and 510 gold are gone, and the map's status line shows the next day. Any other click before the second press
  cancels it.
- **Every craft costs gold** since issue #2830: 250 gold for each base day at difficulty tier 1, times `(residue / 50) +
  1`, and more at a higher tier. **Raising a piece costs days equal to the level it reaches**, so +4 to +5 costs 5 days
  and +0 to +10 costs 55, plus a day for each 100 residue. With too little gold it says so, "Raising it to +2 takes
  1,270 gold; 900 gold held.", and nothing moves.
- **In the log:**

  `PLAY LOOP: upgraded Everyday Torc of Warding from +0 to +1 with two +1 stones, 14 left, and 510 gold; residue 52 to 77; it cost 1 day, day 25 to day 26`

  **and then what those days did**, in the words the capital uses for a walk's days away, after every craft that costs
  a day (issue #2857):

  `PLAY LOOP: at the forge, days 25 to 26: dungeons resolved: none; cities hit: none; cities fallen: none; no surge`

- **When a craft's days run a dungeon's timer out**, its first press says so before you commit, after what it costs:
  "Within 3 days, 1 dungeon's timer runs out: dungeon 13 (the Timed dungeon on Outpost (-3,0)) hits Outpost (-3,0) on
  day 28." Nothing is added when no timer runs out. The second press ends with what the days did, "Meanwhile, days 25
  to 28: dungeons resolved: 13 (the Timed dungeon on Outpost (-3,0)); cities hit: Outpost (-3,0) lost 750 defence and
  1200 people; cities fallen: none; no surge.", and the log says the same:

  `PLAY LOOP: at the forge, days 25 to 28: dungeons resolved: 13 (the Timed dungeon on Outpost (-3,0)); cities hit: Outpost (-3,0) lost 750 defence and 1200 people; cities fallen: none; no surge`

  A dungeon that leaves the map while you are at the forge has resolved and hit its city in those days; clearing
  another dungeon never takes it.

- **Click "2 x Stone +1 into one +2".** Two +1 stones become one +2 for 50 gold, and no day passes. A
  combine costs 50 gold at the lowest rung and twice as much for each rung above it.
- **In the log:**

  `PLAY LOOP: combined two +1 upgrade stones into one +2 for 50 gold: 12 +1 and 20 +2 held`

- **A worn piece raised past the Consumption Threshold** asks that question on the second press, and a third press
  raises it and marks the character, as wearing a piece past it does.
- **During a walk** the screen opens from the map as well, to be read, and every Upgrade and Combine says "The forge can
  be used in the capital, not during a walk." and changes nothing.
- **Close** the screen with its Close button.

### 17. Socket a gem at the forge, and take it out again

Gems drop rarely (step 18), so put some in the bag from the console first: `Cataclysm.GrantGem Gem_Of_Life 3 2` gives
two Superb Of Life, and `Cataclysm.GrantGem Gem_Of_The_Viper 3` one Superb Of The Viper. A Jeweler's Setting Agent and Dismantling Dust are Common materials and drop on the walks.

- **Hover a gem in the bag.** Its tooltip names it, its rarity and type, its effect at that rarity ("Increases HP by
  25%") and the socket it fits ("Fits a Defense socket").
- **Click "Forge", then a piece with sockets.** The line under the buttons lists them: "Sockets: Attack socket: empty;
  Defense socket: empty". Each empty socket offers every carried gem that fits it: "Socket Of Life (Superb) into 2
  Defense". A gem of another type is not offered for that socket.
- **Click it.** The line asks first: "Press again to socket Of Life (Superb) into the Defense socket: one Jeweler's
  Setting Agent, 510 gold, residue 52 to 57, 1 day of the run." Click it again. The piece's sockets now show "Defense socket: Of
  Life (Superb)", one Of Life and one Setting Agent are gone, and a day passes. Worn, the character sheet's maximum
  health rises by 25%.
- **In the log:**

  `PLAY LOOP: socketed Of Life (Superb) into the Defense socket of Everyday Helm for 510 gold; residue 52 to 57; it cost 1 day, day 26 to day 27`

- **Click "Unsocket Of Life from 2"**, twice. One Dismantling Dust and 535 gold are used, Of Life is
  back in the bag, and a day passes. With no Dust it says "Unsocketing a gem takes Dismantling Dust; 0 held." and nothing moves.
- **In the log:**

  `PLAY LOOP: unsocketed Of Life (Superb) from Everyday Helm for 535 gold, back to the bag; residue 57 to 60; it cost 1 day, day 27 to day 28`

- **Dropping a gem stack** from the bag puts the whole stack on the floor as one gem drop, named "Of The Viper
  (Superb)", which comes back into its stack without a click when walked near (issue #46, slice G5).

### 18. Kill creatures until a gem drops

Gems drop from kills (issue #46, slice G5). They are rare: about one a floor when every creature on it is killed, more
often from a Boss (3.4% a kill) or a Cataclysm Boss (8.2%) than from a Common creature (0.1%).

- **A gem on the floor** is named with its rarity, "Of Rot (Everyday)", in that rarity's colour and border, and can be
  read from across the room, as a crafting material can.
- **Walk near it.** It comes to you without a click, within the fifteen metres a material does, and the bag shows it on
  the stack of that gem and rarity. No PLAY LOOP line says so: a gem is a quantity, as a material is, and neither is
  logged when taken.
- **At difficulty tier 1** about eight gems in ten are Everyday or Quality, by gear's own rarity roll; a higher tier
  shifts that towards the rarer rungs.

### 19. Combine two gems into one of the next rarity

At the forge (step 16), each gem stack the bag holds below Cataclysmic has a button (issue #46, slice G6).

- **Click "2 x Of Rot (Everyday) into one Quality".** It is done on one press, as a stone
  combine is: two Everyday Of Rot leave the bag, one Quality Of Rot joins it, 50 gold is paid, and no day passes. A gem
  combine costs what a stone combine of the same rung costs (issue #2830): 50 gold for Everyday, 100 for Quality, and
  so on, doubling.
- **In the log:**

  `PLAY LOOP: combined two Of Rot (Everyday) into one Of Rot (Quality) for 50 gold: 0 Everyday and 1 Quality held`

- **There is no limit by difficulty tier**: two Quality gems make a Superb one at tier 1. With one gem of a kind and
  rarity it says "Combining takes two Of Rot (Everyday); 1 held." and nothing moves.

### 20. Add a socket to a piece, and change a socket's type

At the forge (step 16), for a piece chosen (issue #46, slice G9). A Shattered Core (Rare) and a Focusing Lens (Very
Rare) drop on the walks, rarely: about 1 crafting material drop in 130 is a Shattered Core, and 1 in 430 a Focusing
Lens. So put some in the bag from the console first: `Cataclysm.GrantMaterial Material_Shattered_Core 2` gives two
Shattered Cores, and `Cataclysm.GrantMaterial Material_Focusing_Lens` one Focusing Lens. A row that is no crafting
material, a gem's for one, is refused: "Gem_Of_Life is no crafting material in the crafting material table."

- **A piece below its slot's most sockets** has a button "Add a socket (3 of 6)": a Chest takes 6, a Helm 2, a Ring 1,
  a two-handed weapon 6.
- **Click it.** The line asks first: "Press again to add a socket: one Shattered Core, 1,200 gold, residue 30 to 45, 3
  days of the run; its type is rolled." Click it again. The piece's sockets gain an empty one of type Attack, Defense or
  Utility, the Shattered Core is gone, and three days pass. **The type is the same if you reload and add it again on
  the same day**: it is rolled from the piece and the run's day, so a reload cannot change it.
- **In the log:**

  `PLAY LOOP: added socket 3 to Everyday Jerkin for 1,200 gold, rolled Defense; residue 30 to 45; it cost 3 days, day 28 to day 31`

- **Each empty socket** has two buttons, one for each type it is not: "Make socket 3 Attack", "Make socket 3 Utility".
  A socket holding a gem has none ("Unsocket the gem first."), nor has a socket for any gem.
- **Click one**, twice: "Press again to make socket 3 a Utility socket: one Focusing Lens, 950 gold, residue 45 to 55,
  2 days of the run." The socket is now a Utility socket, the Focusing Lens is gone, and two days pass.
- **In the log:**

  `PLAY LOOP: made socket 3 of Everyday Jerkin Utility, from Defense, for 950 gold; residue 45 to 55; it cost 2 days, day 31 to day 33`

- **At the slot's most sockets** the add button is gone; pressed before it went, it says "That piece holds its most
  sockets, 6." and nothing moves.

### 21. Reroll, perfect and raise the tier of an affix

At the forge (step 16), for a piece chosen that has affixes (issue #47, slice F1). A Corrupted Mote is common (about 1
crafting material drop in 8), a Potency Crystal uncommon (about 1 in 27) and a Primal Spark extremely rare (about 1 in
1,705), so put some in the bag from the console first: `Cataclysm.GrantMaterial Material_Corrupted_Mote 2`,
`Cataclysm.GrantMaterial Material_Potency_Crystal` and `Cataclysm.GrantMaterial Material_Primal_Spark`.

- **The piece's detail lists its affixes**, numbered from 1, each as its tool tip reads it, with its tier and its roll:
  "Affixes: 1. +3 to evasion (tier 2), roll 50 percent; 2. +40 to armor (tier 4), roll 25 percent".
- **Each affix has up to three buttons, each naming the affix as the card does**: "Reroll: +3 to evasion", "Perfect:
  +3 to evasion" while its roll is below 100 percent, and "Raise tier: +3 to evasion, 2 to 3" while its tier is below 7, ending with the tier learned, "(learned up to
  N)" or "(not learned)": a raise past it is refused.
- **Click "Reroll: +3 to evasion"**, twice. The first press asks: "Press again to reroll affix 1: one Corrupted Mote, 450 gold,
  residue 40 to 42, 0 days of the run; its roll, now 50 percent of tier 2's range, is drawn again and can fall." The
  roll is drawn again anywhere in the tier's range, and the tier stays. Below 100 residue no day passes. **The roll is
  the same if you reload and reroll again on the same day**: it is drawn from the piece and the run's day.
- **In the log:**

  `PLAY LOOP: rerolled affix 1 of Quality Helm for 450 gold, its roll 50 to 11 percent of tier 2; residue 40 to 42; it cost 0 days, day 20 to day 20`

- **Click "Perfect: +3 to evasion"**, twice: one Primal Spark, 50 residue and five days. The roll is 100 percent, always.
- **In the log:**

  `PLAY LOOP: perfected affix 1 of Quality Helm for 2,300 gold, its roll 11 to 100 percent of tier 2; residue 42 to 92; it cost 5 days, day 20 to day 25`

- **Click "Raise tier: +40 to armor, 4 to 5"**, twice: one Potency Crystal, 10 residue and one day for each tier the affix has
  (tier 4: 40 residue, 4 days), and the roll is kept.
- **In the log:**

  `PLAY LOOP: raised affix 2 of Quality Helm for 710 gold from tier 4 to tier 5, its roll kept at 25 percent; residue 92 to 132; it cost 4 days, day 25 to day 29`

- **At tier 7 the raise button is gone**, and at a roll of 100 percent the perfect button is. With no material, the
  first press says so and nothing moves: "Raising an affix's tier takes a Potency Crystal; 0 held."

### 22. Add a chosen affix to a piece, and shift an affix to another stat

At the forge (step 16), for a piece chosen (issue #47, slice F2). Schematic Fragments are common (about 1 crafting
material drop in 8) and a Crystal of Instability very rare (about 1 in 426), so put some in the bag from the console
first: `Cataclysm.GrantMaterial Material_Schematic_Fragments 2` and `Cataclysm.GrantMaterial
Material_Crystal_of_Instability`.

- **A piece with a free affix slot of the four** (Everyday, Quality or Superb, a piece with no affix, or a Legendary
  made before 2026-12-09 with three affixes and its enchantment) shows "Affix to add:
  Flat maximum health (prefix), 1 of 27, at tier 1" under its detail, and five buttons: "Previous affix", "Next affix",
  "Lower tier", "Raise tier" and "Add Flat maximum health at tier 1". The list holds only affixes the piece's slot can
  roll and none of a stat it already has. A piece holding four affixes, Masterful and up, says "No affix can be added:
  that piece holds four affixes."
- **Step to an affix and a tier, then click "Add ..."**, twice. The first press asks: "Press again to add Flat block
  chance at tier 3 as affix 3, making the piece Superb: Schematic Fragments, 450 gold, residue 40 to 55, 3 days of the
  run; its roll is drawn in the tier." The piece gains the affix and is one rarity higher; 5 residue and one day for
  each tier.
- **In the log:**

  `PLAY LOOP: added Flat block chance at tier 3 to Quality Helm for 450 gold as affix 3, making it Superb; residue 40 to 55; it cost 3 days, day 20 to day 23`

- **Each affix has "Shift: <the affix>"**. Click it twice: "Press again to shift affix 1, Flat evasion, to another stat,
  keeping tier 2 and its roll: one Crystal of Instability, 525 gold, residue 55 to 70, 1 day of the run; the new stat is
  drawn." The affix becomes another of its prefix or suffix pool, never one the piece already has, at the same tier and
  roll. **It is the same if you reload and shift again on the same day.**
- **In the log:**

  `PLAY LOOP: shifted affix 1 of Superb Helm for 525 gold from Flat evasion to Increased maximum mana, tier 2 kept; residue 55 to 70; it cost 1 day, day 23 to day 24`

### 23. Infuse a weapon with a damage type, and change one

At the forge (step 16), for a weapon chosen (issue #47, slice F4). An Elemental Cinder is uncommon (about 1 crafting
material drop in 27), a Prismatic Catalyst rare (about 1 in 128) and a Sovereign Ingot very rare (about 1 in 426), so
put some in the bag from the console first: `Cataclysm.GrantMaterial Material_Elemental_Cinder`,
`Cataclysm.GrantMaterial Material_Sovereign_Ingot` and `Cataclysm.GrantMaterial Material_Prismatic_Catalyst`.

- **A weapon's detail lists its damage types**: "Damage types: War, Death; 2 of at most 4." A one-handed weapon holds at
  most 4, a two-handed one 8, and never more than the types with skills for its weapon type (a Shield has one, War,
  until more of its skills are written).
- **Below its maximum** it has "Infuse a random damage type" and "Infuse Demonic" for each type it can take and lacks;
  **while any type is left** it has "Change War" for each type it carries, at the maximum too.
- **Click "Infuse a random damage type"**, twice: "Press again to infuse a random damage type: one Elemental Cinder, 450
  gold, residue 40 to 50, 1 day of the run; the type is drawn among those the weapon can take." The weapon gains a type,
  last. **It is the same type if you reload and infuse again on the same day.**
- **In the log:**

  `PLAY LOOP: infused Quality Sword with Chaos, drawn, for 450 gold; residue 40 to 50; it cost 1 day, day 20 to day 21`

- **Click "Infuse Demonic"**, twice: a Sovereign Ingot, 50 residue and five days, and the weapon carries Demonic.
- **In the log:**

  `PLAY LOOP: infused Quality Sword with Demonic, chosen, for 2,500 gold; residue 50 to 100; it cost 5 days, day 21 to day 26`

- **Click "Change War"**, twice: a Prismatic Catalyst and 20 residue; War is replaced, in its place, by a type the
  weapon lacks, drawn. The trees and skills the weapon opens follow its types, as when you swap weapons.
- **In the log:**

  `PLAY LOOP: changed War on Quality Sword to Famine for 750 gold; residue 100 to 120; it cost 1 day, day 26 to day 27`

- **The weapon you were given at creation** takes the infusions, and a change of any type the forge added, but has no
  change button for its first type, the one you chose at creation. Its detail line ends "War was chosen at creation and
  stays." (with your type in place of War). A type the forge added is still on it after you save, quit and load the
  character (issue #2845, option (b)).

### 24. Imprint an enchantment on a piece, and change an enchantment's drawback

At the forge (step 16), for a piece chosen (issue #47, slice F3). An Aetherial Shard (Rare) and a Regret Essence
(Extremely Rare) drop on the walks, rarely, so put some in the bag from the console first:
`Cataclysm.GrantMaterial Material_Aetherial_Shard 2` gives two Aetherial Shards, and
`Cataclysm.GrantMaterial Material_Regret_Essence` one Regret Essence. An imprint needs a piece with four affixes and
fewer than four enchantments, Masterful and up, raised to +4 (step 16's upgrade), because the Legendary it becomes needs
gear level 4. It gives nothing up: since 2026-12-09 an enchantment has a slot of its own.

- **A Masterful piece** has one button, "Imprint a random enchantment", and the screen's detail shows "Enchantments (0 of
  4)" under its affix list (step 21). A piece with fewer than four affixes (Everyday, Quality, Superb) has none, and
  neither does one holding four enchantments.
- **The tool tip** of any piece of gear shows "Affixes (n of 4)" above its affixes, and a piece with four affixes or
  an enchantment shows "Enchantments (n of 4)" above its enchantments.
- **Click it.** The line asks first: "Press again to imprint an enchantment: one Aetherial Shard, 2,300 gold, residue
  180 to 185, 3 days of the run; the piece becomes Legendary, keeps its four affixes, and the enchantment is drawn at
  random." Click it again. The piece is Legendary with its four affixes and one enchantment and its drawback, the
  detail reads "Enchantments (1 of 4): 1. ...", the Aetherial Shard is gone, and three days pass. **The enchantment is
  the same if you reload and imprint it again on the same day**: it is drawn from the piece and the run's day.
- **In the log:**

  `PLAY LOOP: imprinted Gain 20% increased health, drawback You have no armor, on Masterful Helm of Warding, for 2,300 gold; residue 180 to 185; it cost 3 days, day 20 to day 23`

- **Press an imprint button again at +4.** It says "A Mythical piece needs gear level 6, and that piece is +4. Upgrade it
  first." and nothing moves.
- **Each enchantment** that is not a set's has a button "Change <its drawback>", the drawback's own words. Click it
  twice: "Press again to change the drawback of Gain 20% increased health: one Regret Essence, 8,225 gold, residue 185
  to 285, 8 days of the run; a different drawback is drawn at random." The enchantment keeps its benefit and its number,
  and its drawback is a different one, never milder than the benefit.
- **In the log:**

  `PLAY LOOP: changed the drawback of Gain 20% increased health on Legendary Helm of Warding from You have no armor to 80% of your health is reserved for 8,225 gold; residue 185 to 285; it cost 8 days, day 23 to day 31`

### 25. Use a Chaos Stabilizer and Tainted Shards with a craft, and cleanse a piece

At the forge (step 16), for a piece chosen (issue #47, slice F5). A Chaos Stabilizer is rare (about 1 crafting
material drop in 128), a Tainted Shard uncommon (about 1 in 27) and a Purified Essence extremely rare (about 1 in
1,705), so put some in the bag from the console first: `Cataclysm.GrantMaterial Material_Chaos_Stabilizer`,
`Cataclysm.GrantMaterial Material_Tainted_Shard 2` and `Cataclysm.GrantMaterial Material_Purified_Essence`.

- **The piece's buttons gain** "Use a Chaos Stabilizer (halves this craft's residue)", "Tainted Shards: 0 of 2 held" and
  "Cleanse half the residue", each with the count held in its material column. The first two are one press each: the
  Stabilizer turns on and off, its row lifted while on, and each press
  of the Shards asks for one more, back to none after the number held. They apply to whichever craft you press next on
  this piece, and go back to none when you choose another piece.
- **Turn the Stabilizer on, ask for 1 Shard, and press a craft**, on a piece carrying 250 residue: "Add a socket", say.
  Its first press says what the options do: "... With a Chaos Stabilizer: residue 250 to 257.5, not 265. With 1
  Tainted Shard: 4 days, not 5. The options cost 3,000 gold more." The Stabilizer halves the residue the craft adds; a
  Shard removes one day of the residue's penalty (a day for each 100 residue), never one of the craft's own days.
- **Press it again.** The craft's own line, then:

  `PLAY LOOP: used a Chaos Stabilizer and 1 Tainted Shard on Quality Helm for 3,000 gold: 7.5 residue and 1 day saved`

- **Ask for more Shards than the penalty days**, 2 on a piece carrying 150 residue, and the first press refuses: "This
  craft has 1 day of the residue's
  penalty, so at most 1 Tainted Shard can be used." Below 100 residue a craft has no penalty day for a Shard.
- **Click "Cleanse half the residue"**, twice, on a piece carrying 1,200 residue: "Press again to cleanse half the
  residue: one Purified Essence, 6,250 gold, residue 1200 to 600, 3 days of the run." A day for each 500 residue, or
  part of it, and at least one. A worn piece is never asked the Consumption Threshold question here: the residue falls.
- **In the log:**

  `PLAY LOOP: cleansed Quality Helm for 6,250 gold: residue 1200 to 600; it cost 3 days, day 20 to day 23`

- **A character already marked by Consumption stays marked** after a cleanse: only killing the double clears it.

### 26. Dismantle a carried piece

At the forge (step 16), for a CARRIED piece chosen (issue #2848, slice S2). A dismantle costs no gold, no days and no
material, and it destroys the piece.

- **A carried piece with a rarity** has a button "Dismantle this piece (it is destroyed)". A worn piece has none, and
  the weapon made at creation has none.
- **Click it.** The line asks first, for a Masterful helm raised from +0 to +4 with a Superb gem in its one socket:
  "Press again to dismantle Masterful Helm of Warding: it is destroyed, and gives back 1 gem and 4 upgrade stones
  (+1, +2, +3, +4), and about 0.06 Schematic Fragments, 0.02 Dismantling Dust and 0.03 upgrade stones drawn at random.
  No gold, no days."
  - The gem and the refund, one upgrade stone of each level the piece was raised through, are certain.
  - The rest is drawn: the whole part always, and the fraction as one more with that chance.
- **Click it again.** The piece leaves the bag. The gem, the stones and whatever was drawn join it, and the line says
  what: "Dismantled. It gave 4 upgrade stones (+1, +2, +3, +4), Of Life (Superb)."
- **In the log:**

  `PLAY LOOP: dismantled Masterful Helm of Warding into 4 upgrade stones (+1, +2, +3, +4), Of Life (Superb); no gold and no days, day 20`

- **It teaches every affix on the piece** (crafting slice 3, issue #2919): each one becomes known to one tier more
  than it was, or to the affix's own tier on the piece when that is higher, at most tier 7. A helm with Flat life at
  tier 3 and Flat armor at tier 1, neither known before, teaches both, and the log says so on a second line:

  `PLAY LOOP: learned at the forge from Masterful Helm of Warding: Flat life to tier 3, Flat armor to tier 1`

  - **Then choose a piece with a free affix slot** and look at "Affix to add": only learned affixes are offered, and
    the one added is always tier 1. With nothing learned it says "No affix you have learned fits that piece.
    Dismantling a piece teaches the affixes on it."
  - **"Raise tier"** on Flat armor at tier 1 is refused until tier 2 is learned, naming both tiers. Dismantle another
    piece with Flat armor and it is offered: it takes 2 base days, the tier it reaches.
  - **The learning is kept by lethality mode**, as the gold is: a Hardcore character has learned nothing a Standard one
    learned, and a Solo Self-Found character keeps its own. It survives a save and a load.
- **A piece that dropped at +4** (a Legendary) refunds nothing for those four levels: no stone was spent on them.
- **Salvage Protocol and Disassembly Expert** (the empire tree's Artisan branch) raise the drawn yields: 2.5% a point,
  and 20% more on Superb and above. They never raise the refund.

### 27. Sell a carried piece to the merchant

In the capital, between walks (issue #48, slice S1). Open the empire map (M) and click **"Merchant"**, under the
"Forge" button.

- **The screen lists every carried piece of gear** with what it sells for, and the gold held above them. Worn pieces,
  materials and gems are not listed. A piece sells for 100 gold for each tier of each affix, 500 for each enchantment
  and 200 for each upgrade level, the same at every difficulty tier: a +0 piece with one tier 1 affix sells for 100
  gold, and a +3 piece with four tier 1 affixes and no enchantment for 1,000.
- **Click a piece, then "Sell" twice.** For a +3 Masterful piece with four tier 1 affixes, holding 100 gold, the first
  press asks: "Sell Masterful Handwraps of Warding for 1,000 gold? Press Sell again to sell it." The second sells it: the piece leaves the bag, the gold held rises, and **no day passes**. Clicking
  another piece between the two presses cancels the question.
- **During a walk** the screen opens, and "Sell" says "The merchant trades in the capital, not during a walk."
- **In the log:**

  `PLAY LOOP: sold Masterful Handwraps of Warding, +3, for 1,000 gold; 1,100 gold held`

- **Buying from the merchant's stock and buying back a sale** (crafting slice 5). The rules and their saving are in
  the game; the Buy and Buy back tabs are not on the screen yet, so these lines cannot be reached from Play until the
  screen part of the slice lands. When they can, a purchase and a buy back each say one line:

  `PLAY LOOP: bought Superb Greatsword of Ruin, +0, for 1,050 gold; 150 gold held`

  `PLAY LOOP: bought back Masterful Handwraps of Warding, +3, for 1,000 gold; 100 gold held`

### 28. Choose The Soul Forge or The Master Tinkerer in the empire tree, and craft until it fires

The two crafting options of the empire tree's centre milestones (issue #47, slice F6). The Soul Forge is the third
option of Edicts of Power, which opens at 50 points spent in the tree; The Master Tinkerer is the second of The Imperial
Vanguard, which opens at 100. Neither is greyed any more. With Imperial Prowess, either can be the extra option.

- **With The Soul Forge chosen and its point bought, upgrade a piece at the forge.** The first press ends: "The Soul
  Forge: a 15% chance it rises two levels instead of one." It costs what one level costs. About one upgrade in seven
  rises two, never past +10. When it does, after the upgrade's own line:

  `PLAY LOOP: The Soul Forge raised Quality Helm two levels, +3 to +5`

- **With The Master Tinkerer chosen and its point bought, imprint an enchantment or change a drawback.** The first press
  ends: "The Master Tinkerer: a 5% chance of a critical success, its rolls drawn twice with the better kept, taking no
  days." About one craft in twenty is a critical success: the enchantment's benefit is the better of two rolls and its
  drawback the milder of two, no day of the run passes, and the residue, the gold and the material are still taken. After
  the craft's own line:

  `PLAY LOOP: a critical success on Quality Helm: the rolls were drawn twice with the better kept, and the craft took no days`

- **The outcome is not shown before the press**, only the chance. The same piece on the same day draws the same, so a
  reload does not change it.

### 29. Take the forge's gold nodes in the empire tree, and see a forge price fall

The five gold nodes of the empire tree's Artisan branch (issue #47, slice F6a). With none held, note the gold of an
upgrade at the forge (step 16), say 4,500 for a +2 helm carrying 250 residue.

- **Buy Workshop Upgrades to 8 points and Apprentice Oversight.** The same upgrade's question now names 3,060 gold and
  ends: "The empire tree's forge nodes take 32% off its gold." Workshop Upgrades takes 1.5% a point from every forge
  price; Apprentice Oversight 20% more when the craft's material is tier 1 or 2 (the +3 stone is tier 2). A +5 upgrade,
  whose stone is tier 3, takes only Workshop Upgrades' 12%.
- **Architectural Synergy** takes 1% a point for each 10 points spent in the Treasury branch, at most 30%. **Treasury
  Synergy** takes 1% for each 50,000 gold (at tier 1) spent at the forge since the count began, at most 30%. All four
  together are held at 75% off.
- **Forge Upgrades** gives a 1% a point chance that a craft costs a tenth less. When it lands the question adds "Forge
  Upgrades' tenth is in it." The same piece on the same day always draws the same, so a reload does not change it.
- **The price named is the price paid**, and a character holding the discounted price is not refused.

### 30. Take the forge's material nodes in the empire tree, and see a craft keep its materials

The three material nodes of the empire tree's Artisan branch (issue #47, slice F6b).

- **Buy Material Conservation to 10 points.** About one item craft in five then keeps its tier 1 and 2 materials:
  upgrade stones up to +4, the Corrupted Mote, the Jeweler's Setting Agent, a Tainted Shard spent as an option. When it
  will, the craft's question ends, for a +2 to +3 upgrade: "The empire tree keeps 2 Upgrade Stone +3 (Material
  Conservation)." After the craft its stones are still in the bag, and after the craft's own line:

  `PLAY LOOP: the empire tree kept 2 Upgrade Stone +3 (Material Conservation) at the forge on Quality Helm`

- **Resource Management** (1% a point, 20% at 20) keeps the tier 3 to 5 materials the same way: stones from +5, the
  Chaos Stabilizer, the Primal Spark, the Purified Essence of a cleanse.
- **Tempting Fate**: on a piece carrying more than 500 residue, about one craft in seven returns every material it used,
  and the words name Tempting Fate alone.
- **The combines never keep a stone**, and a gem socketed is not kept. The same piece on the same day always draws the
  same, so a reload does not change it.

### 31. Take the forge's residue and day nodes in the empire tree, and see a craft cost less of both

The eight residue and day nodes of the empire tree's Artisan branch (#2741's crafting group, slices C1 and C2). With
none held, note an upgrade's question at the forge: for a +2 helm carrying 250 residue to +3, "residue 250 to 275" and
5 days.

- **Buy Tool Maintenance to 8 points and Master Craftsman to 10.** The same question now ends: "The empire tree's
  crafting nodes: residue 250 to 266.6, not 275; 1 day, not 5." After the upgrade the helm carries 266.6 residue and one
  day of the run has passed.
- **Limited Knowledge** takes 2.5% a point more off the residue of a craft on a piece below +6; **Heat Shielding** 2.5%
  a point off a craft whose own material is tier 3 or above (an upgrade to +5 and higher); both multiply.
- **Stable Compounds** makes a Chaos Stabilizer keep less of what a craft adds: a quarter at 10 points, not a half.
- **Master's Touch**: on a piece carrying residue, 1% for each whole 100 of it that a craft leaves it at 0; when it will,
  the question says "Master's Touch and the empire tree's crafting nodes: residue 640 to 0, not 690." The same piece on
  the same day always draws the same.
- **Industrial Speed** (10% a point, half at 5) and **Sovereign's Assembly** (half) take a share of a craft's days. A craft that took
  at least one day still takes one; a reroll that took none still takes none. The cleanse's days come down the same way.

### 32. Take the forge's affix nodes in the empire tree, and see a craft change more than it was asked to

The five affix nodes of the empire tree's Artisan branch (issue #2741, crafting slices C3 and C4).

- **Buy Rough Draft to 8 points and Quality Materials to 10.** Every priced question at the forge now ends: "The
  empire tree's affix nodes: a 16% chance of a Rough Draft affix, which no craft can change; a 50% chance one affix's
  roll is made its best." Upgrade a Quality Helm. After the craft one of its affixes may read 100 percent of its tier's
  range, the helm may have gained a Rough Draft affix at the run's best drop tier (tier 2 on a tier 1 run), and after
  the craft's own line:

  `PLAY LOOP: the empire tree's affix nodes, at the forge on Quality Helm: added Flat armor at tier 2 as its Rough Draft affix, which no craft can change; made Flat evasion's roll its best, 37 to 100 percent`

- **The Rough Draft affix sits under its own heading,** "Rough Draft affix (no craft can change it)", below the four in
  the tool tip and on the forge card, and "Affixes (n of 4)" does not count it. The rarity does not change. A piece
  with four affixes can gain one too (empire tree slices 6 and 7, 2026-12-17); a piece that has one gains no other. No
  forge button offers a craft on it. The merchant pays for it like any other affix, and a dismantle teaches it.
- **A piece whose rolls are all at the top** has none made its best: the line names only what happened, and no line is
  said when nothing did.
- **Apprentice Smith** (1% a point) raises one affix below tier 7 a tier and keeps its roll; the line says "raised
  Flat armor from tier 2 to tier 3".
- **Master's Workshop and Precision Crafting** act on a roll the forge draws: a reroll's and an added affix's. The
  reroll's question says, at 15 points each, "Its roll is drawn from 30 percent up, with a 45% chance from 75 percent
  up." A reroll then never falls below 30 percent of the range.
- **A dismantle** is never changed by them. The same piece on the same day always draws the same, so a reload does
  not change what happened.

### 33. Take Ancient Techniques and Residue Protocols in the empire tree

Two more crafting nodes of the empire tree's Artisan branch (issue #2741, crafting slice C6).

- **Ancient Techniques** at 10 points: a craft on a piece that already has four affixes takes 10 days fewer, and still
  at least one; the question's words name the days, as Master Craftsman's do. A piece with three affixes takes no fewer.
- **Residue Protocols** at 10 points: the character sheet's line reads "Worn Residue 750 of 4000 (tier 1), 50% ignored
  by Residue Protocols" for 1,500 worn. Putting on a piece is asked about the Consumption Threshold only when the counted
  total crosses it, and so is a forge craft on a worn piece. Each piece still shows its own residue, and a craft's gold
  and days are unchanged.

### 34. Pause with Esc

The project owner, 2026-11-24: "Offline and online, pause is a must". Anywhere in a level: the capital or a dungeon.

- **Press Esc with no screen open.** The game dims, and a panel says "Paused", with a Resume button and "Esc resumes
  as well". Everything stops: creatures, their attacks, projectiles, a burn's ticks, the cooldown sweeps on the skill
  bar. The log says `The game is paused. Esc, or the pause screen's Resume, lets it run again.`
- **Press Quieter and Louder on the three volume rows,** Master, Combat and Voices. Each line moves by 10% and stops at
  0% and 100%. In the console, `Cataclysm.PlaySound Combat_Hit` is quieter with Master or Combat turned down, and
  `Cataclysm.PlaySound Voice_Brute_Attack` with Master or Voices. Both play while the game is paused.
- **Press Esc again,** or click Resume. Everything goes on from where it stopped, and the log says
  `The game runs again.`
- **Open a screen (I, C, P, K, L or M) and press Esc.** The screen closes and the game does **not** pause. A second Esc
  pauses. With two screens open, one Esc closes both.
- **In a dungeon, with a floor object's choice panel open,** Esc closes it as its leave button does, choosing nothing.
- **Shift+Esc stops Play,** and plain Esc no longer does. If plain Esc still stops Play, the editor did not take the
  project's setting: say so, and use `Cataclysm.PauseGame` in the console to pause meanwhile.

### 35. Take Flawless Production and Residue Mastery, and make an Exalted piece

Two crafting nodes of the empire tree's Artisan branch (empire tree slices 6 and 7, 2026-12-17).

- **Buy Flawless Production to 25 points.** Every priced question at the forge ends "...a 25% chance the piece becomes
  Exalted." Craft on a piece until one says, after the craft's own line,
  `PLAY LOOP: the empire tree's affix nodes, at the forge on Quality Helm: made the piece Exalted, every affix 50% above its maximum`.
- **Hover the piece.** Under its name: "Exalted: every affix 50% above its maximum". Each affix's value is its tier's
  highest value times 1.5: Flat armor at tier 5 on a +0 helm reads 89 (its range is 50 to 59). The forge card shows
  "Exalted" beside the rarity and "tier 5, Exalted" where the roll would be. The character sheet's armor rises by the
  same amount when it is worn.
- **Try to reroll or perfect an affix on it.** Both are refused: "An Exalted piece shows every affix at 50% above its
  maximum; rerolling it would change nothing." Raising a tier still works, and the value rises to the new tier's
  maximum times 1.5.
- **Buy Residue Mastery to 10 points** and wear pieces totalling 1,000 residue. The question's chance rises by 10%
  (5% for each whole 500 worn), to at most 20% from this node however much is worn.
- **Save, quit and load.** The piece is still Exalted, and a Rough Draft affix is still there.

### 36. Take Auto-Loot, and see what the loot filter hides sold or dismantled

- Buy **Auto-Loot** in the Explorer branch of the empire tree. **You should see** the list on the left ask what it does: choose **Auto-Seller** or
  **Auto-Shatter**. Click its mark again, between dungeons, to change the choice.
- Press **L** and use a loot filter that hides gear, "Hide worse than worn" or "Strict". Then kill creatures in a dungeon.
- **You should see** a line above the skill bar, such as "Auto-Loot sold 3 hidden items for 120 gold", and more gold. With Auto-Shatter it says what
  the pieces gave; most give nothing by themselves. Hold **Left Alt**: no hidden gear lies there any more.
- **In the log:**

  `PLAY LOOP: Auto-Loot sold 3 hidden items for 120 gold`
  `PLAY LOOP: Auto-Loot dismantled 2 hidden items: 1 Schematic Fragment, 1 enchantment learned`
  `PLAY LOOP: learned from Quality Torc of Warding, which Auto-Loot dismantled: Flat armor to tier 1`

### 37. Change a piece's base at the forge

At the forge (step 16), for a piece chosen: the last group of the Forge tab, **CHANGE BASE**. It needs no material.

- **You should see every base the piece can become at once**, with no list to click through. For a Helm: the line
  "Base now: Helm: +80 to armor", then Circlet, Diadem, Hood and Visage, each with its gold and days, and under
  each its built-in stats at this piece's level beside today's: "+2% to evasion, new; loses +80 to armor". A weapon
  lists the bases of its weapon type, and a higher or lower figure reads "up" or "down": for a Greatsword, the
  Claymore's "+54 to attack damage, down 8; 6% increased area of effect, new".
- **Click "Hood".** The message asks: "Press again to change its base from Helm to Hood: 500 gold, residue 0 to 10,
  1 day of the run. Everything else on the piece is kept." The button at the foot reads "Change to Hood: 500 gold, 1 day". Clicking
  another base chooses that one instead.
- **Click the button at the foot.** "Its base is Hood now, from Helm. It cost 500 gold and 1 day of the run." Hover the piece:
  its name and its built-in stats are the Hood's; its affixes, enchantments, sockets, gems and level are as they were.
  A piece you wear stays worn, and the character sheet follows the new built-in stats.
- **In the log:**

  `PLAY LOOP: changed the base of Quality Helm to Hood for 500 gold; residue 0 to 10; it cost 1 day, day 20 to day 21`

- **With too little gold**, one line under CHANGE BASE says "Changing the base takes 500 gold; 120 gold held.", and the
  bases under it are greyed with their price.
- **Save, quit and load.** The piece is still the new base.

## If a step does not show what it should

Note the step, and copy its PLAY LOOP lines. A line that is missing means that step did not run. A line whose figures
disagree with the screen means the screen or the line is wrong, and the line says which figures the game held.
